/* MiniSharp - inside of the language: bytecode, Program and VM.
 * Only lang/ (compiler, VM, disassembler, REPL) and, for now, the built-in functions in lib/ include it. */
#ifndef MS_VM_H
#define MS_VM_H

#include "ms.h"

/* ---------- bytecode ---------- */
enum {
    OP_ICONST, OP_FCONST, OP_SCONST, OP_NULL, OP_TRUE, OP_FALSE,
    OP_POP, OP_DUP, OP_DUP2,
    OP_LOAD, OP_STORE, OP_STOREP,
    OP_GETSTATIC, OP_SETSTATIC, OP_GETFIELD, OP_SETFIELD, OP_GETELEM, OP_SETELEM,
    OP_IADD, OP_ISUB, OP_IMUL, OP_IDIV, OP_IMOD, OP_INEG,
    OP_FADD, OP_FSUB, OP_FMUL, OP_FDIV, OP_FMOD, OP_FNEG,
    OP_I2F, OP_F2I, OP_TOSTR, OP_CONCAT,
    OP_ILT, OP_ILE, OP_IGT, OP_IGE, OP_IEQ, OP_INE,
    OP_FLT, OP_FLE, OP_FGT, OP_FGE, OP_FEQ, OP_FNE,
    OP_SEQ, OP_SNE, OP_REQ, OP_RNE, OP_NOT,
    OP_JMP, OP_JZ, OP_JFALSE_KEEP, OP_JTRUE_KEEP,
    OP_CALL, OP_CALLN, OP_NULLCHK, OP_RET, OP_RETV,
    OP_NEW, OP_NEWARR, OP_ARRLEN, OP_STRLEN, OP_NORET,
    OP_IAND, OP_IOR, OP_IXOR, OP_ISHL, OP_ISHR, OP_INOT, OP_I2C, OP_C2I,
    OP_LIST,                            /* sub-op (L_*) follows */
    OP_CORO_NEW,                        /* func, argc: calling an iterator method makes a coroutine */
    OP_YIELD,                           /* Y_* kind */
    OP_CORO,                            /* C_* sub-op */
    OP_DICT,                            /* D_* sub-op, | default-value kind << 8 for D_TRYGET */
    OP_CALLV,                           /* selector, argc (with 'this'): virtual / interface call through the object's vtable */
    OP_ISINST,                          /* class, mode: 0 'is' (bool), 1 'as' (object or null), 2 cast (fails if not one) */
    OP_BOX, OP_GETCELL, OP_SETCELL,     /* value -> new cell; cell -> value; cell value -> value */
    OP_UPVAL,                           /* k: push captured cell k of the running lambda */
    OP_CLOSURE,                         /* kind (0 lambda / method, 1 static method, 2 virtual: idx = selector), idx, nup:
                                           self, cells... -> delegate */
    OP_CALLF,                           /* argc, hasResult: delegate, args... -> call it */
    OP_DELEG,                           /* 0 a += b, 1 a -= b */
    OP_JNULL, OP_JNULL_POP, OP_JNNULL,  /* offset: a?.b (null stays / is popped), a ?? b (non-null stays, null is popped) */
    OP_LISTF,                           /* LF_* | default-value kind << 8: list, delegate -> result */
    OP_COPY,                            /* struct -> a copy of it (struct fields copied too) */
    OP_NEWARR2,                         /* default-value kind: rows, cols -> new T[rows, cols] */
    OP_IDX2,                            /* array, i, j -> array, flat index (then GETELEM / SETELEM as usual) */
    OP_ARRDIM,                          /* rank: array, d -> GetLength(d) */
    /* superinstructions: made by the compiler from frequent sequences */
    OP_JNLT, OP_JNLE, OP_JNGT, OP_JNGE, OP_JNEQ, OP_JNNE,   /* offset: int compare + JZ (jump when the comparison is false) */
    OP_IADDK,                           /* k: ICONST k + IADD */
    OP_INCL,                            /* slot, k: LOAD slot + IADDK k + STOREP slot (i++, i += 2) */
    OP_GETFIELDL,                       /* slot, field: LOAD slot + GETFIELD field (this.x, obj.x) */
    OP_JIND,                            /* slot: jump to the code position in that local (end of a finally block) */
    OP_THROW,                           /* rethrow (0 throw, 1 'throw;' keeps where it was first thrown): exception -> */
    OP_ITER,                            /* IT_* sub-op: IEnumerable<T> / IEnumerator<T> */
    OP_LCONST, OP_DCONST,               /* lo, hi: a 64-bit constant (long, double) */
    OP_LOP, OP_DOP,                     /* NO_* sub-op on longs / doubles (a long's << and >> take an int count) */
    OP_CONV,                            /* from | to << 2 | depth << 4 (NK_*): number conversion of the value depth below the top */
    OP_OBJ                              /* OB_* sub-op, arg: what 'object' does (boxing an enum, Equals, GetHashCode) */
};
/* OP_OBJ: OB_BOXENUM arg = enum class: int -> a boxed enum (an instance of the enum class whose field 0 is the value, so
   object.ToString() gives the member's name); OB_EQUALS: a, b -> bool, object.Equals(a, b) with the Equals overrides
   of a's class; OB_DEFEQ: the same without overrides (base.Equals of a class without base: by reference, a struct field
   by field); OB_HASH / OB_DEFHASH: v -> GetHashCode() with / without overrides; OB_REFEQ: a, b -> ReferenceEquals */
enum { OB_BOXENUM, OB_EQUALS, OB_DEFEQ, OB_HASH, OB_DEFHASH, OB_REFEQ };
/* OP_ISINST with a class < 0: a built-in type, -1 - T_* (T_INT, T_STRING, T_LIST...): what 'object' holds is tested */
#define MS_ISINST_BUILTIN(k) (-1 - (k))
enum { NO_ADD, NO_SUB, NO_MUL, NO_DIV, NO_MOD, NO_NEG, NO_LT, NO_LE, NO_GT, NO_GE, NO_EQ, NO_NE,
       NO_AND, NO_OR, NO_XOR, NO_SHL, NO_SHR, NO_NOT };
enum { NK_INT, NK_LONG, NK_FLOAT, NK_DOUBLE };      /* number kinds, in the order C# widens them */
/* IT_BEGIN: sequence -> enumerator (GetEnumerator: a fresh copy of an iterator, an ObjIter over a list...);
   IT_NEXT: enumerator -> bool (MoveNext); IT_CUR: enumerator -> its Current */
enum { IT_BEGIN, IT_NEXT, IT_CUR };
/* Default-value kinds (OP_NEWARR, default(T) in OP_DICT / OP_LISTF): 0 null, 1 int, 2 float, 3 bool, 4 char, 6 long, 7 double,
   MS_KIND_BYTES (byte[]), MS_KIND_STRUCT + class: a new zeroed struct. OP_TOSTR kind MS_KIND_ENUM + class: the name of an enum value. */
#define MS_KIND_STRUCT 16
#define MS_KIND_BYTES 5           /* OP_NEWARR only: a compact byte[] (O_BYTES) */
#define MS_KIND_ENUM 16
/* the run-time type (V_*) of a default-value kind's value (0 for a struct: it is made by new_instance) */
static inline int ms_kind_vtype(int kind) {
    static const unsigned char vt[8] = { V_NULL, V_INT, V_FLOAT, V_BOOL, V_CHAR, V_NULL, V_LONG, V_DOUBLE };
    return kind >= 0 && kind < 8 ? vt[kind] : V_NULL;
}
Value ms_num_conv(Value v, int from, int to);            /* NK_* kinds */
void ms_fmt_double(double d, char* buf, int n);           /* like .NET's double.ToString() */
void ms_fmt_float(float f, char* buf, int n);             /* like .NET's float.ToString() */
/* For lib/ natives that build values (lib/json.c). Keep what is made on the VM stack (ms_vm_push_root) while making
   more: every one of these may run the collector. A null Value = out of memory. */
Value ms_new_list(VM* vm);
int ms_list_add(VM* vm, Value list, Value item);          /* 1 ok, 0 out of memory */
Value ms_new_dict(VM* vm);
int ms_dict_set(VM* vm, Value dict, Value key, Value val);    /* dict[key] = val: 1 ok, 0 out of memory */
Value ms_new_instance(VM* vm, int cls);                   /* default field values, no constructor run (a struct, an object to fill) */
/* ms_vm_fail, but the error becomes an exception of class exClass (e.g. "JsonException"), which must exist */
void ms_vm_fail_as(VM* vm, const char* exClass, const char* fmt, ...);
enum { LF_FIND, LF_FINDLAST, LF_FINDALL, LF_FINDINDEX, LF_FINDLASTINDEX, LF_EXISTS, LF_TRUEFORALL, LF_REMOVEALL, LF_FOREACH, LF_SORT };
enum { D_NEW, D_ADD, D_REMOVE, D_CONTAINS, D_CONTAINSVAL, D_CLEAR, D_TRYGET, D_KEYS, D_VALUES, D_NEXT, D_KEYAT, D_VALAT,
       D_VERSION /* dict -> its version (0 for null) */, D_CHECKVER /* dict, version -> (error if a key was added) */ };
enum { Y_NEXT, Y_SECONDS, Y_CORO, Y_VALUE /* yield return x in an iterator: x -> its Current */ };
enum { C_START, C_STOP, C_STOPALL };
enum { L_NEW, L_ADD, L_INSERT, L_REMOVEAT, L_REMOVE, L_CLEAR, L_INDEXOF, L_ADDRANGE, L_SORT, L_REVERSE,
       L_VERSION /* list -> its version (0 for null) */, L_CHECKVER /* list, version -> (error if changed) */ };

typedef struct {
    int32_t* code; int* lines; int len, cap;
    int nparams, nlocals;
    uint8_t isIter;                     /* calling it makes a coroutine */
    uint8_t fromSource;                 /* from a registered source (ms_register_source): errors show the caller's line */
    char name[64];
    /* try blocks: [start, end, handler] per entry, innermost first. An exception thrown at code position pc
       (start <= pc < end) jumps to handler with the stack emptied to the locals and the exception pushed. */
    int32_t* handlers; int nhandlers;
} Func;

/* Reflection (lang/reflect.c): what a scene loader or an inspector needs to know about a class at run time.
 * Names are indices of Program.strings. */
typedef struct {
    int32_t name;                       /* string index */
    uint8_t kind, elemKind, keyKind, rank;  /* T_* of the field; of the items (T[], List<T>, Dictionary value); of the key */
    uint8_t access, readOnly;           /* AC_* (ast.h), 1 readonly / 2 const */
    int32_t cls, elemCls, keyCls;       /* class / struct / enum of the field, the items, the key; -1 none */
    int32_t owner;                      /* class that declares it */
    int32_t type;                       /* its full type: index of Program.types */
    uint8_t attrs;                      /* FA_JSON* (ast.h) */
    int32_t jsonName;                   /* [JsonPropertyName("x")]: string index, else -1 */
} RtField;
/* A full static type (for the JSON serializer: List<List<int>>, Dictionary<string, Item>...): kind T_*; cls of a
 * class / struct / enum (-1 for others); elem / key = indices of Program.types (-1 none) of the items (T[], List<T>,
 * IEnumerable<T>, a Dictionary's value) and of a Dictionary's key; rank 2 for T[,]. */
typedef struct { uint8_t kind, rank; int32_t cls, elem, key; } RtType;
/* An instance property (for the JSON serializer), in declaration order: get / set = functions of the accessors
 * (-1 none); getSel / setSel >= 0: virtual, call the function in the object's vtable instead; slot >= 0: an
 * automatic property that nothing overrides, its value is in that field. */
typedef struct {
    int32_t name, type;                 /* string index; index of Program.types */
    int32_t get, set, getSel, setSel, slot;
    uint8_t getPublic, setPublic, attrs;    /* attrs: FA_JSON* (ast.h) */
    int32_t jsonName;                   /* [JsonPropertyName("x")]: string index, else -1 */
} RtProp;
typedef struct {
    int32_t name;                       /* string index */
    int32_t func;                       /* function index (-1: abstract, no body) */
    uint8_t np, isStatic, retKind, access;
} RtMethod;

typedef struct {
    char name[32]; int nfields; Value* defaults;
    int32_t fullName;                   /* string index of "Namespace.Name" (just the name in the global namespace) */
    uint8_t kind;                       /* MS_CK_* (ms.h) */
    uint8_t isAbstract, isStatic, fromSource;
    int ctor0;                          /* function of the constructor without parameters, -1 none */
    RtField* fi;                        /* [nfields]: instance fields by slot (inherited ones first) */
    RtMethod* meth; int nmeth;          /* own methods */
    RtProp* props; int nprops;          /* own instance properties (static ones are left out) */
    int base;                           /* base class or -1 */
    int* vtable;                        /* [Program.nsel]: function for each virtual selector, -1 none */
    uint8_t* isa;                       /* [nclasses]: 1 if an object of this class is also that class / interface */
    int toString;                       /* 'override string ToString()' or -1 */
    int equals, hashCode;               /* 'override bool Equals(object)', 'override int GetHashCode()' or -1 */
    uint8_t isStruct, isFlags;
    int nstructf; int32_t* structfIdx; int32_t* structfCls;    /* instance fields that hold a struct: made with the object */
    int nenum; int32_t* enumVals; int32_t* enumStr;             /* enum: member values and their names (indices of strings) */
} ClassRT;

struct Program {
    Func* funcs; int nfuncs, capfuncs;
    ObjString** strings; int nstrings, capstrings;
    ClassRT* classes; int nclasses;
    RtType* types; int ntypes, captypes;    /* full static types (RtType), made as the compiler needs them */
    int nsel;                          /* virtual selectors (length of every vtable) */
    Value* staticDefaults; int nstatics;
    int staticInit, entryMain;
    int nhooks; char hookNames[MS_MAX_HOOKS][MS_HOOK_NAME]; int hookFuncs[MS_MAX_HOOKS];    /* ms_hook */
};

/* ---------- VM ---------- */
#define MS_STACK  8192
#define MS_FRAMES 256

typedef struct { Func* f; int ip; int base; Obj* clo; } Frame;    /* clo: the delegate being run, for OP_UPVAL */

struct VM {
    Program* p;
    Value* stack; int sp;
    Frame frames[MS_FRAMES]; int fp;
    Value* statics;
    Obj* objects; size_t bytes, nextGC;
    Obj** gray; int ngray, capgray;
    char err[1024];
    int quit;
    ObjCoro** coros; int ncoros, capcoros;     /* started coroutines (GC roots) */
    ObjCoro* curCoro;                           /* the one running right now */
    int frameNo;                                /* counts vm_tick_coroutines calls */
    long long deadline; unsigned loops;         /* REPL: a loop still running at time() > deadline stops (0 = never) */
    int depth;                                  /* vm_run calls in progress (1 = run by the host, more = nested) */
    uint8_t waitInput;                          /* Console.ReadLine asked: vm_run stops with MS_WAIT_INPUT */
    uint8_t waitResult;                         /* ... and the native returns a value (the line goes on the stack) */
    int waitFp;                                 /* the startFp of the stopped vm_run, for vm_resume_input */
    /* small objects (up to MS_POOL_MAX bytes) come from 16 KB blocks; a freed one goes to the list of its size */
    void* pool[17]; void* blocks; char* bump; size_t bumpLeft;
    /* values the host keeps between calls (ms_vm_keep): GC roots; released slots wait in freeKept for reuse */
    Value* kept; int nkept, capkept; int* freeKept; int nfreeKept;
    /* exceptions: the one being thrown (from 'throw' until a catch takes it; still set when vm_run fails because of it) */
    Value pendingEx;
    Program* exProg; int exCls[24]; int exMsg, exErr;   /* exception classes and Exception's hidden fields in exProg */
    uint8_t nestedFail;                         /* an Equals / GetHashCode override run by List / Dictionary failed */
    char failCls[40];                           /* ms_vm_fail_as: the exception class of the error in err ("" = by its text) */
};
#define MS_POOL_MAX 128


/* Built-in functions and constants the compiler can see: everything registered so far (register.c). */
extern char ms_hook_names[MS_MAX_HOOKS][MS_HOOK_NAME];    /* register.c: ms_register_hook / ms_register_source */
extern int ms_nhooks;
extern const char* ms_sources[MS_MAX_SOURCES];
extern int ms_nsources;
extern const NativeDef* ms_natives;
extern int ms_nnatives;
extern const ConstDef* ms_consts;
extern int ms_nconsts;
/* modules (ms_register_module): which module each native / constant belongs to (-1 none) and which modules the
 * program being compiled turned on with 'using Name;' (bit k = module k; set by the compiler before it looks up names) */
extern const int8_t* ms_native_module;
extern const int8_t* ms_const_module;
extern uint32_t ms_modules_on;
extern const MsModule* ms_modules[MS_MAX_MODULES];
extern int ms_nmodules;
static inline int ms_native_visible(int i) { int m = ms_native_module[i]; return m < 0 || ((ms_modules_on >> m) & 1u); }
static inline int ms_const_visible(int i) { int m = ms_const_module[i]; return m < 0 || ((ms_modules_on >> m) & 1u); }
const char* ms_module_of_class(const char* n, int l);   /* module of a native class that is off now, or NULL */

#endif
