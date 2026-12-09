/* MiniSharp compiler - calls: methods, overloads, built-in functions, List / Dictionary methods, delegates. */
#include "compiler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

/* ---------- calls ---------- */
void args_for(C* c, Expr* e, Type** params, int np, const char* what) { args_for_ro(c, e, params, np, what, 0); }
static void one_arg(C* c, Expr* e, int i, Type* pt, const char* what, uint32_t ro) {
    char buf[120]; snprintf(buf, sizeof buf, "argument %d of %s", i + 1, what);
    if (pt->k == T_FUNC || (pt->k == T_CLASS && e->args[i]->k == E_COND) || small_const(pt, e->args[i])) { expr_to(c, e->args[i], pt, e->args[i]->line, buf); c->line = e->line; return; }
    Type* t = compile_expr(c, e->args[i]);
    c->line = e->line;
    if (pt->k == T_ANY && (type_isobj(t) || t->k == T_ENUM || t->k == T_OBJECT)) { emit_tostr(c, t, 0, e->line); t = &tString; }   /* may call an override of ToString */
    coerce(c, t, pt, e->args[i]->line, buf);
    if (!(i < 32 && (ro >> i & 1))) copy_struct(c, e->args[i], pt);
}
static int has_named(Expr* e) {
    for (int i = 0; i < e->nargs; i++) if (e->args[i] && e->args[i]->argName) return 1;
    return 0;
}
void args_for_ro(C* c, Expr* e, Type** params, int np, const char* what, uint32_t ro) {
    for (int i = 0; i < e->nargs; i++)
        if (e->args[i]->argName)
            cfail(c, e->args[i]->line, "'%.*s:' - %s does not take arguments by name; pass them in order, without names",
                  e->args[i]->argNameLen, e->args[i]->argName, what);
    if (e->nargs != np) cfail(c, e->line, "%s takes %d argument%s, but %d were given", what, np, np == 1 ? "" : "s", e->nargs);
    for (int i = 0; i < np; i++) one_arg(c, e, i, params[i], what, ro);
}

/* PM_* of parameter i of m */
static int pmode(CMethod* m, int i) { return i >= 32 ? PM_NONE : (m->refs >> i & 1) ? PM_REF : (m->outs >> i & 1) ? PM_OUT : PM_NONE; }

/* 'ref x' / 'out x' / 'out var x' for a ref / out parameter: pushes the variable's cell (the scan before the method
   put every variable passed this way in a cell). For now only local variables and parameters, not fields or elements. */
static void ref_arg(C* c, Expr* a, int i, Type* pt, int mode, const char* what) {
    const char* kw = mode == PM_REF ? "ref" : "out";
    if (a->k != E_OUT || (a->op == 1) != (mode == PM_REF))
        cfail(c, a->line, "argument %d of %s must be passed with '%s', e.g. %s x", i + 1, what, kw, kw);
    if (a->prefix) {                            /* out var x / out int x: a new variable */
        Type* t = a->tn ? resolve_typenode(c, a->tn, 0) : pt;
        if (t != pt) cfail(c, a->line, "'out %s %.*s' does not fit argument %d of %s, which is %s", type_name(c, t), a->nlen, a->name, i + 1, what, type_name(c, pt));
        int slot = declare_local(c, a->name, a->nlen, t, a->line);
        c->locals[c->nlocals - 1].boxed = 1;
        push_default(c, t);
        init_local(c, slot, 1);
        emit_op1(c, OP_LOAD, slot);
        return;
    }
    Expr* v = a->a;
    if (v->k != E_NAME) cfail(c, a->line, "'%s' works only with a variable name for now, not a field, an element or an expression", kw);
    check_writable_local(c, v->name, v->nlen, a->line);
    Res r = resolve_name(c, v->name, v->nlen);
    if (r.k == R_LOCAL) cfail(c, a->line, "'%s %.*s': this variable cannot be passed with '%s'", kw, v->nlen, v->name, kw);
    if (r.k != R_CELL && r.k != R_UPVAL)
        cfail(c, a->line, "'%s %.*s': only a local variable or a parameter can be passed with '%s' for now, not a field or a property", kw, v->nlen, v->name, kw);
    if (r.type != pt)
        cfail(c, a->line, "'%s %.*s' is %s, but argument %d of %s must be exactly %s", kw, v->nlen, v->name, type_name(c, r.type), i + 1, what, type_name(c, pt));
    emit_op1(c, r.k == R_CELL ? OP_LOAD : OP_UPVAL, r.idx);
}

/* arguments of a call to method or constructor m; the ones left out get the default values of their parameters */
static int nreq(CMethod* m) { return m->defs ? m->nreq : m->np; }
/* 'params T[] xs' as the last parameter */
static int has_params(CMethod* m) { return m->decl && m->np > 0 && m->np <= m->decl->nparams && m->decl->params[m->np - 1].isParams; }
/* is call e of m in the expanded form f(1, 2, 3) (the arguments go into a new array), not f(array)? */
static int params_expanded(C* c, CMethod* m, Expr* e, Type* last) {
    if (!has_params(m)) return 0;
    if (e->nargs != m->np) return e->nargs >= m->np - 1;
    if (!last) last = e->args[e->nargs - 1]->k == E_LAMBDA ? NULL : peek_type(c, e->args[e->nargs - 1]);
    return last && last->k != T_NULL && !assignable(last, m->params[m->np - 1]);
}
/* Named arguments, Ruch(1, dy: 2): call e with its arguments in the order of the parameters of m, written into *out
   (a shallow copy of e; a parameter left out = NULL in args, its default value). C# rules: a name must be a parameter,
   no parameter twice, a positional argument after a named one only when that one is in its own place, every
   parameter without a default value given. Returns 0 and a message in err when the arguments do not fit m. */
static int bind_named(C* c, Expr* e, CMethod* m, Expr* out, char* err, int errsz) {
    int np = m->np;
    *out = *e;
    if (!m->decl) { snprintf(err, errsz, "this method does not take arguments by name"); return 0; }
    Expr** a = (Expr**)arena_alloc(&c->A, sizeof(Expr*) * (size_t)(np ? np : 1));
    for (int j = 0; j < np; j++) a[j] = NULL;
    int outOfPlace = 0, last = -1;
    for (int i = 0; i < e->nargs; i++) {
        Expr* x = e->args[i];
        int j = i;
        if (x->argName) {
            for (j = 0; j < np; j++) {
                Param* p = &m->decl->params[j];
                if (nameeq(p->name, p->nlen, x->argName, x->argNameLen)) break;
            }
            if (j == np) { snprintf(err, errsz, "there is no parameter named '%.*s'", x->argNameLen, x->argName); return 0; }
            if (j != i) outOfPlace = 1;
        } else {
            if (outOfPlace) { snprintf(err, errsz, "an argument without a name cannot come after a named one that is not in its own place"); return 0; }
            if (j >= np) { snprintf(err, errsz, "too many arguments"); return 0; }
        }
        if (a[j]) {
            Param* p = &m->decl->params[j];
            snprintf(err, errsz, "parameter '%.*s' is given twice", p->nlen, p->name);
            return 0;
        }
        a[j] = x;
        if (j > last) last = j;
    }
    int req = nreq(m);
    for (int j = 0; j < np; j++)
        if (!a[j] && j < req && !(has_params(m) && j == np - 1)) {
            Param* p = &m->decl->params[j];
            snprintf(err, errsz, "no argument for parameter '%.*s'", p->nlen, p->name);
            return 0;
        }
    if (has_params(m) && !a[np - 1] && last >= 0 && last < np - 1) last = np - 2;   /* params left out: an empty array */
    out->args = a;
    out->nargs = last + 1;
    return 1;
}

/* is a an argument whose value does not depend on when it is evaluated (no calls, no assignments)? */
static int arg_pure(Expr* a) {
    switch (a->k) {
        case E_INT: case E_FLOAT: case E_BOOL: case E_STRING: case E_NULL: case E_NAME: case E_THIS: case E_CHAR:
        case E_LAMBDA: case E_OUT: case E_DEFAULT: return 1;
        case E_UNARY: case E_CAST: return arg_pure(a->a);
        case E_MEMBER: return !a->prefix && arg_pure(a->a);
        case E_BINARY: case E_LOGIC: return arg_pure(a->a) && arg_pure(a->b);
        default: return 0;
    }
}

static void emit_default_arg(C* c, CMethod* m, int i, int line) {
    Expr* d = m->defs ? m->defs[i] : NULL;
    Type* pt = m->params[i];
    if (!d) { push_default(c, pt); return; }
    if (pt->k == T_ENUM) emit_op1(c, OP_ICONST, d->ival);
    else if (d->k == E_INT && pt->k == T_FLOAT) emit_fconst(c, (float)d->ival);
    else if (d->k == E_INT && pt->k == T_DOUBLE) emit_dconst(c, (double)d->ival);
    else expr_to(c, d, pt, line, "default value");
}

static void args_for_m_(C* c, Expr* e, CMethod* m, const char* what, uint32_t ro, int* temps);
void args_for_m(C* c, Expr* e, CMethod* m, const char* what, uint32_t ro) {
    if (!has_named(e)) { args_for_m_(c, e, m, what, ro, NULL); return; }
    Expr ne; char err[160];
    if (!bind_named(c, e, m, &ne, err, sizeof err)) cfail(c, e->line, "%s: %s", what, err);
    /* C# evaluates the arguments in the order they are written: when named ones change the order, the ones with side
       effects (calls, ++, assignments) are evaluated first, in the written order, into temporary slots */
    int temps[32], moved = 0, impure = 0;
    for (int i = 0; i < e->nargs; i++) {
        int j = 0; while (ne.args[j] != e->args[i]) j++;
        if (j != i) moved = 1;
        if (!arg_pure(e->args[i])) impure++;
    }
    if (!moved || impure < 2 || ne.nargs > 32) { args_for_m_(c, &ne, m, what, ro, NULL); return; }
    for (int j = 0; j < ne.nargs; j++) temps[j] = -1;
    for (int i = 0; i < e->nargs; i++) {
        if (arg_pure(e->args[i])) continue;
        int j = 0; while (ne.args[j] != e->args[i]) j++;
        if (pmode(m, j) || (has_params(m) && j == m->np - 1)) continue;
        one_arg(c, &ne, j, m->params[j], what, ro);
        temps[j] = alloc_temp(c);
        emit_op1(c, OP_STORE, temps[j]);
        emit_op(c, OP_POP);
    }
    args_for_m_(c, &ne, m, what, ro, temps);
}

/* one argument i of a call of m in the parameters' order: from a temporary slot, the default value or compiled */
static void arg_m(C* c, Expr* e, CMethod* m, int i, const char* what, uint32_t ro, int* temps) {
    if (temps && temps[i] >= 0) { emit_op1(c, OP_LOAD, temps[i]); return; }
    Expr* a = e->args[i];
    if (!a) { emit_default_arg(c, m, i, e->line); c->line = e->line; return; }
    int mode = pmode(m, i);
    if (mode) { ref_arg(c, a, i, m->params[i], mode, what); c->line = e->line; return; }
    if (a->k == E_OUT) cfail(c, a->line, "parameter %d has no '%s' in %s; remove '%s' from the argument", i + 1, a->op ? "ref" : "out", what, a->op ? "ref" : "out");
    one_arg(c, e, i, m->params[i], what, ro);
}

static void args_for_m_(C* c, Expr* e, CMethod* m, const char* what, uint32_t ro, int* temps) {
    if (params_expanded(c, m, e, NULL)) {
        int fixed = m->np - 1;
        for (int i = 0; i < fixed; i++) arg_m(c, e, m, i, what, ro, temps);
        Type* el = m->params[fixed]->elem;
        c->line = e->line;
        emit_op1(c, OP_ICONST, e->nargs - fixed);
        emit_op1(c, OP_NEWARR, el->k == T_BYTE ? MS_KIND_BYTES : default_kind(el));
        for (int i = fixed; i < e->nargs; i++) {
            emit_op(c, OP_DUP);
            emit_op1(c, OP_ICONST, i - fixed);
            expr_to(c, e->args[i], el, e->args[i]->line, what);
            c->line = e->line;
            emit_op(c, OP_SETELEM);
            emit_op(c, OP_POP);
        }
        return;
    }
    int req = nreq(m);
    if (req == m->np && e->nargs != m->np)
        cfail(c, e->line, "%s takes %d argument%s, but %d were given", what, m->np, m->np == 1 ? "" : "s", e->nargs);
    if (e->nargs < req || e->nargs > m->np)
        cfail(c, e->line, "%s takes %d to %d arguments, but %d %s given", what, req, m->np, e->nargs, e->nargs == 1 ? "was" : "were");
    for (int i = 0; i < e->nargs; i++) arg_m(c, e, m, i, what, ro, temps);
    for (int i = e->nargs; i < m->np; i++) emit_default_arg(c, m, i, e->line);
    c->line = e->line;
}

/* ---------- overloads ---------- */
int same_params(CMethod* a, CMethod* b) {
    if (a->np != b->np || a->refs != b->refs || a->outs != b->outs) return 0;
    for (int i = 0; i < a->np; i++) if (a->params[i] != b->params[i]) return 0;
    return 1;
}

/* every method named n that an object of class cls has: its own first, then its bases' (an override or a method with
   the same parameters in a derived class hides the base one) */
int method_cands(C* c, int cls, const char* n, int l, CMethod** out, int k, int max) {
    for (int ci = cls; ci >= 0; ci = c->classes[ci].base) {
        CClass* kk = &c->classes[ci];
        for (int i = 0; i < kk->nm; i++) {
            CMethod* m = &kk->methods[i];
            if (!nameeq(m->name, m->nlen, n, l)) continue;
            int hidden = 0;
            for (int j = 0; j < k && !hidden; j++) hidden = same_params(out[j], m);
            if (!hidden && k < max) out[k++] = m;
        }
    }
    if (c->classes[cls].isInterface)
        for (int i = 0; i < c->classes[cls].nifaces; i++) k = method_cands(c, c->classes[cls].ifaces[i], n, l, out, k, max);
    return k;
}

/* keeps the methods of cand[0..k) that the code being compiled may call (C# picks an overload only among those);
   when none is left, the error is about the first one */
int accessible_cands(C* c, CMethod** cand, int k, int line) {
    int n = 0;
    for (int i = 0; i < k; i++) if (can_access(c, cand[i]->owner, method_access(cand[i]))) cand[n++] = cand[i];
    if (k && !n) {
        CMethod* m = cand[0];
        CClass* o = &c->classes[m->owner];
        if (m->decl && m->decl->isCtor) {
            if (method_access(m) == AC_PRIVATE) cfail(c, line, "the constructor of '%.*s' is private; only code inside class %.*s can use 'new %.*s(...)'",
                                                      o->nlen, o->name, o->nlen, o->name, o->nlen, o->name);
            cfail(c, line, "the constructor of '%.*s' is protected; only %.*s and classes derived from it can use it", o->nlen, o->name, o->nlen, o->name);
        }
        check_access(c, m->owner, method_access(m), m->name, m->nlen, line);
    }
    return n;
}

/* is e the name of a method used as a value (a delegate)? */
int is_method_group(C* c, Expr* e) {
    if (e->k == E_NAME) return resolve_name(c, e->name, e->nlen).k == R_METHOD;
    if (e->k != E_MEMBER || e->prefix || e->a->k == E_BASE) return 0;
    int cls = -1;
    fold_ns(c, e);
    if (e->a->k == E_NAME) {
        Res r = resolve_name(c, e->a->name, e->a->nlen);
        if (r.k == R_BUILTIN) return 0;
        if (r.k == R_CLASS) cls = r.idx;
    }
    if (cls < 0) { Type* t = peek_type(c, e->a); if (!type_isobj(t)) return 0; cls = t->cls; }
    return !find_field(c, cls, e->name, e->nlen) && !find_prop(c, cls, e->name, e->nlen) && find_method(c, cls, e->name, e->nlen);
}

/* Picks one of n methods with the same name for the arguments of call e: by the number of arguments, then the
   one whose parameter types match best. With only one left it is taken without looking at the arguments, so
   its own error messages stay as clear as for a method without overloads. */
/* the types of the arguments of call e for choosing an overload; special: 1 lambda, 2 method name, 3 ref / out,
   4 left out (named arguments) */
static void arg_info(C* c, Expr* e, Type** at, int* special) {
    for (int i = 0; i < e->nargs && i < 32; i++) {
        Expr* a = e->args[i];
        special[i] = !a ? 4 : a->k == E_OUT ? 3 : a->k == E_LAMBDA ? 1 : is_method_group(c, a) ? 2 : 0;
        at[i] = special[i] == 4 ? NULL : special[i] == 3 ? (a->prefix ? (a->tn ? resolve_typenode(c, a->tn, 0) : NULL) : peek_type(c, a->a))
              : special[i] ? NULL : peek_type(c, a);
    }
}
CMethod* pick_overload(C* c, CMethod** cand, int n, Expr* e, const char* what) {
    if (n == 1) return cand[0];
    CMethod* m[64]; int nc = 0;
    const char* vof = strncmp(what, "constructor", 11) ? "version of " : "";
    int named = has_named(e);
    Expr bound[64];                     /* named arguments: the call's arguments in the order of each candidate's parameters */
    if (named) {
        char err[160], first[160]; first[0] = 0;
        for (int i = 0; i < n && nc < 64; i++) {
            if (bind_named(c, e, cand[i], &bound[nc], err, sizeof err)) m[nc++] = cand[i];
            else if (!first[0]) snprintf(first, sizeof first, "%s", err);
        }
        if (nc == 0) cfail(c, e->line, "no %s%s fits these arguments (%s)", vof, what, first);
    } else
        for (int i = 0; i < n; i++)
            if (((nreq(cand[i]) <= e->nargs && e->nargs <= cand[i]->np) || (has_params(cand[i]) && e->nargs >= cand[i]->np - 1)) && nc < 64)
                m[nc++] = cand[i];
    if (nc == 1) return m[0];
    if (nc == 0) cfail(c, e->line, "no %s%s takes %d argument%s", vof, what, e->nargs, e->nargs == 1 ? "" : "s");
    if (e->nargs > 32) cfail(c, e->line, "too many arguments");
    Type* at[32]; int special[32];
    if (!named) arg_info(c, e, at, special);
    int best = -1, bestScore = -2;      /* equal score: the one with fewer default values used wins (as in C#) */
    for (int k = 0; k < nc; k++) {
        int ok = 1, score = 0;
        Expr* e0 = e;
        if (named) { e = &bound[k]; arg_info(c, e, at, special); }
        int ex = params_expanded(c, m[k], e, e->nargs ? at[e->nargs - 1 < 32 ? e->nargs - 1 : 31] : NULL);
        for (int i = 0; i < e->nargs && i < 32 && ok; i++) {
            Type* pt = ex && i >= m[k]->np - 1 ? m[k]->params[m[k]->np - 1]->elem : m[k]->params[i];
            int mode = ex && i >= m[k]->np - 1 ? PM_NONE : pmode(m[k], i);
            if (special[i] == 3) {           /* ref / out: the same kind and exactly the same type */
                ok = mode && (e->args[i]->op == 1) == (mode == PM_REF) && (!at[i] || at[i] == pt);
                score++;
            } else if (mode) ok = 0;
            else if (special[i] == 1) {
                ok = pt->k == T_FUNC && pt->np == e->args[i]->nparams;
                if (ok && pt->np <= 16) {        /* x => x.Price: as in C#, the overload whose result type the lambda gives exactly wins */
                    int bad;
                    Type* r = try_peek_lambda(c, e->args[i], pt->params, pt->np, &bad);
                    if (bad) ok = 0;
                    else if (pt->elem->k != T_VOID && r && r->k != T_VOID) {
                        if (r == pt->elem) score++;
                        else ok = r->k == T_NULL ? type_isref(pt->elem) : assignable(r, pt->elem);
                    } else if (pt->elem->k != T_VOID && r && r->k == T_VOID) ok = 0;
                }
            }
            else if (special[i] == 2) ok = pt->k == T_FUNC;
            else if (special[i] == 4) { }
            else if (plain_type(at[i]) == pt) score++;
            else ok = assignable(at[i], pt) || small_const(pt, e->args[i]) || conv_op(c, at[i], pt, 0, e->line);
        }
        /* equal score: a method that is not generic wins over a generic one (as in C#), then fewer default values */
        score = score * 2 - (ex ? 1 : 0);   /* f(int a, int b) wins over f(params int[] xs) for f(1, 2), as in C# */
        e = e0;
        if (ok && (score > bestScore || (score == bestScore && ((m[best]->gen && !m[k]->gen) ||
                                                                (!m[best]->gen == !m[k]->gen && m[k]->np < m[best]->np))))) { best = k; bestScore = score; }
    }
    if (best < 0) {
        if (named) cfail(c, e->line, "no %s%s fits these arguments", vof, what);
        char list[160]; int len = 0; list[0] = 0;
        for (int i = 0; i < e->nargs && len < 140; i++)
            len += snprintf(list + len, sizeof list - len, "%s%s", i ? ", " : "", special[i] == 1 ? "lambda" : special[i] == 2 ? "method" : special[i] == 3 ? (e->args[i]->op ? "ref" : "out") : type_name(c, at[i]));
        cfail(c, e->line, "no %s%s takes (%s)", vof, what, list);
    }
    return m[best];
}

/* the method named n of class cls that call e means, or NULL if there is no method with that name */
static int call_extension(C* c, Expr* e, Type** ret);
static Type* call_method(C* c, Expr* e, CMethod* m, int hasThis, int virt);
static CMethod* find_call(C* c, int cls, const char* n, int l, Expr* e) {
    CMethod* cand[64];
    int explicitT = e->a && e->a->ntargs, why;
    int k = method_cands(c, cls, n, l, cand, 0, 64);
    if (explicitT) k = 0;                       /* Max<int>(...): only generic methods */
    k = gen_cands(c, cls, n, l, e, cand, k, 64, &why);
    CClass* ck = &c->classes[cls];
    if (!k) {
        if (why) gen_fail(c, e, ck->name, ck->nlen, n, l, why);
        if (explicitT && method_cands(c, cls, n, l, cand, 0, 64))
            cfail(c, e->line, "'%.*s' is not a generic method; remove the <...> after its name", l, n);
        return NULL;
    }
    k = accessible_cands(c, cand, k, e->line);
    char what[100];
    snprintf(what, sizeof what, "'%.*s.%.*s'", ck->nlen, ck->name, l, n);
    return gen_instance(c, pick_overload(c, cand, k, e, what));
}

/* virt: call through the vtable of the object (virtual and interface methods); otherwise this exact method */
static Type* call_method(C* c, Expr* e, CMethod* m, int hasThis, int virt) {
    char what[100];
    CClass* owner = &c->classes[m->owner];
    snprintf(what, sizeof what, "'%.*s.%.*s'", owner->nlen, owner->name, m->nlen, m->name);
    args_for_m(c, e, m, what, virt && m->sel >= 0 ? 0 : m->roParams);   /* an override may change it */
    c->line = e->line;
    if (virt && m->sel >= 0) emit_op2(c, OP_CALLV, m->sel, m->np + 1);     /* the VM looks up the function (or coroutine) */
    else {
        if (m->func < 0) cfail(c, e->line, "'%.*s' is abstract and has no body to call", m->nlen, m->name);
        emit_op2(c, m->isIter ? OP_CORO_NEW : OP_CALL, m->func, m->np + (hasThis ? 1 : 0));
    }
    return m->ret;
}

static void store_out(C* c, Expr* o, Type* vt);
static int native_index(const char* cls, const char* name) {
    for (int i = 0; i < ms_nnatives; i++) if (ms_native_visible(i) && !strcmp(ms_natives[i].cls, cls) && !strcmp(ms_natives[i].name, name)) return i;
    return -1;
}
/* int.TryParse(s, out n), float.TryParse(s, out x): bool on the stack, the number (or 0) stored in n */
static Type* call_tryparse(C* c, Expr* e, int kind) {     /* NK_* */
    static const char* const clss[] = { "#int", "#long", "#float", "#double" };
    static const char* const whats[] = { "int.TryParse", "long.TryParse", "float.TryParse", "double.TryParse" };
    const char* cls = clss[kind];
    const char* what = whats[kind];
    Type* vt = rank_type(kind);
    int can = native_index(cls, "CanParse"), val = native_index(cls, "TryParse");
    if (can < 0 || val < 0) cfail(c, e->line, "'%s' is not available here", what);
    if (e->nargs != 2 || e->args[1]->k != E_OUT || e->args[1]->op)
        cfail(c, e->line, "'%s' takes a string and 'out %s name', e.g. %s(text, out %s n)", what, type_name(c, vt), what, type_name(c, vt));
    Expr* o = e->args[1];
    if (o->prefix && o->tn && resolve_typenode(c, o->tn, 0) != vt) cfail(c, o->line, "'%s' gives %s, so write 'out %s %.*s'", what, type_name(c, vt), type_name(c, vt), o->nlen, o->name);
    expr_to(c, e->args[0], &tString, e->args[0]->line, "argument 1 of TryParse");
    c->line = e->line;
    int t = alloc_temp(c);
    emit_op1(c, OP_STORE, t);
    emit_op2(c, OP_CALLN, can, 1);
    emit_op1(c, OP_LOAD, t);
    emit_op2(c, OP_CALLN, val, 1);
    store_out(c, o, vt);
    return &tBool;
}

/* string.Join(sep, list or array) and string.Join(sep, a, b, ...): compiled to a loop, so every element is turned
 * into text the same way as in "" + x (an object's ToString override too). A null element gives "", like C#.
 *   s = sep; coll = list; r = ""; for (i = 0; i < coll.Count; i++) { if (i > 0) r += s; r += coll[i]; } -> r */
static Type* call_join(C* c, Expr* e) {
    if (e->nargs < 2) cfail(c, e->line, "string.Join needs a separator and what to join: string.Join(\", \", list)");
    int ns = c->nextSlot;
    Type* st = compile_expr(c, e->args[0]);
    c->line = e->line;
    if (st->k != T_STRING && st->k != T_NULL) {
        if (st->k != T_CHAR) cfail(c, e->line, "the separator of string.Join is a string or a char, not %s", type_name(c, st));
        emit_tostr(c, st, 0, e->line);
    }
    int sep = alloc_temp(c), r = alloc_temp(c);
    emit_op1(c, OP_STORE, sep); emit_pop(c);
    emit_op1(c, OP_SCONST, add_string(c, "", 0)); emit_op1(c, OP_STORE, r); emit_pop(c);
    Type* ct = e->nargs == 2 ? peek_type(c, e->args[1]) : NULL;
    if (ct && ((ct->k == T_ARRAY && ct->rank != 2) || ct->k == T_LIST)) {
        compile_expr(c, e->args[1]);
        c->line = e->line;
        Type* el = ct->elem;
        if (el->k == T_VOID) cfail(c, e->line, "cannot join void values");
        int coll = alloc_temp(c), idx = alloc_temp(c);
        emit_op1(c, OP_NULLCHK, 0);
        emit_op1(c, OP_STORE, coll); emit_pop(c);
        emit_op1(c, OP_ICONST, 0); emit_op1(c, OP_STORE, idx); emit_pop(c);
        int start = code_label(c);
        emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_LOAD, coll); emit_op(c, OP_ARRLEN); emit_op(c, OP_ILT);
        int jend = emit_jump(c, OP_JZ);
        emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_ICONST, 0); emit_op(c, OP_IGT);
        int jfirst = emit_jump(c, OP_JZ);
        emit_op1(c, OP_LOAD, r); emit_op1(c, OP_LOAD, sep); emit_op(c, OP_CONCAT); emit_op1(c, OP_STORE, r); emit_pop(c);
        patch_jump(c, jfirst);
        emit_op1(c, OP_LOAD, r);
        emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LOAD, idx); emit_op(c, OP_GETELEM);
        if (el->k != T_STRING) emit_tostr(c, el, 0, e->line);
        emit_op(c, OP_CONCAT); emit_op1(c, OP_STORE, r); emit_pop(c);
        emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_ICONST, 1); emit_op(c, OP_IADD); emit_op1(c, OP_STORE, idx); emit_pop(c);
        emit_jump_back(c, OP_JMP, start);
        patch_jump(c, jend);
    } else if (ct && (ct->k == T_SEQ || (ct->k == T_CLASS && ct->seqElem))) {      /* IEnumerable<T>: it = GetEnumerator(), MoveNext... */
        Type* el = seq_elem(ct);
        Type* at = compile_expr(c, e->args[1]);
        coerce(c, at, seq_of(c, el), e->line, "string.Join");
        c->line = e->line;
        emit_op1(c, OP_ITER, IT_BEGIN);
        int it = alloc_temp(c), idx = alloc_temp(c);
        emit_op1(c, OP_STORE, it); emit_pop(c);
        emit_op1(c, OP_ICONST, 0); emit_op1(c, OP_STORE, idx); emit_pop(c);
        int start = code_label(c);
        emit_op1(c, OP_LOAD, it); emit_op1(c, OP_ITER, IT_NEXT);
        int jend = emit_jump(c, OP_JZ);
        emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_ICONST, 0); emit_op(c, OP_IGT);
        int jfirst = emit_jump(c, OP_JZ);
        emit_op1(c, OP_LOAD, r); emit_op1(c, OP_LOAD, sep); emit_op(c, OP_CONCAT); emit_op1(c, OP_STORE, r); emit_pop(c);
        patch_jump(c, jfirst);
        emit_op1(c, OP_LOAD, r);
        emit_op1(c, OP_LOAD, it); emit_op1(c, OP_ITER, IT_CUR);
        if (el->k != T_STRING) emit_tostr(c, el, 0, e->line);
        emit_op(c, OP_CONCAT); emit_op1(c, OP_STORE, r); emit_pop(c);
        emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_ICONST, 1); emit_op(c, OP_IADD); emit_op1(c, OP_STORE, idx); emit_pop(c);
        emit_jump_back(c, OP_JMP, start);
        patch_jump(c, jend);
    } else {
        if (ct && ct->k == T_ARRAY) cfail(c, e->line, "string.Join works on T[] and List<T>, not on %s", type_name(c, ct));
        for (int i = 1; i < e->nargs; i++) {               /* string.Join(", ", a, b, c) */
            emit_op1(c, OP_LOAD, r);
            if (i > 1) { emit_op1(c, OP_LOAD, sep); emit_op(c, OP_CONCAT); }
            Type* t = compile_expr(c, e->args[i]);
            c->line = e->line;
            if (t->k != T_STRING && t->k != T_NULL) emit_tostr(c, t, 0, e->line);
            emit_op(c, OP_CONCAT); emit_op1(c, OP_STORE, r); emit_pop(c);
        }
    }
    emit_op1(c, OP_LOAD, r);
    c->nextSlot = ns;
    return &tString;
}

/* a native's 'object' parameter takes a reference as it is (the host reads its fields): not a number */
static int native_obj(Type* t) { return type_isref(t) || t->k == T_STRUCT; }

/* Built-in method from the native table. With 'self' the receiver is already on the stack and
 * the table lists it as the first parameter (class names starting with '.', e.g. ".string"). */
static Type* call_native(C* c, Expr* e, const char* cls, int clen, int self) {
    Expr* f = e->a;
    if (!self && namecs(f->name, f->nlen, "TryParse") && (namecs(cls, clen, "int") || namecs(cls, clen, "float") ||
                                                          namecs(cls, clen, "long") || namecs(cls, clen, "double")))
        return call_tryparse(c, e, namecs(cls, clen, "int") ? NK_INT : namecs(cls, clen, "long") ? NK_LONG :
                                   namecs(cls, clen, "float") ? NK_FLOAT : NK_DOUBLE);
    if (!self && namecs(f->name, f->nlen, "Join") && namecs(cls, clen, "string")) return call_join(c, e);
    /* overloads: same name, pick by argument count, then exact types, then convertible types */
    Type* at[MS_MAXNATIVEARGS];
    if (e->nargs > MS_MAXNATIVEARGS) cfail(c, e->line, "too many arguments for '%.*s'", f->nlen, f->name);
    for (int i = 0; i < e->nargs; i++) at[i] = peek_type(c, e->args[i]);
    int ni = -1, any = -1, sameCount = -1;
    for (int pass = 0; pass < 2 && ni < 0; pass++)
        for (int i = 0; i < ms_nnatives; i++) {
            const NativeDef* d = &ms_natives[i];
            if (!ms_native_visible(i) || !namecs(cls, clen, d->cls) || !namecs(f->name, f->nlen, d->name)) continue;
            if (any < 0) any = i;
            if (d->np == e->nargs + self && sameCount < 0) sameCount = i;
            if (d->np != e->nargs + self) continue;
            int ok = 1;
            for (int q = 0; q < e->nargs && ok; q++) {
                Type* pt = code_type(c, d->params[q + self]);
                ok = pass == 0 ? (plain_type(at[q]) == pt || (pt->k == T_ANY && at[q]->k != T_VOID) || (at[q]->k == T_NULL && pt->k == T_STRING) ||
                                  (pt->k == T_OBJECT && native_obj(at[q])))
                               : pt->k == T_OBJECT ? native_obj(at[q]) : assignable(at[q], pt);
            }
            if (ok) { ni = i; break; }
        }
    const char* shown = self ? cls + 1 : cls; int slen = self ? clen - 1 : clen;
    if (any < 0) cfail(c, e->line, "'%.*s' has no method '%.*s'", slen, shown, f->nlen, f->name);
    if (ni < 0) ni = sameCount >= 0 ? sameCount : any;   /* report the mismatch against the closest overload */
    const NativeDef* nd = &ms_natives[ni];
    Type* params[MS_MAXNATIVEARGS];
    for (int i = self; i < nd->np; i++) params[i - self] = code_type(c, nd->params[i]);
    char what[80]; snprintf(what, sizeof what, "'%.*s.%s'", slen, shown, nd->name);
    for (int q = 0; q < e->nargs && q < nd->np - self; q++)
        if (params[q]->k == T_OBJECT && !native_obj(at[q]))
            cfail(c, e->line, "argument %d of %s must be an object, an array, a list or a string, not %s", q + 1, what, type_name(c, at[q]));
    args_for(c, e, params, nd->np - self, what);
    c->line = e->line;
    emit_op2(c, OP_CALLN, ni, nd->np);
    return code_type(c, nd->ret);
}

/* ================= extension methods: static T First<T>(this IEnumerable<T> s) ================= */
static int ext_named(C* c, int ci, const char* n, int l) {
    CClass* k = &c->classes[ci];
    for (int i = 0; i < k->nm; i++) if (k->methods[i].decl && k->methods[i].decl->isExt && nameeq(k->methods[i].name, k->methods[i].nlen, n, l)) return 1;
    for (int i = 0; i < c->ngt; i++)
        if (c->gtmpls[i].owner == ci && c->gtmpls[i].decl->isExt && nameeq(c->gtmpls[i].decl->name, c->gtmpls[i].decl->nlen, n, l)) return 1;
    return 0;
}

/* does a value of type t have a method of its own named n? (it wins over an extension method, as in C#) */
static int own_method(C* c, Type* t, const char* n, int l) {
    #define IS(s) namecs(n, l, s)
    if (IS("ToString") || IS("Equals") || IS("GetHashCode")) return 1;     /* every object has them */
    switch (t->k) {
        case T_CLASS: case T_STRUCT: {
            if (find_method(c, t->cls, n, l)) return 1;
            for (int ci = t->cls; ci >= 0; ci = c->classes[ci].base)
                for (int i = 0; i < c->ngt; i++)
                    if (c->gtmpls[i].owner == ci && nameeq(c->gtmpls[i].decl->name, c->gtmpls[i].decl->nlen, n, l)) return 1;
            CField* df = find_field(c, t->cls, n, l);
            CProp* dp = find_prop(c, t->cls, n, l);
            return (df && df->type->k == T_FUNC) || (dp && dp->type->k == T_FUNC);
        }
        case T_STRING:
            for (int i = 0; i < ms_nnatives; i++) if (!strcmp(ms_natives[i].cls, ".string") && IS(ms_natives[i].name)) return 1;
            return IS("GetEnumerator") || IS("CompareTo") || IS("Equals");
        case T_LIST:
            return IS("Add") || IS("Insert") || IS("RemoveAt") || IS("Remove") || IS("Clear") || IS("AddRange") || IS("IndexOf") ||
                   IS("Find") || IS("FindLast") || IS("FindAll") || IS("FindIndex") || IS("FindLastIndex") || IS("Exists") ||
                   IS("TrueForAll") || IS("RemoveAll") || IS("ForEach") || IS("Sort") || IS("Reverse") || IS("Contains") || IS("GetEnumerator");
        case T_DICT:
            return IS("Add") || IS("Remove") || IS("ContainsKey") || IS("ContainsValue") || IS("Clear") || IS("TryGetValue");
        case T_ARRAY: return IS("GetLength") || IS("GetEnumerator");
        case T_SEQ: return IS("GetEnumerator");
        case T_ITER: return 1;
        case T_FUNC: return IS("Invoke");
        default:
            return (type_isnum(t) || t->k == T_CHAR || t->k == T_BOOL || t->k == T_ENUM) && (IS("CompareTo") || IS("Equals"));
    }
    #undef IS
}

/* x.M(args) as Cls.M(x, args) when M is an extension method of a static class for x's type; 0: not one */
static int call_extension(C* c, Expr* e, Type** ret) {
    Expr* f = e->a;
    int any = -1;
    for (int ci = 0; ci < c->nclasses && any < 0; ci++) if (c->classes[ci].decl->isStatic && ext_named(c, ci, f->name, f->nlen)) any = ci;
    if (any < 0) return 0;
    Type* t = peek_type(c, f->a);
    if (t->k == T_VOID || own_method(c, t, f->name, f->nlen)) return 0;
    if (e->nargs >= 32) cfail(c, e->line, "too many arguments");
    Expr ce = *e;
    ce.args = (Expr**)arena_alloc(&c->A, sizeof(Expr*) * (size_t)(e->nargs + 1));
    ce.args[0] = f->a;
    for (int i = 0; i < e->nargs; i++) ce.args[i + 1] = e->args[i];
    ce.nargs = e->nargs + 1;
    /* the program's own extension classes first, then the library's (Enumerable) */
    for (int pass = 0; pass < 2; pass++)
        for (int ci = 0; ci < c->nclasses; ci++) {
            CClass* k = &c->classes[ci];
            if (!k->decl->isStatic || k->decl->fromSource != pass || !ext_named(c, ci, f->name, f->nlen)) continue;
            CMethod* cand[64]; int n = 0, why;
            if (!f->ntargs) n = method_cands(c, ci, f->name, f->nlen, cand, 0, 64);
            n = gen_cands(c, ci, f->name, f->nlen, &ce, cand, n, 64, &why);
            int m = 0;
            for (int i = 0; i < n; i++) if (cand[i]->decl && cand[i]->decl->isExt && cand[i]->np >= 1) cand[m++] = cand[i];
            if (!m) continue;
            /* the receiver must fit the 'this' parameter (else this class does not extend it) */
            int q = 0;
            for (int i = 0; i < m; i++) if (assignable(t, cand[i]->params[0])) cand[q++] = cand[i];
            if (!q) continue;
            q = accessible_cands(c, cand, q, e->line);
            char what[100];
            snprintf(what, sizeof what, "'%.*s.%.*s'", k->nlen, k->name, f->nlen, f->name);
            CMethod* mm = gen_instance(c, pick_overload(c, cand, q, &ce, what));
            *ret = call_method(c, &ce, mm, 0, 0);
            return 1;
        }
    return 0;
}

/* obj.GetEnumerator() of a class used as IEnumerable<X> (obj is on the stack) */
void emit_get_enumerator(C* c, Type* cls, int line) {
    CMethod* m = NULL;
    for (int ci = cls->cls; ci >= 0 && !m; ci = c->classes[ci].base) {
        CClass* k = &c->classes[ci];
        for (int i = 0; i < k->nm && !m; i++)
            if (namecs(k->methods[i].name, k->methods[i].nlen, "GetEnumerator") && k->methods[i].np == 0 && !k->methods[i].isStatic) m = &k->methods[i];
    }
    if (!m || m->ret->k != T_ITER)
        cfail(c, line, "%s needs a method 'public IEnumerator<%s> GetEnumerator()' (with 'yield return') to give its items",
              type_name(c, cls), cls->seqElem ? type_name(c, cls->seqElem) : "T");
    if (cls->seqElem && m->ret->elem != cls->seqElem)
        cfail(c, line, "GetEnumerator of %s gives %s, but the class says IEnumerable<%s>", type_name(c, cls), type_name(c, m->ret), type_name(c, cls->seqElem));
    c->line = line;
    if (m->sel >= 0) emit_op2(c, OP_CALLV, m->sel, 1);
    else {
        emit_op1(c, OP_NULLCHK, 0);
        emit_op2(c, m->isIter ? OP_CORO_NEW : OP_CALL, m->func, 1);
    }
}

/* x.CompareTo(y) / x.Equals(y) on a number, char, bool or enum (x is already on the stack): IComparable<T> of C# */
static Type* call_cmp(C* c, Expr* e, Type* t, int eq) {
    const char* cls = t->k == T_FLOAT ? ".float" : t->k == T_DOUBLE ? ".double" : t->k == T_LONG ? ".long" :
                      t->k == T_CHAR ? ".char" : t->k == T_BOOL ? ".bool" : ".int";
    const char* name = eq ? "Equals" : "CompareTo";
    char what[80]; snprintf(what, sizeof what, "'%s.%s'", type_name(c, t), name);
    if (e->nargs != 1) cfail(c, e->line, "%s takes 1 argument", what);
    if (!eq && (type_small(t) || t->k == T_CHAR)) {
        /* byte, sbyte, short, ushort, char: .NET gives the difference (200.CompareTo(100) on bytes is 100), not -1/0/1 */
        if (t->k == T_CHAR) emit_op1(c, OP_C2I, 0);
        expr_to(c, e->args[0], t, e->args[0]->line, what);
        if (t->k == T_CHAR) emit_op1(c, OP_C2I, 0);
        c->line = e->line;
        emit_op(c, OP_ISUB);
        return &tInt;
    }
    expr_to(c, e->args[0], t, e->args[0]->line, what);
    int ni = -1;
    for (int i = 0; i < ms_nnatives && ni < 0; i++)
        if (!strcmp(ms_natives[i].cls, cls) && !strcmp(ms_natives[i].name, name)) ni = i;
    if (ni < 0) cfail(c, e->line, "internal error: %s", what);
    c->line = e->line;
    emit_op2(c, OP_CALLN, ni, 2);
    return eq ? &tBool : &tInt;
}

/* list.Add(x) etc.; the list is already on the stack (the VM checks it for null) */
static Type* call_list(C* c, Expr* e, Type* lt) {
    Expr* f = e->a;
    Type* el = lt->elem;
    Type* pInsert[2] = { &tInt, el };
    char what[80]; snprintf(what, sizeof what, "'%s.%.*s'", type_name(c, lt), f->nlen, f->name);
    #define IS(n) namecs(f->name, f->nlen, n)
    if (IS("Add")) { args_for(c, e, &el, 1, what); emit_op1(c, OP_LIST, L_ADD); return &tVoid; }
    if (IS("Insert")) { args_for(c, e, pInsert, 2, what); emit_op1(c, OP_LIST, L_INSERT); return &tVoid; }
    if (IS("RemoveAt")) { args_for(c, e, pInsert, 1, what); emit_op1(c, OP_LIST, L_REMOVEAT); return &tVoid; }
    if (IS("Remove")) { args_for(c, e, &el, 1, what); emit_op1(c, OP_LIST, L_REMOVE); return &tBool; }
    if (IS("Clear")) { args_for(c, e, NULL, 0, what); emit_op1(c, OP_LIST, L_CLEAR); return &tVoid; }
    if (IS("AddRange")) {
        if (e->nargs != 1) cfail(c, e->line, "%s takes 1 argument", what);
        Type* st = compile_expr(c, e->args[0]);
        if (!((st->k == T_LIST || (st->k == T_ARRAY && st->rank != 2)) && st->elem == el))
            cfail(c, e->line, "%s needs a %s or %s[], not %s", what, type_name(c, lt), type_name(c, el), type_name(c, st));
        c->line = e->line;
        emit_op1(c, OP_LIST, L_ADDRANGE);
        return &tVoid;
    }
    if (IS("IndexOf")) { args_for(c, e, &el, 1, what); emit_op1(c, OP_LIST, L_INDEXOF); return &tInt; }
    /* with a delegate: Find(x => ...), Sort((a, b) => ...) */
    Type* pred = func_of(c, &el, 1, &tBool);
    Type* act = func_of(c, &el, 1, &tVoid);
    Type* two[2] = { el, el };
    Type* cmp = func_of(c, two, 2, &tInt);
    struct { const char* name; int sub; Type** param; Type* ret; } lf[] = {
        { "Find", LF_FIND, &pred, el }, { "FindLast", LF_FINDLAST, &pred, el }, { "FindAll", LF_FINDALL, &pred, lt },
        { "FindIndex", LF_FINDINDEX, &pred, &tInt }, { "FindLastIndex", LF_FINDLASTINDEX, &pred, &tInt },
        { "Exists", LF_EXISTS, &pred, &tBool }, { "TrueForAll", LF_TRUEFORALL, &pred, &tBool },
        { "RemoveAll", LF_REMOVEALL, &pred, &tInt }, { "ForEach", LF_FOREACH, &act, &tVoid },
    };
    for (size_t i = 0; i < sizeof lf / sizeof lf[0]; i++)
        if (IS(lf[i].name)) {
            args_for(c, e, lf[i].param, 1, what);
            emit_op1(c, OP_LISTF, lf[i].sub | default_kind(el) << 8);
            if (lf[i].ret == el && el->k == T_STRUCT) emit_op(c, OP_COPY);     /* a method's result is a new value */
            return lf[i].ret;
        }
    if (IS("Sort")) {
        if (e->nargs == 0 && type_isobj(el) && find_method(c, el->cls, "CompareTo", 9)) {
            /* IComparable<T> of a class or struct (Comparer<T>.Default of .NET): Sort(($a, $b) => $a.CompareTo($b)) */
            Expr* lam = (Expr*)arena_alloc(&c->A, sizeof(Expr));
            Param* ps = (Param*)arena_alloc(&c->A, 2 * sizeof(Param));
            Expr* call = (Expr*)arena_alloc(&c->A, sizeof(Expr));
            Expr* mem = (Expr*)arena_alloc(&c->A, sizeof(Expr));
            Expr* na = (Expr*)arena_alloc(&c->A, sizeof(Expr));
            Expr* nb = (Expr*)arena_alloc(&c->A, sizeof(Expr));
            Expr** cargs = (Expr**)arena_alloc(&c->A, sizeof(Expr*));
            memset(lam, 0, sizeof *lam); memset(ps, 0, 2 * sizeof *ps); memset(call, 0, sizeof *call);
            memset(mem, 0, sizeof *mem); memset(na, 0, sizeof *na); memset(nb, 0, sizeof *nb);
            ps[0].name = "$a"; ps[0].nlen = 2; ps[1].name = "$b"; ps[1].nlen = 2;
            na->k = E_NAME; na->name = "$a"; na->nlen = 2; na->line = e->line;
            nb->k = E_NAME; nb->name = "$b"; nb->nlen = 2; nb->line = e->line;
            mem->k = E_MEMBER; mem->a = na; mem->name = "CompareTo"; mem->nlen = 9; mem->line = e->line;
            cargs[0] = nb;
            call->k = E_CALL; call->a = mem; call->args = cargs; call->nargs = 1; call->line = e->line;
            lam->k = E_LAMBDA; lam->params = ps; lam->nparams = 2; lam->a = call; lam->line = e->line;
            Expr sort = *e; Expr* sargs[1] = { lam }; sort.args = sargs; sort.nargs = 1;
            args_for(c, &sort, &cmp, 1, what);
            emit_op1(c, OP_LISTF, LF_SORT);
            return &tVoid;
        }
        if (e->nargs == 0) {
            if (!type_isnum(el) && el->k != T_STRING && el->k != T_ENUM)
                cfail(c, e->line, "%s can only sort numbers, chars and strings by itself; give it a comparison: Sort((a, b) => ...)", what);
            emit_op1(c, OP_LIST, L_SORT);
            return &tVoid;
        }
        args_for(c, e, &cmp, 1, what);
        emit_op1(c, OP_LISTF, LF_SORT);
        return &tVoid;
    }
    if (IS("Reverse")) { args_for(c, e, NULL, 0, what); emit_op1(c, OP_LIST, L_REVERSE); return &tVoid; }
    if (IS("Contains")) {
        args_for(c, e, &el, 1, what);
        emit_op1(c, OP_LIST, L_INDEXOF); emit_op1(c, OP_ICONST, 0); emit_op(c, OP_IGE);
        return &tBool;
    }
    #undef IS
    cfail(c, e->line, "List has no method '%.*s' (there is Add, AddRange, Insert, Remove, RemoveAt, RemoveAll, Clear, Contains, IndexOf, "
          "Find, FindLast, FindAll, FindIndex, FindLastIndex, Exists, TrueForAll, ForEach, Sort, Reverse, Count)", f->nlen, f->name);
}

/* stores the value on top of the stack into an 'out' argument and pops it */
static void store_out(C* c, Expr* o, Type* vt) {
    if (o->k != E_OUT) cfail(c, o->line, "this argument must be 'out var name'");
    if (o->prefix) {
        Type* t = o->tn ? resolve_typenode(c, o->tn, 0) : vt;
        coerce(c, vt, t, o->line, "'out' variable");
        if (t->k == T_STRUCT) emit_op(c, OP_COPY);
        int slot = declare_local(c, o->name, o->nlen, t, o->line);
        if (c->lastBoxed) emit_op(c, OP_BOX);
        emit_op1(c, OP_STORE, slot);
    } else {
        if (o->a->k != E_NAME) cfail(c, o->line, "'out' works with a variable name");
        Res r = resolve_name(c, o->a->name, o->a->nlen);
        if (r.k != R_LOCAL && r.k != R_STATIC && r.k != R_CELL && r.k != R_UPVAL) cfail(c, o->line, "'out' works with a local variable or a static field");
        coerce(c, vt, r.type, o->line, "'out' argument");
        if (vt->k == T_STRUCT) emit_op(c, OP_COPY);
        if (r.k == R_CELL || r.k == R_UPVAL) {      /* cell value -> value */
            int t = alloc_temp(c);
            emit_op1(c, OP_STORE, t); emit_pop(c);
            emit_op1(c, r.k == R_CELL ? OP_LOAD : OP_UPVAL, r.idx);
            emit_op1(c, OP_LOAD, t);
            emit_op(c, OP_SETCELL);
        } else emit_op1(c, r.k == R_LOCAL ? OP_STORE : OP_SETSTATIC, r.idx);
    }
    emit_pop(c);
}

/* d.Add(k, v) etc.; the dictionary is already on the stack (the VM checks it for null) */
static Type* call_dict(C* c, Expr* e, Type* dt) {
    Expr* f = e->a;
    Type* kv[2] = { dt->key, dt->elem };
    char what[96]; snprintf(what, sizeof what, "'%s.%.*s'", type_name(c, dt), f->nlen, f->name);
    #define IS(n) namecs(f->name, f->nlen, n)
    if (IS("Add")) { args_for(c, e, kv, 2, what); emit_op1(c, OP_DICT, D_ADD); return &tVoid; }
    if (IS("Remove")) { args_for(c, e, kv, 1, what); emit_op1(c, OP_DICT, D_REMOVE); return &tBool; }
    if (IS("ContainsKey")) { args_for(c, e, kv, 1, what); emit_op1(c, OP_DICT, D_CONTAINS); return &tBool; }
    if (IS("ContainsValue")) { args_for(c, e, &kv[1], 1, what); emit_op1(c, OP_DICT, D_CONTAINSVAL); return &tBool; }
    if (IS("Clear")) { args_for(c, e, NULL, 0, what); emit_op1(c, OP_DICT, D_CLEAR); return &tVoid; }
    if (IS("TryGetValue")) {
        if (e->nargs != 2) cfail(c, e->line, "%s takes 2 arguments: key and 'out var value'", what);
        expr_to(c, e->args[0], dt->key, e->args[0]->line, "argument 1 of TryGetValue");
        c->line = e->line;
        emit_op1(c, OP_DICT, D_TRYGET | default_kind(dt->elem) << 8);
        store_out(c, e->args[1], dt->elem);
        return &tBool;
    }
    #undef IS
    cfail(c, e->line, "Dictionary has no method '%.*s' (there is Add, Remove, ContainsKey, ContainsValue, TryGetValue, Clear, Count, Keys, Values)", f->nlen, f->name);
}

/* f(args): the delegate is already on the stack */
static Type* invoke(C* c, Expr* e, Type* ft) {
    char what[110]; snprintf(what, sizeof what, "the %s", type_name(c, ft));
    args_for(c, e, ft->params, ft->np, what);
    c->line = e->line;
    emit_op2(c, OP_CALLF, ft->np, ft->elem->k != T_VOID);
    return ft->elem;
}

/* ---------- what every object has (System.Object) ---------- */
static int is_object_method(Expr* f, int nargs) {
    return (namecs(f->name, f->nlen, "Equals") && nargs == 1) || (namecs(f->name, f->nlen, "GetHashCode") && nargs == 0) ||
           namecs(f->name, f->nlen, "GetType");
}
/* x.Equals(y) / x.GetHashCode() of object (x of type t is on the stack): the overrides of x's class run, else a struct
   compares field by field and other objects by reference. virt 0: base.Equals / base.GetHashCode (object's own). */
static Type* object_method(C* c, Expr* e, Type* t, int virt) {
    Expr* f = e->a;
    if (namecs(f->name, f->nlen, "GetType"))
        cfail(c, e->line, "GetType() is not supported; test the type with 'is' or a pattern: if (x is int n) ...");
    if (type_isref(t)) emit_op1(c, OP_NULLCHK, 0);
    else coerce(c, t, &tObject, e->line, "object");      /* a boxed enum keeps its type */
    if (namecs(f->name, f->nlen, "GetHashCode")) {
        args_for(c, e, NULL, 0, "'GetHashCode'");
        c->line = e->line;
        emit_op2(c, OP_OBJ, virt ? OB_HASH : OB_DEFHASH, 0);
        return &tInt;
    }
    Type* pt = &tObject;
    args_for(c, e, &pt, 1, "'Equals'");
    c->line = e->line;
    emit_op2(c, OP_OBJ, virt ? OB_EQUALS : OB_DEFEQ, 0);
    return &tBool;
}
/* object.Equals(a, b), object.ReferenceEquals(a, b) (also without 'object.' inside a class, as in C#); NULL: not one */
static Type* object_static(C* c, Expr* e) {
    Expr* f = e->a;
    int eq = namecs(f->name, f->nlen, "Equals"), ref = namecs(f->name, f->nlen, "ReferenceEquals");
    if ((!eq && !ref) || e->nargs != 2) return NULL;
    Type* ps[2] = { &tObject, &tObject };
    args_for(c, e, ps, 2, eq ? "'object.Equals'" : "'object.ReferenceEquals'");
    c->line = e->line;
    emit_op2(c, OP_OBJ, eq ? OB_EQUALS : OB_REFEQ, 0);    /* OB_EQUALS: null and null are equal, null and x not */
    return &tBool;
}
/* the name 'object' / 'Object' (when the program has no class Object and no variable of that name) */
static int names_object(C* c, Expr* a) {
    if (a->k != E_NAME) return 0;
    if (namecs(a->name, a->nlen, "object")) return 1;
    if (!namecs(a->name, a->nlen, "Object") && !namecs(a->name, a->nlen, "System.Object")) return 0;
    return resolve_name(c, a->name, a->nlen).k == R_NONE && find_class(c, a->name, a->nlen) < 0;
}

Type* compile_call(C* c, Expr* e) {
    Expr* f = e->a;
    if (f->k == E_NAME && namecs(f->name, f->nlen, "nameof") && !find_method(c, c->cur, f->name, f->nlen)) {   /* nameof(x.Name) = "Name" */
        if (e->nargs != 1) cfail(c, e->line, "nameof takes one name, e.g. nameof(Score)");
        Expr* a = e->args[0];
        if (a->k != E_NAME && a->k != E_MEMBER) cfail(c, e->line, "nameof needs a name (a variable, field, method or class)");
        emit_op1(c, OP_SCONST, add_string(c, a->name, a->nlen));
        return &tString;
    }
    if (f->k == E_NAME && f->ntargs == 1 && namecs(f->name, f->nlen, "__TypeId")) {
        /* __TypeId<T>(): the number of type T in Program.types (RtType), for library code that needs the full type at
           run time (JsonSerializer.Deserialize<T>); in a generic method T is the type argument of this instance */
        if (e->nargs) cfail(c, e->line, "__TypeId<T>() takes no arguments");
        emit_op1(c, OP_ICONST, rt_type_id(c, resolve_typenode(c, f->targs[0], 0)));
        return &tInt;
    }
    if (f->k == E_MEMBER && f->prefix) {        /* a?.M(): nothing is called when a is null */
        Type* t = compile_expr(c, f->a);
        c->line = e->line;
        if (!type_isref(t) || t->k == T_NULL) cfail(c, e->line, "'?.' needs something that can be null, not %s", type_name(c, t));
        int j = emit_jump(c, OP_JNULL);
        Expr st = *f; st.k = E_STACK; c->stackType = t;
        Expr mf = *f; mf.prefix = 0; mf.a = &st;
        Expr ce = *e; ce.a = &mf;
        Type* rt = compile_call(c, &ce);
        if (rt->k == T_VOID) c->fn->code[j - 1] = OP_JNULL_POP;
        else if (!type_isref(rt)) cfail(c, e->line, "'?.%.*s()' gives %s or null, and there is no %s? here; add a value for null: ?.%.*s() ?\? 0",
                                   f->nlen, f->name, type_name(c, rt), type_name(c, rt), f->nlen, f->name);
        patch_jump(c, j);
        return rt;
    }
    if (f->k == E_NAME) {
        Res rv = resolve_name(c, f->name, f->nlen);
        if (rv.type && rv.type->k == T_FUNC && rv.k != R_METHOD) { compile_expr(c, f); return invoke(c, e, rv.type); }
        CMethod* m = find_call(c, c->cur, f->name, f->nlen, e);
        if (!m) { Type* ot = object_static(c, e); if (ot) return ot; }            /* Equals(a, b), ReferenceEquals(a, b) */
        if (!m && !c->curStatic && is_object_method(f, e->nargs)) {               /* Equals(x), GetHashCode() of this */
            emit_op1(c, OP_LOAD, 0);
            return object_method(c, e, c->classes[c->cur].type, 1);
        }
        if (!m && (namecs(f->name, f->nlen, "StartCoroutine") || namecs(f->name, f->nlen, "StopCoroutine"))) {
            int start = namecs(f->name, f->nlen, "StartCoroutine");
            Type* pt = &tCoro;
            args_for(c, e, &pt, 1, start ? "'StartCoroutine'" : "'StopCoroutine'");
            c->line = e->line;
            emit_op1(c, OP_CORO, start ? C_START : C_STOP);
            return start ? &tCoro : &tVoid;
        }
        if (!m && namecs(f->name, f->nlen, "StopAllCoroutines")) {
            args_for(c, e, NULL, 0, "'StopAllCoroutines'");
            emit_op1(c, OP_CORO, C_STOPALL);
            return &tVoid;
        }
        if (!m) {
            Res r = resolve_name(c, f->name, f->nlen);
            if (r.k != R_NONE) cfail(c, e->line, "'%.*s' is not a method", f->nlen, f->name);
            cfail(c, e->line, "unknown method '%.*s'", f->nlen, f->name);
        }
        if (!m->isStatic) {
            if (c->curStatic) cfail(c, e->line, "cannot call instance method '%.*s' from a static method", f->nlen, f->name);
            emit_op1(c, OP_LOAD, 0);
        }
        return call_method(c, e, m, !m->isStatic, 1);
    }
    if (f->k == E_MEMBER) {
        if (f->a->k == E_BASE) {               /* base.Method(): the base class's version, not the override */
            int b = c->classes[c->cur].base;
            if (b < 0 && !c->curStatic && namecs(f->name, f->nlen, "ToString") && e->nargs == 0) {
                emit_op1(c, OP_LOAD, 0);       /* no base class: object.ToString(), the class name */
                emit_op2(c, OP_TOSTR, 4, 0);
                return &tString;
            }
            if (b < 0 && !c->curStatic && is_object_method(f, e->nargs)) {        /* base.Equals(o), base.GetHashCode() of object */
                emit_op1(c, OP_LOAD, 0);
                return object_method(c, e, c->classes[c->cur].type, 0);
            }
            compile_expr(c, f->a);
            CMethod* m = find_call(c, b, f->name, f->nlen, e);
            if (!m && namecs(f->name, f->nlen, "ToString") && e->nargs == 0) { emit_op2(c, OP_TOSTR, 4, 0); return &tString; }
            if (!m && is_object_method(f, e->nargs)) return object_method(c, e, c->classes[b].type, 0);
            if (!m) cfail(c, e->line, "base class '%.*s' has no method '%.*s'", c->classes[b].nlen, c->classes[b].name, f->nlen, f->name);
            if (m->isStatic) { emit_op(c, OP_POP); return call_method(c, e, m, 0, 0); }
            return call_method(c, e, m, 1, 0);
        }
        fold_ns(c, f);
        if (names_object(c, f->a)) {             /* object.Equals(a, b), object.ReferenceEquals(a, b) */
            Type* ot = object_static(c, e);
            if (!ot) cfail(c, e->line, "object has no static method '%.*s' (there is Equals(a, b) and ReferenceEquals(a, b))", f->nlen, f->name);
            return ot;
        }
        if (f->a->k == E_NAME) {
            Res r = resolve_name(c, f->a->name, f->a->nlen);
            builtin_fallback(c, &r, f->a->name, f->a->nlen, f->name, f->nlen);
            if (r.k == R_CLASS) {
                if (c->classes[r.idx].isEnum) cfail(c, e->line, "enum '%.*s' has no methods", f->a->nlen, f->a->name);
                CMethod* m = find_call(c, r.idx, f->name, f->nlen, e);
                CField* df = m ? NULL : use_field(c, find_field(c, r.idx, f->name, f->nlen), e->line);
                CProp* dp = m || df ? NULL : find_prop(c, r.idx, f->name, f->nlen);
                if ((df && df->type->k == T_FUNC) || (dp && dp->type->k == T_FUNC)) { Type* ft = compile_expr(c, f); return invoke(c, e, ft); }      /* Game.onWin() */
                if (!m && (df || dp))       /* Console.BackgroundColor(ConsoleColor.Blue): a property, set with = */
                    cfail(c, e->line, "'%.*s' is a %s of '%.*s', not a method: set it with %.*s.%.*s = value; (read it without ( ))",
                          f->nlen, f->name, dp ? "property" : "field", f->a->nlen, f->a->name, f->a->nlen, f->a->name, f->nlen, f->name);
                if (!m) cfail(c, e->line, "class '%.*s' has no method '%.*s'", f->a->nlen, f->a->name, f->nlen, f->name);
                if (!m->isStatic) cfail(c, e->line, "'%.*s' is not static; call it on an object", f->nlen, f->name);
                return call_method(c, e, m, 0, 0);
            }
            if (r.k == R_BUILTIN) return call_native(c, e, f->a->name, f->a->nlen, 0);
        }
        { Type* rt; if (call_extension(c, e, &rt)) return rt; }        /* list.Where(...): an extension method */
        Type* t = compile_expr(c, f->a);
        c->line = e->line;
        if (namecs(f->name, f->nlen, "ToString") && e->nargs == 1 && type_isnum(t)) {
            int ni = native_index("string", "__Fmt");          /* 255.ToString("X2"), x.ToString("F2") */
            if (ni < 0) cfail(c, e->line, "'ToString(format)' is not available here");
            expr_to(c, e->args[0], &tString, e->args[0]->line, "format of ToString");
            c->line = e->line;
            emit_op1(c, OP_ICONST, 0);
            emit_op2(c, OP_CALLN, ni, 3);
            return &tString;
        }
        if (namecs(f->name, f->nlen, "ToString") && e->nargs == 0 && t->k != T_VOID) {
            if (t->k == T_STRING || t->k == T_OBJECT) emit_op1(c, OP_NULLCHK, 0);
            emit_tostr(c, t, 0, e->line);
            return &tString;
        }
        if (t->k == T_OBJECT) {
            if (is_object_method(f, e->nargs)) return object_method(c, e, t, 1);
            cfail(c, e->line, "object has no method '%.*s' (there is ToString, Equals, GetHashCode); cast it first: ((Type)x).%.*s(...)",
                  f->nlen, f->name, f->nlen, f->name);
        }
        if (is_object_method(f, e->nargs) && !namecs(f->name, f->nlen, "Equals") &&
            (t->k == T_STRING || type_isnum(t) || t->k == T_CHAR || t->k == T_BOOL || t->k == T_ENUM))
            return object_method(c, e, t, 1);                          /* 5.GetHashCode(), s.GetHashCode() */
        if (is_object_method(f, e->nargs) && (t->k == T_LIST || t->k == T_DICT || t->k == T_ARRAY || t->k == T_FUNC || t->k == T_SEQ || t->k == T_CORO))
            return object_method(c, e, t, 1);                          /* by reference */
        if (t->k == T_STRING) {
            emit_op1(c, OP_NULLCHK, 0);
            return call_native(c, e, ".string", 7, 1);
        }
        if (namecs(f->name, f->nlen, "GetEnumerator") && t->k != T_CLASS && seq_elem(t)) {   /* list.GetEnumerator() */
            args_for(c, e, NULL, 0, "'GetEnumerator'");
            if (t->k == T_STRING) emit_op1(c, OP_NULLCHK, 0);
            c->line = e->line;
            emit_op1(c, OP_ITER, IT_BEGIN);
            return iter_of(c, seq_elem(t));
        }
        if (t->k == T_ITER) {
            if (namecs(f->name, f->nlen, "MoveNext")) { args_for(c, e, NULL, 0, "'MoveNext'"); c->line = e->line; emit_op1(c, OP_ITER, IT_NEXT); return &tBool; }
            if (namecs(f->name, f->nlen, "Dispose")) { args_for(c, e, NULL, 0, "'Dispose'"); emit_op(c, OP_POP); return &tVoid; }
            cfail(c, e->line, "%s has no method '%.*s' (there is MoveNext, Current, Dispose)", type_name(c, t), f->nlen, f->name);
        }
        if (t->k == T_LIST) return call_list(c, e, t);
        if (t->k == T_DICT) return call_dict(c, e, t);
        if ((type_isnum(t) || t->k == T_CHAR || t->k == T_BOOL || t->k == T_ENUM) &&
            (namecs(f->name, f->nlen, "CompareTo") || namecs(f->name, f->nlen, "Equals")))
            return call_cmp(c, e, t, namecs(f->name, f->nlen, "Equals"));
        if (t->k == T_ARRAY && namecs(f->name, f->nlen, "GetLength")) {      /* t.GetLength(0): rows, (1): columns of a T[,] */
            if (e->nargs != 1) cfail(c, e->line, "GetLength takes 1 argument (the dimension: 0 or 1)");
            Type* dt = compile_expr(c, e->args[0]);
            if (!type_isint(dt)) cfail(c, e->line, "GetLength needs an int, not %s", type_name(c, dt));
            c->line = e->line;
            emit_op1(c, OP_ARRDIM, t->rank == 2 ? 2 : 1);
            return &tInt;
        }
        if (t->k == T_FUNC && namecs(f->name, f->nlen, "Invoke")) return invoke(c, e, t);
        if (type_isobj(t)) {
            CMethod* m = find_call(c, t->cls, f->name, f->nlen, e);
            CField* df = m ? NULL : use_field(c, find_field(c, t->cls, f->name, f->nlen), e->line);
            CProp* dp = m || df ? NULL : find_prop(c, t->cls, f->name, f->nlen);
            if (df && df->type->k == T_FUNC && !df->isStatic) { emit_op1(c, OP_GETFIELD, df->slot); return invoke(c, e, df->type); }
            if (dp && dp->type->k == T_FUNC && !dp->isStatic) { emit_get(c, dp, f->a->k != E_BASE, e->line); return invoke(c, e, dp->type); }
            if (!m && !df && !dp && is_object_method(f, e->nargs)) return object_method(c, e, t, 1);    /* object's Equals, GetHashCode */
            if (!m && (df || dp))
                cfail(c, e->line, "'%.*s' is a %s of %s, not a method: set it with x.%.*s = value; (read it without ( ))",
                      f->nlen, f->name, dp ? "property" : "field", type_name(c, t), f->nlen, f->name);
            if (!m) cfail(c, e->line, "%s has no method '%.*s'", type_name(c, t), f->nlen, f->name);
            if (m->isStatic && f->a->k == E_NAME && nameeq(f->a->name, f->a->nlen, c->classes[t->cls].name, c->classes[t->cls].nlen)) {
                emit_op(c, OP_POP);         /* 'Distance Distance' (a member named like its type): Distance.M() is the type's static M, as in C# */
                return call_method(c, e, m, 0, 0);
            }
            if (m->isStatic) cfail(c, e->line, "'%.*s' is static; call it as %s.%.*s()", f->nlen, f->name, type_name(c, t), f->nlen, f->name);
            if (m->sel < 0) emit_op1(c, OP_NULLCHK, 0);     /* OP_CALLV checks it itself */
            return call_method(c, e, m, 1, 1);
        }
        cfail(c, e->line, "%s has no method '%.*s'", type_name(c, t), f->nlen, f->name);
    }
    if (f->k != E_NAME && f->k != E_MEMBER) {                      /* GetAction()(), actions[i](1) */
        Type* t = compile_expr(c, f);
        if (t->k == T_FUNC) return invoke(c, e, t);
    }
    cfail(c, e->line, "this cannot be called like a method");
}
