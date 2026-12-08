/* MiniSharp - tokens, AST and arena allocator (internal to the compiler). */
#ifndef MS_AST_H
#define MS_AST_H

#include <stdint.h>
#include "msjmp.h"          /* setjmp without the SEH unwind on 64-bit MinGW */
#include <stddef.h>

/* ---------- arena ---------- */
typedef struct ArenaBlock { struct ArenaBlock* next; size_t used, cap; char data[]; } ArenaBlock;
typedef struct { ArenaBlock* head; } Arena;
void* arena_alloc(Arena* a, size_t n);
void arena_free(Arena* a);
void* arena_grow(Arena* a, void* old, int n, int* cap, size_t sz);

/* ---------- tokens ---------- */
enum {
    TK_EOF, TK_IDENT, TK_INT, TK_FLOAT, TK_STRING,
    TK_CLASS, TK_STATIC, TK_VOID, TK_KINT, TK_KFLOAT, TK_KBOOL, TK_KSTRING, TK_VAR,
    TK_IF, TK_ELSE, TK_WHILE, TK_FOR, TK_RETURN, TK_NEW, TK_TRUE, TK_FALSE, TK_NULL,
    TK_BREAK, TK_CONTINUE, TK_THIS, TK_PUBLIC, TK_PRIVATE, TK_USING, TK_NAMESPACE, TK_DO, TK_CONST, TK_READONLY,
    TK_LPAREN, TK_RPAREN, TK_LBRACE, TK_RBRACE, TK_LBRACK, TK_RBRACK,
    TK_SEMI, TK_COMMA, TK_DOT, TK_QUESTION, TK_COLON,
    TK_PLUS, TK_MINUS, TK_STAR, TK_SLASH, TK_PERCENT, TK_BANG,
    TK_ASSIGN, TK_PLUSEQ, TK_MINUSEQ, TK_STAREQ, TK_SLASHEQ, TK_PERCENTEQ,
    TK_EQ, TK_NE, TK_LT, TK_LE, TK_GT, TK_GE, TK_AND, TK_OR, TK_INC, TK_DEC,
    TK_CHAR, TK_KCHAR, TK_FOREACH, TK_IN, TK_SWITCH, TK_CASE, TK_DEFAULT,
    TK_AMP, TK_PIPE, TK_CARET, TK_TILDE, TK_SHL, TK_AMPEQ, TK_PIPEEQ, TK_CARETEQ, TK_SHLEQ,
    TK_SHR, TK_SHREQ,                   /* never made by the lexer: the parser joins '>' '>' (see optok) */
    TK_OUT,
    TK_ABSTRACT, TK_VIRTUAL, TK_OVERRIDE, TK_SEALED, TK_INTERFACE, TK_BASE, TK_IS, TK_AS,
    TK_ARROW,                           /* => */
    TK_QDOT, TK_QQ,                     /* ?. ?? */
    TK_ENUM, TK_STRUCT,
    TK_INTERP,                          /* $"...{x}...": the whole literal; the parser lexes the holes again */
    TK_FILESEP,                         /* byte 0x1C that project.c puts between files: 'using' ends there */
    TK_PROTECTED, TK_INTERNAL, TK_REF,
    TK_TRY, TK_CATCH, TK_FINALLY, TK_THROW,
    TK_KBYTE, TK_KSBYTE, TK_KSHORT, TK_KUSHORT,
    TK_KLONG, TK_KDOUBLE, TK_LONG          /* TK_LONG: a long literal (lval) */
};

/* TK_FLOAT: ival = its suffix (0 none: a double, 'f', 'd') */
typedef struct { int kind; const char* start; int len; int line; int32_t ival; double fval; int64_t lval; } Token;

/* ---------- AST ---------- */
typedef struct TypeNode {
    int base; const char* name; int nlen; int dims; int line;
    int rect;                           /* the (only) array level is rectangular: T[,] (then dims == 1) */
    struct TypeNode *arg, *arg2;        /* List<arg>, Dictionary<arg, arg2> */
    struct TypeNode** args; int nargs;  /* all type arguments: Func<int, int, bool> */
    /* a tuple type (int x, string): base = TK_LPAREN, args = the element types, enames[i] / enlens[i] = the element's
       name (NULL / 0 when not written) */
    const char** enames; int* enlens;
} TypeNode;

enum {
    E_INT, E_FLOAT, E_BOOL, E_STRING, E_NULL, E_NAME, E_THIS,
    E_MEMBER, E_INDEX, E_CALL, E_NEW, E_NEWARR,
    E_UNARY, E_BINARY, E_LOGIC, E_ASSIGN, E_INCDEC, E_CAST, E_COND,
    E_CHAR, E_NEWLIST,              /* E_NEWLIST: tn = List<T> or Dictionary<K,V>, args = initializer items, a = capacity or NULL */
    E_PAIR,                         /* dictionary initializer item: {a, b}, or [a] = b when prefix is set */
    E_OUT,                          /* 'out x' (a = target) or 'out var x' / 'out T x' (prefix = 1, tn = type or NULL, name); op = 1: 'ref x' */
    E_BASE,                         /* 'base' (only as base.Member) */
    E_IS, E_AS,                     /* a is T [name] / a as T: tn = type (NULL: 'is null'), name = pattern variable; op = 1 for 'is not' */
    E_LAMBDA,                       /* params / nparams (tn NULL if not written), body (block) or a (expression) */
    E_COALESCE,                     /* a ?? b */
    E_STACK,                        /* compiler only: a value already on the stack (for a?.b) */
    E_INTERP,                       /* $"...": args = the parts in order; text pieces are E_STRING with prefix = 1 */
    E_SEQ,                          /* a, b: only in the first and the third part of 'for' (each part a statement) */
    E_THROW,                        /* 'throw a' as an expression: after '??', in '?:' and in '=> throw a' */
    E_DEFAULT,                      /* default(T) (tn = T), or 'default' alone (tn NULL: the type comes from where it goes) */
    E_PAT,                          /* a pattern (op = PK_*), after 'is', 'case' and in a switch expression's arm; c = its 'when' */
    E_SWITCH,                       /* a switch { pattern => value, ... }: args = E_PAIR arms (a = pattern, b = value) */
    E_LONG,                         /* a long literal: lval */
    E_OBJINIT,                      /* new X(...) { A = 1, B = 2 }: a = the E_NEW, args = E_ASSIGN items (a = E_NAME of the member) */
    E_TUPLE                         /* (a, b) or (x: 1, y: 2): args = the elements, enames[i] / enlens[i] = a written name (or
                                       NULL). On the left of '=' (deconstruction) an element can also declare a variable:
                                       E_OUT with op = 2, prefix = 1, tn (NULL: var) and name, as in (int a, var b) = t; */
};
/* E_FLOAT: op = the suffix: 0 none (a double that may also go into a float: float x = 0.5;), 'f' float, 'd' double */
/* patterns: PK_CONST a = the value; PK_REL ival = TK_LT / TK_LE / TK_GT / TK_GE, a = the value; PK_TYPE tn [name];
   PK_NAME tn and a: a name that is a type (Boss) or a constant (Dir.Up), the compiler decides; PK_VAR name;
   PK_DISCARD _; PK_AND / PK_OR a, b; PK_NOT a; PK_PROPS [tn] { args: E_PAIR name = member, a = its pattern } [name] */
enum { PK_CONST, PK_REL, PK_TYPE, PK_NAME, PK_VAR, PK_DISCARD, PK_AND, PK_OR, PK_NOT, PK_PROPS };

typedef struct Expr Expr;
struct Expr {
    int k, line, op;
    int32_t ival; double fval; int64_t lval;
    const char* name; int nlen;     /* identifiers, member names, string literal text */
    Expr *a, *b, *c;
    Expr** args; int nargs;
    TypeNode* tn;
    int prefix;                     /* ++x vs x++ ; for E_NEWARR: 1 has initializer list, 2 written short (int[] t = { 1, 2 }); E_MEMBER: a?.name */
    struct Param* params; int nparams; struct Stmt* body;      /* E_LAMBDA */
    const char *s0, *s1;            /* source text [s0, s1) this node was parsed from (NULL: made up by the parser) */
    TypeNode** targs; int ntargs;   /* E_NAME / E_MEMBER called as a generic method with its type arguments: Max<int>(...) */
    const char** enames; int* enlens;   /* E_TUPLE: element names (see E_TUPLE) */
    const char* argName; int argNameLen;    /* an argument of a call written with a name: Ruch(dy: 1) (NULL: positional) */
};

enum { S_BLOCK, S_VAR, S_EXPR, S_IF, S_WHILE, S_DO, S_FOR, S_RETURN, S_BREAK, S_CONTINUE,
       S_FOREACH, S_SWITCH, S_CASE, S_YIELD, S_YIELDBREAK,   /* S_SWITCH: list = S_CASE sections; S_CASE: labels + list of statements */
       S_THROW,                     /* e = the exception, NULL for 'throw;' */
       S_TRY,                       /* body = try block, list = S_CATCH clauses, els = finally block (or NULL) */
       S_CATCH,                     /* tn = type (NULL: catch alone), name = variable (or NULL), e = 'when' filter, body */
       S_USING };                   /* using (init = S_VAR, or e = an expression) body; isDefault: 'using var x = e;' (body = the
                                       rest of the block). els = the same as the parser lowered it: { var x = e; try body
                                       finally { if (x != null) x.Dispose(); } } - the compiler compiles only els */

typedef struct Stmt Stmt;
struct Stmt {
    int k, line;
    Stmt** list; int n;
    TypeNode* tn;                   /* S_VAR: NULL means 'var' */
    const char* name; int nlen;
    Expr* e; Expr* step;
    Stmt *body, *els, *init;
    Expr** labels; int nlabels; int isDefault;
    const char *s0, *s1;            /* source text incl. ';' (NULL: made up by the parser, e.g. the body of '=> expr') */
};

/* def: 'int b = 10' (or NULL); mode: PM_REF 'ref int x', PM_OUT 'out int x' */
enum { PM_NONE, PM_REF, PM_OUT };
typedef struct Param { TypeNode* tn; const char* name; int nlen; struct Expr* def; int mode; int isParams; } Param;   /* isParams: 'params T[] xs' */
enum { MK_NONE, MK_VIRTUAL, MK_OVERRIDE, MK_ABSTRACT };
/* 'where T : class, IFoo, new()': the constraints of one type parameter (checked for each set of type arguments) */
enum { TC_CLASS = 1, TC_STRUCT = 2, TC_NEW = 4, TC_UNMANAGED = 8, TC_NOTNULL = 16 };
typedef struct TpCons { int flags, line; TypeNode** types; int ntypes; } TpCons;
/* access modifier of a member. AC_NONE (nothing written), AC_PUBLIC and AC_INTERNAL: every class may use it;
   AC_PRIVATE: only its own class; AC_PROTECTED: its class and the classes derived from it. */
enum { AC_NONE, AC_PUBLIC, AC_PRIVATE, AC_PROTECTED, AC_INTERNAL };
typedef struct {
    int line, isStatic, isCtor, isIter;     /* isIter: the body uses 'yield' */
    int kind;                               /* MK_*; interface methods are MK_ABSTRACT */
    int access;                             /* AC_* */
    TypeNode* ret; const char* name; int nlen;
    Param* params; int nparams;
    Stmt* body;                             /* NULL for abstract and interface methods */
    Expr* baseCall;                         /* constructor: ': base(args)' (or ': this(args)', see thisCall) as an E_CALL, or NULL */
    int thisCall;                           /* baseCall is ': this(args)': another constructor of the same class */
    int exprBody;                           /* written as '=> expr;' (body is a made-up block with one statement) */
    int opTok;                              /* 'operator +': its token (TK_PLUS...); name is then "operator +" */
    const char *s0, *s1;                    /* source text from the first modifier to the closing '}' or ';' */
    const char** tps; int* tpl; int ntp;    /* a generic method 'T Max<T>(...)': its type parameters */
    TpCons* tpc;                            /* NULL (no 'where'), or ntp constraints */
    int isExt;                              /* an extension method: 'this' before its first parameter */
    int indexer;                            /* made from 'this[...]': 1 its get_Item, 2 its set_Item (+4: written 'T this[int i] => expr;') */
    int propAccess;                         /* indexer: the access written before it (access = of this accessor) */
} MethodDecl;
enum { FA_IN = 1, FA_OUT = 2, FA_ORDER = 4, FA_FLAGS = 8,   /* attributes: [In] / [Out] on a field, [Order(n)] on a class, [Flags] on an enum */
       FA_JSONIGNORE = 16, FA_JSONINCLUDE = 32, FA_JSONNAME = 64 };   /* [JsonIgnore], [JsonInclude], [JsonPropertyName("x")] on a field or property */
#define FA_JSON (FA_JSONIGNORE | FA_JSONINCLUDE | FA_JSONNAME)
/* readOnly: 1 readonly, 2 const (both: cannot be assigned after the initializer). An enum member is a FieldDecl with tn = NULL (init = its value or NULL). */
typedef struct { int line, isStatic; TypeNode* tn; const char* name; int nlen; Expr* init; const char *s0, *s1; int attrs, readOnly, access;
                const char* jname; int jlen; } FieldDecl;   /* jname: [JsonPropertyName("x")] (a string literal with its quotes) */
/* A property. The compiler turns it into methods get_Name / set_Name (and a hidden field for { get; set; }). */
typedef struct {
    int line, isStatic, kind;               /* kind: MK_*; interface properties are MK_ABSTRACT */
    int access, getAccess, setAccess;       /* AC_*: of the property and of 'private set;' (AC_NONE: as the property) */
    TypeNode* tn; const char* name; int nlen;
    int hasGet, hasSet;
    Stmt *getBody, *setBody;                /* NULL: automatic ({ get; set; }) or abstract */
    int getExpr, setExpr;                   /* the accessor is 'get => expr;' (its body is a made-up block with one statement) */
    int arrow;                              /* the whole property is 'int X => expr;' (getBody made up, getExpr = 1) */
    Expr* init;                             /* '{ get; set; } = value;' */
    const char *s0, *s1;
    int attrs; const char* jname; int jlen; /* FA_JSON* and the name of [JsonPropertyName("x")], as in FieldDecl */
} PropDecl;
/* a namespace name with dots, e.g. "Lib.Monsters"; in a class's 'usings' an entry with alias = 'using G = Lib.Monsters;'
 * (G stands for the namespace or class s), without alias = 'using Lib.Monsters;' */
typedef struct { const char* s; int l; const char* alias; int alen; } NsName;
typedef struct ClassDecl {
    int line; const char* name; int nlen;
    NsName ns;                              /* namespace it is declared in (l = 0: the global one) */
    NsName* usings; int nusings;            /* 'using X;' in effect where it is declared (its file and namespace blocks) */
    int isAbstract, isInterface, isEnum, isStruct, isFlags;
    int isStatic;                           /* 'static class': no 'new', every member static */
    TypeNode** bases; int nbases;           /* ': Base, IFoo, IBar' (which one is the class is decided later) */
    FieldDecl* fields; int nfields;
    MethodDecl* methods; int nmethods;
    PropDecl* props; int nprops;
    const char *s0, *s1;                    /* source text from the first attribute or modifier to the closing '}' */
    int order;                              /* [Order(n)]: its Main/Update/Draw run before the ones of higher numbers (0 by default) */
    int fromSource;                         /* added by ms_register_source, not written in the program */
    /* generics: a template 'class Stack<T, U>' has ntp type parameters (tps[i] / tpl[i]: names). The compiler makes
       one class for each set of type arguments the program uses (an instance: name "Stack<int>", tmpl = the template,
       targs = the arguments as written, site = the class where they are written, whose names they use); the instance
       shares the template's members, and T in them means targs[i]. */
    const char** tps; int* tpl; int ntp;
    struct ClassDecl* tmpl; TypeNode** targs; int site;
    TpCons* tpc;                            /* NULL (no 'where'), or ntp constraints of the type parameters */
    int useLine;                            /* an instance: the line of the first Name<args> that made it */
} ClassDecl;
typedef struct { ClassDecl* classes; int nclasses; int nlambdas; } ProgramAST;

/* ---------- front end ---------- */
typedef struct {
    Arena* A;
    jmp_buf* jb;
    char* err; int errlen;
    /* Stack<int>.Count: the name 'Stack<int>' (an E_NAME whose text is the whole type) and its TypeNode */
    TypeNode** gnames; int ngnames, gcap;
} ParseCtx;

/* Both functions longjmp to ctx->jb on error, after writing ctx->err. */
Token* ms_lex(ParseCtx* ctx, const char* src, int* ntok);
ProgramAST* ms_parse(ParseCtx* ctx, Token* toks, int ntok);
/* name of the static method that 'operator <tok>' becomes ("operator +"; code cannot call it by name), or NULL */
const char* operator_method_name(int tok);
/* 'implicit operator T(S x)' / 'explicit operator T(S x)': MethodDecl.opTok and the method's name */
#define OPTOK_IMPLICIT (-1)
#define OPTOK_EXPLICIT (-2)
#define OP_IMPLICIT_NAME "operator implicit"
#define OP_EXPLICIT_NAME "operator explicit"

#endif
