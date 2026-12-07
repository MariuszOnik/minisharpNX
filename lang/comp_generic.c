/* MiniSharp compiler - generic classes (class Stack<T>).
 *
 * As in C#, every set of type arguments makes its own class: Stack<int> and Stack<string> have their own static
 * fields, and a Stack<Vector2> keeps its structs without boxing. Before the classes are collected, this pass finds
 * every Name<args> the program writes - in its classes, and in the instances it makes, where T means their
 * arguments (Queue<int> uses Stack<T>: that is Stack<int>) - and adds one class for each (an instance: a copy of the
 * template's ClassDecl named "Stack<int>", sharing its members). The template itself is not compiled. When the
 * instance is compiled, T is its argument (resolve_typenode with the instance as the scope). */
#include "compiler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define MAX_INSTANCES 256

typedef struct {
    C* c;
    ClassDecl** tmpls; int ntmpl;
    ClassDecl* out; int n, cap, kcap;       /* the classes after this pass: the program's non-generic ones, then the instances */
    char** keys;                        /* keys[i]: the name of the class out[i] when it is an instance, else NULL */
    int lambdas;                        /* lambdas in the instances: each instance compiles its own copy */
    ClassDecl* sub;                     /* the instance whose type parameters are being replaced (NULL: none) */
} G;

/* the name without its namespace: "Lib.Stack" -> "Stack" */
static const char* last_part(const char* n, int l, int* ol) {
    int i = l;
    while (i > 0 && n[i - 1] != '.') i--;
    *ol = l - i;
    return n + i;
}

/* the template that 'Name<...>' with nargs arguments names, or NULL */
static ClassDecl* find_tmpl(G* g, TypeNode* tn) {
    int bl; const char* bn = last_part(tn->name, tn->nlen, &bl);
    ClassDecl* found = NULL;
    for (int i = 0; i < g->ntmpl; i++) {
        ClassDecl* t = g->tmpls[i];
        if (t->nlen != bl || memcmp(t->name, bn, bl)) continue;
        if (t->ntp != tn->nargs) continue;
        if (found) cfail(g->c, tn->line, "two generic classes named '%.*s' (in different namespaces) are not supported", bl, bn);
        found = t;
    }
    return found;
}

/* tn with the type parameters of g->sub replaced by its arguments (tn itself when it has none) */
static TypeNode* subst(G* g, TypeNode* tn) {
    if (!tn) return NULL;
    ClassDecl* s = g->sub;
    if (s && tn->base == TK_IDENT && !tn->nargs && !memchr(tn->name, '.', tn->nlen)) {
        for (int i = 0; i < s->ntp; i++) {
            if (s->tpl[i] != tn->nlen || memcmp(s->tps[i], tn->name, tn->nlen)) continue;
            TypeNode* b = s->targs[i];
            if (!tn->dims) return b;
            TypeNode* r = (TypeNode*)arena_alloc(&g->c->A, sizeof(TypeNode));
            *r = *b;
            if (tn->rect) {
                if (b->dims) cfail(g->c, tn->line, "%.*s[,] with %.*s = an array is not supported", tn->nlen, tn->name, tn->nlen, tn->name);
                r->dims = 1; r->rect = 1;
            } else {
                if (b->rect) cfail(g->c, tn->line, "%.*s[] with %.*s = an array T[,] is not supported", tn->nlen, tn->name, tn->nlen, tn->name);
                r->dims += tn->dims;
            }
            return r;
        }
    }
    if (!tn->nargs) return tn;
    TypeNode* r = (TypeNode*)arena_alloc(&g->c->A, sizeof(TypeNode));
    *r = *tn;
    r->args = (TypeNode**)arena_alloc(&g->c->A, sizeof(TypeNode*) * tn->nargs);
    for (int i = 0; i < tn->nargs; i++) r->args[i] = subst(g, tn->args[i]);
    r->arg = r->args[0];
    r->arg2 = tn->nargs > 1 ? r->args[1] : NULL;
    return r;
}

typedef struct { char s[512]; int n; } Buf;
static void bput(G* g, Buf* b, const char* s, int l, int line) {
    if (b->n + l >= (int)sizeof b->s) cfail(g->c, line, "generic type name too long; does a generic class use itself with ever bigger type arguments?");
    memcpy(b->s + b->n, s, l); b->n += l; b->s[b->n] = 0;
}
static void bputs(G* g, Buf* b, const char* s, int line) { bput(g, b, s, (int)strlen(s), line); }

/* The name of a type (already without type parameters) as one text, the same for every way of writing it:
   Lib.Item -> Item, Predicate<int> -> Func<int,bool>. Two type arguments with the same text are the same type. */
static void canon(G* g, Buf* b, TypeNode* tn) {
    switch (tn->base) {
        case TK_KINT: bputs(g, b, "int", tn->line); break;
        case TK_KFLOAT: bputs(g, b, "float", tn->line); break;
        case TK_KBOOL: bputs(g, b, "bool", tn->line); break;
        case TK_KSTRING: bputs(g, b, "string", tn->line); break;
        case TK_KCHAR: bputs(g, b, "char", tn->line); break;
        case TK_KBYTE: bputs(g, b, "byte", tn->line); break;
        case TK_KSBYTE: bputs(g, b, "sbyte", tn->line); break;
        case TK_KSHORT: bputs(g, b, "short", tn->line); break;
        case TK_KUSHORT: bputs(g, b, "ushort", tn->line); break;
        case TK_VOID: cfail(g->c, tn->line, "void cannot be a type argument");
        default: {
            int bl; const char* bn = last_part(tn->name, tn->nlen, &bl);
            if (bl == 9 && !memcmp(bn, "Predicate", 9) && tn->nargs == 1) {
                bputs(g, b, "Func<", tn->line); canon(g, b, tn->args[0]); bputs(g, b, ",bool>", tn->line);
            } else if (bl == 10 && !memcmp(bn, "Comparison", 10) && tn->nargs == 1) {
                bputs(g, b, "Func<", tn->line); canon(g, b, tn->args[0]); bputs(g, b, ",", tn->line);
                canon(g, b, tn->args[0]); bputs(g, b, ",int>", tn->line);
            } else if (bl == 9 && !memcmp(bn, "Coroutine", 9) && !tn->nargs) {
                bputs(g, b, "IEnumerator", tn->line);
            } else {
                bput(g, b, bn, bl, tn->line);
                for (int i = 0; i < tn->nargs; i++) { bputs(g, b, i ? "," : "<", tn->line); canon(g, b, tn->args[i]); }
                if (tn->nargs) bputs(g, b, ">", tn->line);
            }
        }
    }
    if (tn->rect) bputs(g, b, "[,]", tn->line);
    else for (int i = 0; i < tn->dims; i++) bputs(g, b, "[]", tn->line);
}

/* the instance that the (replaced) 'Name<args>' tn needs: found, or added at the end of g->out */
static void need_instance(G* g, ClassDecl* t, TypeNode* tn, int site) {
    Buf b; b.n = 0; b.s[0] = 0;
    bput(g, &b, t->name, t->nlen, tn->line);
    for (int i = 0; i < tn->nargs; i++) { bputs(g, &b, i ? "," : "<", tn->line); canon(g, &b, tn->args[i]); }
    bputs(g, &b, ">", tn->line);
    for (int i = 0; i < g->n; i++)
        if (g->keys[i] && !strcmp(g->keys[i], b.s) && g->out[i].tmpl == t) return;
    int ninst = 0;
    for (int i = 0; i < g->n; i++) ninst += g->keys[i] != NULL;
    if (ninst >= MAX_INSTANCES)
        cfail(g->c, tn->line, "too many generic classes made (%d); does '%.*s' use itself with ever bigger type arguments?",
              MAX_INSTANCES, t->nlen, t->name);
    g->out = (ClassDecl*)arena_grow(&g->c->A, g->out, g->n, &g->cap, sizeof(ClassDecl));
    g->keys = (char**)arena_grow(&g->c->A, g->keys, g->n, &g->kcap, sizeof(char*));
    ClassDecl* d = &g->out[g->n];
    *d = *t;
    char* name = (char*)arena_alloc(&g->c->A, (size_t)b.n + 1);
    memcpy(name, b.s, (size_t)b.n + 1);
    d->name = name; d->nlen = b.n;
    d->tmpl = t; d->site = site;
    d->targs = (TypeNode**)arena_alloc(&g->c->A, sizeof(TypeNode*) * tn->nargs);
    for (int i = 0; i < tn->nargs; i++) d->targs[i] = tn->args[i];
    g->keys[g->n] = name;
    g->n++;
}

/* every Name<args> in tn (List<Stack<int>> too) */
static void visit_tn(G* g, TypeNode* tn, int site) {
    if (!tn || !tn->nargs) return;
    for (int i = 0; i < tn->nargs; i++) visit_tn(g, tn->args[i], site);
    ClassDecl* t = find_tmpl(g, tn);
    if (t) need_instance(g, t, subst(g, tn), site);
}

static void visit_stmt(G* g, Stmt* s, int site);
static void visit_expr(G* g, Expr* e, int site) {
    if (!e) return;
    visit_tn(g, e->tn, site);
    visit_expr(g, e->a, site); visit_expr(g, e->b, site); visit_expr(g, e->c, site);
    for (int i = 0; i < e->nargs; i++) visit_expr(g, e->args[i], site);
    if (e->k == E_LAMBDA) {
        if (g->sub) g->lambdas++;
        for (int i = 0; i < e->nparams; i++) { visit_tn(g, e->params[i].tn, site); visit_expr(g, e->params[i].def, site); }
        visit_stmt(g, e->body, site);
    }
}
static void visit_stmt(G* g, Stmt* s, int site) {
    if (!s) return;
    visit_tn(g, s->tn, site);
    for (int i = 0; i < s->n; i++) visit_stmt(g, s->list[i], site);
    visit_expr(g, s->e, site); visit_expr(g, s->step, site);
    for (int i = 0; i < s->nlabels; i++) visit_expr(g, s->labels[i], site);
    visit_stmt(g, s->body, site); visit_stmt(g, s->els, site); visit_stmt(g, s->init, site);
}

static void visit_class(G* g, int ci) {
    ClassDecl d = g->out[ci];                       /* a copy: g->out moves when instances are added */
    g->sub = d.tmpl ? &d : NULL;
    for (int i = 0; i < d.nbases; i++) visit_tn(g, d.bases[i], ci);
    for (int i = 0; i < d.nfields; i++) { visit_tn(g, d.fields[i].tn, ci); visit_expr(g, d.fields[i].init, ci); }
    for (int i = 0; i < d.nmethods; i++) {
        MethodDecl* m = &d.methods[i];
        visit_tn(g, m->ret, ci);
        for (int j = 0; j < m->nparams; j++) { visit_tn(g, m->params[j].tn, ci); visit_expr(g, m->params[j].def, ci); }
        visit_expr(g, m->baseCall, ci);
        visit_stmt(g, m->body, ci);
    }
    g->sub = NULL;
}

void make_generics(C* c, ProgramAST* ast) {
    G g; memset(&g, 0, sizeof g);
    g.c = c;
    int tcap = 0;
    for (int i = 0; i < ast->nclasses; i++)
        if (ast->classes[i].ntp) {
            g.tmpls = (ClassDecl**)arena_grow(&c->A, g.tmpls, g.ntmpl, &tcap, sizeof(ClassDecl*));
            ClassDecl* copy = (ClassDecl*)arena_alloc(&c->A, sizeof(ClassDecl));
            *copy = ast->classes[i];
            g.tmpls[g.ntmpl++] = copy;
        }
    if (!g.ntmpl) return;
    c->tmpls = g.tmpls; c->ntmpl = g.ntmpl;
    for (int i = 0; i < ast->nclasses; i++) {
        if (ast->classes[i].ntp) continue;
        g.out = (ClassDecl*)arena_grow(&c->A, g.out, g.n, &g.cap, sizeof(ClassDecl));
        g.keys = (char**)arena_grow(&c->A, g.keys, g.n, &g.kcap, sizeof(char*));
        g.out[g.n] = ast->classes[i];
        g.keys[g.n] = NULL;
        g.n++;
    }
    for (int i = 0; i < g.n; i++) visit_class(&g, i);    /* g.n grows while instances are added */
    ast->classes = g.out; ast->nclasses = g.n;
    ast->nlambdas += g.lambdas;
}
