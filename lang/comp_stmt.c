/* MiniSharp compiler - statements. */
#include "compiler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

/* ================= statements ================= */


static void cond_expr(C* c, Expr* e, const char* what) {
    Type* t = compile_expr(c, e);
    need_bool(c, t, e->line, what);
}

void expr_stmt(C* c, Expr* e) {
    if (e->k == E_SEQ) { expr_stmt(c, e->a); expr_stmt(c, e->b); return; }   /* for (...; ...; a++, b--) */
    if (e->k == E_INCDEC) e->prefix = 1;       /* value unused: x++ behaves like ++x */
    if (e->k != E_ASSIGN && e->k != E_INCDEC && e->k != E_CALL && e->k != E_NEW && e->k != E_OBJINIT)
        cfail(c, e->line, "only assignments, calls, ++/-- and 'new' can be used as a statement");
    c->assignUnused = e->k == E_ASSIGN && e->op == TK_ASSIGN;
    Type* t = compile_expr(c, e);
    c->assignUnused = 0;
    if (t->k != T_VOID) emit_pop(c);
}

/* REPL: 'var x = 5;' at the top of the input makes a static field that the next inputs still see.
 * Declaring it again with the same type just assigns it. */
static void repl_var(C* c, Stmt* s) {
    for (; s; s = s->els) {
        c->line = s->line;
        CField* f = find_field(c, c->cur, s->name, s->nlen);
        Local* rv = NULL;
        for (int i = 0; i < c->nreplVars; i++)
            if (nameeq(c->replVars[i].name, c->replVars[i].nlen, s->name, s->nlen)) rv = &c->replVars[i];
        Type* old = f ? f->type : rv ? rv->type : NULL;
        Type* t;
        if (s->tn) {
            t = resolve_typenode(c, s->tn, 0);
            if (old && old != t) cfail(c, s->line, "'%.*s' is already a %s", s->nlen, s->name, type_name(c, old));
            if (s->e) expr_to(c, s->e, t, s->line, "variable initializer");
            else push_default(c, t);
        } else {
            t = plain_type(compile_expr(c, s->e));
            if (t->k == T_VOID) cfail(c, s->line, "cannot assign a void value to a variable");
            if (t->k == T_NULL) cfail(c, s->line, "cannot use 'var' with null; write the type");
            copy_struct(c, s->e, t);
            if (old) { coerce(c, t, old, s->line, "assignment"); t = old; }
        }
        c->line = s->line;
        int slot;
        if (f) slot = f->slot;
        else if (rv) slot = rv->slot;
        else {
            if (c->nreplVars >= 64) cfail(c, s->line, "too many variables in one line");
            int used = (int)strlen(c->replDecls);
            int n = snprintf(c->replDecls + used, c->replDeclsCap - used, "static %s %.*s; ", type_name(c, t), s->nlen, s->name);
            if (n >= c->replDeclsCap - used) cfail(c, s->line, "too many variables (restart the terminal)");
            Program* P = c->P;
            Value* d = (Value*)realloc(P->staticDefaults, sizeof(Value) * (P->nstatics + 1));
            if (!d) cfail(c, s->line, "out of memory");
            P->staticDefaults = d;
            slot = P->nstatics++;
            d[slot] = default_value(t);
            Local* lo = &c->replVars[c->nreplVars++];
            lo->name = s->name; lo->nlen = s->nlen; lo->type = t; lo->slot = slot;
        }
        emit_op1(c, OP_SETSTATIC, slot);
        emit_pop(c);
    }
}

/* REPL: an expression on its own is printed, like in C# Interactive */
static void repl_expr(C* c, Expr* e) {
    if (e->k == E_ASSIGN || e->k == E_INCDEC) { expr_stmt(c, e); return; }
    Type* t = compile_expr(c, e);
    if (type_isobj(t) || t->k == T_ENUM) emit_tostr(c, t, 0, e->line);
    if (t->k != T_VOID) emit_op2(c, OP_CALLN, c->replPrint, 1);
}

static void push_loop(C* c, Loop* l, int contTarget) {
    memset(l, 0, sizeof *l); l->contTarget = contTarget; l->prev = c->loop; c->loop = l;
    l->tryc = c->tryc; l->inFinally = c->inFinally;
}

/* ---------- try / catch / finally ---------- */
int exception_class(C* c) {
    for (int i = 0; i < c->nclasses; i++)
        if (nameeq(c->classes[i].name, c->classes[i].nlen, "Exception", 9) && !c->classes[i].isStruct && !c->classes[i].isEnum &&
            !c->classes[i].isInterface) return i;
    return -1;
}
void need_exception(C* c, Type* t, int line, const char* what) {
    if (t->k == T_NULL) return;
    int e = exception_class(c);
    if (t->k != T_CLASS || e < 0 || !t->isa || !t->isa[e])
        cfail(c, line, "%s needs an exception (Exception or a class derived from it), not %s", what, type_name(c, t));
}
void compile_throw(C* c, Expr* ex, int line) {
    Type* t = compile_expr(c, ex);
    c->line = line;
    need_exception(c, t, line, "'throw'");
    emit_op1(c, OP_THROW, 0);
}
static void add_handler(C* c, int start, int end, int target) {
    Func* f = c->fn;
    if (end <= start) return;
    int32_t* h = (int32_t*)realloc(f->handlers, sizeof(int32_t) * 3 * (size_t)(f->nhandlers + 1));
    if (!h) cfail(c, c->line, "out of memory");
    f->handlers = h;
    h += 3 * f->nhandlers++;
    h[0] = start; h[1] = end; h[2] = target;
}
/* runs the finally code of t and comes back here */
static void call_finally(C* c, TryCtx* t) {
    emit_op1(c, OP_ICONST, 0);
    int at = c->fn->len - 1;
    emit_op1(c, OP_STORE, t->finSlot); emit_pop(c);
    if (t->nj >= 128) cfail(c, c->line, "too many ways out of one 'try' block");
    t->jumps[t->nj++] = emit_jump(c, OP_JMP);
    c->fn->code[at] = code_label(c);
}
/* leaving the try blocks from the innermost one down to (not including) stop: their finally code runs on the way out */
static void leave_trys(C* c, TryCtx* stop) {
    for (TryCtx* t = c->tryc; t && t != stop; t = t->prev) call_finally(c, t);
}

static void compile_try(C* c, Stmt* s) {
    int ns = c->nextSlot;
    int exc = exception_class(c);
    if (exc < 0) cfail(c, s->line, "'try' needs the class Exception, and there is none");
    c->tryNest++;
    TryCtx tc;
    memset(&tc, 0, sizeof tc);
    tc.prev = c->tryc;
    if (s->els) { tc.finSlot = alloc_temp(c); c->tryc = &tc; }
    int start = code_label(c);
    compile_stmt(c, s->body);
    int endTry = code_label(c);
    int out[64], nout = 0;                              /* jumps past the catches */
    if (s->n) {
        if (s->n > 60) cfail(c, s->line, "too many 'catch' clauses");
        out[nout++] = emit_jump(c, OP_JMP);
        add_handler(c, start, endTry, code_label(c));
        int ex = alloc_temp(c);
        emit_op1(c, OP_STORE, ex); emit_pop(c);
        Type** seen = (Type**)arena_alloc(&c->A, sizeof(Type*) * (size_t)s->n);
        for (int i = 0; i < s->n; i++) {
            Stmt* cc = s->list[i];
            c->line = cc->line;
            Type* ct = cc->tn ? resolve_typenode(c, cc->tn, 0) : c->classes[exc].type;
            if (cc->tn) need_exception(c, ct, cc->line, "'catch'");
            if (ct->k == T_NULL) cfail(c, cc->line, "'catch' needs an exception type");
            for (int j = 0; j < i; j++)
                if (!s->list[j]->e && ct->isa[seen[j]->cls])
                    cfail(c, cc->line, "this 'catch' is never reached: the 'catch' above already catches every %s",
                          type_name(c, seen[j]));
            seen[i] = ct;
            int jnext = -1, jwhen = -1;
            if (ct->cls != exc) {
                emit_op1(c, OP_LOAD, ex);
                emit_op2(c, OP_ISINST, ct->cls, 0);
                jnext = emit_jump(c, OP_JZ);
            }
            int nl = c->nlocals;
            if (cc->name) {
                emit_op1(c, OP_LOAD, ex);
                int slot = declare_local(c, cc->name, cc->nlen, ct, cc->line);
                init_local(c, slot, c->lastBoxed);
            }
            if (cc->e) { cond_expr(c, cc->e, "'when' condition"); jwhen = emit_jump(c, OP_JZ); }
            int sc = c->catchSlot;
            c->catchSlot = ex + 1;
            compile_stmt(c, cc->body);
            c->catchSlot = sc;
            c->nlocals = nl;
            out[nout++] = emit_jump(c, OP_JMP);
            if (jnext >= 0) patch_jump(c, jnext);
            if (jwhen >= 0) patch_jump(c, jwhen);
        }
        c->line = s->line;
        emit_op1(c, OP_LOAD, ex);                       /* no catch fits: on to the try blocks around */
        emit_op1(c, OP_THROW, 1);
    }
    for (int i = 0; i < nout; i++) patch_jump(c, out[i]);
    if (s->els) {
        int endFin = code_label(c);
        c->tryc = tc.prev;
        c->line = s->line;
        emit_op1(c, OP_ICONST, 0);                      /* the normal way out: on after the finally code */
        int atEnd = c->fn->len - 1;
        emit_op1(c, OP_STORE, tc.finSlot); emit_pop(c);
        int fin = code_label(c);
        for (int i = 0; i < tc.nj; i++) patch_jump(c, tc.jumps[i]);
        int sc = c->catchSlot;
        c->inFinally++; c->catchSlot = 0;
        compile_stmt(c, s->els);
        c->inFinally--; c->catchSlot = sc;
        c->line = s->line;
        emit_op1(c, OP_JIND, tc.finSlot);
        add_handler(c, start, endFin, code_label(c));   /* an exception: the finally code, then on to the blocks around */
        int ex2 = alloc_temp(c);
        emit_op1(c, OP_STORE, ex2); emit_pop(c);
        emit_op1(c, OP_ICONST, 0);
        int atRe = c->fn->len - 1;
        emit_op1(c, OP_STORE, tc.finSlot); emit_pop(c);
        emit_jump_back(c, OP_JMP, fin);
        c->fn->code[atRe] = code_label(c);
        emit_op1(c, OP_LOAD, ex2);
        emit_op1(c, OP_THROW, 1);
        c->fn->code[atEnd] = code_label(c);
    }
    c->tryNest--;
    c->nextSlot = ns;
}
static void pop_loop(C* c) {
    Loop* l = c->loop;
    for (int i = 0; i < l->nb; i++) patch_jump(c, l->breaks[i]);
    c->loop = l->prev;
}

void compile_stmt(C* c, Stmt* s) {
    c->line = s->line;
    switch (s->k) {
        case S_BLOCK: {
            int nl = c->nlocals, ns = c->nextSlot;
            for (int i = 0; i < s->n; i++) {
                Stmt* t = s->list[i];
                if (s == c->replBody && t->k == S_VAR) repl_var(c, t);
                else if (s == c->replBody && t->k == S_EXPR) { c->line = t->line; repl_expr(c, t->e); }
                else compile_stmt(c, t);
            }
            c->nlocals = nl; c->nextSlot = ns;
            return;
        }
        case S_VAR: {
          for (; s; s = s->els) {
            c->line = s->line;
            Type* t;
            if (s->tn) {
                t = resolve_typenode(c, s->tn, 0);
                if (s->e) expr_to(c, s->e, t, s->line, "variable initializer");
                else push_default(c, t);
            } else {
                t = plain_type(compile_expr(c, s->e));
                if (t->k == T_VOID) cfail(c, s->line, "cannot assign a void value to a variable");
                if (t->k == T_NULL) cfail(c, s->line, "cannot use 'var' with null; write the type");
                copy_struct(c, s->e, t);
            }
            c->line = s->line;
            int slot = declare_local(c, s->name, s->nlen, t, s->line);
            init_local(c, slot, c->lastBoxed);
          }
          return;
        }
        case S_EXPR: expr_stmt(c, s->e); return;
        case S_IF: {
            cond_expr(c, s->e, "'if' condition");
            int jz = emit_jump(c, OP_JZ);
            compile_stmt(c, s->body);
            if (s->els) {
                int je = emit_jump(c, OP_JMP);
                patch_jump(c, jz);
                compile_stmt(c, s->els);
                patch_jump(c, je);
            } else patch_jump(c, jz);
            return;
        }
        case S_WHILE: {
            int start = code_label(c);
            cond_expr(c, s->e, "'while' condition");
            int jz = emit_jump(c, OP_JZ);
            Loop l; push_loop(c, &l, start);
            compile_stmt(c, s->body);
            emit_jump_back(c, OP_JMP, start);
            patch_jump(c, jz);
            pop_loop(c);
            return;
        }
        case S_DO: {
            int start = code_label(c);
            Loop l; push_loop(c, &l, -1);
            compile_stmt(c, s->body);
            for (int i = 0; i < l.nc; i++) patch_jump(c, l.conts[i]);
            cond_expr(c, s->e, "'while' condition");
            emit_op(c, OP_NOT);
            emit_jump_back(c, OP_JZ, start);
            pop_loop(c);
            return;
        }
        case S_FOR: {
            int nl = c->nlocals, ns = c->nextSlot;
            if (s->init) {
                if (s->init->k == S_EXPR) expr_stmt(c, s->init->e);
                else compile_stmt(c, s->init);
            }
            int start = code_label(c);
            int jz = -1;
            if (s->e) { cond_expr(c, s->e, "'for' condition"); jz = emit_jump(c, OP_JZ); }
            Loop l; push_loop(c, &l, -1);
            compile_stmt(c, s->body);
            for (int i = 0; i < l.nc; i++) patch_jump(c, l.conts[i]);
            if (s->step) expr_stmt(c, s->step);
            emit_jump_back(c, OP_JMP, start);
            if (jz >= 0) patch_jump(c, jz);
            pop_loop(c);
            c->nlocals = nl; c->nextSlot = ns;
            return;
        }
        case S_TRY: compile_try(c, s); return;
        case S_USING: compile_stmt(c, s->els); return;
        case S_CATCH: cfail(c, s->line, "internal error: catch outside try");
        case S_THROW: {
            if (!s->e) {
                if (!c->catchSlot) cfail(c, s->line, "'throw;' without an exception can only be used inside 'catch'");
                emit_op1(c, OP_LOAD, c->catchSlot - 1);
                emit_op1(c, OP_THROW, 1);
                return;
            }
            compile_throw(c, s->e, s->line);
            return;
        }
        case S_YIELDBREAK:
            if (!c->isIter) cfail(c, s->line, "'yield' can only be used in a method that returns IEnumerator");
            if (c->tryNest) cfail(c, s->line, "'yield' cannot be used inside try, catch or finally (yet)");
            emit_op(c, OP_RET);
            return;
        case S_YIELD: {
            if (!c->isIter) cfail(c, s->line, "'yield' can only be used in a method that returns IEnumerator");
            if (c->tryNest) cfail(c, s->line, "'yield' cannot be used inside try, catch or finally (yet)");
            Expr* y = s->e;
            if (c->retType->k == T_SEQ || c->retType->k == T_ITER) {       /* an iterator: yield return item */
                expr_to(c, y, c->retType->elem, s->line, "'yield return'");
                if (c->retType->elem->k == T_STRUCT) emit_op(c, OP_COPY);
                c->line = s->line;
                emit_op1(c, OP_YIELD, Y_VALUE);
                return;
            }
            if (y->k == E_NULL || y->k == E_INT) { emit_op1(c, OP_YIELD, Y_NEXT); return; }     /* yield return null / 0: next frame */
            if (y->k == E_NEW && y->tn->base == TK_IDENT) {
                if (namecs(y->tn->name, y->tn->nlen, "WaitForSeconds") || namecs(y->tn->name, y->tn->nlen, "WaitForSecondsRealtime")) {
                    Type* pf = &tFloat;
                    args_for(c, y, &pf, 1, "'WaitForSeconds'");
                    c->line = s->line;
                    emit_op1(c, OP_YIELD, Y_SECONDS);
                    return;
                }
                if (namecs(y->tn->name, y->tn->nlen, "WaitForEndOfFrame")) {
                    args_for(c, y, NULL, 0, "'WaitForEndOfFrame'");
                    emit_op1(c, OP_YIELD, Y_NEXT);
                    return;
                }
            }
            Type* t = compile_expr(c, y);
            c->line = s->line;
            if (t->k != T_CORO) cfail(c, s->line, "'yield return' takes null, new WaitForSeconds(s) or a coroutine, not %s", type_name(c, t));
            emit_op1(c, OP_YIELD, Y_CORO);       /* wait until that coroutine ends (it is started if needed) */
            return;
        }
        case S_RETURN:
            if (c->isIter) cfail(c, s->line, "a coroutine cannot use 'return'; use 'yield break' to stop it");
            if (c->inFinally) cfail(c, s->line, "'return' cannot leave a 'finally' block");
            if (c->isCtor) {
                if (s->e) cfail(c, s->line, "a constructor cannot return a value");
                leave_trys(c, NULL);
                emit_op1(c, OP_LOAD, 0); emit_op(c, OP_RETV);
            } else if (c->retType == &tInfer) {        /* a lambda whose result type is being inferred */
                if (s->e) infer_ret(c, compile_expr(c, s->e));
                else infer_ret(c, &tVoid);
                emit_op(c, OP_RETV);
            } else if (c->retType->k == T_VOID) {
                if (s->e) cfail(c, s->line, "a void method cannot return a value");
                leave_trys(c, NULL);
                emit_op(c, OP_RET);
            } else {
                if (!s->e) cfail(c, s->line, "this method must return a %s", type_name(c, c->retType));
                expr_to(c, s->e, c->retType, s->line, "return value");
                if (c->tryc) {                          /* the finally code runs between: the value waits in a variable */
                    int ns = c->nextSlot, t = alloc_temp(c);
                    emit_op1(c, OP_STORE, t); emit_pop(c);
                    leave_trys(c, NULL);
                    emit_op1(c, OP_LOAD, t);
                    c->nextSlot = ns;
                }
                emit_op(c, OP_RETV);
            }
            return;
        case S_BREAK:
            if (!c->loop) cfail(c, s->line, "'break' outside of a loop");
            if (c->loop->inFinally != c->inFinally) cfail(c, s->line, "'break' cannot leave a 'finally' block");
            if (c->loop->nb >= 128) cfail(c, s->line, "too many 'break' statements in one loop");
            leave_trys(c, c->loop->tryc);
            c->loop->breaks[c->loop->nb++] = emit_jump(c, OP_JMP);
            return;
        case S_CONTINUE: {
            Loop* l = c->loop;
            while (l && l->isSwitch) l = l->prev;
            if (!l) cfail(c, s->line, "'continue' outside of a loop");
            if (l->inFinally != c->inFinally) cfail(c, s->line, "'continue' cannot leave a 'finally' block");
            leave_trys(c, l->tryc);
            if (l->contTarget >= 0) emit_jump_back(c, OP_JMP, l->contTarget);
            else {
                if (l->nc >= 128) cfail(c, s->line, "too many 'continue' statements in one loop");
                l->conts[l->nc++] = emit_jump(c, OP_JMP);
            }
            return;
        }
        case S_FOREACH: {
            /* for (int i = 0; i < coll.Length; i++) { T x = coll[i]; body }  over a copy of the reference */
            int nl = c->nlocals, ns = c->nextSlot;
            Type* ct = compile_expr(c, s->e);
            c->line = s->line;
            if (ct->k == T_DICT) {
                /* for (i = next(0); i >= 0; i = next(i + 1)) { kv = entry i } ; kv takes two slots: key, value */
                if (s->tn && resolve_typenode(c, s->tn, 0) != ct->kvp)
                    cfail(c, s->line, "'foreach' over %s gives %s; write 'var'", type_name(c, ct), type_name(c, ct->kvp));
                int coll = alloc_temp(c), idx = alloc_temp(c), ver = alloc_temp(c);
                emit_op1(c, OP_STORE, coll); emit_pop(c);
                emit_op1(c, OP_ICONST, 0); emit_op1(c, OP_STORE, idx); emit_pop(c);
                emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_DICT, D_VERSION); emit_op1(c, OP_STORE, ver); emit_pop(c);
                int kslot = declare_local(c, s->name, s->nlen, ct->kvp, s->line);
                c->locals[c->nlocals - 1].boxed = 0;          /* two slots; a lambda cannot use it */
                c->locals[c->nlocals - 1].readOnly = 1;
                alloc_temp(c);                                  /* kslot + 1: the value */
                int start = code_label(c);
                emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LOAD, ver); emit_op1(c, OP_DICT, D_CHECKVER);   /* new key: error */
                emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_DICT, D_NEXT);
                emit_op1(c, OP_STORE, idx); emit_op1(c, OP_ICONST, 0); emit_op(c, OP_IGE);
                int jz = emit_jump(c, OP_JZ);
                emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_DICT, D_KEYAT); emit_op1(c, OP_STORE, kslot); emit_pop(c);
                emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_DICT, D_VALAT); emit_op1(c, OP_STORE, kslot + 1); emit_pop(c);
                Loop l; push_loop(c, &l, -1);
                compile_stmt(c, s->body);
                for (int i = 0; i < l.nc; i++) patch_jump(c, l.conts[i]);
                c->line = s->line;
                emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_ICONST, 1); emit_op(c, OP_IADD); emit_op1(c, OP_STORE, idx); emit_pop(c);
                emit_jump_back(c, OP_JMP, start);
                patch_jump(c, jz);
                pop_loop(c);
                c->nlocals = nl; c->nextSlot = ns;
                return;
            }
            if (ct->k == T_SEQ || (ct->k == T_CLASS && (ct->seqElem || find_method(c, ct->cls, "GetEnumerator", 13)))) {
                /* IEnumerable<T> or a class with GetEnumerator(): it = GetEnumerator(); while (it.MoveNext()) { T x = it.Current; body } */
                Type* el;
                if (ct->k == T_SEQ) { el = ct->elem; emit_op1(c, OP_ITER, IT_BEGIN); }
                else {
                    emit_get_enumerator(c, ct, s->line);
                    el = NULL;
                    for (int ci = ct->cls; ci >= 0 && !el; ci = c->classes[ci].base)
                        for (int i = 0; i < c->classes[ci].nm && !el; i++) {
                            CMethod* gm = &c->classes[ci].methods[i];
                            if (namecs(gm->name, gm->nlen, "GetEnumerator") && gm->np == 0 && !gm->isStatic) el = gm->ret->elem;
                        }
                }
                Type* vt = s->tn ? resolve_typenode(c, s->tn, 0) : el;
                if (!assignable(el, vt)) cfail(c, s->line, "'foreach': cannot convert %s to %s", type_name(c, el), type_name(c, vt));
                int it = alloc_temp(c);
                emit_op1(c, OP_STORE, it); emit_pop(c);
                int var = declare_local(c, s->name, s->nlen, vt, s->line), varBoxed = c->lastBoxed;
                c->locals[c->nlocals - 1].readOnly = 1;
                int start = code_label(c);
                emit_op1(c, OP_LOAD, it); emit_op1(c, OP_ITER, IT_NEXT);
                int jz = emit_jump(c, OP_JZ);
                emit_op1(c, OP_LOAD, it); emit_op1(c, OP_ITER, IT_CUR);
                coerce(c, el, vt, s->line, "'foreach' variable");
                if (vt->k == T_STRUCT) emit_op(c, OP_COPY);
                init_local(c, var, varBoxed);
                Loop l; push_loop(c, &l, start);
                compile_stmt(c, s->body);
                for (int i = 0; i < l.nc; i++) patch_jump(c, l.conts[i]);
                c->line = s->line;
                emit_jump_back(c, OP_JMP, start);
                patch_jump(c, jz);
                pop_loop(c);
                c->nlocals = nl; c->nextSlot = ns;
                return;
            }
            Type* el = ct->k == T_ARRAY || ct->k == T_LIST ? ct->elem : ct->k == T_STRING ? &tChar : NULL;
            if (!el) cfail(c, s->line, "'foreach' needs an array, a List, a Dictionary, a string or an IEnumerable<T>, not %s", type_name(c, ct));
            Type* vt = s->tn ? resolve_typenode(c, s->tn, 0) : el;
            if (!assignable(el, vt)) cfail(c, s->line, "'foreach': cannot convert %s to %s", type_name(c, el), type_name(c, vt));
            int coll = alloc_temp(c), idx = alloc_temp(c), ver = ct->k == T_LIST ? alloc_temp(c) : -1;
            emit_op1(c, OP_STORE, coll); emit_pop(c);
            emit_op1(c, OP_ICONST, 0); emit_op1(c, OP_STORE, idx); emit_pop(c);
            if (ver >= 0) { emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LIST, L_VERSION); emit_op1(c, OP_STORE, ver); emit_pop(c); }
            int var = declare_local(c, s->name, s->nlen, vt, s->line), varBoxed = c->lastBoxed;
            c->locals[c->nlocals - 1].readOnly = 1;
            int start = code_label(c);
            /* a List changed by the body stops the loop with an error, as in C# (checked before every step, also the last) */
            if (ver >= 0) { emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LOAD, ver); emit_op1(c, OP_LIST, L_CHECKVER); }
            emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_LOAD, coll); emit_op(c, OP_ARRLEN); emit_op(c, OP_ILT);
            int jz = emit_jump(c, OP_JZ);
            emit_op1(c, OP_LOAD, coll); emit_op1(c, OP_LOAD, idx); emit_op(c, OP_GETELEM);
            coerce(c, el, vt, s->line, "'foreach' variable");
            if (vt->k == T_STRUCT) emit_op(c, OP_COPY);
            init_local(c, var, varBoxed);                   /* a new variable each time round, as in C# */
            Loop l; push_loop(c, &l, -1);
            compile_stmt(c, s->body);
            for (int i = 0; i < l.nc; i++) patch_jump(c, l.conts[i]);
            c->line = s->line;
            emit_op1(c, OP_LOAD, idx); emit_op1(c, OP_ICONST, 1); emit_op(c, OP_IADD); emit_op1(c, OP_STORE, idx); emit_pop(c);
            emit_jump_back(c, OP_JMP, start);
            patch_jump(c, jz);
            pop_loop(c);
            c->nlocals = nl; c->nextSlot = ns;
            return;
        }
        case S_SWITCH: {
            /* Each section in order: its labels (patterns, with 'when') are tested, the first that matches runs the
               section's statements; 'default' runs when no label anywhere matches (wherever it is written, as in C#).
               The variables of a section's patterns (case Boss b:) are seen only in that section. */
            int ns = c->nextSlot;
            Type* st = compile_expr(c, s->e);
            c->line = s->line;
            if (st->k == T_VOID) cfail(c, s->line, "'switch' needs a value, and this has none (void)");
            int tmp = alloc_temp(c);
            emit_op1(c, OP_STORE, tmp); emit_pop(c);
            int def = -1, jdefBody = -1;
            for (int i = 0; i < s->n; i++)
                if (s->list[i]->isDefault) { if (def >= 0) cfail(c, s->list[i]->line, "'switch' has two 'default' labels"); def = i; }
            Loop l; push_loop(c, &l, -1); l.isSwitch = 1;
            int* defJumps = NULL; int ndj = 0;
            int jnext = -1;
            for (int i = 0; i < s->n; i++) {
                Stmt* sec = s->list[i];
                if (jnext >= 0) { patch_jump(c, jnext); jnext = -1; }
                int nl = c->nlocals, ns2 = c->nextSlot;
                int* hits = (int*)arena_alloc(&c->A, sizeof(int) * (sec->nlabels ? sec->nlabels : 1));
                for (int j = 0; j < sec->nlabels; j++) {
                    c->line = sec->labels[j]->line;
                    compile_match(c, sec->labels[j], st, tmp);
                    emit_op(c, OP_NOT);
                    hits[j] = emit_jump(c, OP_JZ);          /* matched: into the section */
                }
                jnext = emit_jump(c, OP_JMP);               /* none of its labels: the next section */
                for (int j = 0; j < sec->nlabels; j++) patch_jump(c, hits[j]);
                if (i == def) { jdefBody = code_label(c); defJumps = &jdefBody; ndj = 1; }
                for (int k = 0; k < sec->n; k++) compile_stmt(c, sec->list[k]);
                c->nlocals = nl; c->nextSlot = ns2;
                /* no fall-through: the end of a section leaves the switch (C# requires 'break' there anyway) */
                if (l.nb >= 128) cfail(c, sec->line, "too many 'case' sections in one switch");
                l.breaks[l.nb++] = emit_jump(c, OP_JMP);
            }
            if (jnext >= 0) patch_jump(c, jnext);
            if (ndj) emit_jump_back(c, OP_JMP, *defJumps);  /* nothing matched: default */
            pop_loop(c);
            c->nextSlot = ns;
            return;
        }
    }
}

/* ================= reachability ================= */
/* Like C#: a method that returns a value must not reach its closing '}'. can_end tells whether the end of a statement
   can be reached once the statement is; a reachable 'break' / 'continue' is noted in Flow for the loop or switch around it.
   Only the literals true/false count as constant conditions (while (true), for (;;), if (false)...). */
typedef struct { int brk, cont; } Flow;
static int is_true(Expr* e)  { return !e || (e->k == E_BOOL && e->ival); }     /* for (;;): no condition = true */
static int is_false(Expr* e) { return e && e->k == E_BOOL && !e->ival; }

static int can_end(Stmt* s, Flow* f) {
    if (!s) return 1;
    switch (s->k) {
        case S_BLOCK:
            for (int i = 0; i < s->n; i++) if (!can_end(s->list[i], f)) return 0;  /* the rest cannot be reached */
            return 1;
        case S_RETURN: case S_YIELDBREAK: case S_THROW: return 0;
        case S_USING: return can_end(s->els, f);
        case S_TRY: {
            /* the end is reached when the try block or a catch can end, and then the finally block too */
            int end = can_end(s->body, f);
            for (int i = 0; i < s->n; i++) if (can_end(s->list[i]->body, f)) end = 1;
            if (s->els && !can_end(s->els, f)) return 0;
            return end;
        }
        case S_BREAK: f->brk = 1; return 0;
        case S_CONTINUE: f->cont = 1; return 0;
        case S_IF: {
            int t = is_false(s->e) ? 0 : can_end(s->body, f);
            int e = is_true(s->e) ? 0 : can_end(s->els, f);   /* no 'else': its end is reached when the condition is false */
            return t || e;
        }
        case S_WHILE: case S_FOR: {
            if (is_false(s->e)) return 1;
            Flow in = {0, 0};
            can_end(s->body, &in);
            return in.brk || !is_true(s->e);
        }
        case S_DO: {
            Flow in = {0, 0};
            int b = can_end(s->body, &in);
            return in.brk || ((b || in.cont) && !is_true(s->e));
        }
        case S_FOREACH: { Flow in = {0, 0}; can_end(s->body, &in); return 1; }
        case S_SWITCH: {
            Flow in = {0, 0};
            int end = 0, def = 0;
            for (int i = 0; i < s->n; i++) {
                Stmt* sec = s->list[i];
                if (sec->isDefault) def = 1;
                int r = 1;
                for (int k = 0; k < sec->n && r; k++) r = can_end(sec->list[k], &in);
                if (r) end = 1;                 /* the end of a section leaves the switch */
            }
            if (in.cont) f->cont = 1;           /* 'continue' in a switch belongs to the loop around it */
            return end || in.brk || !def;
        }
        default: return 1;                      /* S_VAR, S_EXPR, S_YIELD */
    }
}

int stmt_can_end(Stmt* s) { Flow f = {0, 0}; return can_end(s, &f); }

/* ================= 'out' parameters ================= */
/* Like C#: an 'out' parameter gets a value on every path before the method ends. da() walks the statements with
   'in' = the parameter surely has a value here, and returns the same after the statement (1 when its end cannot be
   reached). A plain assignment 'x = ...' or passing it as 'out x' gives the value; '&&', '||', '??' and '?:' count
   only on the part that always runs. Loops count only their condition, as their body may not run. */
typedef struct { const char* n; int l; int brkAll, hasBrk, contAll, hasCont; } OutChk;

static int expr_sets(Expr* e, const char* n, int l) {
    if (!e || e->k == E_LAMBDA) return 0;
    if (e->k == E_ASSIGN && e->op == TK_ASSIGN && e->a->k == E_NAME && nameeq(e->a->name, e->a->nlen, n, l)) return 1;
    if (e->k == E_OUT && !e->op && !e->prefix && e->a->k == E_NAME && nameeq(e->a->name, e->a->nlen, n, l)) return 1;
    if (e->k == E_LOGIC || e->k == E_COALESCE) return expr_sets(e->a, n, l);
    if (e->k == E_COND) return expr_sets(e->a, n, l) || (expr_sets(e->b, n, l) && expr_sets(e->c, n, l));
    if (e->k == E_MEMBER && e->prefix) return expr_sets(e->a, n, l);
    if (expr_sets(e->a, n, l) || expr_sets(e->b, n, l) || expr_sets(e->c, n, l)) return 1;
    for (int i = 0; i < e->nargs; i++) if (expr_sets(e->args[i], n, l)) return 1;
    return 0;
}

static int da(C* c, Stmt* s, OutChk* k, int in) {
    if (!s) return in;
    switch (s->k) {
        case S_BLOCK:
            for (int i = 0; i < s->n; i++) {
                in = da(c, s->list[i], k, in);
                if (!stmt_can_end(s->list[i])) return 1;    /* the rest cannot be reached */
            }
            return in;
        case S_VAR:
            for (; s; s = s->els) in |= expr_sets(s->e, k->n, k->l);
            return in;
        case S_EXPR: case S_YIELD: return in || expr_sets(s->e, k->n, k->l);
        case S_RETURN:
            if (!in && !expr_sets(s->e, k->n, k->l))
                cfail(c, s->line, "'out' parameter '%.*s' must get a value before 'return'", k->l, k->n);
            return 1;
        case S_THROW: return 1;
        case S_USING: return da(c, s->els, k, in);
        case S_TRY: {
            /* a catch may start anywhere in the try block: it only knows what was set before it; finally counts after */
            int r = da(c, s->body, k, in);
            for (int i = 0; i < s->n; i++) r &= da(c, s->list[i]->body, k, in);
            if (s->els) r |= da(c, s->els, k, in);
            return r;
        }
        case S_BREAK: k->brkAll &= in; k->hasBrk = 1; return 1;
        case S_CONTINUE: k->contAll &= in; k->hasCont = 1; return 1;
        case S_IF:
            in |= expr_sets(s->e, k->n, k->l);
            if (is_true(s->e)) return da(c, s->body, k, in);
            if (is_false(s->e)) return da(c, s->els, k, in);
            { int t = da(c, s->body, k, in); int e = da(c, s->els, k, in); return t && e; }
        case S_WHILE: case S_FOR: {
            if (s->k == S_FOR) in = da(c, s->init, k, in);
            in |= expr_sets(s->e, k->n, k->l);
            OutChk lp = { k->n, k->l, 1, 0, 1, 0 };
            da(c, s->body, &lp, in);
            if (is_true(s->e)) return lp.hasBrk ? lp.brkAll : 1;
            return in;
        }
        case S_DO: {
            OutChk lp = { k->n, k->l, 1, 0, 1, 0 };
            int b = da(c, s->body, &lp, in);
            int atCond = (b && (lp.hasCont ? lp.contAll : 1)) || expr_sets(s->e, k->n, k->l);
            if (is_true(s->e)) return lp.hasBrk ? lp.brkAll : 1;
            return atCond && (lp.hasBrk ? lp.brkAll : 1);
        }
        case S_FOREACH: {
            in |= expr_sets(s->e, k->n, k->l);
            OutChk lp = { k->n, k->l, 1, 0, 1, 0 };
            da(c, s->body, &lp, in);
            return in;
        }
        case S_SWITCH: {
            in |= expr_sets(s->e, k->n, k->l);
            OutChk sw = { k->n, k->l, 1, 0, 1, 0 };
            int res = 1, def = 0;
            for (int i = 0; i < s->n; i++) {
                Stmt* sec = s->list[i];
                if (sec->isDefault) def = 1;
                int r = in;
                for (int q = 0; q < sec->n; q++) {
                    r = da(c, sec->list[q], &sw, r);
                    if (!stmt_can_end(sec->list[q])) { r = 1; break; }
                }
                res &= r;
            }
            if (sw.hasCont) { k->hasCont = 1; k->contAll &= sw.contAll; }   /* 'continue' belongs to the loop around */
            if (sw.hasBrk) res &= sw.brkAll;
            if (!def) res &= in;
            return res;
        }
        default: return in;
    }
}

void check_out_params(C* c, MethodDecl* d) {
    for (int i = 0; i < d->nparams; i++) {
        Param* pa = &d->params[i];
        if (pa->mode != PM_OUT) continue;
        OutChk k = { pa->name, pa->nlen, 1, 0, 1, 0 };
        int r = da(c, d->body, &k, 0);
        if (stmt_can_end(d->body) && !r)
            cfail(c, d->line, "'out' parameter '%.*s' must get a value on every path before '%.*s' ends", pa->nlen, pa->name, d->nlen, d->name);
    }
}
