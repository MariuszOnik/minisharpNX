/* MiniSharp compiler - expressions: conversions, operators, l-values and the main expression switch. */
#include "compiler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

/* ================= expressions ================= */

/* A user-defined conversion (public static implicit/explicit operator T(S x)) from 'from' to 'to': the operators of
   both types (and their base classes) whose parameter takes 'from' and whose result goes into 'to' (with the
   conversions C# makes on its own); the most specific one (exact types) wins. expl: explicit ones count too (a cast).
   NULL: none. Ambiguous: an error. */
CMethod* conv_op(C* c, Type* from, Type* to, int expl, int line) {
    if (from == to || from->k == T_NULL || from->k == T_VOID) return NULL;
    int isu = from->k == T_CLASS || from->k == T_STRUCT, tsu = to->k == T_CLASS || to->k == T_STRUCT;
    if (!isu && !tsu) return NULL;
    CMethod* best = NULL; int bestScore = -1, ties = 0;
    for (int side = 0; side < 2; side++) {
        Type* t = side ? to : from;
        if (!(t->k == T_CLASS || t->k == T_STRUCT) || (side && isu && to->cls == from->cls)) continue;
        for (int ci = t->cls; ci >= 0; ci = c->classes[ci].base) {
            CClass* k = &c->classes[ci];
            for (int i = 0; i < k->nm; i++) {
                CMethod* m = &k->methods[i];
                if (!m->decl || (m->decl->opTok != OPTOK_IMPLICIT && !(expl && m->decl->opTok == OPTOK_EXPLICIT))) continue;
                if (!assignable(from, m->params[0]) || !assignable(m->ret, to)) continue;
                int score = (from == m->params[0]) * 2 + (m->ret == to) * 2 + (m->decl->opTok == OPTOK_IMPLICIT);
                if (score > bestScore) { best = m; bestScore = score; ties = 0; }
                else if (score == bestScore && m != best) ties++;
            }
        }
    }
    if (best && ties) cfail(c, line, "more than one conversion operator turns %s into %s; cast in steps", type_name(c, from), type_name(c, to));
    return best;
}

/* an int, long, float or double on the stack becomes number type 'to', as a cast does ((byte)300 == 44) */
static void emit_cast_num(C* c, Type* t, Type* to) {
    int rk = num_rank(t);
    if (to->k == T_INT) emit_conv(c, rk, NK_INT, 0);
    else if (type_small(to)) { emit_conv(c, rk, NK_INT, 0); emit_narrow(c, to); }
    else if (to->k == T_CHAR) { emit_conv(c, rk, NK_INT, 0); emit_op(c, OP_I2C); }
    else emit_conv(c, rk, num_rank(to), 0);
}

/* the value of type 'from' on the stack goes through conversion operator m and becomes 'to' */
void emit_conv_op(C* c, CMethod* m, Type* from, Type* to, int line) {
    Type* p = m->params[0];
    coerce(c, from, p, line, "conversion operator");
    if (p->k == T_STRUCT && !(m->roParams & 1)) emit_op(c, OP_COPY);
    emit_op2(c, OP_CALL, m->func, 1);
    coerce(c, m->ret, to, line, "conversion operator");
}

void coerce(C* c, Type* from, Type* to, int line, const char* what) {
    if (!assignable(from, to)) {
        CMethod* cv = conv_op(c, from, to, 0, line);
        if (cv) { emit_conv_op(c, cv, from, to, line); return; }
        if (conv_op(c, from, to, 1, line))
            cfail(c, line, "%s: the conversion from %s to %s is 'explicit'; write a cast (%s)x", what, type_name(c, from), type_name(c, to), type_name(c, to));
        if (from->k == T_VOID) cfail(c, line, "%s: this expression has no value (void)", what);
        if (to->k == T_FLOAT && from->k == T_DOUBLE)
            cfail(c, line, "%s: cannot convert double to float automatically; use (float)x, or Mathf (Mathf.Sin...) which works on floats", what);
        if (num_rank(from) > num_rank(to) && num_rank(to) >= 0 && !type_small(to))
            cfail(c, line, "%s: cannot convert %s to %s automatically, use (%s)", what, type_name(c, from), type_name(c, to), type_name(c, to));
        if (type_small(to) && type_isnum(from)) cfail(c, line, "%s: cannot convert %s to %s automatically, use (%s)", what, type_name(c, from), type_name(c, to), type_name(c, to));
        if (from->k == T_OBJECT)
            cfail(c, line, "%s: cannot convert object to %s automatically; use a cast (%s)x, or a pattern: if (x is %s v) ...",
                  what, type_name(c, to), type_name(c, to), type_name(c, to));
        if (from->k == T_ENUM && type_isnum(to)) cfail(c, line, "%s: cannot convert %s to %s automatically, use (%s)", what, type_name(c, from), type_name(c, to), type_name(c, to));
        if (type_isint(from) && to->k == T_ENUM) cfail(c, line, "%s: cannot convert %s to %s automatically, use (%s)", what, type_name(c, from), type_name(c, to), type_name(c, to));
        if (from->k == T_CLASS && to->k == T_CLASS && to->isa[from->cls])
            cfail(c, line, "%s: not every %s is a %s; use a cast (%s)x, or 'x as %s' / 'x is %s y'", what,
                  type_name(c, from), type_name(c, to), type_name(c, to), type_name(c, to), type_name(c, to));
        cfail(c, line, "%s: cannot convert %s to %s", what, type_name(c, from), type_name(c, to));
    }
    if (to->k == T_OBJECT) {                            /* boxing: an enum keeps its type (ToString gives the name), a struct is copied */
        if (from->k == T_ENUM) emit_op2(c, OP_OBJ, OB_BOXENUM, from->cls);
        else if (from->k == T_STRUCT) emit_op(c, OP_COPY);
    }
    else if (from->k == T_STRUCT && to->k == T_CLASS) emit_op(c, OP_COPY);    /* struct -> its interface: boxing, a copy */
    else if (from->tup && to->tup) tuple_convert(c, from, to, line);
    else if (from->k == T_CHAR && (to->k == T_INT || to->k == T_USHORT)) emit_op1(c, OP_C2I, 0);
    else if (num_rank(from) >= 0 && num_rank(to) >= 0) emit_conv(c, num_rank(from), num_rank(to), 0);
    else if (from->k == T_CLASS && to->k == T_SEQ) emit_get_enumerator(c, from, line);   /* its items: an iterator, run anew by each foreach */
}

static Type* peek_(C* c, Expr* e, Type* ft) {
    int fn = (int)(c->fn - c->P->funcs);               /* an index: P->funcs moves when it grows */
    int len = c->fn->len, ll = c->lastLabel, ns = c->nextSlot, nl = c->nlocals, line = c->line, nf = c->P->nfuncs, ngi = c->ngi;
    Type* sir = c->inferRet;
    Type* t;
    if (ft) { c->inferRet = NULL; expr_to(c, e, ft, e->line, "lambda"); t = c->inferRet; c->inferRet = sir; }
    else t = compile_expr(c, e);
    c->fn = &c->P->funcs[fn];
    c->fn->len = len; c->ngi = ngi;                     /* generic method instances made here are made again when needed */ c->lastOp = c->prevOp = c->prevOp2 = -1; c->lastLabel = ll; c->nextSlot = ns; c->nlocals = nl; c->line = line;
    for (int i = nf; i < c->P->nfuncs; i++) {
        Func* g = &c->P->funcs[i];
        free(g->code); free(g->lines);
        memset(g, 0, sizeof *g);
    }
    c->P->nfuncs = nf;
    return t;
}
Type* peek_type(C* c, Expr* e) { return peek_(c, e, NULL); }
Type* peek_lambda(C* c, Expr* lam, Type** ps, int np) { return peek_(c, lam, func_of(c, ps, np, &tInfer)); }
/* peek_lambda that does not stop the compile when the lambda does not compile with these parameter types: *failed = 1
   and everything the attempt changed is put back (used to choose between overloads: Sum(Func<T, int>) / Sum(Func<T, float>)) */
Type* try_peek_lambda(C* c, Expr* lam, Type** ps, int np, int* failed) {
    C* save = (C*)malloc(sizeof(C));
    if (!save) cfail(c, lam->line, "out of memory");
    memcpy(save, c, sizeof(C));
    int fn = (int)(c->fn - c->P->funcs), len = c->fn->len, nf = c->P->nfuncs;
    Type* volatile r = NULL;
    *failed = 0;
    if (setjmp(c->jb) == 0) {
        r = peek_lambda(c, lam, ps, np);
        memcpy(&c->jb, &save->jb, sizeof(jmp_buf));
    } else {
        Program* P = c->P;
        memcpy(c, save, sizeof(C));                     /* jb too */
        c->P = P;
        c->fn = &P->funcs[fn];
        c->fn->len = len;
        for (int i = nf; i < P->nfuncs; i++) {
            Func* g = &P->funcs[i];
            free(g->code); free(g->lines);
            memset(g, 0, sizeof *g);
        }
        P->nfuncs = nf;
        *failed = 1;
    }
    free(save);
    return r;
}
void infer_ret(C* c, Type* t) {
    t = plain_type(t);
    Type* o = c->inferRet;
    if (!o || o == t || (assignable(o, t) && !assignable(t, o))) c->inferRet = t;
    else if (!assignable(t, o)) c->inferRet = &tVoid;   /* int and string: nothing fits both */
}

void emit_tostr(C* c, Type* t, int depth, int line) {
    if (t->k == T_VOID) cfail(c, line, "cannot use a void value in a string");
    int kind = t->k == T_INT || type_small(t) || t->k == T_LONG ? 0 : t->k == T_FLOAT || t->k == T_DOUBLE ? 1 : t->k == T_BOOL ? 2 : t->k == T_ENUM ? MS_KIND_ENUM + t->cls : 3;
    emit_op2(c, OP_TOSTR, kind, depth);
}

static const char* cast_kw_name(int tok) {
    return tok == TK_KBYTE ? "byte" : tok == TK_KSBYTE ? "sbyte" : tok == TK_KSHORT ? "short" : tok == TK_KUSHORT ? "ushort" : "";
}
static Type* cast_kw_type(int tok) {
    switch (tok) {
        case TK_KINT: return &tInt; case TK_KFLOAT: return &tFloat; case TK_KCHAR: return &tChar;
        case TK_KLONG: return &tLong; case TK_KDOUBLE: return &tDouble;
        default: return small_type_named(cast_kw_name(tok), (int)strlen(cast_kw_name(tok)));
    }
}

/* What an 'object' on the stack holds, as a 'to' (checked at run time by OP_ISINST): mode 0 'is' (a bool), 1 'as' (the
   value or null), 2 a cast (unboxing: an exception if it is not one; a boxed enum gives its value, a struct is copied) */
void emit_obj_test(C* c, Type* to, int mode, int line) {
    int code;
    switch (to->k) {
        case T_CLASS: case T_STRUCT: case T_ENUM: code = to->cls; break;
        case T_VOID: case T_NULL: case T_ANY: case T_KVP:
            cfail(c, line, "an object cannot be turned into %s", type_name(c, to));
        default: code = MS_ISINST_BUILTIN(to->k); break;
    }
    emit_op2(c, OP_ISINST, code, mode);
    if (mode == 2 && to->k == T_STRUCT) emit_op(c, OP_COPY);
}

static const char* opname(int tok) {
    switch (tok) {
        case TK_PLUS: return "+"; case TK_MINUS: return "-"; case TK_STAR: return "*";
        case TK_SLASH: return "/"; case TK_PERCENT: return "%"; case TK_LT: return "<";
        case TK_LE: return "<="; case TK_GT: return ">"; case TK_GE: return ">=";
        case TK_EQ: return "=="; case TK_NE: return "!=";
        case TK_AMP: return "&"; case TK_PIPE: return "|"; case TK_CARET: return "^";
        case TK_SHL: return "<<"; case TK_SHR: return ">>";
    }
    return "?";
}

static int is_user_type(Type* t) { return t && (t->k == T_CLASS || t->k == T_STRUCT); }

/* A user-defined operator (public static T operator +(T a, T b)) for operands of types lt and rt (rt NULL: unary),
   already on the stack. As in C#, the operators of both operand types (and their base classes) are candidates.
   NULL: no candidate fits, so the built-in operators decide (and give the error). */
static Type* user_op(C* c, int tok, Type* lt, Type* rt, int line) {
    if (!is_user_type(lt) && !is_user_type(rt)) return NULL;
    const char* n = operator_method_name(tok);
    if (!n) return NULL;
    int nl = (int)strlen(n), np = rt ? 2 : 1, k = 0;
    CMethod* cand[64];
    if (is_user_type(lt)) k = method_cands(c, lt->cls, n, nl, cand, k, 64);
    if (is_user_type(rt) && !(is_user_type(lt) && rt->cls == lt->cls)) k = method_cands(c, rt->cls, n, nl, cand, k, 64);
    CMethod* best = NULL; int bestScore = -1, ties = 0;
    for (int i = 0; i < k; i++) {
        CMethod* m = cand[i];
        if (m->np != np || !m->decl || !m->decl->opTok) continue;
        int a0 = assignable(lt, m->params[0]), a1 = !rt || assignable(rt, m->params[1]);
        if ((!a0 && !conv_op(c, lt, m->params[0], 0, line)) || (!a1 && !conv_op(c, rt, m->params[1], 0, line))) continue;
        int score = (lt == m->params[0]) * 2 + (rt && rt == m->params[1]) * 2 + a0 + a1;     /* user conversions last */
        if (score > bestScore) { best = m; bestScore = score; ties = 0; }
        else if (score == bestScore) ties++;
    }
    if (!best) return NULL;
    if (ties) {
        if (rt) cfail(c, line, "'%s' with %s and %s fits more than one operator; cast one side", n, type_name(c, lt), type_name(c, rt));
        cfail(c, line, "'%s' with %s fits more than one operator", n, type_name(c, lt));
    }
    Type* p0 = best->params[0];
    if (rt) {
        Type* p1 = best->params[1];
        coerce(c, rt, p1, line, "right side of an operator");
        if (p1->k == T_STRUCT && !(best->roParams >> 1 & 1)) emit_op(c, OP_COPY);     /* the operator may change its copy */
        if (!assignable(lt, p0)) {             /* the left one through a conversion operator: the right one goes aside */
            int tmp = alloc_temp(c);
            emit_op1(c, OP_STORE, tmp);
            emit_pop(c);
            coerce(c, lt, p0, line, "left side of an operator");
            emit_op1(c, OP_LOAD, tmp);
            c->nextSlot--;
        }
        else if (lt->k == T_CHAR && (p0->k == T_INT || p0->k == T_USHORT)) emit_op1(c, OP_C2I, 1);
        else if (num_rank(lt) >= 0 && num_rank(p0) >= 0) emit_conv(c, num_rank(lt), num_rank(p0), 1);
        if (p0->k == T_STRUCT && !(best->roParams & 1) && assignable(lt, p0)) {   /* copy the left one under the right one */
            int tmp = alloc_temp(c);
            emit_op1(c, OP_STORE, tmp);
            emit_pop(c);
            emit_op(c, OP_COPY);
            emit_op1(c, OP_LOAD, tmp);
            c->nextSlot--;
        }
    } else {
        coerce(c, lt, p0, line, "operand of an operator");
        if (p0->k == T_STRUCT && !(best->roParams & 1)) emit_op(c, OP_COPY);
    }
    emit_op2(c, OP_CALL, best->func, np);
    return best->ret;
}

/* two numbers on the stack: both become the type C# computes them in (int, long, float, double), which is returned.
   A double literal (0.5) with a float stays a float (MiniSharp: speed * 0.5 is a float); with ints it stays a literal. */
static Type* promote(C* c, Type* lt, Type* rt) {
    int rl = num_rank(lt), rr = num_rank(rt);
    int r = rl > rr ? rl : rr;
    Type* res = rank_type(r);
    if (r == NK_DOUBLE) {
        int ls = lt == &tDoubleLit, rs = rt == &tDoubleLit;
        if ((ls && rr == NK_FLOAT) || (rs && rl == NK_FLOAT)) { r = NK_FLOAT; res = &tFloat; }
        else if ((ls || rl < NK_DOUBLE) && (rs || rr < NK_DOUBLE)) res = &tDoubleLit;
    }
    if (r == NK_INT) { if (lt->k == T_CHAR) emit_op1(c, OP_C2I, 1); }      /* 'a' + 1 is an int */
    else { emit_conv(c, rl, r, 1); emit_conv(c, rr, r, 0); }
    return res;
}

/* both operands already on the stack */
static Type* arith(C* c, int tok, Type* lt, Type* rt, int line) {
    Type* u = user_op(c, tok, lt, rt, line);
    if (u) return u;
    if (tok == TK_PLUS && (lt->k == T_STRING || rt->k == T_STRING)) {
        if (lt->k != T_STRING) emit_tostr(c, lt, 1, line);
        if (rt->k != T_STRING) emit_tostr(c, rt, 0, line);
        emit_op(c, OP_CONCAT);
        return &tString;
    }
    /* enums: e + 1 and e - 1 stay the enum, e1 - e2 is an int (as in C#) */
    if (lt->k == T_ENUM || rt->k == T_ENUM) {
        if (lt->k == T_ENUM && rt->k == T_ENUM && lt == rt && tok == TK_MINUS) { emit_op(c, OP_ISUB); return &tInt; }
        if (lt->k == T_ENUM && type_isint(rt) && (tok == TK_PLUS || tok == TK_MINUS)) {
            if (rt->k == T_CHAR) emit_op1(c, OP_C2I, 0);
            emit_op(c, tok == TK_PLUS ? OP_IADD : OP_ISUB); return lt;
        }
        if (rt->k == T_ENUM && type_isint(lt) && tok == TK_PLUS) { if (lt->k == T_CHAR) emit_op1(c, OP_C2I, 1); emit_op(c, OP_IADD); return rt; }
        cfail(c, line, "operator '%s' cannot be used with %s and %s (use (int) to get the number of an enum value)", opname(tok), type_name(c, lt), type_name(c, rt));
    }
    if (!type_isnum(lt) || !type_isnum(rt))
        cfail(c, line, "operator '%s' cannot be used with %s and %s", opname(tok), type_name(c, lt), type_name(c, rt));
    Type* res = promote(c, lt, rt);
    int r = num_rank(res);
    static const int nop[] = { NO_ADD, NO_SUB, NO_MUL, NO_DIV, NO_MOD };
    int k = tok == TK_PLUS ? 0 : tok == TK_MINUS ? 1 : tok == TK_STAR ? 2 : tok == TK_SLASH ? 3 : 4;
    if (r == NK_INT) { static const int io[] = { OP_IADD, OP_ISUB, OP_IMUL, OP_IDIV, OP_IMOD }; emit_op(c, io[k]); }
    else if (r == NK_FLOAT) { static const int fo[] = { OP_FADD, OP_FSUB, OP_FMUL, OP_FDIV, OP_FMOD }; emit_op(c, fo[k]); }
    else emit_op1(c, r == NK_LONG ? OP_LOP : OP_DOP, nop[k]);
    return res;
}

/* & | ^ on ints or bools, << >> on ints; both operands already on the stack */
static Type* bitwise(C* c, int tok, Type* lt, Type* rt, int line) {
    Type* u = user_op(c, tok, lt, rt, line);
    if (u) return u;
    if (lt->k == T_BOOL && rt->k == T_BOOL && tok != TK_SHL && tok != TK_SHR) {
        emit_op(c, tok == TK_AMP ? OP_IAND : tok == TK_PIPE ? OP_IOR : OP_IXOR);
        return &tBool;
    }
    if (lt->k == T_ENUM && lt == rt && tok != TK_SHL && tok != TK_SHR) {     /* flags: Dir.Up | Dir.Left */
        emit_op(c, tok == TK_AMP ? OP_IAND : tok == TK_PIPE ? OP_IOR : OP_IXOR);
        return lt;
    }
    int rl = num_rank(lt), rr = num_rank(rt);
    if (rl < 0 || rr < 0 || rl > NK_LONG || rr > NK_LONG || (lt->k == T_ENUM || rt->k == T_ENUM))
        cfail(c, line, "operator '%s' cannot be used with %s and %s", opname(tok), type_name(c, lt), type_name(c, rt));
    if (rl == NK_LONG || rr == NK_LONG) {              /* long: a shift count stays an int */
        if (tok == TK_SHL || tok == TK_SHR) {
            if (rr == NK_LONG) cfail(c, line, "the shift count of '%s' must be an int, not long", opname(tok));
            emit_conv(c, rl, NK_LONG, 1);
        } else { emit_conv(c, rl, NK_LONG, 1); emit_conv(c, rr, NK_LONG, 0); }
        emit_op1(c, OP_LOP, tok == TK_AMP ? NO_AND : tok == TK_PIPE ? NO_OR : tok == TK_CARET ? NO_XOR : tok == TK_SHL ? NO_SHL : NO_SHR);
        return &tLong;
    }
    if (lt->k == T_CHAR) emit_op1(c, OP_C2I, 1);
    switch (tok) {
        case TK_AMP: emit_op(c, OP_IAND); break;
        case TK_PIPE: emit_op(c, OP_IOR); break;
        case TK_CARET: emit_op(c, OP_IXOR); break;
        case TK_SHL: emit_op(c, OP_ISHL); break;
        case TK_SHR: emit_op(c, OP_ISHR); break;
    }
    return &tInt;
}

static int is_bitwise(int tok) { return tok == TK_AMP || tok == TK_PIPE || tok == TK_CARET || tok == TK_SHL || tok == TK_SHR; }

Type* compare_op(C* c, int tok, Type* lt, Type* rt, int line) {
    if (lt->tup && rt->tup) return tuple_compare(c, tok, lt, rt, line);
    Type* u = user_op(c, tok, lt, rt, line);
    if (u) return u;
    if ((type_isnum(lt) && type_isnum(rt)) || (lt->k == T_ENUM && lt == rt)) {
        int r = lt->k == T_ENUM ? NK_INT : num_rank(promote(c, lt, rt));
        int k = tok == TK_LT ? 0 : tok == TK_LE ? 1 : tok == TK_GT ? 2 : tok == TK_GE ? 3 : tok == TK_EQ ? 4 : 5;
        static const int io[] = { OP_ILT, OP_ILE, OP_IGT, OP_IGE, OP_IEQ, OP_INE }, fo[] = { OP_FLT, OP_FLE, OP_FGT, OP_FGE, OP_FEQ, OP_FNE },
                         no[] = { NO_LT, NO_LE, NO_GT, NO_GE, NO_EQ, NO_NE };
        if (r == NK_INT) emit_op(c, io[k]);
        else if (r == NK_FLOAT) emit_op(c, fo[k]);
        else emit_op1(c, r == NK_LONG ? OP_LOP : OP_DOP, no[k]);
        return &tBool;
    }
    if (tok != TK_EQ && tok != TK_NE)
        cfail(c, line, "operator '%s' cannot be used with %s and %s", opname(tok), type_name(c, lt), type_name(c, rt));
    if (lt->k == T_BOOL && rt->k == T_BOOL) { emit_op(c, tok == TK_EQ ? OP_IEQ : OP_INE); return &tBool; }
    if ((lt->k == T_OBJECT || rt->k == T_OBJECT) && type_isref(lt) && type_isref(rt)) {   /* object == x: the same object? */
        emit_op2(c, OP_OBJ, OB_REFEQ, 0);
        if (tok == TK_NE) emit_op(c, OP_NOT);
        return &tBool;
    }
    if ((lt->k == T_STRING || rt->k == T_STRING) && type_isref(lt) && type_isref(rt) &&
        (lt->k == T_STRING || lt->k == T_NULL) && (rt->k == T_STRING || rt->k == T_NULL)) {
        emit_op(c, tok == TK_EQ ? OP_SEQ : OP_SNE); return &tBool;
    }
    if (type_isref(lt) && type_isref(rt) && (lt == rt || lt->k == T_NULL || rt->k == T_NULL || (lt->k == T_CLASS && rt->k == T_CLASS))) {
        emit_op(c, tok == TK_EQ ? OP_REQ : OP_RNE); return &tBool;
    }
    cfail(c, line, "cannot compare %s with %s", type_name(c, lt), type_name(c, rt));
}

void need_bool(C* c, Type* t, int line, const char* what) {
    if (t->k != T_BOOL) cfail(c, line, "%s must be bool, not %s", what, type_name(c, t));
}

/* const and static readonly fields with a literal value: the value is put in the code instead of reading the field */
int is_const_field(CField* f) {
    if (!f || !f->isStatic || !f->decl || !f->decl->readOnly || !f->decl->init) return 0;
    int k = f->decl->init->k;
    return k == E_INT || k == E_FLOAT || k == E_BOOL || k == E_CHAR || k == E_STRING || k == E_LONG;
}
static void emit_const_field(C* c, CField* f) {
    Expr* v = f->decl->init;
    if (v->k == E_INT && f->type->k == T_FLOAT) emit_fconst(c, (float)v->ival);
    else if (v->k == E_INT && f->type->k == T_DOUBLE) emit_dconst(c, (double)v->ival);
    else expr_to(c, v, f->type, v->line, "constant");
}
static void no_const_write(C* c, CField* f, int line) {
    if (f && f->isStatic && f->decl && f->decl->readOnly)
        cfail(c, line, "'%.*s' is const or readonly, so it cannot be changed", f->nlen, f->name);
}

/* ---------- l-values ---------- */
enum { LV_LOCAL, LV_STATIC, LV_FIELD, LV_ELEM, LV_CELL, LV_PROP, LV_INDEXER };
/* LV_INDEXER: the object and idx indexes are on the stack; get / set = get_Item / set_Item of its this[...] */
typedef struct { int kind, idx; Type* type; CProp* prop; int virt; CMethod *get, *set; } LV;

/* calls the getter of a property; the object (if it is not static) is on the stack. virt 0: base.X */
void emit_get(C* c, CProp* pp, int virt, int line) {
    CMethod* g = pp->get;
    check_access(c, pp->owner, pp->decl->access, pp->name, pp->nlen, line);
    if (!g) cfail(c, line, "property '%.*s' has no 'get', so it can only be assigned", pp->nlen, pp->name);
    if (pp->decl->getAccess && !can_access(c, pp->owner, pp->decl->getAccess))
        cfail(c, line, "'get' of property '%.*s' is %s, so it cannot be read here", pp->nlen, pp->name, pp->decl->getAccess == AC_PRIVATE ? "private" : "protected");
    if (pp->backing && g->sel < 0 && g->owner == pp->owner) {      /* { get; set; } that nothing overrides: read the field */
        if (pp->isStatic) emit_op1(c, OP_GETSTATIC, pp->backing->slot);
        else emit_op1(c, OP_GETFIELD, pp->backing->slot);
        return;
    }
    if (virt && g->sel >= 0) emit_op2(c, OP_CALLV, g->sel, 1);
    else {
        if (g->func < 0) cfail(c, line, "property '%.*s' is abstract here", pp->nlen, pp->name);
        emit_op2(c, OP_CALL, g->func, g->isStatic ? 0 : 1);
    }
}

/* a property as the target of an assignment. In a constructor, a property { get; } of this class sets its hidden field. */
static LV prop_lvalue(C* c, CProp* pp, int virt, int viaThis, int line) {
    LV lv = { LV_PROP, 0, pp->type, pp, virt, NULL, NULL };
    check_access(c, pp->owner, pp->decl->access, pp->name, pp->nlen, line);
    if (pp->set && pp->decl->setAccess && !can_access(c, pp->owner, pp->decl->setAccess))
        cfail(c, line, "'set' of property '%.*s' is %s, so it cannot be assigned here (only read)", pp->nlen, pp->name,
              pp->decl->setAccess == AC_PRIVATE ? "private" : "protected");
    if (!pp->set) {
        if (pp->backing && viaThis && pp->owner == c->cur && c->isCtor && !pp->isStatic) {
            lv.kind = pp->isStatic ? LV_STATIC : LV_FIELD; lv.idx = pp->backing->slot; lv.prop = NULL;
            return lv;
        }
        cfail(c, line, "property '%.*s' has no 'set', so it cannot be assigned%s", pp->nlen, pp->name,
              pp->backing ? " (except in a constructor of its class)" : "");
    }
    return lv;
}

/* is e a property (x, obj.X, Class.X)? */
static int is_prop_access(C* c, Expr* e) {
    if (e->k == E_NAME) return resolve_name(c, e->name, e->nlen).k == R_PROP;
    if (e->k != E_MEMBER || e->prefix) return 0;
    fold_ns(c, e);
    if (e->a->k == E_NAME) {
        Res r = resolve_name(c, e->a->name, e->a->nlen);
        if (r.k == R_CLASS) return !find_field(c, r.idx, e->name, e->nlen) && find_prop(c, r.idx, e->name, e->nlen);
        if (r.k == R_BUILTIN) return 0;
    }
    Type* t = peek_type(c, e->a);
    return type_isobj(t) && !t->tup && !find_field(c, t->cls, e->name, e->nlen) && find_prop(c, t->cls, e->name, e->nlen);
}
/* a struct value that is a copy, not a variable: changing its fields would be lost (C# does not allow it) */
static int is_temp_struct(C* c, Expr* e) {
    if (e->k == E_INDEX) return peek_type(c, e->a)->k == T_LIST;
    return is_prop_access(c, e);
}

/* the index of t[i] (array, List, string) or t[i, j] (T[,]: OP_IDX2 makes one index of the two); the collection is
   already on the stack, after this the index too, ready for GETELEM / SETELEM */
static void index_args(C* c, Expr* e, Type* t) {
    int rect = t->k == T_ARRAY && t->rank == 2;
    if (rect && !e->c) cfail(c, e->line, "%s needs two indexes: [row, column]", type_name(c, t));
    if (!rect && e->c) cfail(c, e->line, "%s takes one index, not two (only T[,] arrays take [row, column])", type_name(c, t));
    Type* it = compile_expr(c, e->b);
    if (!type_isint(it)) cfail(c, e->line, "index must be int, not %s", type_name(c, it));
    if (rect) {
        Type* jt = compile_expr(c, e->c);
        if (!type_isint(jt)) cfail(c, e->line, "index must be int, not %s", type_name(c, jt));
        c->line = e->line;
        emit_op(c, OP_IDX2);
    }
    c->line = e->line;
}

static CMethod* indexer_args(C* c, Expr* e, Type* t, CMethod** get, CMethod** set);
static LV lvalue(C* c, Expr* e) {
    LV lv = { 0, 0, NULL, NULL, 0, NULL, NULL };
    c->line = e->line;
    if (e->k == E_NAME) {
        check_writable_local(c, e->name, e->nlen, e->line);
        Res r = resolve_name(c, e->name, e->nlen);
        switch (r.k) {
            case R_PROP:
                if (!r.prop->isStatic) {
                    if (c->curStatic) cfail(c, e->line, "cannot use instance property '%.*s' in a static method", e->nlen, e->name);
                    emit_op1(c, OP_LOAD, 0);
                }
                return prop_lvalue(c, r.prop, 1, 1, e->line);
            case R_LOCAL: lv.kind = LV_LOCAL; lv.idx = r.idx; lv.type = r.type; return lv;
            case R_CELL: case R_UPVAL:
                emit_op1(c, r.k == R_CELL ? OP_LOAD : OP_UPVAL, r.idx);
                lv.kind = LV_CELL; lv.type = r.type; return lv;
            case R_STATIC: no_const_write(c, r.field, e->line); lv.kind = LV_STATIC; lv.idx = r.idx; lv.type = r.type; return lv;
            case R_FIELD:
                if (c->curStatic) cfail(c, e->line, "cannot use instance field '%.*s' in a static method", e->nlen, e->name);
                emit_op1(c, OP_LOAD, 0);
                lv.kind = LV_FIELD; lv.idx = r.idx; lv.type = r.type; return lv;
            case R_NONE: cfail(c, e->line, "unknown name '%.*s'%s", e->nlen, e->name, class_hint(c, e->name, e->nlen));
            default: cfail(c, e->line, "cannot assign to '%.*s'", e->nlen, e->name);
        }
    }
    if (e->k == E_MEMBER) {
        fold_ns(c, e);
        if (e->a->k == E_NAME) {
            Res r = resolve_name(c, e->a->name, e->a->nlen);
            builtin_fallback(c, &r, e->a->name, e->a->nlen, e->name, e->nlen);
            if (r.k == R_CLASS) {
                if (c->classes[r.idx].isEnum) cfail(c, e->line, "enum members cannot be changed");
                CField* f = use_field(c, find_field(c, r.idx, e->name, e->nlen), e->line);
                CProp* pp = f ? NULL : find_prop(c, r.idx, e->name, e->nlen);
                if (pp) {
                    if (!pp->isStatic) cfail(c, e->line, "'%.*s' is not static; use an object", e->nlen, e->name);
                    return prop_lvalue(c, pp, 1, r.idx == c->cur, e->line);
                }
                if (!f) cfail(c, e->line, "class '%.*s' has no field '%.*s'", e->a->nlen, e->a->name, e->nlen, e->name);
                if (!f->isStatic) cfail(c, e->line, "'%.*s' is not static; use an object", e->nlen, e->name);
                no_const_write(c, f, e->line);
                lv.kind = LV_STATIC; lv.idx = f->slot; lv.type = f->type; return lv;
            }
            if (r.k == R_BUILTIN) cfail(c, e->line, "'%.*s.%.*s' is read-only", e->a->nlen, e->a->name, e->nlen, e->name);
        }
        Type* t = compile_expr(c, e->a);
        c->line = e->line;
        if (t->k == T_STRUCT && (e->a->k == E_CALL || is_temp_struct(c, e->a)))
            cfail(c, e->line, "cannot change '%.*s' of a copy: this %s is a value given back by a method, property or List; "
                  "put it in a variable, change it there and store it back", e->nlen, e->name, type_name(c, t));
        if (t->tup) {                               /* t.Item1 = 5; p.x = 5; */
            int slot;
            Type* ft = tuple_member(c, t, e->name, e->nlen, &slot);
            if (!ft) tuple_no_member(c, t, e->name, e->nlen, e->line);
            lv.kind = LV_FIELD; lv.idx = slot; lv.type = ft; return lv;
        }
        if (type_isobj(t)) {
            CField* f = use_field(c, find_field(c, t->cls, e->name, e->nlen), e->line);
            CProp* pp = f ? NULL : find_prop(c, t->cls, e->name, e->nlen);
            if (pp) {
                if (pp->isStatic) cfail(c, e->line, "'%.*s' is static; use %s.%.*s", e->nlen, e->name, type_name(c, t), e->nlen, e->name);
                return prop_lvalue(c, pp, e->a->k != E_BASE, e->a->k == E_THIS, e->line);
            }
            if (!f) cfail(c, e->line, "%s has no field '%.*s'", type_name(c, t), e->nlen, e->name);
            if (f->isStatic) cfail(c, e->line, "'%.*s' is static; use %s.%.*s", e->nlen, e->name, type_name(c, t), e->nlen, e->name);
            lv.kind = LV_FIELD; lv.idx = f->slot; lv.type = f->type; return lv;
        }
        cfail(c, e->line, "cannot assign to '%.*s' of %s", e->nlen, e->name, type_name(c, t));
    }
    if (e->k == E_INDEX) {
        Type* t = compile_expr(c, e->a);
        if (t->k == T_STRING) cfail(c, e->line, "strings cannot be changed; build a new string instead");
        if (t->k == T_DICT) {
            if (e->c) cfail(c, e->line, "a dictionary takes one key, not two");
            expr_to(c, e->b, t->key, e->line, "dictionary key");
            c->line = e->line;
            lv.kind = LV_ELEM; lv.type = t->elem; return lv;
        }
        if (type_isobj(t)) {
            CMethod* m = indexer_args(c, e, t, &lv.get, &lv.set);
            lv.kind = LV_INDEXER; lv.idx = e->c ? 2 : 1; lv.virt = e->a->k != E_BASE;
            lv.type = lv.get ? lv.get->ret : m->params[m->np - 1];
            return lv;
        }
        if (t->k != T_ARRAY && t->k != T_LIST) cfail(c, e->line, "only arrays and lists can be indexed, not %s", type_name(c, t));
        index_args(c, e, t);
        lv.kind = LV_ELEM; lv.type = t->elem; return lv;
    }
    cfail(c, e->line, "the left side must be a variable, field or array element");
}
/* calls get_Item / set_Item of an indexer; the object, the indexes (and the value) are on the stack */
static void call_indexer(C* c, CMethod* m, int argc, int line, int virt) {
    if (virt && m->sel >= 0) emit_op2(c, OP_CALLV, m->sel, argc);
    else {
        if (m->func < 0) cfail(c, line, "this indexer is abstract here");
        emit_op2(c, OP_CALL, m->func, argc);
    }
}
/* obj[i] of a class or struct with 'this[...]': the object is on the stack; pushes the indexes (converted to the
   indexer's parameter types) and returns the getter or setter (whichever exists; NULL: no indexer) */
static CMethod* indexer_args(C* c, Expr* e, Type* t, CMethod** get, CMethod** set) {
    *get = find_method(c, t->cls, "get_Item", 8);
    *set = find_method(c, t->cls, "set_Item", 8);
    CMethod* m = *get ? *get : *set;
    if (!m) cfail(c, e->line, "%s cannot be indexed: it has no indexer this[...]", type_name(c, t));
    int n = e->c ? 2 : 1, np = *get ? m->np : m->np - 1;
    if (n != np) cfail(c, e->line, "the indexer of %s takes %d index%s, not %d", type_name(c, t), np, np == 1 ? "" : "es", n);
    check_access(c, m->owner, m->decl ? m->decl->access : 0, "this[]", 6, e->line);
    expr_to(c, e->b, m->params[0], e->line, "index");
    if (e->c) expr_to(c, e->c, m->params[1], e->line, "index");
    c->line = e->line;
    return m;
}

static void lv_dup(C* c, LV* lv) {
    if (lv->kind == LV_INDEXER) {
        if (lv->idx == 1) { emit_op(c, OP_DUP2); return; }
        int t0 = alloc_temp(c), t1 = alloc_temp(c), t2 = alloc_temp(c);   /* obj, x, y -> obj, x, y, obj, x, y */
        emit_op1(c, OP_STOREP, t2); emit_op1(c, OP_STOREP, t1); emit_op1(c, OP_STOREP, t0);
        for (int k = 0; k < 2; k++) { emit_op1(c, OP_LOAD, t0); emit_op1(c, OP_LOAD, t1); emit_op1(c, OP_LOAD, t2); }
        c->nextSlot -= 3;
        return;
    }
    if (lv->kind == LV_FIELD || lv->kind == LV_CELL || (lv->kind == LV_PROP && !lv->prop->isStatic)) emit_op(c, OP_DUP);
    else if (lv->kind == LV_ELEM) emit_op(c, OP_DUP2);
}
static void lv_load(C* c, LV* lv) {
    switch (lv->kind) {
        case LV_PROP: emit_get(c, lv->prop, lv->virt, c->line); break;
        case LV_INDEXER:
            if (!lv->get) cfail(c, c->line, "this indexer has no 'get', so it can only be assigned");
            call_indexer(c, lv->get, 1 + lv->idx, c->line, lv->virt);
            break;
        case LV_LOCAL: emit_op1(c, OP_LOAD, lv->idx); break;
        case LV_STATIC: emit_op1(c, OP_GETSTATIC, lv->idx); break;
        case LV_FIELD: emit_op1(c, OP_GETFIELD, lv->idx); break;
        case LV_ELEM: emit_op(c, OP_GETELEM); break;
        case LV_CELL: emit_op(c, OP_GETCELL); break;
    }
}
/* stores the value on top of the stack and leaves it there (a property's setter returns nothing: the value is kept in a
   temporary local), or with 'unused' (an assignment statement) leaves nothing and returns 0 */
static int lv_store_(C* c, LV* lv, int unused) {
    if (lv->kind == LV_INDEXER) {
        if (!lv->set) cfail(c, c->line, "this indexer has no 'set', so it can only be read");
        int tmp = -1;
        if (!unused) { tmp = alloc_temp(c); emit_op1(c, OP_STORE, tmp); }
        call_indexer(c, lv->set, 2 + lv->idx, c->line, lv->virt);
        if (unused) return 0;
        emit_op1(c, OP_LOAD, tmp);
        c->nextSlot--;
        return 1;
    }
    if (lv->kind == LV_PROP) {
        CMethod* s = lv->prop->set;
        if (lv->prop->backing && s->sel < 0 && s->owner == lv->prop->owner) {   /* { get; set; }: write the field */
            emit_op1(c, lv->prop->isStatic ? OP_SETSTATIC : OP_SETFIELD, lv->prop->backing->slot);
            if (unused) { emit_pop(c); return 0; }
            return 1;
        }
        int argc = s->isStatic ? 1 : 2, tmp = -1;
        if (!unused) { tmp = alloc_temp(c); emit_op1(c, OP_STORE, tmp); }
        if (lv->virt && s->sel >= 0) emit_op2(c, OP_CALLV, s->sel, argc);
        else {
            if (s->func < 0) cfail(c, c->line, "property '%.*s' is abstract here", lv->prop->nlen, lv->prop->name);
            emit_op2(c, OP_CALL, s->func, argc);
        }
        if (unused) return 0;
        emit_op1(c, OP_LOAD, tmp);
        c->nextSlot--;
        return 1;
    }
    switch (lv->kind) {
        case LV_LOCAL: emit_op1(c, OP_STORE, lv->idx); break;
        case LV_STATIC: emit_op1(c, OP_SETSTATIC, lv->idx); break;
        case LV_FIELD: emit_op1(c, OP_SETFIELD, lv->idx); break;
        case LV_ELEM: emit_op(c, OP_SETELEM); break;
        case LV_CELL: emit_op(c, OP_SETCELL); break;
    }
    return 1;
}
static void lv_store(C* c, LV* lv) { lv_store_(c, lv, 0); }

/* A struct read from a variable, field, element or property is copied before it is stored somewhere else, so the two
   places do not share one object. 'new S()', a method's result (methods return copies) and ?: (its branches copy)
   are new values already. */
void copy_struct(C* c, Expr* e, Type* t) {
    if (t->k == T_STRUCT && e->k != E_NEW && e->k != E_CALL && e->k != E_COND && e->k != E_BINARY && e->k != E_UNARY && e->k != E_TUPLE) emit_op(c, OP_COPY);   /* a + b of structs: an operator's result */
}

/* (a, b) = t; var (x, y) = t; (int i, string s) = t: the tuple t (type rt) is on the stack and stays there (the value
   of the assignment). Each element goes to its variable, field or array element; 'int a' / 'var a' declare a new
   variable; '_' drops the element; (a, (b, c)) takes a nested tuple apart. The whole tuple is made first, so
   (a, b) = (b, a) swaps. */
static void deconstruct(C* c, Expr* L, Type* rt) {
    if (!rt->tup) cfail(c, L->line, "only a tuple can be taken apart this way, not %s", type_name(c, rt));
    if (rt->np != L->nargs) cfail(c, L->line, "the tuple has %d elements, but the left side has %d", rt->np, L->nargs);
    int tmp = alloc_temp(c);
    emit_op1(c, OP_STORE, tmp);
    for (int j = 0; j < L->nargs; j++) {
        Expr* x = L->args[j];
        Type* et = rt->params[j];
        c->line = x->line;
        int discard = (x->k == E_NAME || (x->k == E_OUT && x->op == 2)) && x->nlen == 1 && x->name[0] == '_';
        if (discard && (x->k == E_OUT || resolve_name(c, "_", 1).k == R_NONE)) continue;      /* _: not wanted */
        if (L->enames && L->enames[j]) cfail(c, x->line, "'%.*s:' cannot be written on the left of '='", L->enlens[j], L->enames[j]);
        if (x->k == E_TUPLE) {
            emit_op1(c, OP_LOAD, tmp); emit_op1(c, OP_GETFIELD, j);
            deconstruct(c, x, et);
            emit_pop(c);
            continue;
        }
        if (x->k == E_OUT && x->op == 2) {          /* int a / var a: a new variable */
            Type* t = x->tn ? resolve_typenode(c, x->tn, 0) : plain_type(et);
            emit_op1(c, OP_LOAD, tmp); emit_op1(c, OP_GETFIELD, j);
            coerce(c, et, t, x->line, "tuple element");
            if (t->k == T_STRUCT) emit_op(c, OP_COPY);
            c->line = x->line;
            int slot = declare_local(c, x->name, x->nlen, t, x->line);
            init_local(c, slot, c->lastBoxed);
            continue;
        }
        if (x->k == E_OUT) cfail(c, x->line, "'%s' cannot be used here", x->op ? "ref" : "out");
        LV lv = lvalue(c, x);
        emit_op1(c, OP_LOAD, tmp); emit_op1(c, OP_GETFIELD, j);
        coerce(c, et, lv.type, x->line, "tuple element");
        if (lv.type->k == T_STRUCT) emit_op(c, OP_COPY);
        c->line = x->line;
        if (lv_store_(c, &lv, 1)) emit_pop(c);
    }
    if (c->nextSlot == tmp + 1) c->nextSlot--;      /* no variable was declared after it */
    c->line = L->line;
}

/* ---------- main expression switch ---------- */
Type* compile_expr(C* c, Expr* e) {
    c->line = e->line;
    if (e->ntargs) cfail(c, e->line, "'%.*s<...>' can only be called here: a generic method cannot be used as a value yet", e->nlen, e->name);
    switch (e->k) {
        case E_INT: emit_op1(c, OP_ICONST, e->ival); return &tInt;
        case E_FLOAT:
            if (e->op == 'f') { emit_fconst(c, (float)e->fval); return &tFloat; }
            emit_dconst(c, e->fval); return e->op ? &tDouble : &tDoubleLit;
        case E_LONG: emit_lconst(c, e->lval); return &tLong;
        case E_BOOL: emit_op(c, e->ival ? OP_TRUE : OP_FALSE); return &tBool;
        case E_CHAR: emit_op1(c, OP_ICONST, e->ival); emit_op(c, OP_I2C); return &tChar;
        case E_OUT: cfail(c, e->line, "'%s' can only be used for an argument of a method with a '%s' parameter", e->op ? "ref" : "out", e->op ? "ref" : "out");
        case E_PAIR: cfail(c, e->line, "{ key, value } is only allowed in a Dictionary initializer");
        case E_LAMBDA: cfail(c, e->line, "a lambda needs a known type here, e.g. Func<int, int> f = x => x * 2;");
        case E_STACK: return c->stackType;
        case E_COALESCE: {
            Expr* ca = e->a;
            int condCall = ca->k == E_CALL && ca->a->k == E_MEMBER && ca->a->prefix, condMember = ca->k == E_MEMBER && ca->prefix;
            if (condCall || condMember) {       /* a?.b ?? x, a?.F() ?? x: also for int, float... results */
                Expr* recv = condCall ? ca->a->a : ca->a;
                Type* t = compile_expr(c, recv);
                c->line = e->line;
                if (!type_isref(t) || t->k == T_NULL) cfail(c, e->line, "'?.' needs something that can be null, not %s", type_name(c, t));
                int jnull = emit_jump(c, OP_JNULL_POP);
                Expr st = *recv; st.k = E_STACK; c->stackType = t;
                Expr mf = condCall ? *ca->a : *ca; mf.prefix = 0; mf.a = &st;
                Expr ce; Type* rt;
                if (condCall) { ce = *ca; ce.a = &mf; rt = compile_call(c, &ce); } else rt = compile_expr(c, &mf);
                if (rt->k == T_VOID) cfail(c, e->line, "'?\?' needs a value on its left");
                Type* bt = e->b->k == E_LAMBDA || e->b->k == E_THROW ? rt : peek_type(c, e->b);
                Type* T = assignable(bt, rt) ? rt : assignable(rt, bt) ? bt : NULL;
                if (!T) cfail(c, e->line, "'?\?' needs both sides of the same type (%s vs %s)", type_name(c, rt), type_name(c, bt));
                coerce(c, rt, T, e->line, "'?\?'");
                int jend = emit_jump(c, type_isref(rt) ? OP_JNNULL : OP_JMP);    /* a null result also takes the right side */
                patch_jump(c, jnull);
                expr_or_throw(c, e->b, T, e->line, "right side of '?\?'");
                patch_jump(c, jend);
                return T;
            }
            Type* lt = peek_type(c, e->a);
            Type* rt = e->b->k == E_LAMBDA || e->b->k == E_THROW ? lt : peek_type(c, e->b);
            if (!type_isref(lt)) cfail(c, e->line, "the left side of '?\?' must be something that can be null, not %s", type_name(c, lt));
            Type* t = lt->k == T_NULL ? rt : assignable(rt, lt) ? lt : assignable(lt, rt) ? rt : NULL;
            if (!t) cfail(c, e->line, "'?\?' needs both sides of the same type (%s vs %s)", type_name(c, lt), type_name(c, rt));
            compile_expr(c, e->a);
            c->line = e->line;
            int j = emit_jump(c, OP_JNNULL);
            expr_or_throw(c, e->b, t, e->line, "right side of '?\?'");
            patch_jump(c, j);
            return t;
        }
        case E_SEQ: cfail(c, e->line, "a list with ',' is allowed only in the first and the last part of 'for'");
        case E_THROW: cfail(c, e->line, "'throw' can be a value only after '?\?', in '?:' or after '=>'");
        case E_DEFAULT: {
            if (!e->tn) cfail(c, e->line, "'default' alone needs a type from where it goes (T x = default;); write default(T) here");
            Type* t = resolve_typenode(c, e->tn, 0);
            if (t->k == T_VOID) cfail(c, e->line, "default(void) has no value");
            c->line = e->line;
            push_default(c, t);
            return t;
        }
        case E_NULL: emit_op(c, OP_NULL); return &tNull;
        case E_STRING: emit_op1(c, OP_SCONST, add_string(c, e->name, e->nlen)); return &tString;
        case E_INTERP: {                        /* $"a{x}b" is "a" + x + "b"; it starts with a text piece, so a null string gives "" */
            int n = 0;
            for (int i = 0; i < e->nargs; i++) {
                Expr* part = e->args[i];
                if (n == 0 && !(part->k == E_STRING && part->prefix)) { emit_op1(c, OP_SCONST, add_string(c, "", 0)); n++; }
                Type* t = compile_expr(c, part);
                c->line = e->line;
                if (t->k != T_STRING) emit_tostr(c, t, 0, part->line);
                if (n++) emit_op(c, OP_CONCAT);
            }
            if (!n) emit_op1(c, OP_SCONST, add_string(c, "", 0));
            return &tString;
        }
        case E_THIS:
            if (c->curStatic) cfail(c, e->line, "'this' cannot be used in a static method");
            emit_op1(c, OP_LOAD, 0);
            return c->classes[c->cur].type;
        case E_BASE: {
            if (c->curStatic) cfail(c, e->line, "'base' cannot be used in a static method");
            int b = c->classes[c->cur].base;
            if (b < 0) cfail(c, e->line, "class '%.*s' has no base class", c->classes[c->cur].nlen, c->classes[c->cur].name);
            emit_op1(c, OP_LOAD, 0);
            return c->classes[b].type;
        }
        case E_IS: return compile_is(c, e);
        case E_SWITCH: return compile_switch_expr(c, e);
        case E_PAT: cfail(c, e->line, "a pattern can only be used after 'is', 'case' or in a switch expression");
        case E_AS: {
            Type* t = compile_expr(c, e->a);
            c->line = e->line;
            const char* w = "as";
            Type* to = resolve_typenode(c, e->tn, 0);
            if (to->k == T_OBJECT) { coerce(c, t, to, e->line, "'as'"); return to; }      /* x as object */
            if (t->k == T_OBJECT) {             /* o as string, o as Enemy: the value, or null when it is not one */
                if (!type_isref(to))
                    cfail(c, e->line, "'as' needs a type that can be null, and %s cannot; use a pattern: if (x is %s v) ...",
                          type_name(c, to), type_name(c, to));
                emit_obj_test(c, to, 1, e->line);
                return to;
            }
            if (to->k != T_CLASS) cfail(c, e->line, "'%s' works with classes and interfaces, not %s", w, type_name(c, to));
            if (t->k != T_CLASS && t->k != T_NULL) cfail(c, e->line, "'%s' works with objects of classes, not %s", w, type_name(c, t));
            emit_op2(c, OP_ISINST, to->cls, 1);
            return to;
        }

        case E_NAME: {
            Res r = resolve_name(c, e->name, e->nlen);
            switch (r.k) {
                case R_LOCAL:
                    if (r.type->k == T_KVP) cfail(c, e->line, "use '%.*s.Key' and '%.*s.Value'", e->nlen, e->name, e->nlen, e->name);
                    emit_op1(c, OP_LOAD, r.idx); return r.type;
                case R_CELL: emit_op1(c, OP_LOAD, r.idx); emit_op(c, OP_GETCELL); return r.type;
                case R_UPVAL: emit_op1(c, OP_UPVAL, r.idx); emit_op(c, OP_GETCELL); return r.type;
                case R_STATIC: if (is_const_field(r.field)) emit_const_field(c, r.field); else emit_op1(c, OP_GETSTATIC, r.idx); return r.type;
                case R_FIELD:
                    if (c->curStatic) cfail(c, e->line, "cannot use instance field '%.*s' in a static method", e->nlen, e->name);
                    emit_op1(c, OP_LOAD, 0); emit_op1(c, OP_GETFIELD, r.idx); return r.type;
                case R_PROP:
                    if (!r.prop->isStatic) {
                        if (c->curStatic) cfail(c, e->line, "cannot use instance property '%.*s' in a static method", e->nlen, e->name);
                        emit_op1(c, OP_LOAD, 0);
                    }
                    emit_get(c, r.prop, 1, e->line);
                    return r.type;
                case R_METHOD: cfail(c, e->line, "'%.*s' is a method; call it with ()", e->nlen, e->name);
                case R_CLASS: case R_BUILTIN: cfail(c, e->line, "'%.*s' is a class, not a value", e->nlen, e->name);
                default: cfail(c, e->line, "unknown name '%.*s'%s", e->nlen, e->name, class_hint(c, e->name, e->nlen));
            }
        }

        case E_MEMBER: {
            if (e->prefix) {                    /* a?.field: null when a is null */
                Type* t = compile_expr(c, e->a);
                c->line = e->line;
                if (!type_isref(t) || t->k == T_NULL) cfail(c, e->line, "'?.' needs something that can be null, not %s", type_name(c, t));
                int j = emit_jump(c, OP_JNULL);
                Expr st = *e; st.k = E_STACK; c->stackType = t;
                Expr m = *e; m.prefix = 0; m.a = &st;
                Type* rt = compile_expr(c, &m);
                if (!type_isref(rt)) cfail(c, e->line, "'?.%.*s' gives %s or null, and there is no %s? here; add a value for null: ?.%.*s ?\? 0",
                                      e->nlen, e->name, type_name(c, rt), type_name(c, rt), e->nlen, e->name);
                patch_jump(c, j);
                return rt;
            }
            int ei = enum_of(c, e->a);
            if (ei >= 0) {                              /* Dir.Up, Player.State.Jump: a constant */
                CClass* k = &c->classes[ei];
                CField* f = find_field(c, ei, e->name, e->nlen);
                if (!f) cfail(c, e->line, "enum '%.*s' has no member '%.*s'", k->nlen, k->name, e->nlen, e->name);
                emit_op1(c, OP_ICONST, f->value);
                return k->type;
            }
            fold_ns(c, e);
            if (e->a->k == E_NAME) {
                Res r = resolve_name(c, e->a->name, e->a->nlen);
                if (r.k == R_LOCAL && r.type->k == T_KVP) {     /* foreach pair: key and value live in two slots */
                    int isKey = namecs(e->name, e->nlen, "Key");
                    if (!isKey && !namecs(e->name, e->nlen, "Value")) cfail(c, e->line, "a KeyValuePair has only 'Key' and 'Value'");
                    emit_op1(c, OP_LOAD, r.idx + (isKey ? 0 : 1));
                    return isKey ? r.type->key : r.type->elem;
                }
                builtin_fallback(c, &r, e->a->name, e->a->nlen, e->name, e->nlen);
                if (r.k == R_CLASS) {
                    CClass* k = &c->classes[r.idx];
                    CField* f = use_field(c, find_field(c, r.idx, e->name, e->nlen), e->line);
                    if (k->isEnum) {                    /* Dir.Up: a constant */
                        if (!f) cfail(c, e->line, "enum '%.*s' has no member '%.*s'", e->a->nlen, e->a->name, e->nlen, e->name);
                        emit_op1(c, OP_ICONST, f->value);
                        return k->type;
                    }
                    CProp* pp = f ? NULL : find_prop(c, r.idx, e->name, e->nlen);
                    if (pp) {
                        if (!pp->isStatic) cfail(c, e->line, "'%.*s' is not static; use an object", e->nlen, e->name);
                        emit_get(c, pp, 1, e->line);
                        return pp->type;
                    }
                    if (!f) cfail(c, e->line, "class '%.*s' has no field '%.*s'", e->a->nlen, e->a->name, e->nlen, e->name);
                    if (!f->isStatic) cfail(c, e->line, "'%.*s' is not static; use an object", e->nlen, e->name);
                    if (is_const_field(f)) emit_const_field(c, f); else emit_op1(c, OP_GETSTATIC, f->slot);
                    return f->type;
                }
                if (r.k == R_BUILTIN) {
                    for (int i = 0; i < ms_nconsts; i++)
                        if (ms_const_visible(i) && namecs(e->a->name, e->a->nlen, ms_consts[i].cls) && namecs(e->name, e->nlen, ms_consts[i].name)) {
                            if (ms_consts[i].isFloat == 2) { emit_dconst(c, ms_consts[i].fvalue); return &tDouble; }
                            if (ms_consts[i].isFloat == 3) { emit_lconst(c, ms_consts[i].ivalue); return &tLong; }
                            if (ms_consts[i].isFloat) { emit_fconst(c, (float)ms_consts[i].fvalue); return &tFloat; }
                            emit_op1(c, OP_ICONST, (int32_t)ms_consts[i].ivalue);
                            Type* st = small_type_named(ms_consts[i].cls, (int)strlen(ms_consts[i].cls));
                            return st ? st : &tInt;
                        }
                    cfail(c, e->line, "'%.*s' has no member '%.*s'", e->a->nlen, e->a->name, e->nlen, e->name);
                }
            }
            Type* t = compile_expr(c, e->a);
            c->line = e->line;
            if ((t->k == T_STRING || t->k == T_ARRAY) && namecs(e->name, e->nlen, "Length")) {
                emit_op(c, t->k == T_STRING ? OP_STRLEN : OP_ARRLEN);
                return &tInt;
            }
            if ((t->k == T_LIST || t->k == T_DICT) && namecs(e->name, e->nlen, "Count")) { emit_op(c, OP_ARRLEN); return &tInt; }
            if (t->k == T_ITER && namecs(e->name, e->nlen, "Current")) { emit_op1(c, OP_ITER, IT_CUR); return t->elem; }
            if (t->k == T_DICT && namecs(e->name, e->nlen, "Keys")) { emit_op1(c, OP_DICT, D_KEYS); return list_of(c, t->key); }
            if (t->k == T_DICT && namecs(e->name, e->nlen, "Values")) { emit_op1(c, OP_DICT, D_VALUES); return list_of(c, t->elem); }
            if (t->k == T_LIST && namecs(e->name, e->nlen, "Length")) cfail(c, e->line, "a List has 'Count', not 'Length'");
            if (t->k == T_ARRAY && namecs(e->name, e->nlen, "Count")) cfail(c, e->line, "an array has 'Length', not 'Count'");
            if (t->tup) {                               /* t.Item1, p.x */
                int slot;
                Type* ft = tuple_member(c, t, e->name, e->nlen, &slot);
                if (!ft) tuple_no_member(c, t, e->name, e->nlen, e->line);
                emit_op1(c, OP_GETFIELD, slot);
                return ft;
            }
            if (type_isobj(t)) {
                CField* f = use_field(c, find_field(c, t->cls, e->name, e->nlen), e->line);
                CProp* pp = f ? NULL : find_prop(c, t->cls, e->name, e->nlen);
                /* 'Distance Distance' (a member named like its type): Distance.Zero is the type's static member, as in C# */
                int colorColor = e->a->k == E_NAME && nameeq(e->a->name, e->a->nlen, c->classes[t->cls].name, c->classes[t->cls].nlen);
                if (colorColor && ((pp && pp->isStatic) || (f && f->isStatic))) {
                    emit_op(c, OP_POP);
                    if (pp) { emit_get(c, pp, 1, e->line); return pp->type; }
                    if (is_const_field(f)) emit_const_field(c, f); else emit_op1(c, OP_GETSTATIC, f->slot);
                    return f->type;
                }
                if (pp) {
                    if (pp->isStatic) cfail(c, e->line, "'%.*s' is static; use %s.%.*s", e->nlen, e->name, type_name(c, t), e->nlen, e->name);
                    emit_get(c, pp, e->a->k != E_BASE, e->line);
                    return pp->type;
                }
                if (!f) {
                    if (find_method(c, t->cls, e->name, e->nlen)) cfail(c, e->line, "'%.*s' is a method; call it with ()", e->nlen, e->name);
                    cfail(c, e->line, "%s has no field '%.*s'", type_name(c, t), e->nlen, e->name);
                }
                if (f->isStatic) cfail(c, e->line, "'%.*s' is static; use %s.%.*s", e->nlen, e->name, type_name(c, t), e->nlen, e->name);
                emit_op1(c, OP_GETFIELD, f->slot);
                return f->type;
            }
            cfail(c, e->line, "%s has no member '%.*s'", type_name(c, t), e->nlen, e->name);
        }

        case E_INDEX: {
            Type* t = compile_expr(c, e->a);
            if (t->k == T_DICT) {
                if (e->c) cfail(c, e->line, "a dictionary takes one key, not two");
                expr_to(c, e->b, t->key, e->line, "dictionary key");
                c->line = e->line;
                emit_op(c, OP_GETELEM);
                return t->elem;
            }
            if (type_isobj(t)) {
                CMethod *g, *st;
                indexer_args(c, e, t, &g, &st);
                if (!g) cfail(c, e->line, "the indexer of %s has no 'get', so it can only be assigned", type_name(c, t));
                call_indexer(c, g, e->c ? 3 : 2, e->line, e->a->k != E_BASE);
                return g->ret;
            }
            if (t->k != T_ARRAY && t->k != T_LIST && t->k != T_STRING) cfail(c, e->line, "only arrays, lists, dictionaries and strings can be indexed, not %s", type_name(c, t));
            index_args(c, e, t);
            emit_op(c, OP_GETELEM);
            return t->k == T_STRING ? &tChar : t->elem;
        }

        case E_CALL: return compile_call(c, e);

        case E_OBJINIT: {                       /* new X { A = 1 }: each item is 'stack.A = 1;' on a copy of the reference */
            Type* t = compile_expr(c, e->a);
            if (!type_isobj(t)) cfail(c, e->line, "an object initializer { ... } needs a class or struct, not %s", type_name(c, t));
            if (e->prefix == 1) {               /* a collection initializer: obj.Add(item) for each item */
                if (!find_method(c, t->cls, "Add", 3))
                    cfail(c, e->line, "%s has no method Add for a collection initializer { a, b }; to set fields write 'Name = value', e.g. new Point { X = 1, Y = 2 }", type_name(c, t));
                for (int i = 0; i < e->nargs; i++) {
                    Expr st; memset(&st, 0, sizeof st); st.k = E_STACK; st.line = e->args[i]->line;
                    Expr mem = *e->args[i]->a; mem.a = &st;
                    Expr call = *e->args[i]; call.a = &mem;
                    c->line = call.line;
                    emit_op(c, OP_DUP);
                    c->stackType = t;
                    expr_stmt(c, &call);
                }
                c->line = e->line;
                return t;
            }
            for (int i = 0; i < e->nargs; i++) {
                Expr* as = e->args[i];
                for (int j = 0; j < i; j++)
                    if (nameeq(e->args[j]->a->name, e->args[j]->a->nlen, as->a->name, as->a->nlen))
                        cfail(c, as->line, "'%.*s' is set twice in this initializer", as->a->nlen, as->a->name);
                Expr st; memset(&st, 0, sizeof st); st.k = E_STACK; st.line = as->line;
                Expr mem = *as->a; mem.k = E_MEMBER; mem.a = &st;
                Expr asg = *as; asg.a = &mem;
                c->line = as->line;
                emit_op(c, OP_DUP);
                c->stackType = t;
                expr_stmt(c, &asg);
            }
            c->line = e->line;
            return t;
        }

        case E_NEW: {
            if (e->tn->base != TK_IDENT) cfail(c, e->line, "cannot use 'new' with a built-in type like that");
            if (namecs(e->tn->name, e->tn->nlen, "WaitForSeconds") || namecs(e->tn->name, e->tn->nlen, "WaitForSecondsRealtime") ||
                namecs(e->tn->name, e->tn->nlen, "WaitForEndOfFrame"))
                cfail(c, e->line, "'new %.*s(...)' can only be used in 'yield return'", e->tn->nlen, e->tn->name);
            if (is_tparam(c, e->tn)) {                         /* new T(): needs 'where T : new()' (or struct), as in C# */
                TpCons* tk = tp_cons(c, e->tn);
                if (!tk || !(tk->flags & (TC_NEW | TC_STRUCT | TC_UNMANAGED)))
                    cfail(c, e->line, "cannot create a '%.*s' with 'new %.*s()': add the constraint 'where %.*s : new()'",
                          e->tn->nlen, e->tn->name, e->tn->nlen, e->tn->name, e->tn->nlen, e->tn->name);
                if (e->nargs) cfail(c, e->line, "'new %.*s(...)' cannot take arguments; only new %.*s()", e->tn->nlen, e->tn->name, e->tn->nlen, e->tn->name);
                Type* tt = type_param(c, e->tn);
                if (tt->k == T_LIST) { emit_op1(c, OP_LIST, L_NEW); return tt; }
                if (tt->k == T_DICT) { emit_op1(c, OP_DICT, D_NEW); return tt; }
                if (tt->k != T_CLASS && tt->k != T_STRUCT) { push_default(c, tt); return tt; }   /* T = int: new T() is 0 */
            }
            int ci = generic_class(c, e->tn);                 /* new Stack<int>(), new T() */
            if (ci < 0) ci = find_class(c, e->tn->name, e->tn->nlen);
            if (ci < 0) {
                if (is_builtin_class(e->tn->name, e->tn->nlen)) cfail(c, e->line, "'%.*s' is built-in and cannot be created", e->tn->nlen, e->tn->name);
                cfail(c, e->line, "unknown class '%.*s'%s", e->tn->nlen, e->tn->name, class_hint(c, e->tn->name, e->tn->nlen));
            }
            CClass* k = &c->classes[ci];
            if (k->isEnum) cfail(c, e->line, "'%.*s' is an enum; use one of its members, e.g. %.*s.%.*s", k->nlen, k->name, k->nlen, k->name,
                                 k->decl->nfields ? k->decl->fields[0].nlen : 1, k->decl->nfields ? k->decl->fields[0].name : "X");
            if (k->isInterface) cfail(c, e->line, "'%.*s' is an interface; create an object of a class that implements it", k->nlen, k->name);
            if (k->isAbstract) cfail(c, e->line, "'%.*s' is abstract; create an object of a class derived from it", k->nlen, k->name);
            if (k->decl->isStatic) cfail(c, e->line, "'%.*s' is a static class, so no object of it can be made; use its members directly: %.*s.Name",
                                         k->nlen, k->name, k->nlen, k->name);
            char what[80]; snprintf(what, sizeof what, "constructor of '%.*s'", k->nlen, k->name);
            CMethod* cand[64]; int n = 0, has0 = 0;
            for (int i = 0; i < k->nctors && n < 64; i++) { cand[n++] = &k->ctors[i]; has0 |= k->ctors[i].np == 0; }
            n = accessible_cands(c, cand, n, e->line);
            if (k->isStruct && !e->nargs && !has0) { emit_op1(c, OP_NEW, ci); return k->type; }   /* new V2(): a zeroed struct, as in C# */
            CMethod* ct = pick_overload(c, cand, n, e, what);
            emit_op1(c, OP_NEW, ci);
            args_for_m(c, e, ct, what, ct->roParams);
            c->line = e->line;
            emit_op2(c, OP_CALL, ct->func, ct->np + 1);
            return k->type;
        }

        case E_NEWLIST: {
            Type* lt = resolve_typenode(c, e->tn, 0);
            Type* ct = e->a ? peek_type(c, e->a) : NULL;
            if (ct && type_isint(ct)) { compile_expr(c, e->a); emit_op(c, OP_POP); ct = NULL; }   /* the capacity is only a hint */
            c->line = e->line;
            if (ct) {                           /* new List<T>(otherListOrArray): a copy */
                if (lt->k != T_LIST || !((ct->k == T_LIST || (ct->k == T_ARRAY && ct->rank != 2)) && ct->elem == lt->elem))
                    cfail(c, e->line, "'new %s(...)' takes a capacity (int) or a %s / %s[] to copy, not %s",
                          type_name(c, lt), type_name(c, lt), type_name(c, lt->elem), type_name(c, ct));
                emit_op1(c, OP_LIST, L_NEW);
                emit_op(c, OP_DUP);
                compile_expr(c, e->a);
                c->line = e->line;
                emit_op1(c, OP_LIST, L_ADDRANGE);
            }
            if (lt->k == T_DICT) {
                emit_op1(c, OP_DICT, D_NEW);
                for (int i = 0; i < e->nargs; i++) {
                    Expr* it = e->args[i];
                    if (it->k != E_PAIR) cfail(c, it->line, "dictionary items are written { key, value } or [key] = value");
                    emit_op(c, OP_DUP);
                    expr_to(c, it->a, lt->key, it->line, "dictionary key");
                    expr_to(c, it->b, lt->elem, it->line, "dictionary value");
                    c->line = it->line;
                    if (it->prefix) { emit_op(c, OP_SETELEM); emit_op(c, OP_POP); }   /* [k] = v overwrites */
                    else emit_op1(c, OP_DICT, D_ADD);                             /* {k, v} is Add: duplicates fail */
                }
                return lt;
            }
            if (lt->k != T_LIST) cfail(c, e->line, "'new %s' needs '()'", type_name(c, lt));
            if (!ct) emit_op1(c, OP_LIST, L_NEW);
            for (int i = 0; i < e->nargs; i++) {
                if (e->args[i]->k == E_PAIR) cfail(c, e->args[i]->line, "a List item is a single value, not { a, b }");
                emit_op(c, OP_DUP);
                expr_to(c, e->args[i], lt->elem, e->args[i]->line, "list element");
                emit_op1(c, OP_LIST, L_ADD);
            }
            return lt;
        }

        case E_NEWARR: {
            Type* elem = NULL;
            if (!e->tn) {                           /* new[] { a, b }: the type every item converts to, as in C# */
                for (int i = 0; i < e->nargs; i++) {
                    Type* it = peek_type(c, e->args[i]);
                    if (it->k == T_NULL || it->k == T_VOID) continue;
                    if (!elem || (assignable(elem, it) && !assignable(it, elem))) elem = it;
                }
                if (!elem) cfail(c, e->line, "no type for 'new[] { ... }': write it, e.g. new string[] { null }");
                for (int i = 0; i < e->nargs; i++) {
                    Type* it = peek_type(c, e->args[i]);
                    if (!assignable(it, elem)) cfail(c, e->args[i]->line, "'new[] { ... }': items of different types (%s and %s); write the type: new %s[] { ... }",
                                                     type_name(c, elem), type_name(c, it), type_name(c, elem));
                }
            } else elem = resolve_typenode(c, e->tn, 0);
            if (elem->k == T_VOID) cfail(c, e->line, "cannot make an array of void");
            if (e->op == 2) {                       /* T[,]: new T[rows, cols] or { { .. }, { .. } } (items row after row) */
                if (!e->prefix) {
                    Type* rt = compile_expr(c, e->a);
                    if (rt->k != T_INT) cfail(c, e->line, "array size must be int, not %s", type_name(c, rt));
                    Type* ct = compile_expr(c, e->c);
                    if (ct->k != T_INT) cfail(c, e->line, "array size must be int, not %s", type_name(c, ct));
                    c->line = e->line;
                    emit_op1(c, OP_NEWARR2, default_kind(elem));
                } else {
                    emit_op1(c, OP_ICONST, (int)e->fval);
                    emit_op1(c, OP_ICONST, e->ival);
                    emit_op1(c, OP_NEWARR2, default_kind(elem));
                    for (int i = 0; i < e->nargs; i++) {
                        emit_op(c, OP_DUP);
                        emit_op1(c, OP_ICONST, i);
                        expr_to(c, e->args[i], elem, e->args[i]->line, "array element");
                        emit_op(c, OP_SETELEM);
                        emit_op(c, OP_POP);
                    }
                }
                return array2_of(c, elem);
            }
            if (!e->prefix) {
                Type* st = compile_expr(c, e->a);
                if (st->k != T_INT && !type_small(st)) cfail(c, e->line, "array size must be int, not %s", type_name(c, st));
                c->line = e->line;
                emit_op1(c, OP_NEWARR, elem->k == T_BYTE ? MS_KIND_BYTES : default_kind(elem));
            } else {
                emit_op1(c, OP_ICONST, e->nargs);
                emit_op1(c, OP_NEWARR, elem->k == T_BYTE ? MS_KIND_BYTES : default_kind(elem));
                for (int i = 0; i < e->nargs; i++) {
                    emit_op(c, OP_DUP);
                    emit_op1(c, OP_ICONST, i);
                    expr_to(c, e->args[i], elem, e->args[i]->line, "array element");
                    emit_op(c, OP_SETELEM);
                    emit_op(c, OP_POP);
                }
            }
            return array_of(c, elem);
        }

        case E_UNARY: {
            Type* t = compile_expr(c, e->a);
            c->line = e->line;
            Type* u = user_op(c, e->op, t, NULL, e->line);      /* -v, !x, ~x of a class or struct */
            if (u) return u;
            if (e->op == TK_MINUS) {
                if (type_isint(t)) { if (t->k == T_CHAR) emit_op1(c, OP_C2I, 0); emit_op(c, OP_INEG); return &tInt; }
                if (t->k == T_FLOAT) { emit_op(c, OP_FNEG); return t; }
                if (t->k == T_LONG || t->k == T_DOUBLE) { emit_op1(c, t->k == T_LONG ? OP_LOP : OP_DOP, NO_NEG); return t; }
                cfail(c, e->line, "operator '-' cannot be used with %s", type_name(c, t));
            }
            if (e->op == TK_TILDE) {
                if (t->k == T_ENUM) { emit_op(c, OP_INOT); return t; }
                if (t->k == T_LONG) { emit_op1(c, OP_LOP, NO_NOT); return t; }
                if (!type_isint(t)) cfail(c, e->line, "operator '~' cannot be used with %s", type_name(c, t));
                if (t->k == T_CHAR) emit_op1(c, OP_C2I, 0);
                emit_op(c, OP_INOT);
                return &tInt;
            }
            need_bool(c, t, e->line, "operand of '!'");
            emit_op(c, OP_NOT);
            return &tBool;
        }

        case E_CAST: {
            Type* t = compile_expr(c, e->a);
            c->line = e->line;
            if (t->k == T_OBJECT) {             /* (int)o, (string)o, (Enemy)o: unboxing, checked at run time */
                Type* to = e->tn ? resolve_typenode(c, e->tn, 0) : cast_kw_type(e->op);
                if (!to) cfail(c, e->line, "internal error: cast");
                if (to->k != T_OBJECT) emit_obj_test(c, to, 2, e->line);
                return to;
            }
            if (is_user_type(t) || (e->tn && t->k != T_NULL)) {     /* (float)meter, (Meter)5.0f: a conversion operator */
                Type* to = e->tn ? resolve_typenode(c, e->tn, 0) : cast_kw_type(e->op);
                if (to && !assignable(t, to)) {
                    CMethod* cv = conv_op(c, t, to, 1, e->line);
                    if (!cv && type_isnum(to) && is_user_type(t)) {  /* (int)meter with only 'operator float': then float -> int */
                        for (int r = NK_INT; r <= NK_DOUBLE; r++) {
                            Type* via = rank_type(r);
                            CMethod* m = conv_op(c, t, via, 1, e->line);
                            if (m && m->ret == via) { emit_conv_op(c, m, t, via, e->line); emit_cast_num(c, via, to); return to; }
                        }
                    }
                    if (cv) { emit_conv_op(c, cv, t, to, e->line); return to; }
                }
            }
            if (e->tn) {                        /* (Enemy)x */
                Type* to = resolve_typenode(c, e->tn, 0);
                if (to->k == T_ENUM) {          /* (Dir)2 */
                    if (t->k == T_CHAR) emit_op1(c, OP_C2I, 0);
                    else if (num_rank(t) > NK_INT) emit_conv(c, num_rank(t), NK_INT, 0);
                    else if (t->k != T_INT && t->k != T_ENUM && !type_small(t)) cfail(c, e->line, "cannot convert %s to %s", type_name(c, t), type_name(c, to));
                    return to;
                }
                if (to->k == T_STRUCT) {
                    if (t != to) cfail(c, e->line, "cannot convert %s to %s", type_name(c, t), type_name(c, to));
                    return to;
                }
                if (to->k != T_CLASS && (assignable(t, to) || (t->k == T_NULL && type_isref(to)))) {   /* (IEnumerable<char>)"abc" */
                    if (t->k != T_NULL) coerce(c, t, to, e->line, "cast");
                    return to;
                }
                if (to->k != T_CLASS) cfail(c, e->line, "cannot cast %s to %s this way", type_name(c, t), type_name(c, to));
                if (t->k == T_NULL || assignable(t, to)) return to;          /* up-cast: nothing to check */
                if (t->k != T_CLASS) cfail(c, e->line, "cannot convert %s to %s", type_name(c, t), type_name(c, to));
                if (!to->isa[t->cls] && !c->classes[t->cls].isInterface && !c->classes[to->cls].isInterface)
                    cfail(c, e->line, "cannot convert %s to %s (neither derives from the other)", type_name(c, t), type_name(c, to));
                emit_op2(c, OP_ISINST, to->cls, 2);  /* fails at run time if the object is not one */
                return to;
            }
            if (t->k == T_ENUM) {               /* (int)Dir.Up */
                if (e->op == TK_KINT) return &tInt;
                if (e->op == TK_KLONG || e->op == TK_KDOUBLE) { emit_conv(c, NK_INT, e->op == TK_KLONG ? NK_LONG : NK_DOUBLE, 0); return e->op == TK_KLONG ? &tLong : &tDouble; }
                if (e->op == TK_KCHAR) { emit_op(c, OP_I2C); return &tChar; }
                Type* st = small_type_named(cast_kw_name(e->op), (int)strlen(cast_kw_name(e->op)));
                if (st) { emit_narrow(c, st); return st; }
                emit_op1(c, OP_I2F, 0); return &tFloat;
            }
            if (!type_isnum(t)) cfail(c, e->line, "cannot cast %s to a number", type_name(c, t));
            int rk = num_rank(t);
            if (e->op == TK_KINT) { if (t->k == T_CHAR) emit_op1(c, OP_C2I, 0); else emit_conv(c, rk, NK_INT, 0); return &tInt; }
            Type* small = small_type_named(cast_kw_name(e->op), (int)strlen(cast_kw_name(e->op)));
            if (small) {                           /* (byte)300 == 44: the low bits, as in C# (unchecked) */
                if (t == small) return small;
                if (t->k == T_CHAR) emit_op1(c, OP_C2I, 0); else emit_conv(c, rk, NK_INT, 0);
                if (!assignable(t, small)) emit_narrow(c, small);
                return small;
            }
            if (e->op == TK_KCHAR) {
                emit_conv(c, rk, NK_INT, 0);
                if (t->k != T_CHAR) emit_op(c, OP_I2C);
                return &tChar;
            }
            int to = e->op == TK_KLONG ? NK_LONG : e->op == TK_KDOUBLE ? NK_DOUBLE : NK_FLOAT;
            emit_conv(c, rk, to, 0);
            return rank_type(to);
        }

        case E_BINARY: {
            Type* lt = compile_expr(c, e->a);
            Type* rt = compile_expr(c, e->b);
            c->line = e->line;
            switch (e->op) {
                case TK_PLUS: case TK_MINUS: case TK_STAR: case TK_SLASH: case TK_PERCENT:
                    return arith(c, e->op, lt, rt, e->line);
                case TK_AMP: case TK_PIPE: case TK_CARET: case TK_SHL: case TK_SHR:
                    return bitwise(c, e->op, lt, rt, e->line);
                default:
                    return compare_op(c, e->op, lt, rt, e->line);
            }
        }

        case E_LOGIC: {
            Type* lt = compile_expr(c, e->a);
            need_bool(c, lt, e->line, e->op == TK_AND ? "left side of '&&'" : "left side of '||'");
            c->line = e->line;
            int j = emit_jump(c, e->op == TK_AND ? OP_JFALSE_KEEP : OP_JTRUE_KEEP);
            Type* rt = compile_expr(c, e->b);
            need_bool(c, rt, e->line, e->op == TK_AND ? "right side of '&&'" : "right side of '||'");
            patch_jump(c, j);
            return &tBool;
        }

        case E_COND: {
            Type* ct = compile_expr(c, e->a);
            need_bool(c, ct, e->line, "condition of '?:'");
            if (e->b->k == E_THROW && e->c->k == E_THROW) cfail(c, e->line, "only one side of '?:' can be 'throw'");
            /* 'throw' and 'default' alone take the type of the other side */
            int nb = e->b->k == E_THROW || (e->b->k == E_DEFAULT && !e->b->tn), nc = e->c->k == E_THROW || (e->c->k == E_DEFAULT && !e->c->tn);
            if (nb && nc) cfail(c, e->line, "'?:' needs a type from one of its sides (both are 'throw' or 'default')");
            Type* tb = nb ? NULL : peek_type(c, e->b);
            Type* tc = nc ? tb : peek_type(c, e->c);
            if (!tb) tb = tc;
            Type* t;
            if (tb == tc) t = tb;
            else if (type_isnum(tb) && type_isnum(tc)) {
                int rb = num_rank(tb), rc = num_rank(tc);
                t = rank_type(rb > rc ? rb : rc);
                if (t->k == T_DOUBLE && ((tb == &tDoubleLit && tc->k == T_FLOAT) || (tc == &tDoubleLit && tb->k == T_FLOAT))) t = &tFloat;
                else if (t->k == T_DOUBLE && (tb == &tDoubleLit || rb < NK_DOUBLE) && (tc == &tDoubleLit || rc < NK_DOUBLE)) t = &tDoubleLit;
            }
            else if (tb->k == T_NULL && type_isref(tc)) t = tc;
            else if (tc->k == T_NULL && type_isref(tb)) t = tb;
            else if (tb->k == T_CLASS && assignable(tc, tb)) t = tb;
            else if (tc->k == T_CLASS && assignable(tb, tc)) t = tc;
            else cfail(c, e->line, "both sides of '?:' must have the same type (%s vs %s)", type_name(c, tb), type_name(c, tc));
            if (t->k == T_VOID) cfail(c, e->line, "'?:' branches cannot be void");
            c->line = e->line;
            int jz = emit_jump(c, OP_JZ);
            expr_or_throw(c, e->b, t, e->line, "'?:'");
            int je = emit_jump(c, OP_JMP);
            patch_jump(c, jz);
            expr_or_throw(c, e->c, t, e->line, "'?:'");
            patch_jump(c, je);
            return t;
        }

        case E_TUPLE: return compile_tuple(c, e, NULL);
        case E_ASSIGN: {
            int unused = c->assignUnused;       /* a statement 'X = v;': a property's setter need not keep the value */
            c->assignUnused = 0;
            if (e->a->k == E_TUPLE) {           /* (a, b) = t; var (x, y) = t; (int i, string s) = t; */
                if (e->op != TK_ASSIGN) cfail(c, e->line, "only '=' can take a tuple apart: (a, b) = t;");
                Type* rt = e->b->k == E_TUPLE ? compile_tuple(c, e->b, NULL) : compile_expr(c, e->b);
                c->line = e->line;
                deconstruct(c, e->a, rt);
                return rt;
            }
            LV lv = lvalue(c, e->a);
            if (e->op == TK_ASSIGN) {
                expr_to(c, e->b, lv.type, e->line, "assignment");
                c->line = e->line;
                return lv_store_(c, &lv, unused && lv.kind == LV_PROP) ? lv.type : &tVoid;
            }
            if (lv.type->k == T_FUNC && (e->op == TK_PLUSEQ || e->op == TK_MINUSEQ)) {    /* onHit += Handler; */
                lv_dup(c, &lv);
                lv_load(c, &lv);
                expr_to(c, e->b, lv.type, e->line, e->op == TK_PLUSEQ ? "'+='" : "'-='");
                c->line = e->line;
                emit_op1(c, OP_DELEG, e->op == TK_MINUSEQ);
                lv_store(c, &lv);
                return lv.type;
            }
            int tok = e->op == TK_PLUSEQ ? TK_PLUS : e->op == TK_MINUSEQ ? TK_MINUS :
                      e->op == TK_STAREQ ? TK_STAR : e->op == TK_SLASHEQ ? TK_SLASH :
                      e->op == TK_AMPEQ ? TK_AMP : e->op == TK_PIPEEQ ? TK_PIPE : e->op == TK_CARETEQ ? TK_CARET :
                      e->op == TK_SHLEQ ? TK_SHL : e->op == TK_SHREQ ? TK_SHR : TK_PERCENT;
            lv_dup(c, &lv);
            lv_load(c, &lv);
            Type* rt = compile_expr(c, e->b);
            c->line = e->line;
            Type* res = is_bitwise(tok) ? bitwise(c, tok, lv.type, rt, e->line) : arith(c, tok, lv.type, rt, e->line);
            if (lv.type->k == T_CHAR && res->k == T_INT) emit_op(c, OP_I2C);     /* c += 1 stays a char, like C# */
            else if (type_small(lv.type) && res->k == T_INT) emit_narrow(c, lv.type);   /* b += 1 too */
            else coerce(c, res, lv.type, e->line, "compound assignment");
            lv_store(c, &lv);
            return lv.type;
        }

        case E_INCDEC: {
            LV lv = lvalue(c, e->a);
            if (!type_isnum(lv.type) && lv.type->k != T_ENUM) cfail(c, e->line, "'%s' needs an int or float, not %s", e->op == TK_INC ? "++" : "--", type_name(c, lv.type));
            c->line = e->line;
            lv_dup(c, &lv);
            lv_load(c, &lv);
            int tmp = -1;
            if (!e->prefix) { tmp = alloc_temp(c); emit_op1(c, OP_STORE, tmp); }
            if (type_isint(lv.type) || lv.type->k == T_ENUM) { emit_op1(c, OP_ICONST, 1); emit_op(c, e->op == TK_INC ? OP_IADD : OP_ISUB); }   /* a char stays a char */
            else if (lv.type->k == T_LONG) { emit_lconst(c, 1); emit_op1(c, OP_LOP, e->op == TK_INC ? NO_ADD : NO_SUB); }
            else if (lv.type->k == T_DOUBLE) { emit_dconst(c, 1.0); emit_op1(c, OP_DOP, e->op == TK_INC ? NO_ADD : NO_SUB); }
            else { emit_fconst(c, 1.0f); emit_op(c, e->op == TK_INC ? OP_FADD : OP_FSUB); }
            if (type_small(lv.type)) emit_narrow(c, lv.type);                    /* a byte's 255 + 1 wraps to 0 */
            lv_store(c, &lv);
            if (!e->prefix) { emit_pop(c); emit_op1(c, OP_LOAD, tmp); c->nextSlot--; }
            return lv.type;
        }
    }
    cfail(c, e->line, "internal error: unknown expression");
}
