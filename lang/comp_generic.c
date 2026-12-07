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
    MethodDecl* md;                     /* the method being visited: Stack<T> with T of a generic method is made later, if at all */
} G;

/* does tn use a type parameter of the generic method being visited? */
static int mentions_mtp(G* g, TypeNode* tn) {
    if (!tn || !g->md || !g->md->ntp) return 0;
    if (tn->base == TK_IDENT && !tn->nargs)
        for (int i = 0; i < g->md->ntp; i++) if (g->md->tpl[i] == tn->nlen && !memcmp(g->md->tps[i], tn->name, tn->nlen)) return 1;
    for (int i = 0; i < tn->nargs; i++) if (mentions_mtp(g, tn->args[i])) return 1;
    return 0;
}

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
        case TK_KLONG: bputs(g, b, "long", tn->line); break;
        case TK_KDOUBLE: bputs(g, b, "double", tn->line); break;
        case TK_KBOOL: bputs(g, b, "bool", tn->line); break;
        case TK_KSTRING: bputs(g, b, "string", tn->line); break;
        case TK_KCHAR: bputs(g, b, "char", tn->line); break;
        case TK_KBYTE: bputs(g, b, "byte", tn->line); break;
        case TK_KSBYTE: bputs(g, b, "sbyte", tn->line); break;
        case TK_KSHORT: bputs(g, b, "short", tn->line); break;
        case TK_KUSHORT: bputs(g, b, "ushort", tn->line); break;
        case TK_VOID: cfail(g->c, tn->line, "void cannot be a type argument");
        case TK_LPAREN:                                 /* (int,string): a tuple (element names do not matter) */
            for (int i = 0; i < tn->nargs; i++) { bputs(g, b, i ? "," : "(", tn->line); canon(g, b, tn->args[i]); }
            bputs(g, b, ")", tn->line);
            break;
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
    d->tmpl = t; d->site = site; d->useLine = tn->line;
    d->targs = (TypeNode**)arena_alloc(&g->c->A, sizeof(TypeNode*) * tn->nargs);
    for (int i = 0; i < tn->nargs; i++) d->targs[i] = tn->args[i];
    g->keys[g->n] = name;
    g->n++;
}

/* every Name<args> in tn (List<Stack<int>> too) */
static void visit_tn(G* g, TypeNode* tn, int site) {
    if (!tn || !tn->nargs) return;
    for (int i = 0; i < tn->nargs; i++) visit_tn(g, tn->args[i], site);
    if (tn->base == TK_LPAREN || mentions_mtp(g, tn)) return;      /* a tuple type is not Name<args> */
    ClassDecl* t = find_tmpl(g, tn);
    if (t) need_instance(g, t, subst(g, tn), site);
}

static void visit_stmt(G* g, Stmt* s, int site);
static void visit_expr(G* g, Expr* e, int site) {
    if (!e) return;
    visit_tn(g, e->tn, site);
    visit_expr(g, e->a, site); visit_expr(g, e->b, site); visit_expr(g, e->c, site);
    for (int i = 0; i < e->nargs; i++) visit_expr(g, e->args[i], site);
    for (int i = 0; i < e->ntargs; i++) visit_tn(g, e->targs[i], site);     /* Max<Stack<int>>(...) */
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
        g->md = m;
        visit_tn(g, m->ret, ci);
        for (int j = 0; j < m->nparams; j++) { visit_tn(g, m->params[j].tn, ci); visit_expr(g, m->params[j].def, ci); }
        visit_expr(g, m->baseCall, ci);
        visit_stmt(g, m->body, ci);
    }
    g->md = NULL;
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

/* ================= generic methods: T Max<T>(T a, T b) =================
 * A generic method is a template too: each set of type arguments it is called with makes its own method (an
 * instance, like Max<int>), compiled with T meaning its argument (C.gm while resolving types). Unlike classes, the
 * instances are found while compiling, from the types of the arguments of each call (or Max<int>(...) written), so
 * they are queued and compiled after the other methods (compile_generic_methods). */

#define MAX_GINST 256

void add_gmethod(C* c, int cls, MethodDecl* md) {
    CClass* k = &c->classes[cls];
    if (k->isInterface) cfail(c, md->line, "generic methods in an interface are not supported yet");
    if (md->kind != MK_NONE) cfail(c, md->line, "a generic method cannot be virtual, abstract or override yet");
    if (md->ntp > 16) cfail(c, md->line, "too many type parameters");
    if (find_field(c, cls, md->name, md->nlen)) cfail(c, md->line, "'%.*s' is both a field and a method", md->nlen, md->name);
    for (int q = 0; q < md->nparams; q++) {
        if (md->params[q].mode && md->isIter) cfail(c, md->line, "'%.*s' uses 'yield', so it cannot have 'ref' or 'out' parameters", md->nlen, md->name);
        if (md->params[q].mode && q >= 32) cfail(c, md->line, "'ref' / 'out' can only be used on the first 32 parameters");
        for (int r = 0; r < q; r++)
            if (nameeq(md->params[r].name, md->params[r].nlen, md->params[q].name, md->params[q].nlen))
                cfail(c, md->line, "parameter '%.*s' is listed twice", md->params[q].nlen, md->params[q].name);
    }
    c->gtmpls = (GTmpl*)arena_grow(&c->A, c->gtmpls, c->ngt, &c->gtcap, sizeof(GTmpl));
    c->gtmpls[c->ngt].decl = md; c->gtmpls[c->ngt].owner = cls;
    c->ngt++;
}

/* type parameter tn of method d (its index), or -1 */
static int tp_index(MethodDecl* d, TypeNode* tn) {
    if (tn->base != TK_IDENT || tn->nargs) return -1;
    for (int i = 0; i < d->ntp; i++) if (nameeq(d->tps[i], d->tpl[i], tn->name, tn->nlen)) return i;
    return -1;
}

/* one more type for T: as in C#, of two candidates the one the other converts to (int and float: float) */
static int bind_tp(Type** slot, Type* at) {
    at = plain_type(at);
    if (!*slot || *slot == at) { *slot = at; return 1; }
    if (assignable(*slot, at) && !assignable(at, *slot)) { *slot = at; return 1; }
    return assignable(at, *slot);
}

/* Type inference: what the parameter type tn (written with the type parameters of d) says about them, given an
   argument of type at. 0: a contradiction (T is int and string). Types that do not match the shape say nothing:
   the call is checked with the inferred types afterwards. */
static int unify(C* c, MethodDecl* d, TypeNode* tn, Type* at, Type** b) {
    if (!at || at->k == T_NULL || at->k == T_VOID) return 1;
    if (tn->rect) {
        if (at->k != T_ARRAY || at->rank != 2) return 1;
        at = at->elem;
    } else for (int i = 0; i < tn->dims; i++) {
        if (at->k != T_ARRAY || at->rank == 2) return 1;
        at = at->elem;
    }
    if (tn->base == TK_LPAREN) {                        /* (T, int): a tuple, element by element */
        if (!at->tup || at->np != tn->nargs) return 1;
        for (int i = 0; i < tn->nargs; i++) if (!unify(c, d, tn->args[i], at->params[i], b)) return 0;
        return 1;
    }
    if (tn->base != TK_IDENT) return 1;
    if (!tn->nargs) { int i = tp_index(d, tn); return i < 0 ? 1 : bind_tp(&b[i], at); }
    int bl; const char* bn = last_part(tn->name, tn->nlen, &bl);
    #define IS(s) (bl == (int)strlen(s) && !memcmp(bn, s, bl))
    if (IS("List")) return at->k != T_LIST || unify(c, d, tn->args[0], at->elem, b);
    if (IS("IEnumerable") && tn->nargs == 1) { Type* el = seq_elem(at); return !el || unify(c, d, tn->args[0], el, b); }
    if (IS("IEnumerator") && tn->nargs == 1) return at->k != T_ITER || unify(c, d, tn->args[0], at->elem, b);
    if (IS("Dictionary") || IS("KeyValuePair")) {
        if (at->k != (IS("Dictionary") ? T_DICT : T_KVP) || tn->nargs != 2) return 1;
        return unify(c, d, tn->args[0], at->key, b) && unify(c, d, tn->args[1], at->elem, b);
    }
    if (IS("Func") || IS("Action") || IS("Predicate") || IS("Comparison")) {
        if (at->k != T_FUNC) return 1;
        int np = IS("Func") ? tn->nargs - 1 : IS("Action") ? tn->nargs : IS("Predicate") ? 1 : 2;
        if (at->np != np) return 1;
        for (int i = 0; i < np; i++) if (!unify(c, d, tn->args[IS("Comparison") ? 0 : i], at->params[i], b)) return 0;
        return !IS("Func") || unify(c, d, tn->args[tn->nargs - 1], at->elem, b);
    }
    #undef IS
    if ((at->k != T_CLASS && at->k != T_STRUCT) || !at->isa) return 1;
    for (int q = 0; q < c->nclasses; q++) {             /* Stack<T>: the class itself, or one of its bases or interfaces */
        CClass* k = &c->classes[q];
        if (!at->isa[q] || !k->targs || !k->decl->tmpl || k->decl->ntp != tn->nargs) continue;
        if (!nameeq(k->decl->tmpl->name, k->decl->tmpl->nlen, bn, bl)) continue;
        for (int i = 0; i < tn->nargs; i++) if (!unify(c, d, tn->args[i], k->targs[i], b)) return 0;
        return 1;
    }
    return 1;
}

/* does tn use a type parameter of d that b does not know yet? */
static int unbound(MethodDecl* d, TypeNode* tn, Type** b) {
    int i = tp_index(d, tn);
    if (i >= 0) return !b[i];
    for (int q = 0; q < tn->nargs; q++) if (unbound(d, tn->args[q], b)) return 1;
    return 0;
}

/* Lambdas given to Func<A, R>: once A is known (from the other arguments), R is the type of what the lambda gives
   (x => "#" + x: string). Repeated while it finds something: one lambda's result may tell the next one's A. */
static int infer_lambdas(C* c, int ti, Expr* e, Type** b) {
    MethodDecl* d = c->gtmpls[ti].decl;
    for (int pass = 0; pass < e->nargs; pass++) {
        int progress = 0;
        for (int i = 0; i < e->nargs; i++) {
            Expr* a = e->args[i];
            TypeNode* pt = d->params[i].tn;
            if (a->k != E_LAMBDA || pt->base != TK_IDENT) continue;
            int bl; const char* bn = last_part(pt->name, pt->nlen, &bl);
            if (pt->dims || bl != 4 || memcmp(bn, "Func", 4) || pt->nargs - 1 != a->nparams || a->nparams > 16) continue;
            TypeNode* rt = pt->args[pt->nargs - 1];
            if (!unbound(d, rt, b)) continue;
            int known = 1;
            for (int q = 0; q < a->nparams && known; q++) known = !unbound(d, pt->args[q], b);
            if (!known) continue;
            Type* ps[16];
            CMethod tmp; memset(&tmp, 0, sizeof tmp);
            tmp.decl = d; tmp.targs = b;
            CMethod* sgm = c->gm; int sscope = c->scope;
            c->gm = &tmp; c->scope = c->gtmpls[ti].owner;
            for (int q = 0; q < a->nparams; q++) ps[q] = resolve_typenode(c, pt->args[q], 0);
            c->gm = sgm; c->scope = sscope;
            Type* r = peek_lambda(c, a, ps, a->nparams);
            if (!r || r->k == T_VOID || r->k == T_NULL) continue;
            if (!unify(c, d, rt, r, b)) return 0;
            progress = 1;
        }
        if (!progress) break;
    }
    return 1;
}

/* a candidate for a call: template ti with type arguments b (its types resolved; made an instance only if picked) */
static CMethod* make_cand(C* c, int ti, Type** b) {
    GTmpl* t = &c->gtmpls[ti];
    MethodDecl* md = t->decl;
    CMethod* m = (CMethod*)arena_alloc(&c->A, sizeof(CMethod));
    memset(m, 0, sizeof *m);
    m->targs = (Type**)arena_alloc(&c->A, sizeof(Type*) * md->ntp);
    memcpy(m->targs, b, sizeof(Type*) * md->ntp);
    m->gen = ti + 1; m->decl = md; m->name = md->name; m->nlen = md->nlen; m->isStatic = md->isStatic;
    m->owner = t->owner; m->sel = -1; m->func = -1; m->isIter = md->isIter; m->np = md->nparams;
    CMethod* sgm = c->gm; int sscope = c->scope, scur = c->cur, snl = c->nlocals;
    c->gm = m; c->scope = c->cur = t->owner; c->nlocals = 0;   /* the method's own names, not the caller's */
    m->params = (Type**)arena_alloc(&c->A, sizeof(Type*) * (md->nparams ? md->nparams : 1));
    for (int q = 0; q < md->nparams; q++) {
        m->params[q] = resolve_typenode(c, md->params[q].tn, 0);
        if (md->params[q].mode == PM_REF) m->refs |= 1u << q;
        else if (md->params[q].mode == PM_OUT) m->outs |= 1u << q;
    }
    m->ret = resolve_typenode(c, md->ret, 0);
    resolve_defaults(c, m);
    c->gm = sgm; c->scope = sscope; c->cur = scur; c->nlocals = snl;
    return m;
}

static char gen_why[240];
static const char* cons_fail(C* c, Type* at, TpCons* k, char* buf, int cap);

int gen_cands(C* c, int cls, const char* n, int l, Expr* e, CMethod** out, int k, int max, int* why) {
    *why = 0;
    if (!c->ngt) return k;
    Expr* f = e->a;
    int nt = f ? f->ntargs : 0, have = 0;
    Type* at[32]; Type* ex[16];
    if (nt > 16) cfail(c, e->line, "too many type arguments");
    for (int i = 0; i < nt; i++) {
        ex[i] = resolve_typenode(c, f->targs[i], 0);
        if (ex[i]->k == T_VOID) cfail(c, f->targs[i]->line, "void cannot be a type argument");
    }
    for (int ci = cls; ci >= 0; ci = c->classes[ci].base)
        for (int ti = 0; ti < c->ngt; ti++) {
            MethodDecl* d = c->gtmpls[ti].decl;
            if (c->gtmpls[ti].owner != ci || !nameeq(d->name, d->nlen, n, l)) continue;
            if (!*why) *why = 1;
            if (nt && nt != d->ntp) continue;
            if (*why < 2) *why = 2;
            int req = 0;
            while (req < d->nparams && !d->params[req].def) req++;
            if (e->nargs < req || e->nargs > d->nparams) continue;
            if (*why < 3) *why = 3;
            Type* b[16]; memset(b, 0, sizeof b);
            if (nt) memcpy(b, ex, sizeof(Type*) * nt);
            else {
                if (e->nargs > 32) cfail(c, e->line, "too many arguments");
                if (!have) {
                    for (int i = 0; i < e->nargs; i++) {
                        Expr* a = e->args[i];
                        at[i] = a->k == E_OUT ? (a->prefix ? (a->tn ? resolve_typenode(c, a->tn, 0) : NULL) : peek_type(c, a->a))
                              : a->k == E_LAMBDA || (a->k == E_DEFAULT && !a->tn) || is_method_group(c, a) ? NULL : peek_type(c, a);
                    }
                    have = 1;
                }
                int ok = 1;
                for (int i = 0; i < e->nargs && ok; i++) ok = unify(c, d, d->params[i].tn, at[i], b);
                if (ok) ok = infer_lambdas(c, ti, e, b);
                for (int q = 0; q < d->ntp && ok; q++) ok = b[q] != NULL;
                if (!ok) {
                    int len = snprintf(gen_why, sizeof gen_why, "the type argument%s of '%.*s' cannot be inferred from (",
                                       d->ntp == 1 ? "" : "s", d->nlen, d->name);
                    for (int i = 0; i < e->nargs && len < 160; i++)
                        len += snprintf(gen_why + len, sizeof gen_why - len, "%s%s", i ? ", " : "", at[i] ? type_name(c, at[i]) : e->args[i]->k == E_LAMBDA ? "lambda" : "?");
                    len += snprintf(gen_why + len, sizeof gen_why - len, "); write %s: %.*s<", d->ntp == 1 ? "it" : "them", d->nlen, d->name);
                    for (int q = 0; q < d->ntp && len < 220; q++)
                        len += snprintf(gen_why + len, sizeof gen_why - len, "%s%s", q ? ", " : "", b[q] ? type_name(c, b[q]) : "int");
                    snprintf(gen_why + len, sizeof gen_why - len, ">(...)");
                    continue;
                }
            }
            if (d->tpc) {                                   /* where T : ...: a candidate only if they fit */
                CMethod tmp; memset(&tmp, 0, sizeof tmp);
                tmp.decl = d; tmp.targs = b;
                CMethod* sgm = c->gm; int sscope = c->scope;
                c->gm = &tmp; c->scope = c->gtmpls[ti].owner;
                const char* bad = NULL; int q = 0; char why2[200];
                for (; q < d->ntp && !bad; q++) bad = cons_fail(c, b[q], &d->tpc[q], why2, sizeof why2);
                c->gm = sgm; c->scope = sscope;
                if (bad) {
                    q--;
                    snprintf(gen_why, sizeof gen_why, "'%s' cannot be used as '%.*s' in '%.*s<...>': %s", type_name(c, b[q]),
                             d->tpl[q], d->tps[q], d->nlen, d->name, bad);
                    if (*why < 4) *why = 4;
                    continue;
                }
            }
            if (k < max) out[k++] = make_cand(c, ti, b);
        }
    return k;
}

/* the error when no method fits a call and the only methods with its name are generic (why from gen_cands) */
void gen_fail(C* c, Expr* e, const char* cname, int clen, const char* n, int l, int why) {
    Expr* f = e->a;
    if (why == 1) cfail(c, e->line, "no generic method '%.*s.%.*s' takes %d type argument%s", clen, cname, l, n, f->ntargs, f->ntargs == 1 ? "" : "s");
    if (why == 2) cfail(c, e->line, "no version of '%.*s.%.*s' takes %d argument%s", clen, cname, l, n, e->nargs, e->nargs == 1 ? "" : "s");
    cfail(c, e->line, "%s", gen_why);
}

CMethod* gen_instance(C* c, CMethod* cand) {
    if (!cand->gen) return cand;
    MethodDecl* md = cand->decl;
    for (int i = 0; i < c->ngi; i++) {
        CMethod* g = c->ginst[i];
        if (g->gen != cand->gen) continue;
        int same = 1;
        for (int q = 0; q < md->ntp && same; q++) same = g->targs[q] == cand->targs[q];
        if (same) return g;
    }
    if (c->ngi >= MAX_GINST) {
        c->gm = NULL;                           /* the name of the instance it is in says nothing more */
        cfail(c, c->line, "too many generic methods made (%d); does '%.*s' call itself with ever bigger type arguments?", MAX_GINST, md->nlen, md->name);
    }
    if (cand->isIter && cand->ret->k != T_CORO && cand->ret->k != T_SEQ && cand->ret->k != T_ITER)
        cfail(c, md->line, "'%.*s' uses 'yield', so it must return IEnumerable<T>, IEnumerator<T> or IEnumerator", md->nlen, md->name);
    char buf[160]; int len = snprintf(buf, sizeof buf, "%.*s", md->nlen, md->name);
    for (int q = 0; q < md->ntp && len < (int)sizeof buf; q++)
        len += snprintf(buf + len, sizeof buf - len, "%s%s", q ? ", " : "<", type_name(c, cand->targs[q]));
    if (len < (int)sizeof buf) len += snprintf(buf + len, sizeof buf - len, ">");
    if (len >= (int)sizeof buf) len = (int)sizeof buf - 1;
    char* name = (char*)arena_alloc(&c->A, (size_t)len + 1);
    memcpy(name, buf, (size_t)len + 1);
    cand->name = name; cand->nlen = len;
    cand->func = new_func(c, c->line);
    c->P->funcs[cand->func].isIter = (uint8_t)cand->isIter;
    CMethod* sgm = c->gm; int sscope = c->scope;
    c->gm = cand; c->scope = cand->owner;
    cand->roParams = !cand->isIter ? ro_params(c, md) : 0;
    c->gm = sgm; c->scope = sscope;
    c->ginst = (CMethod**)arena_grow(&c->A, c->ginst, c->ngi, &c->gicap, sizeof(CMethod*));
    c->ginst[c->ngi++] = cand;
    return cand;
}

void compile_generic_methods(C* c) {
    for (int i = 0; i < c->ngi; i++) {          /* c->ngi grows while the instances need others */
        c->gm = c->ginst[i];
        compile_method(c, c->gm->owner, c->gm);
        c->gm = NULL;
    }
}

/* ================= constraints: where T : class, struct, new(), IFoo, Base, U =================
 * Checked for each set of type arguments: a class instance once its classes are collected (check_class_constraints),
 * a generic method when a call picks it (gen_cands). The constraint types are resolved where T means its argument
 * (the caller sets c->gm / c->scope). */

/* the instance of generic class template 'name<args>' with these resolved arguments, or -1 (not made: not used) */
static int find_inst(C* c, TypeNode* tn, Type** a) {
    int bl; const char* bn = last_part(tn->name, tn->nlen, &bl);
    for (int i = 0; i < c->nclasses; i++) {
        CClass* k = &c->classes[i];
        ClassDecl* t = k->decl->tmpl;
        if (!t || !k->targs || t->ntp != tn->nargs || !nameeq(t->name, t->nlen, bn, bl)) continue;
        int same = 1;
        for (int q = 0; q < tn->nargs && same; q++) same = k->targs[q] == a[q];
        if (same) return i;
    }
    return -1;
}

static int is_value_type(Type* t) {
    return type_isnum(t) || t->k == T_BOOL || t->k == T_CHAR || t->k == T_ENUM || t->k == T_STRUCT || t->k == T_KVP;
}

/* a built-in type that compares and equals itself: int, float, string, char, bool, enums, byte... */
static int builtin_comparable(Type* t) {
    return type_isnum(t) || t->k == T_STRING || t->k == T_CHAR || t->k == T_BOOL || t->k == T_ENUM;
}

/* does type argument at satisfy constraint tn? */
static int cons_type_ok(C* c, Type* at, TypeNode* tn) {
    if (!tn->nargs) {
        Type* ct = resolve_typenode(c, tn, 0);          /* a class, an interface or another type parameter (U) */
        if (ct == at) return 1;
        if (ct->k == T_CLASS && at->isa && (at->k == T_CLASS || at->k == T_STRUCT)) return at->isa[ct->cls];
        return assignable(at, ct);
    }
    Type* a[16];
    if (tn->nargs > 16) cfail(c, tn->line, "too many type arguments");
    for (int i = 0; i < tn->nargs; i++) a[i] = resolve_typenode(c, tn->args[i], 0);
    int bl; const char* bn = last_part(tn->name, tn->nlen, &bl);
    if (tn->nargs == 1 && a[0] == at && builtin_comparable(at) &&
        ((bl == 11 && !memcmp(bn, "IComparable", 11)) || (bl == 10 && !memcmp(bn, "IEquatable", 10)))) return 1;
    int ci = find_inst(c, tn, a);
    if (ci < 0 || !at->isa || (at->k != T_CLASS && at->k != T_STRUCT)) return 0;
    return at->isa[ci];
}

/* a parameterless constructor anyone may call (or none written: the default one) */
static int has_new(C* c, Type* at) {
    if (is_value_type(at) || at->k == T_LIST || at->k == T_DICT) return 1;
    if (at->k != T_CLASS) return 0;
    CClass* k = &c->classes[at->cls];
    if (k->isAbstract || k->isInterface || k->decl->isStatic) return 0;
    for (int i = 0; i < k->nctors; i++)
        if (k->ctors[i].np == 0) return k->ctors[i].decl ? (k->ctors[i].decl->access == AC_PUBLIC || k->ctors[i].decl->access == AC_INTERNAL) : 1;
    return k->nctors == 0;
}

/* NULL: at satisfies k, else what it misses (in buf) */
static const char* cons_fail(C* c, Type* at, TpCons* k, char* buf, int cap) {
    if (!k || !k->line) return NULL;
    const char* tn = type_name(c, at);
    if ((k->flags & TC_CLASS) && !(type_isref(at) && at->k != T_NULL)) { snprintf(buf, cap, "%s is not a reference type (where ...: class)", tn); return buf; }
    if ((k->flags & (TC_STRUCT | TC_UNMANAGED)) && !is_value_type(at)) { snprintf(buf, cap, "%s is not a value type (where ...: struct)", tn); return buf; }
    if ((k->flags & TC_NEW) && at->k == T_CLASS && (c->classes[at->cls].isAbstract || c->classes[at->cls].isInterface)) {
        snprintf(buf, cap, "%s is %s, so 'new' cannot make it (where ...: new())", tn, c->classes[at->cls].isInterface ? "an interface" : "abstract");
        return buf;
    }
    if ((k->flags & TC_NEW) && !has_new(c, at)) {
        snprintf(buf, cap, "%s has no public constructor without parameters (where ...: new())", tn); return buf;
    }
    for (int i = 0; i < k->ntypes; i++)
        if (!cons_type_ok(c, at, k->types[i])) {
            TypeNode* ct = k->types[i];
            int bl; const char* bn = last_part(ct->name, ct->nlen, &bl);
            int len = snprintf(buf, cap, "%s is not %.*s", tn, bl, bn);
            for (int q = 0; q < ct->nargs && len < cap - 40; q++)
                len += snprintf(buf + len, cap - len, "%s%s", q ? ", " : "<", type_name(c, resolve_typenode(c, ct->args[q], 0)));
            if (ct->nargs && len < cap - 2) snprintf(buf + len, cap - len, ">");
            return buf;
        }
    return NULL;
}

void check_class_constraints(C* c) {
    for (int i = 0; i < c->nclasses; i++) {
        CClass* k = &c->classes[i];
        ClassDecl* d = k->decl;
        if (!d->tmpl || !d->tpc || !k->targs) continue;
        int scope = c->scope; c->scope = i;
        for (int q = 0; q < d->ntp; q++) {
            char why[200];
            if (cons_fail(c, k->targs[q], &d->tpc[q], why, sizeof why)) {
                int bl; const char* bn = last_part(d->tmpl->name, d->tmpl->nlen, &bl);
                cfail(c, d->useLine, "'%s' cannot be used as '%.*s' in '%.*s<...>': %s", type_name(c, k->targs[q]),
                      d->tpl[q], d->tps[q], bl, bn, why);
            }
        }
        c->scope = scope;
    }
}

/* the constraint of type parameter tn where the code is (a generic method's first, then its class's), or NULL */
TpCons* tp_cons(C* c, TypeNode* tn) {
    if (tn->base != TK_IDENT || tn->nargs) return NULL;
    if (c->gm)
        for (int i = 0; i < c->gm->decl->ntp; i++)
            if (nameeq(c->gm->decl->tps[i], c->gm->decl->tpl[i], tn->name, tn->nlen)) return c->gm->decl->tpc ? &c->gm->decl->tpc[i] : NULL;
    if (c->scope < 0 || c->scope >= c->nclasses || !c->classes[c->scope].targs) return NULL;
    ClassDecl* d = c->classes[c->scope].decl;
    for (int i = 0; i < d->ntp; i++)
        if (nameeq(d->tps[i], d->tpl[i], tn->name, tn->nlen)) return d->tpc ? &d->tpc[i] : NULL;
    return NULL;
}

/* is tn a type parameter where the code is? */
int is_tparam(C* c, TypeNode* tn) {
    if (tn->base != TK_IDENT || tn->nargs) return 0;
    if (c->gm)
        for (int i = 0; i < c->gm->decl->ntp; i++)
            if (nameeq(c->gm->decl->tps[i], c->gm->decl->tpl[i], tn->name, tn->nlen)) return 1;
    return type_param(c, tn) != NULL;
}
