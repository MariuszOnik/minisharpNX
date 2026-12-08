/* MiniSharp - inside of the compiler: compiler state and the functions its files share.
 * Only the comp_*.c files and compiler.c include it. */
#ifndef MS_COMPILER_H
#define MS_COMPILER_H

#include "vm.h"
#include "ast.h"
#include "msjmp.h"          /* setjmp without the SEH unwind on 64-bit MinGW */

typedef struct Type Type;
struct Type {
    int k; int cls;
    Type* elem;                     /* T[] / List<T>: element; Dictionary and KeyValuePair: value type */
    Type* key;                      /* Dictionary and KeyValuePair: key type */
    Type* arr; Type* list;          /* cached T[] and List<T> */
    Type* arr2; int rank;           /* cached T[,]; rank 2 for a T[,] (T_ARRAY), else 0 */
    Type* kvp; Type* next;          /* Dictionary: its KeyValuePair type; next Dictionary type in C.dicts */
    uint8_t* isa;                   /* class / interface: isa[k] = 1 if it can be used as class k (itself, bases, interfaces) */
    Type** params; int np;          /* Func / Action: parameter types; elem = return type (void for Action) */
    Type* seq; Type* iter;          /* cached IEnumerable<T> and IEnumerator<T> (T_SEQ / T_ITER: elem = T) */
    Type* seqElem;                  /* a class that implements IEnumerable<X>: X (its GetEnumerator gives the items) */
    /* a tuple (int x, string): k = T_STRUCT, cls = a struct made by the compiler for these element types (fields Item1..,
       see comp_tuple.c), params / np = the element types, enames[i] / enlens[i] = element names (NULL: none) */
    int tup;
    const char** enames; int* enlens;
};

extern Type tInfer;        /* the result type of a lambda whose result type is being inferred (peek_lambda) */
extern Type tVoid, tInt, tFloat, tBool, tString,
            tNull, tAny, tChar, tCoro, tObject, tByte, tSByte, tShort, tUShort, tLong, tDouble, tDoubleLit;

/* enum member: isStatic, slot unused, value = its number */
typedef struct { const char* name; int nlen; Type* type; int isStatic; int slot; FieldDecl* decl; int32_t value; int owner; } CField;
/* sel >= 0: virtual, abstract, override or interface method, called through the class's vtable[sel];
 * func < 0: abstract (no body). Constructors are CMethods too (in CClass.ctors). */
/* roParams: bit i set = struct parameter i is never changed by the method, so callers pass it without a copy */
typedef struct { const char* name; int nlen; int isStatic, isIter; Type* ret; Type** params; int np; int func, sel, owner; MethodDecl* decl; uint32_t roParams;
                 uint32_t refs, outs;   /* bit i: parameter i is 'ref' / 'out' (gets a cell) */
                 int nreq; struct Expr** defs;   /* nreq: parameters without a default value; defs[i]: a literal or NULL */
                 int gen; Type** targs; } CMethod;   /* an instance of generic method template C.gtmpls[gen - 1] (0: not generic)
                                                        with these type arguments (T of decl->tps[i] is targs[i]) */
/* a generic method 'T Max<T>(...)' of class owner (a template: never compiled itself, see comp_generic.c) */
typedef struct { MethodDecl* decl; int owner; } GTmpl;
/* property: its get_X / set_X methods (NULL if it has none); backing: the hidden field of { get; set; } */
typedef struct { const char* name; int nlen; Type* type; int isStatic, owner; CMethod *get, *set; CField* backing; PropDecl* decl; } CProp;
typedef struct {
    const char* name; int nlen; Type* type;
    CField* fields; int nf; int ninst;          /* own fields; ninst counts the inherited ones too */
    CMethod* methods; int nm;                   /* own methods */
    CMethod* ctors; int nctors;                 /* constructors (one without parameters is made when there is none) */
    CProp* props; int nprops;                   /* own properties */
    ClassDecl* decl;
    int base;                                   /* base class or -1 */
    int* ifaces; int nifaces;                   /* interfaces listed after ':' (for an interface: the ones it extends) */
    int isInterface, isAbstract, isEnum, isStruct, state;   /* state: hierarchy walk (0 new, 1 visiting, 2 done) */
    int* vtable;                                /* [nsel]: function, -1 not there, -2 abstract */
    Type** targs;                               /* an instance of a generic class (decl->tmpl): its type arguments */
} CClass;

/* depth: 0 for the method, 1 inside a lambda, 2 in a lambda inside that...
 * boxed: a lambda uses it, so the slot holds a cell (ObjCell) with the value */
typedef struct { const char* name; int nlen; Type* type; int slot; int depth, boxed, refMode, readOnly; } Local;   /* refMode: PM_* of a parameter; readOnly: the variable of a foreach */

/* the lambda being compiled: the cells it captures from the functions around it */
typedef struct LamCtx {
    int depth;
    struct { int li, from; } ups[64];   /* li: index in C.locals; from: upvalue of the parent lambda, or -1 = parent's local */
    int nup;
    struct LamCtx* parent;
} LamCtx;
typedef struct { const char* n; int l; } Name;
typedef struct { Name* v; int n, cap; } NameList;

/* a try block with 'finally' being compiled: the finally code is placed once, after the catches; every way out of
   the block (its end, return, break, continue) stores where to go on in finSlot and jumps there (OP_JIND at its end) */
typedef struct TryCtx {
    struct TryCtx* prev;
    int finSlot;
    int jumps[128], nj;             /* jumps to the finally code, patched when it is placed */
} TryCtx;

typedef struct Loop {
    struct TryCtx* tryc;            /* the try blocks around the loop: break / continue leave the ones inside it */
    int inFinally;                  /* C.inFinally where the loop is */
    int isSwitch;                   /* 'break' leaves a switch too, 'continue' skips past it */
    int breaks[128], nb;
    int conts[128], nc;
    int contTarget;                 /* >= 0: continue jumps straight back here */
    struct Loop* prev;
} Loop;

typedef struct {
    ParseCtx pc; Arena A; jmp_buf jb;
    Program* P;
    CClass* classes; int nclasses;
    int cur, curStatic, isCtor, isIter;
    int scope;                      /* class whose namespace and 'using' decide what a class name means (-1: global) */
    Type* retType;
    Func* fn; int line;
    Local locals[256]; int nlocals; int nextSlot;
    Loop* loop;
    int lastOp, lastLabel;
    int prevOp, prevOp2;            /* the two instructions before lastOp (for superinstructions), -1 unknown */
    Type* dicts;                    /* every Dictionary<K,V> type made so far */
    int* order;                     /* classes with every base before the classes that derive from it */
    CMethod** sels; int nsel, capsel;   /* the method that introduced each virtual selector */
    int toStringSel;                /* selector of 'override string ToString()', or -1 */
    int equalsSel, hashSel;         /* selectors of 'override bool Equals(object)' / 'override int GetHashCode()', or -1 */
    Type* funcs;                    /* every Func / Action type made so far */
    int fdepth; LamCtx* lam;        /* lambda nesting while compiling a method */
    NameList caps;                  /* names that lambdas in this method use from outside themselves */
    int lastBoxed;                  /* the local declare_local just made is boxed */
    int assignUnused;               /* the E_ASSIGN being compiled is a statement on its own */
    Type* stackType;                /* type of the E_STACK value (a?.b) */
    /* try / catch / finally being compiled */
    TryCtx* tryc;                   /* innermost try block with 'finally' around the code */
    int catchSlot;                  /* 1 + the slot of the exception of the catch around the code ('throw;'), 0 none */
    int inFinally;                  /* inside a finally block (return / break / continue cannot leave it) */
    int tryNest;                    /* inside a try statement (its block, a catch or the finally): no 'yield' there */
    /* REPL: variables declared at the top of Repl.Main's body become static fields */
    Stmt* replBody;
    Local replVars[64]; int nreplVars;          /* slot = static slot; seen only in class replCls (Repl) */
    int replCls;
    char* replDecls; int replDeclsCap;          /* "static int x; " for each of them */
    int replPrint;                              /* native Console.WriteLine(x) */
    struct ClassDecl** tmpls; int ntmpl;        /* generic classes (templates, not compiled themselves) */
    /* generic methods: templates, the instances made so far (compiled after the other methods, in this order) */
    GTmpl* gtmpls; int ngt, gtcap;
    CMethod** ginst; int ngi, gicap;
    CMethod* gm;                                /* the generic method instance whose T is being resolved (NULL: none) */
    Type* inferRet;                             /* the result type of a lambda being inferred (see peek_lambda), NULL: none yet */
    /* tuples (comp_tuple.c): every tuple type made so far (named ones too); the structs made for them are classes
       nclasses .. nclasses + ntupcls - 1 (c->classes has room for TUPLE_CLASSES more; P->classes gets them at the end) */
    Type** tuples; int ntup, tupcap;
    int ntupcls;
} C;
#define TUPLE_CLASSES 256

/* what a name resolves to (resolve_name) */
enum { R_NONE, R_LOCAL, R_FIELD, R_STATIC, R_CLASS, R_BUILTIN, R_METHOD, R_CELL /* boxed local */, R_UPVAL /* captured by this lambda */,
       R_PROP };
typedef struct { int k; int idx; Type* type; CProp* prop; CField* field; } Res;

void cfail(C* c, int line, const char* fmt, ...) __attribute__((noreturn));

/* types, emission, lookups, locals (comp_types.c) */
int nameeq(const char* a, int al, const char* b, int bl);
int namecs(const char* a, int al, const char* s);
int rt_type_id(C* c, Type* t);                  /* index of t in Program.types (RtType: full types for the JSON serializer) */
Type* array_of(C* c, Type* t);
Type* array2_of(C* c, Type* t);                 /* T[,] (rank 2) */
Type* func_of(C* c, Type** ps, int np, Type* ret);
Type* list_of(C* c, Type* t);
Type* seq_of(C* c, Type* t);                    /* IEnumerable<t> */
Type* iter_of(C* c, Type* t);                   /* IEnumerator<t> */
Type* seq_elem(Type* t);                        /* the item type when t can be used as an IEnumerable<X> (X), else NULL */
const char* type_name(C* c, Type* t);
int type_isint(Type* t);
int type_small(Type* t);           /* byte, sbyte, short, ushort: an int at run time with a smaller range */
int small_min(Type* t);
int small_max(Type* t);
Type* small_type_named(const char* n, int l);   /* "byte" -> &tByte..., else NULL */
void emit_narrow(C* c, Type* t);   /* int on the stack -> t's range, as an unchecked cast in C# ((byte)300 == 44) */
int type_isnum(Type* t);
int type_isobj(Type* t);
int type_isref(Type* t);
int assignable(Type* from, Type* to);
Type* code_type(C* c, int k);
Value default_value(Type* t);
int default_kind(Type* t);
void emit1(C* c, int32_t v);
void emit_op(C* c, int o);
void emit_op1(C* c, int o, int a);
void emit_op2(C* c, int o, int a, int b);
int emit_jump(C* c, int o);
void patch_jump(C* c, int pos);
void emit_jump_back(C* c, int o, int target);
int code_label(C* c);
void emit_pop(C* c);
void emit_fconst(C* c, float v);
void emit_dconst(C* c, double v);
void emit_lconst(C* c, int64_t v);
int num_rank(Type* t);
Type* rank_type(int r);
Type* plain_type(Type* t);
void emit_conv(C* c, int from, int to, int depth);
int add_string(C* c, const char* s, int len);
void push_default(C* c, Type* t);
CField* find_field(C* c, int cls, const char* n, int l);
CMethod* find_method(C* c, int cls, const char* n, int l);
CProp* find_prop(C* c, int cls, const char* n, int l);
int can_access(C* c, int owner, int access);
void check_access(C* c, int owner, int access, const char* n, int l, int line);
CField* use_field(C* c, CField* f, int line);
int method_access(CMethod* m);
int class_in(C* c, int i, const char* ns, int nsl, const char* n, int l);
int find_class(C* c, const char* n0, int l0);
const char* class_hint(C* c, const char* n, int l);
int is_builtin_class(const char* n, int l);
void builtin_fallback(C* c, Res* r, const char* cls, int clen, const char* m, int ml);
int find_local(C* c, const char* n, int l);
void check_writable_local(C* c, const char* n, int l, int line);   /* error for the variable of a foreach */
Res resolve_name(C* c, const char* n, int l);
void fold_ns(C* c, Expr* m);
int declare_local(C* c, const char* n, int l, Type* t, int line);
void init_local(C* c, int slot, int boxed);
void box_params(C* c);
int alloc_temp(C* c);
Type* resolve_typenode(C* c, TypeNode* tn, int extraDims);
int enum_of(C* c, Expr* e);
int is_const_field(CField* f);
void check_out_params(C* c, MethodDecl* d);
void args_for_m(C* c, Expr* e, CMethod* m, const char* what, uint32_t ro);

/* generic classes (comp_generic.c, comp_types.c) */
void make_generics(C* c, ProgramAST* ast);      /* adds a class for every Name<args> the program uses */
int generic_class(C* c, TypeNode* tn);          /* the class of Name<args>, or of T bound to a class; -1: tn is neither */
Type* type_param(C* c, TypeNode* tn);           /* the argument that type parameter tn means here, or NULL */
/* generic methods (comp_generic.c) */
void add_gmethod(C* c, int cls, MethodDecl* md);    /* collect: a template */
int gen_cands(C* c, int cls, const char* n, int l, Expr* e, CMethod** out, int k, int max, int* why);   /* fitting templates, as instance candidates */
void gen_fail(C* c, Expr* e, const char* cname, int clen, const char* n, int l, int why) __attribute__((noreturn));
CMethod* gen_instance(C* c, CMethod* cand);         /* the instance for a picked candidate (made and queued if new) */
void compile_generic_methods(C* c);                 /* compiles the queued instances (and the ones they need) */
void check_class_constraints(C* c);                 /* 'where' of every generic class instance (after collect) */
TpCons* tp_cons(C* c, TypeNode* tn);                /* the constraints of type parameter tn here, or NULL */
int is_tparam(C* c, TypeNode* tn);                  /* tn is a type parameter here */
/* tuples (comp_tuple.c) */
Type* tuple_of(C* c, Type** el, int n, const char** names, const int* nlens, int line);
Type* resolve_tuple(C* c, TypeNode* tn);
const char* tuple_type_name(C* c, Type* t, char* b, int n);
Type* tuple_member(C* c, Type* t, const char* n, int l, int* slot);   /* element by name or ItemN; NULL: none */
void tuple_no_member(C* c, Type* t, const char* n, int l, int line) __attribute__((noreturn));
void tuple_convert(C* c, Type* from, Type* to, int line);             /* (int, int) -> (long, double) */
Type* compile_tuple(C* c, Expr* e, Type* target);                      /* (a, b); target: its type, or NULL */
Type* tuple_compare(C* c, int tok, Type* lt, Type* rt, int line);     /* == / != of two tuples on the stack */
void finish_tuples(C* c);                                              /* run-time classes and ToString, at the end */
/* compiler.c */
int new_func(C* c, int line);                       /* a new function slot in P->funcs (grows it) */
uint32_t ro_params(C* c, MethodDecl* md);
void resolve_defaults(C* c, CMethod* m);
void compile_method(C* c, int cls, CMethod* m);

/* expressions (comp_expr.c) */
void coerce(C* c, Type* from, Type* to, int line, const char* what);
Type* peek_type(C* c, Expr* e);
Type* peek_lambda(C* c, Expr* lam, Type** ps, int np);   /* the result type of lambda lam with these parameter types, or NULL */
Type* try_peek_lambda(C* c, Expr* lam, Type** ps, int np, int* failed);   /* the same; *failed: it does not compile with them */
void infer_ret(C* c, Type* t);                  /* one more result of the lambda being inferred */
void emit_tostr(C* c, Type* t, int depth, int line);
void emit_obj_test(C* c, Type* to, int mode, int line);     /* 'object' -> 'to' at run time: 0 is, 1 as, 2 cast */
Type* compare_op(C* c, int tok, Type* lt, Type* rt, int line);
void need_bool(C* c, Type* t, int line, const char* what);
void emit_get(C* c, CProp* pp, int virt, int line);
void copy_struct(C* c, Expr* e, Type* t);
Type* compile_expr(C* c, Expr* e);
void emit_get_enumerator(C* c, Type* cls, int line);   /* object of a class with GetEnumerator() -> its IEnumerator<T> */

/* calls and overloads (comp_call.c) */
void args_for(C* c, Expr* e, Type** params, int np, const char* what);
void args_for_ro(C* c, Expr* e, Type** params, int np, const char* what, uint32_t ro);
int same_params(CMethod* a, CMethod* b);
int is_method_group(C* c, Expr* e);             /* e names a method used as a value (a delegate) */
int method_cands(C* c, int cls, const char* n, int l, CMethod** out, int k, int max);
CMethod* conv_op(C* c, Type* from, Type* to, int expl, int line);      /* implicit/explicit operator from -> to, or NULL */
void emit_conv_op(C* c, CMethod* m, Type* from, Type* to, int line);
int accessible_cands(C* c, CMethod** cand, int k, int line);
CMethod* pick_overload(C* c, CMethod** cand, int n, Expr* e, const char* what);
Type* compile_call(C* c, Expr* e);

/* lambdas (comp_lambda.c) */
void scan_captures(C* c, Stmt* body, Expr* extra);
void expr_to(C* c, Expr* e, Type* t, int line, const char* what);
int small_const(Type* t, Expr* e); /* an int literal in t's range: becomes t without a cast (byte b = 200;), as in C# */
void expr_or_throw(C* c, Expr* e, Type* t, int line, const char* what);   /* expr_to, or 'throw x' in its place */

/* patterns (comp_pattern.c) */
void compile_match(C* c, Expr* pat, Type* vt, int slot);   /* bool: does the value in slot match (with its 'when') */
Type* compile_is(C* c, Expr* e);
Type* compile_switch_expr(C* c, Expr* e);

/* statements (comp_stmt.c) */
void expr_stmt(C* c, Expr* e);
void compile_stmt(C* c, Stmt* s);
int exception_class(C* c);              /* the class Exception (lib/exception.c), -1 if there is none */
void need_exception(C* c, Type* t, int line, const char* what);   /* t is null or a class derived from Exception */
void compile_throw(C* c, Expr* ex, int line);   /* throw ex (E_THROW's a, S_THROW's e) */
int stmt_can_end(Stmt* s);              /* the end of s can be reached (a method with a result must not get there) */

#endif
