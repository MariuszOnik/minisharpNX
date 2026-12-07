/* MiniSharp compiler - tuples: (int, string) t = (1, "a"); t.Item1; (int x, int y) p; p.x; var (a, b) = t; t == u.
 *
 * A tuple type is a struct made by the compiler: one for each list of element types (the names do not matter), with
 * fields Item1..ItemN. Its class comes after the program's classes (c->classes has room for TUPLE_CLASSES of them) and
 * gets its run-time class (P->classes) and a ToString "(1, a)" in finish_tuples, at the end of the compile. Being a
 * struct, a tuple is copied on assignment like any struct, and its default is a zeroed struct ((0, null)).
 * Element names live on the type only (Type.enames): (int x, int y) and (int a, int b) share one class. */
#include "compiler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static const char* const ITEM[7] = { "Item1", "Item2", "Item3", "Item4", "Item5", "Item6", "Item7" };

/* the type without element names (of a tuple; other types as they are) */
static Type* unnamed(C* c, Type* t) { return t->tup ? c->classes[t->cls].type : t; }

/* the struct for these element types: found, or made */
static int tuple_class(C* c, Type** el, int n, int line) {
    Type* u[7];
    for (int j = 0; j < n; j++) u[j] = unnamed(c, el[j]);
    for (int i = 0; i < c->ntupcls; i++) {
        CClass* k = &c->classes[c->nclasses + i];
        if (k->nf != n) continue;
        int same = 1;
        for (int j = 0; j < n && same; j++) same = k->fields[j].type == u[j];
        if (same) return c->nclasses + i;
    }
    if (c->ntupcls == TUPLE_CLASSES) cfail(c, line, "too many different tuple types (at most %d)", TUPLE_CLASSES);
    int ci = c->nclasses + c->ntupcls++;
    CClass* k = &c->classes[ci];
    memset(k, 0, sizeof *k);
    char name[256]; int len = 0;
    name[len++] = '(';
    for (int j = 0; j < n; j++) len += snprintf(name + len, sizeof name - (size_t)len, "%s%s", j ? ", " : "", type_name(c, u[j]));
    if (len > (int)sizeof name - 2) len = (int)sizeof name - 2;
    name[len++] = ')';
    char* nm = (char*)arena_alloc(&c->A, (size_t)len + 1);
    memcpy(nm, name, (size_t)len); nm[len] = 0;
    ClassDecl* d = (ClassDecl*)arena_alloc(&c->A, sizeof(ClassDecl));
    memset(d, 0, sizeof *d);
    d->name = nm; d->nlen = len; d->ns.s = ""; d->isStruct = 1; d->fromSource = 1; d->line = line;
    k->name = nm; k->nlen = len; k->decl = d; k->isStruct = 1; k->base = -1;
    k->fields = (CField*)arena_alloc(&c->A, sizeof(CField) * (size_t)n);
    memset(k->fields, 0, sizeof(CField) * (size_t)n);
    for (int j = 0; j < n; j++) {
        CField* f = &k->fields[j];
        f->name = ITEM[j]; f->nlen = 5; f->type = u[j]; f->slot = j; f->owner = ci;
    }
    k->nf = k->ninst = n;
    k->methods = (CMethod*)arena_alloc(&c->A, sizeof(CMethod));
    k->ctors = (CMethod*)arena_alloc(&c->A, sizeof(CMethod));
    k->ifaces = (int*)arena_alloc(&c->A, sizeof(int));
    Type* t = (Type*)arena_alloc(&c->A, sizeof(Type));
    memset(t, 0, sizeof *t);
    t->k = T_STRUCT; t->cls = ci; t->tup = n;
    t->params = (Type**)arena_alloc(&c->A, sizeof(Type*) * (size_t)n);
    memcpy(t->params, u, sizeof(Type*) * (size_t)n);
    t->np = n;
    t->isa = (uint8_t*)arena_alloc(&c->A, (size_t)(c->nclasses ? c->nclasses : 1));
    memset(t->isa, 0, (size_t)(c->nclasses ? c->nclasses : 1));
    k->type = t;
    return ci;
}

Type* tuple_of(C* c, Type** el, int n, const char** names, const int* nlens, int line) {
    for (int j = 0; j < n; j++) {
        if (el[j]->k == T_VOID) cfail(c, line, "an element of a tuple cannot be void");
        if (el[j]->k == T_NULL) cfail(c, line, "the type of null in a tuple is not known; write the tuple's type, e.g. (string, int) t = (null, 0);");
        for (int q = 0; names && names[j] && q < j; q++)
            if (names[q] && nameeq(names[q], nlens[q], names[j], nlens[j])) cfail(c, line, "the tuple has two elements named '%.*s'", nlens[j], names[j]);
    }
    int ci = tuple_class(c, el, n, line);
    int named = 0, plain = 1;
    for (int j = 0; j < n; j++) { named |= names && names[j]; plain &= el[j] == c->classes[ci].fields[j].type; }
    if (!named && plain) return c->classes[ci].type;
    for (int i = 0; i < c->ntup; i++) {             /* the same names (and element types) as a type made before */
        Type* t = c->tuples[i];
        if (t->cls != ci) continue;
        int same = 1;
        for (int j = 0; j < n && same; j++) {
            const char* a = names ? names[j] : NULL; int al = a ? nlens[j] : 0;
            same = t->params[j] == el[j] && ((!a && !t->enames[j]) || (a && t->enames[j] && nameeq(a, al, t->enames[j], t->enlens[j])));
        }
        if (same) return t;
    }
    Type* t = (Type*)arena_alloc(&c->A, sizeof(Type));
    *t = *c->classes[ci].type;
    t->arr = t->list = t->arr2 = t->seq = t->iter = NULL;
    t->params = (Type**)arena_alloc(&c->A, sizeof(Type*) * (size_t)n);
    memcpy(t->params, el, sizeof(Type*) * (size_t)n);
    t->enames = (const char**)arena_alloc(&c->A, sizeof(const char*) * (size_t)n);
    t->enlens = (int*)arena_alloc(&c->A, sizeof(int) * (size_t)n);
    for (int j = 0; j < n; j++) { t->enames[j] = names ? names[j] : NULL; t->enlens[j] = names && names[j] ? nlens[j] : 0; }
    c->tuples = (Type**)arena_grow(&c->A, c->tuples, c->ntup, &c->tupcap, sizeof(Type*));
    c->tuples[c->ntup++] = t;
    return t;
}

Type* resolve_tuple(C* c, TypeNode* tn) {
    Type* el[7];
    for (int j = 0; j < tn->nargs; j++) el[j] = resolve_typenode(c, tn->args[j], 0);
    return tuple_of(c, el, tn->nargs, tn->enames, tn->enlens, tn->line);
}

const char* tuple_type_name(C* c, Type* t, char* b, int n) {
    int len = snprintf(b, (size_t)n, "(");
    for (int j = 0; j < t->np && len < n; j++) {
        len += snprintf(b + len, (size_t)(n - len), "%s%s", j ? ", " : "", type_name(c, t->params[j]));
        if (t->enames && t->enames[j] && len < n) len += snprintf(b + len, (size_t)(n - len), " %.*s", t->enlens[j], t->enames[j]);
    }
    if (len < n) snprintf(b + len, (size_t)(n - len), ")");
    return b;
}

/* element n of tuple t (by its name or ItemN): its type, *slot = its field; NULL: no such element */
Type* tuple_member(C* c, Type* t, const char* n, int l, int* slot) {
    (void)c;
    for (int j = 0; j < t->np; j++)
        if ((t->enames && t->enames[j] && nameeq(t->enames[j], t->enlens[j], n, l)) || nameeq(ITEM[j], 5, n, l)) { *slot = j; return t->params[j]; }
    return NULL;
}
void tuple_no_member(C* c, Type* t, const char* n, int l, int line) {
    cfail(c, line, "%s has no element '%.*s'; its elements are Item1..Item%d%s", type_name(c, t), l, n, t->np,
          t->enames ? " or their names" : " (name them in the type: (int x, int y))");
}

/* a tuple of the same length but other element types (int -> long, or nested tuples): a new tuple, element by element */
void tuple_convert(C* c, Type* from, Type* to, int line) {
    if (from->cls == to->cls) return;               /* only the names differ */
    int tmp = alloc_temp(c);
    emit_op1(c, OP_STOREP, tmp);
    emit_op1(c, OP_NEW, to->cls);
    for (int j = 0; j < to->np; j++) {
        emit_op(c, OP_DUP);
        emit_op1(c, OP_LOAD, tmp);
        emit_op1(c, OP_GETFIELD, j);
        coerce(c, from->params[j], to->params[j], line, "tuple element");
        if (to->params[j]->k == T_STRUCT && !(from->params[j]->tup && from->params[j]->cls != to->params[j]->cls)) emit_op(c, OP_COPY);
        emit_op1(c, OP_SETFIELD, j);
        emit_pop(c);
    }
    c->nextSlot--;
}

/* (a, b) / (x: 1, y: 2): target = the type it goes to (its element types and names), or NULL */
Type* compile_tuple(C* c, Expr* e, Type* target) {
    int n = e->nargs;
    for (int j = 0; j < n; j++)
        if (e->args[j]->k == E_OUT && e->args[j]->op == 2)
            cfail(c, e->args[j]->line, "'%.*s' can be declared in a tuple only on the left of '=': (int a, int b) = t;", e->args[j]->nlen, e->args[j]->name);
    Type* t = target;
    if (!t) {
        Type* el[7]; const char* nm[7]; int nl[7];
        for (int j = 0; j < n; j++) {
            Expr* x = e->args[j];
            el[j] = plain_type(peek_type(c, x));
            nm[j] = e->enames[j]; nl[j] = e->enlens[j];
            if (!nm[j] && (x->k == E_NAME || x->k == E_MEMBER) && !x->ntargs) { nm[j] = x->name; nl[j] = x->nlen; }   /* (a, b): names a, b */
        }
        for (int j = 0; j < n; j++) {                  /* inferred names: not two the same, not ItemN */
            if (e->enames[j] || !nm[j]) continue;
            int drop = nl[j] == 5 && !memcmp(nm[j], "Item", 4) && nm[j][4] >= '1' && nm[j][4] <= '7';
            for (int q = 0; q < n && !drop; q++) drop = q != j && nm[q] && nameeq(nm[q], nl[q], nm[j], nl[j]);
            if (drop) nm[j] = NULL;
        }
        for (int j = 0; j < n; j++) if (!nm[j]) nl[j] = 0;
        t = tuple_of(c, el, n, nm, nl, e->line);
    }
    c->line = e->line;
    emit_op1(c, OP_NEW, t->cls);
    for (int j = 0; j < n; j++) {
        emit_op(c, OP_DUP);
        Type* ft = c->classes[t->cls].fields[j].type;
        expr_to(c, e->args[j], t->params[j], e->args[j]->line, "tuple element");
        if (t->params[j] != ft) coerce(c, t->params[j], ft, e->line, "tuple element");   /* named nested tuple: same struct */
        c->line = e->line;
        emit_op1(c, OP_SETFIELD, j);
        emit_pop(c);
    }
    return t;
}

/* t == u / t != u: element by element (both are on the stack), as in C# */
Type* tuple_compare(C* c, int tok, Type* lt, Type* rt, int line) {
    if (tok != TK_EQ && tok != TK_NE) cfail(c, line, "tuples can only be compared with == and !=");
    if (lt->np != rt->np) cfail(c, line, "cannot compare a tuple of %d elements with one of %d", lt->np, rt->np);
    int ta = alloc_temp(c), tb = alloc_temp(c);
    emit_op1(c, OP_STOREP, tb);
    emit_op1(c, OP_STOREP, ta);
    int ends[7], ne = 0;
    for (int j = 0; j < lt->np; j++) {
        emit_op1(c, OP_LOAD, ta); emit_op1(c, OP_GETFIELD, j);
        emit_op1(c, OP_LOAD, tb); emit_op1(c, OP_GETFIELD, j);
        compare_op(c, TK_EQ, lt->params[j], rt->params[j], line);
        if (j < lt->np - 1) ends[ne++] = emit_jump(c, OP_JFALSE_KEEP);
    }
    for (int j = 0; j < ne; j++) patch_jump(c, ends[j]);
    if (tok == TK_NE) emit_op(c, OP_NOT);
    c->nextSlot -= 2;
    return &tBool;
}

/* At the end of the compile: the run-time classes of the tuples (after the program's) and their ToString. */
void finish_tuples(C* c) {
    if (!c->ntupcls) return;
    Program* P = c->P;
    int nc = c->nclasses, total = nc + c->ntupcls;
    ClassRT* nk = (ClassRT*)realloc(P->classes, sizeof(ClassRT) * (size_t)total);
    if (!nk) cfail(c, 1, "out of memory");
    P->classes = nk;
    memset(&P->classes[nc], 0, sizeof(ClassRT) * (size_t)c->ntupcls);
    P->nclasses = total;
    for (int ci = nc; ci < total; ci++) {
        CClass* k = &c->classes[ci];
        ClassRT* rt = &P->classes[ci];
        int n = k->nf;
        snprintf(rt->name, sizeof rt->name, "%.*s", k->nlen, k->name);
        rt->fullName = add_string(c, k->name, k->nlen);
        rt->kind = MS_CK_STRUCT; rt->isStruct = 1; rt->fromSource = 1;
        rt->nfields = n; rt->base = -1; rt->ctor0 = -1;
        rt->defaults = (Value*)calloc((size_t)n, sizeof(Value));
        rt->fi = (RtField*)calloc((size_t)n, sizeof(RtField));
        rt->meth = (RtMethod*)calloc(1, sizeof(RtMethod));
        rt->vtable = (int*)malloc(sizeof(int) * (size_t)(c->nsel ? c->nsel : 1));
        rt->isa = (uint8_t*)calloc((size_t)total, 1);
        int nsf = 0;
        for (int j = 0; j < n; j++) nsf += k->fields[j].type->k == T_STRUCT;
        if (nsf) {
            rt->structfIdx = (int32_t*)malloc(sizeof(int32_t) * (size_t)nsf);
            rt->structfCls = (int32_t*)malloc(sizeof(int32_t) * (size_t)nsf);
        }
        if (!rt->defaults || !rt->fi || !rt->meth || !rt->vtable || !rt->isa || (nsf && (!rt->structfIdx || !rt->structfCls)))
            cfail(c, 1, "out of memory");
        rt->isa[ci] = 1;
        for (int j = 0; j < n; j++) {
            Type* ft = k->fields[j].type;
            rt->defaults[j] = default_value(ft);
            if (ft->k == T_STRUCT) { rt->structfIdx[rt->nstructf] = j; rt->structfCls[rt->nstructf++] = ft->cls; }
            RtField* r = &rt->fi[j];
            r->name = add_string(c, ITEM[j], 5);
            r->kind = (uint8_t)ft->k;
            r->cls = ft->k == T_CLASS || ft->k == T_STRUCT || ft->k == T_ENUM ? ft->cls : -1;
            r->elemCls = r->keyCls = -1;
            r->owner = ci;
        }
        /* ToString: "(" + Item1 + ", " + Item2 + ")", each element as in "" + x (enum names, ToString overrides) */
        int fi = new_func(c, 1);
        c->fn = &P->funcs[fi];
        snprintf(c->fn->name, sizeof c->fn->name, "%.*s.ToString", k->nlen > 40 ? 40 : k->nlen, k->name);
        c->fn->fromSource = 1;
        c->fn->nparams = 1; c->fn->nlocals = 1;
        c->lastOp = c->prevOp = c->prevOp2 = -1; c->lastLabel = -1; c->line = 1;
        for (int j = 0; j < n; j++) {
            emit_op1(c, OP_SCONST, add_string(c, j ? ", " : "(", j ? 2 : 1));
            if (j) emit_op(c, OP_CONCAT);
            emit_op1(c, OP_LOAD, 0);
            emit_op1(c, OP_GETFIELD, j);
            emit_tostr(c, k->fields[j].type, 0, 1);
            emit_op(c, OP_CONCAT);
        }
        emit_op1(c, OP_SCONST, add_string(c, ")", 1));
        emit_op(c, OP_CONCAT);
        emit_op(c, OP_RETV);
        for (int s = 0; s < c->nsel; s++) rt->vtable[s] = -1;
        if (c->toStringSel >= 0) rt->vtable[c->toStringSel] = fi;
        rt->toString = fi;
        rt->equals = rt->hashCode = -1;
    }
}
