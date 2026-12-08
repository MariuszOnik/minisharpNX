/* MiniSharp compiler - patterns (C# 7-9): x is Boss b, case int n when n > 5:, case > 0 and < 10:,
 * case Kot { Imie: "Tom" } k:, and the switch expression  x switch { 1 => "one", _ => "many" }.
 *
 * A pattern is tested against a value kept in a local slot (so every part can load it again): match() leaves a
 * bool on the stack and stores the variables the pattern declares (Boss b, var x) as it goes. 'and' / 'or' jump
 * past their right side as soon as the answer is known, like && and ||. */
#include "compiler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static void match(C* c, Expr* p, Type* vt, int slot);

/* inside an instance of a generic class or method: a pattern that can never match (T = string, 'is int') is only
   false there, as in C# (outside generics it is an error) */
static int in_generic(C* c) { return c->gm || (c->cur >= 0 && c->cur < c->nclasses && c->classes[c->cur].targs); }

/* the value in slot becomes the new variable name of type t (the pattern declares it) */
static void bind(C* c, const char* name, int nlen, Type* t, int line) {
    int s = declare_local(c, name, nlen, t, line);
    if (t->k == T_STRUCT) emit_op(c, OP_COPY);
    if (c->lastBoxed) { emit_op(c, OP_DUP); init_local(c, s, 1); }
    else emit_op1(c, OP_STORE, s);              /* STORE keeps the value on the stack */
}

/* Boss b: is the value (type vt) a 'to'? Leaves a bool; with name, the variable gets the value as a 'to'.
   outSlot >= 0: the value as a 'to' is also stored there (for a property pattern after it). */
static void type_test(C* c, Type* to, const char* name, int nlen, Type* vt, int slot, int outSlot, int line) {
    int same = to == vt || (vt->k == T_CLASS && to->k == T_CLASS && vt->isa[to->cls]) ||
               (to->k == T_SEQ && assignable(vt, to) && vt->k != T_CLASS) || to->k == T_OBJECT;
    if (same) {                                                 /* always one, unless it is null */
        emit_op1(c, OP_LOAD, slot);
        if ((to->k == T_SEQ || to->k == T_OBJECT) && vt != to) coerce(c, vt, to, line, "pattern");
        if (outSlot >= 0) emit_op1(c, OP_STORE, outSlot);
        if (name) bind(c, name, nlen, to, line);
        if (type_isref(vt)) { emit_op(c, OP_NULL); emit_op(c, OP_RNE); }
        else { emit_op(c, OP_POP); emit_op(c, OP_TRUE); }
        return;
    }
    if (vt->k == T_OBJECT) {                                    /* object o: what it holds, checked at run time */
        if (type_isref(to)) {                                   /* string, a class, a List...: the value or null */
            emit_op1(c, OP_LOAD, slot);
            emit_obj_test(c, to, 1, line);
            if (outSlot >= 0) emit_op1(c, OP_STORE, outSlot);
            if (name) bind(c, name, nlen, to, line);
            emit_op(c, OP_NULL); emit_op(c, OP_RNE);
            return;
        }
        emit_op1(c, OP_LOAD, slot);                             /* int, a struct, an enum: test, then unbox */
        emit_obj_test(c, to, 0, line);
        int j = emit_jump(c, OP_JFALSE_KEEP);
        emit_op1(c, OP_LOAD, slot);
        emit_obj_test(c, to, 2, line);
        if (outSlot >= 0) emit_op1(c, OP_STORE, outSlot);
        if (name) bind(c, name, nlen, to, line);
        emit_op(c, OP_POP); emit_op(c, OP_TRUE);
        patch_jump(c, j);
        return;
    }
    if (to->k == T_CLASS && (vt->k == T_CLASS || vt->k == T_NULL)) {   /* derived class or interface: checked at run time */
        if (vt->k == T_CLASS && !to->isa[vt->cls] && !c->classes[vt->cls].isInterface && !c->classes[to->cls].isInterface) {
            if (!in_generic(c)) cfail(c, line, "a %s can never be a %s (neither derives from the other)", type_name(c, vt), type_name(c, to));
        } else {
            emit_op1(c, OP_LOAD, slot);
            emit_op2(c, OP_ISINST, to->cls, 1);                 /* the object, or null */
            if (outSlot >= 0) emit_op1(c, OP_STORE, outSlot);
            if (name) bind(c, name, nlen, to, line);
            emit_op(c, OP_NULL); emit_op(c, OP_RNE);
            return;
        }
    }
    if (!in_generic(c))
        cfail(c, line, "a %s can never be a %s here%s", type_name(c, vt), type_name(c, to),
              type_isnum(vt) && type_isnum(to) ? " (for a number of another type use a cast or a relational pattern)" : "");
    if (name) { declare_local(c, name, nlen, to, line); }      /* never set: the pattern never matches */
    emit_op(c, OP_FALSE);
}

/* does the name in a pattern mean a type (case Boss:) rather than a constant (case Dir.Up:)? */
static int names_type(C* c, TypeNode* tn) {
    if (tn->base != TK_IDENT || type_param(c, tn) || namecs(tn->name, tn->nlen, "object")) return 1;
    if (!memchr(tn->name, '.', tn->nlen)) {
        Res r = resolve_name(c, tn->name, tn->nlen);
        if (r.k != R_NONE && r.k != R_CLASS && r.k != R_BUILTIN) return 0;       /* a variable or field: a constant */
    }
    return find_class(c, tn->name, tn->nlen) >= 0;
}

static void match_const(C* c, Expr* a, Type* vt, int slot, int line) {
    if (a->k == E_NULL && !type_isref(vt)) {
        if (!in_generic(c)) cfail(c, line, "%s can never be null", type_name(c, vt));
        emit_op(c, OP_FALSE);
        return;
    }
    emit_op1(c, OP_LOAD, slot);
    if (a->k == E_NULL) { emit_op(c, OP_NULL); emit_op(c, OP_REQ); return; }   /* is null: never a user's operator == */
    Type* ct = compile_expr(c, a);
    c->line = line;
    if (vt->k == T_OBJECT) {                    /* o is 5, case "tak": a value of the constant's type and equal to it */
        coerce(c, ct, &tObject, line, "pattern");
        emit_op2(c, OP_OBJ, OB_DEFEQ, 0);
        return;
    }
    if (vt->k == T_CLASS && ct->k != T_NULL && ct->k != T_CLASS)
        cfail(c, line, "a %s cannot be compared with %s in a pattern", type_name(c, vt), type_name(c, ct));
    compare_op(c, TK_EQ, vt, ct, line);
}

static void match(C* c, Expr* p, Type* vt, int slot) {
    c->line = p->line;
    switch (p->op) {
        case PK_DISCARD: emit_op(c, OP_TRUE); return;
        case PK_VAR:
            emit_op1(c, OP_LOAD, slot);
            bind(c, p->name, p->nlen, vt, p->line);
            emit_op(c, OP_POP); emit_op(c, OP_TRUE);
            return;
        case PK_CONST: match_const(c, p->a, vt, slot, p->line); return;
        case PK_REL: {
            if (!type_isnum(vt) && vt->k != T_ENUM)
                cfail(c, p->line, "'%s' in a pattern works with numbers, chars and enums, not %s",
                      p->ival == TK_LT ? "<" : p->ival == TK_LE ? "<=" : p->ival == TK_GT ? ">" : ">=", type_name(c, vt));
            emit_op1(c, OP_LOAD, slot);
            Type* ct = compile_expr(c, p->a);
            c->line = p->line;
            compare_op(c, p->ival, vt, ct, p->line);
            return;
        }
        case PK_NOT: match(c, p->a, vt, slot); emit_op(c, OP_NOT); return;
        case PK_AND: case PK_OR: {
            match(c, p->a, vt, slot);
            int j = emit_jump(c, p->op == PK_AND ? OP_JFALSE_KEEP : OP_JTRUE_KEEP);
            match(c, p->b, vt, slot);
            patch_jump(c, j);
            return;
        }
        case PK_NAME:
            if (!names_type(c, p->tn)) { match_const(c, p->a, vt, slot, p->line); return; }
            type_test(c, resolve_typenode(c, p->tn, 0), NULL, 0, vt, slot, -1, p->line);
            return;
        case PK_TYPE:
            type_test(c, resolve_typenode(c, p->tn, 0), p->name, p->nlen, vt, slot, -1, p->line);
            return;
        case PK_PROPS: {
            /* [Type] { A: p1, B: p2 } [name]: not null (and of that type), then each member matches its pattern */
            Type* to = p->tn ? resolve_typenode(c, p->tn, 0) : vt;
            int s2 = alloc_temp(c);
            if (p->tn) type_test(c, to, p->name, p->nlen, vt, slot, s2, p->line);
            else {
                emit_op1(c, OP_LOAD, slot);
                emit_op1(c, OP_STORE, s2);
                if (p->name) bind(c, p->name, p->nlen, to, p->line);
                if (type_isref(vt)) { emit_op(c, OP_NULL); emit_op(c, OP_RNE); }
                else { emit_op(c, OP_POP); emit_op(c, OP_TRUE); }
            }
            int* fails = (int*)arena_alloc(&c->A, sizeof(int) * (size_t)(p->nargs ? p->nargs : 1));
            for (int i = 0; i < p->nargs; i++) {
                Expr* mem = p->args[i];
                fails[i] = emit_jump(c, OP_JFALSE_KEEP);        /* false so far: it stays the answer */
                emit_op1(c, OP_LOAD, s2);
                Expr st; memset(&st, 0, sizeof st); st.k = E_STACK; st.line = mem->line;
                Expr me; memset(&me, 0, sizeof me); me.k = E_MEMBER; me.line = mem->line; me.a = &st; me.name = mem->name; me.nlen = mem->nlen;
                c->stackType = to;
                Type* mt = compile_expr(c, &me);
                int s3 = alloc_temp(c);
                emit_op1(c, OP_STORE, s3); emit_pop(c);
                match(c, mem->a, mt, s3);
            }
            for (int i = 0; i < p->nargs; i++) patch_jump(c, fails[i]);
            return;
        }
    }
    cfail(c, p->line, "internal error: pattern %d", p->op);
}

/* the pattern of a case label or an arm, and its 'when': a bool on the stack */
void compile_match(C* c, Expr* pat, Type* vt, int slot) {
    match(c, pat, vt, slot);
    if (pat->c) {
        c->line = pat->c->line;
        int j = emit_jump(c, OP_JFALSE_KEEP);
        Type* wt = compile_expr(c, pat->c);
        need_bool(c, wt, pat->c->line, "'when'");
        patch_jump(c, j);
    }
}

/* x is pattern */
Type* compile_is(C* c, Expr* e) {
    Type* t = compile_expr(c, e->a);
    c->line = e->line;
    if (t->k == T_VOID) cfail(c, e->line, "'is' needs a value, and this has none (void)");
    int slot = alloc_temp(c);
    emit_op1(c, OP_STORE, slot); emit_pop(c);
    match(c, e->b, t, slot);
    return &tBool;
}

/* x switch { pattern [when c] => value, ... }: the first arm that matches gives the value; none: an exception */
Type* compile_switch_expr(C* c, Expr* e) {
    Type* st = compile_expr(c, e->a);
    c->line = e->line;
    if (st->k == T_VOID) cfail(c, e->line, "'switch' needs a value, and this has none (void)");
    /* the type of the result: the one every arm converts to (throw arms say nothing) */
    Type* rt = NULL;
    for (int i = 0; i < e->nargs; i++) {
        Expr* v = e->args[i]->b;
        if (v->k == E_THROW) continue;
        int nl = c->nlocals, ns = c->nextSlot;
        int slot = alloc_temp(c);                        /* the arm's pattern variables, for peeking at its value */
        (void)slot;
        Type* at = NULL;
        {
            /* the value may use the pattern's variables: peek with them declared */
            int fn = (int)(c->fn - c->P->funcs), len = c->fn->len, ll = c->lastLabel;
            compile_match(c, e->args[i]->a, st, slot);
            at = peek_type(c, v);
            c->fn = &c->P->funcs[fn];
            c->fn->len = len; c->lastLabel = ll; c->lastOp = c->prevOp = c->prevOp2 = -1;
        }
        c->nlocals = nl; c->nextSlot = ns;
        if (at->k == T_VOID) cfail(c, v->line, "an arm of a switch expression must give a value");
        if (at->k == T_NULL) continue;
        if (!rt || (assignable(rt, at) && !assignable(at, rt))) rt = at;
    }
    if (!rt) {
        for (int i = 0; i < e->nargs; i++) if (e->args[i]->b->k != E_THROW) rt = &tNull;
        if (!rt) cfail(c, e->line, "every arm of this switch expression throws; it has no value");
        cfail(c, e->line, "the switch expression has no type (every arm is null); write a cast on one arm: (string)null");
    }
    int slot = alloc_temp(c);
    emit_op1(c, OP_STORE, slot); emit_pop(c);
    int* ends = (int*)arena_alloc(&c->A, sizeof(int) * (size_t)e->nargs);
    for (int i = 0; i < e->nargs; i++) {
        Expr* arm = e->args[i];
        int nl = c->nlocals;
        compile_match(c, arm->a, st, slot);
        int jnext = emit_jump(c, OP_JZ);
        expr_or_throw(c, arm->b, rt, arm->b->line, "the arm of a switch expression");
        ends[i] = emit_jump(c, OP_JMP);
        patch_jump(c, jnext);
        c->nlocals = nl;                                /* the arm's variables end with it (their slots stay used) */
    }
    /* no arm matched: as in C#, an exception (InvalidOperationException here; .NET: SwitchExpressionException) */
    c->line = e->line;
    TypeNode* tn = (TypeNode*)arena_alloc(&c->A, sizeof(TypeNode));
    memset(tn, 0, sizeof *tn);
    tn->base = TK_IDENT; tn->name = "InvalidOperationException"; tn->nlen = 25; tn->line = e->line;
    Expr* msg = (Expr*)arena_alloc(&c->A, sizeof(Expr));
    memset(msg, 0, sizeof *msg);
    msg->k = E_STRING; msg->line = e->line;
    msg->name = "Non-exhaustive switch expression failed to match its input.\nUnmatched value was "; msg->nlen = (int)strlen(msg->name);
    /* as in .NET: "...its input.\nUnmatched value was 5." – the value from its slot, through a hidden local "$sw" */
    if (c->nlocals >= 256) cfail(c, e->line, "too many local variables in one method");
    Local* lo = &c->locals[c->nlocals++];
    memset(lo, 0, sizeof *lo);
    lo->name = "$sw"; lo->nlen = 3; lo->type = st; lo->slot = slot; lo->depth = c->fdepth;
    Expr* val = (Expr*)arena_alloc(&c->A, sizeof(Expr));
    memset(val, 0, sizeof *val);
    val->k = E_NAME; val->name = "$sw"; val->nlen = 3; val->line = e->line;
    Expr* dot = (Expr*)arena_alloc(&c->A, sizeof(Expr));
    memset(dot, 0, sizeof *dot);
    dot->k = E_STRING; dot->name = "."; dot->nlen = 1; dot->line = e->line;
    Expr* cat1 = (Expr*)arena_alloc(&c->A, sizeof(Expr));
    memset(cat1, 0, sizeof *cat1);
    cat1->k = E_BINARY; cat1->op = TK_PLUS; cat1->a = msg; cat1->b = val; cat1->line = e->line;
    Expr* cat2 = (Expr*)arena_alloc(&c->A, sizeof(Expr));
    memset(cat2, 0, sizeof *cat2);
    cat2->k = E_BINARY; cat2->op = TK_PLUS; cat2->a = cat1; cat2->b = dot; cat2->line = e->line;
    msg = cat2;
    Expr* ne = (Expr*)arena_alloc(&c->A, sizeof(Expr));
    memset(ne, 0, sizeof *ne);
    ne->k = E_NEW; ne->line = e->line; ne->tn = tn;
    ne->args = (Expr**)arena_alloc(&c->A, sizeof(Expr*)); ne->args[0] = msg; ne->nargs = 1;
    compile_throw(c, ne, e->line);
    c->nlocals--;                                       /* the hidden "$sw" */
    for (int i = 0; i < e->nargs; i++) patch_jump(c, ends[i]);
    return rt;
}
