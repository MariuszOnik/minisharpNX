/* MiniSharp - JSON (System.Text.Json): JsonSerializer.Serialize / Deserialize<T> over the reflection the compiler
 * keeps (lang/vm.h: RtType, RtProp, RtField). Same rules as .NET: public instance properties with a public getter
 * (fields only with IncludeFields or [JsonInclude]), the most derived class first, the declared type decides which
 * properties are written (object: the type of the value), enums as numbers (as names with JsonStringEnumConverter),
 * byte[] as base64, dictionaries as objects, non-ASCII and HTML characters escaped as \uXXXX. Errors are
 * JsonException (with .NET's "Path: $.a | LineNumber: 0 | BytePositionInLine: 5"), NotSupportedException
 * and ArgumentException (NaN, infinity). The C# side (options, the generic methods) is JSON_SRC below. */
#include "libvalue.h"
#include "lib.h"
#include "vm.h"
#include "ast.h"           /* FA_JSON*: the JSON attributes of a member */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <stdarg.h>

/* options, packed by JsonSerializerOptions.__Flags() */
enum { F_INDENT = 1, F_FIELDS = 2, F_CI = 4, F_IGNRO = 8, F_STRENUM = 16, F_TRAILING = 32, F_COMMENTS = 64 };
#define F_NAMING(f) (((f) >> 8) & 7)        /* JsonNamingPolicy: 0 none, 1 camelCase, 2 snake_case, 3 SNAKE_CASE, 4 kebab-case, 5 KEBAB-CASE */
#define F_DICTPOL(f) (((f) >> 12) & 7)
#define F_IGNORE(f) (((f) >> 16) & 3)       /* JsonIgnoreCondition: 0 Never, 1 Always (as Never here), 2 WhenWritingDefault, 3 WhenWritingNull */
#define F_ENUMPOL(f) (((f) >> 20) & 7)      /* the naming policy of JsonStringEnumConverter */
#define F_MAXDEPTH(f) (((f) >> 24) & 255)   /* 0 = 64 */

#define NPATH 600

/* ================= shared: names, paths, types ================= */
typedef struct {
    VM* vm; Program* P; int flags, maxDepth;
    char path[NPATH]; int plen;             /* "$.Items[2].Name" so far */
    int sp0;                                /* vm->sp when the native started: every root pushed is dropped at the end */
    int failed;
} Ctx;

static int strcasecmp_ascii(const char* a, const char* b) {
    for (;; a++, b++) {
        int x = (unsigned char)*a, y = (unsigned char)*b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y || !x) return x - y;
    }
}
static const char* pstr(Program* P, int i) { return i >= 0 && i < P->nstrings ? P->strings[i]->chars : ""; }

static int path_push_name(Ctx* c, const char* n, int len) {
    int old = c->plen;
    int w = snprintf(c->path + c->plen, NPATH - c->plen, ".%.*s", len, n);
    c->plen = c->plen + w < NPATH ? c->plen + w : NPATH - 1;
    return old;
}
static int path_push_index(Ctx* c, int i) {
    int old = c->plen;
    int w = snprintf(c->path + c->plen, NPATH - c->plen, "[%d]", i);
    c->plen = c->plen + w < NPATH ? c->plen + w : NPATH - 1;
    return old;
}
static void path_pop(Ctx* c, int old) { c->plen = old; c->path[old] = 0; }

static int push_root(Ctx* c, Value v) {
    if (c->vm->sp + 600 >= MS_STACK) { ms_vm_fail(c->vm, "stack overflow (the JSON is nested too deeply)"); c->failed = 1; return 0; }
    ms_vm_push_root(c->vm, v);
    return 1;
}

/* .NET's name of a type, for messages: System.Int32, Item, System.Collections.Generic.List`1[System.Int32] */
static void type_name(Program* P, int tid, char* buf, int n) {
    if (tid < 0 || tid >= P->ntypes) { snprintf(buf, n, "System.Object"); return; }
    RtType* t = &P->types[tid];
    char a[200], b[200];
    switch (t->kind) {
        case T_INT: snprintf(buf, n, "System.Int32"); return;
        case T_FLOAT: snprintf(buf, n, "System.Single"); return;
        case T_DOUBLE: snprintf(buf, n, "System.Double"); return;
        case T_LONG: snprintf(buf, n, "System.Int64"); return;
        case T_BOOL: snprintf(buf, n, "System.Boolean"); return;
        case T_STRING: snprintf(buf, n, "System.String"); return;
        case T_CHAR: snprintf(buf, n, "System.Char"); return;
        case T_BYTE: snprintf(buf, n, "System.Byte"); return;
        case T_SBYTE: snprintf(buf, n, "System.SByte"); return;
        case T_SHORT: snprintf(buf, n, "System.Int16"); return;
        case T_USHORT: snprintf(buf, n, "System.UInt16"); return;
        case T_CLASS: case T_STRUCT: case T_ENUM:
            snprintf(buf, n, "%s", t->cls >= 0 ? pstr(P, P->classes[t->cls].fullName) : "?"); return;
        case T_ARRAY: type_name(P, t->elem, a, sizeof a); snprintf(buf, n, "%s[%s]", a, t->rank == 2 ? "," : ""); return;
        case T_LIST: type_name(P, t->elem, a, sizeof a); snprintf(buf, n, "System.Collections.Generic.List`1[%s]", a); return;
        case T_SEQ: type_name(P, t->elem, a, sizeof a); snprintf(buf, n, "System.Collections.Generic.IEnumerable`1[%s]", a); return;
        case T_DICT: case T_KVP:
            type_name(P, t->key, a, sizeof a); type_name(P, t->elem, b, sizeof b);
            snprintf(buf, n, "System.Collections.Generic.%s`2[%.120s,%.120s]", t->kind == T_DICT ? "Dictionary" : "KeyValuePair", a, b); return;
        case T_FUNC: snprintf(buf, n, "System.Delegate"); return;
        default: snprintf(buf, n, "System.Object"); return;
    }
}

/* a property name through a JsonNamingPolicy (as .NET's camelCase / snake_case / kebab-case) */
static int is_up(int ch) { return ch >= 'A' && ch <= 'Z'; }
static int is_lo(int ch) { return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'); }
static void apply_policy(int pol, const char* s, char* out, int n) {
    int len = (int)strlen(s);
    if (len >= n) len = n - 1;
    if (pol == 1) {                         /* camelCase: the leading capitals become small ("URLValue" -> "urlValue") */
        memcpy(out, s, len); out[len] = 0;
        for (int i = 0; i < len; i++) {
            if (i == 1 && !is_up(out[i])) break;
            if (i > 0 && i + 1 < len && !is_up(out[i + 1])) { if (out[i + 1] == ' ') out[i] = (char)(out[i] + 32 * is_up(out[i])); break; }
            if (is_up(out[i])) out[i] = (char)(out[i] + 32);
        }
        return;
    }
    if (pol >= 2 && pol <= 5) {             /* words split before a capital that follows a small letter or starts a word */
        char sep = pol <= 3 ? '_' : '-';
        int upper = pol == 3 || pol == 5, o = 0;
        for (int i = 0; i < len && o < n - 2; i++) {
            int ch = (unsigned char)s[i];
            if (ch == '_' || ch == '-' || ch == ' ') { if (o && out[o - 1] != sep) out[o++] = sep; continue; }
            if (is_up(ch) && i > 0 && o && out[o - 1] != sep &&
                (is_lo((unsigned char)s[i - 1]) || (i + 1 < len && is_up((unsigned char)s[i - 1]) && is_lo((unsigned char)s[i + 1]) && !(s[i + 1] >= '0' && s[i + 1] <= '9'))))
                out[o++] = sep;
            if (upper && ch >= 'a' && ch <= 'z') ch -= 32;
            if (!upper && is_up(ch)) ch += 32;
            out[o++] = (char)ch;
        }
        out[o] = 0;
        return;
    }
    memcpy(out, s, len); out[len] = 0;
}

/* the member's name in JSON: [JsonPropertyName] or the naming policy */
static void member_json_name(Ctx* c, int jsonName, int name, char* out, int n) {
    if (jsonName >= 0) snprintf(out, n, "%s", pstr(c->P, jsonName));
    else apply_policy(F_NAMING(c->flags), pstr(c->P, name), out, n);
}

/* the members JSON uses, of class cls (the most derived first; a name already seen in a derived class is skipped):
   kind 0 a property (RtProp*), 1 a field (RtField*, slot) */
typedef struct { int kind; RtProp* p; RtField* f; int slot; int cls; } Member;
#define MAXMEM 256
static int class_members(Ctx* c, int cls, Member* out, int forWrite) {
    Program* P = c->P;
    int n = 0;
    int names[MAXMEM]; int nn = 0;
    for (int k = cls; k >= 0 && n < MAXMEM; k = P->classes[k].base) {
        ClassRT* K = &P->classes[k];
        for (int i = 0; i < K->nprops && n < MAXMEM; i++) {
            RtProp* p = &K->props[i];
            int seen = 0;
            for (int j = 0; j < nn; j++) if (!strcmp(pstr(P, names[j]), pstr(P, p->name))) seen = 1;
            if (seen) continue;
            if (nn < MAXMEM) names[nn++] = p->name;
            if (p->attrs & FA_JSONIGNORE) continue;
            int inc = (p->attrs & FA_JSONINCLUDE) != 0;
            if (forWrite ? !(p->getPublic || (inc && p->get >= 0)) : !(p->setPublic || (inc && p->set >= 0))) {
                if (!forWrite && (p->getPublic || inc)) { out[n].kind = 0; out[n].p = p; out[n].f = NULL; out[n].slot = -2; out[n].cls = k; n++; }  /* read-only: matched, then skipped */
                continue;
            }
            if (forWrite && (c->flags & F_IGNRO) && !p->setPublic) continue;
            out[n].kind = 0; out[n].p = p; out[n].f = NULL; out[n].slot = -1; out[n].cls = k; n++;
        }
        for (int s = 0; s < K->nfields && n < MAXMEM; s++) {
            RtField* f = &K->fi[s];
            if (f->owner != k) continue;
            const char* fname = pstr(P, f->name);
            if (fname[0] == '<') continue;                      /* the hidden field of { get; set; } */
            int inc = (f->attrs & FA_JSONINCLUDE) != 0;
            if (f->attrs & FA_JSONIGNORE) continue;
            if (!inc && !((c->flags & F_FIELDS) && f->access == MS_ACC_PUBLIC)) continue;
            int seen = 0;
            for (int j = 0; j < nn; j++) if (!strcmp(pstr(P, names[j]), fname)) seen = 1;
            if (seen) continue;
            if (nn < MAXMEM) names[nn++] = f->name;
            if (!forWrite && f->readOnly) { out[n].kind = 1; out[n].p = NULL; out[n].f = f; out[n].slot = -2; out[n].cls = k; n++; continue; }
            out[n].kind = 1; out[n].p = NULL; out[n].f = f; out[n].slot = s; out[n].cls = k; n++;
        }
    }
    return n;
}

/* ================= writing ================= */
typedef struct { Ctx c; char* buf; int len, cap; int depth; } W;

static int wput(W* w, const char* s, int n) {
    if (w->len + n + 1 > w->cap) {
        int ncap = w->cap ? w->cap * 2 : 256;
        while (ncap < w->len + n + 1) ncap *= 2;
        char* nb = (char*)realloc(w->buf, ncap);
        if (!nb) { ms_vm_fail(w->c.vm, "out of memory"); w->c.failed = 1; return 0; }
        w->buf = nb; w->cap = ncap;
    }
    memcpy(w->buf + w->len, s, n); w->len += n;
    return 1;
}
static void wputs(W* w, const char* s) { wput(w, s, (int)strlen(s)); }
static void wnewline(W* w) {
    if (!(w->c.flags & F_INDENT)) return;
    wput(w, "\n", 1);
    for (int i = 0; i < w->depth; i++) wput(w, "  ", 2);
}

/* a UTF-8 text as a JSON string, escaped as .NET's default encoder does */
static void wstring(W* w, const char* s, int len) {
    static const char hex[] = "0123456789ABCDEF";
    wput(w, "\"", 1);
    int i = 0;
    while (i < len) {
        unsigned ch = (unsigned char)s[i];
        int start = i;
        while (i < len && ch >= 0x20 && ch < 0x7F && ch != '"' && ch != '\\' && ch != '<' && ch != '>' && ch != '&' &&
               ch != '\'' && ch != '+' && ch != '`') { i++; ch = i < len ? (unsigned char)s[i] : 0; }
        if (i > start) wput(w, s + start, i - start);
        if (i >= len) break;
        unsigned cp; int n = 1;
        if (ch < 0x80) cp = ch;
        else if ((ch & 0xE0) == 0xC0 && i + 1 < len) { cp = ((ch & 0x1F) << 6) | (s[i + 1] & 0x3F); n = 2; }
        else if ((ch & 0xF0) == 0xE0 && i + 2 < len) { cp = ((ch & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F); n = 3; }
        else if ((ch & 0xF8) == 0xF0 && i + 3 < len) { cp = ((ch & 0x07) << 18) | ((s[i + 1] & 0x3F) << 12) | ((s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F); n = 4; }
        else cp = 0xFFFD;
        i += n;
        const char* sh = NULL;
        switch (cp) { case '\b': sh = "\\b"; break; case '\t': sh = "\\t"; break; case '\n': sh = "\\n"; break;
                      case '\f': sh = "\\f"; break; case '\r': sh = "\\r"; break; case '\\': sh = "\\\\"; break; }
        if (sh) { wput(w, sh, 2); continue; }
        unsigned units[2]; int nu = 1;
        if (cp >= 0x10000) { cp -= 0x10000; units[0] = 0xD800 + (cp >> 10); units[1] = 0xDC00 + (cp & 0x3FF); nu = 2; }
        else units[0] = cp;
        for (int u = 0; u < nu; u++) {
            char e[6] = { '\\', 'u', hex[(units[u] >> 12) & 15], hex[(units[u] >> 8) & 15], hex[(units[u] >> 4) & 15], hex[units[u] & 15] };
            wput(w, e, 6);
        }
    }
    wput(w, "\"", 1);
}

static void wchar16(W* w, int ch) {         /* a char (UTF-16 unit) as a one-character string */
    char u[4]; int n;
    if (ch < 0x80) { u[0] = (char)ch; n = 1; }
    else if (ch < 0x800) { u[0] = (char)(0xC0 | (ch >> 6)); u[1] = (char)(0x80 | (ch & 0x3F)); n = 2; }
    else { u[0] = (char)(0xE0 | (ch >> 12)); u[1] = (char)(0x80 | ((ch >> 6) & 0x3F)); u[2] = (char)(0x80 | (ch & 0x3F)); n = 3; }
    wstring(w, u, n);
}

static void wbase64(W* w, const uint8_t* b, int n) {
    static const char tb[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    wput(w, "\"", 1);
    for (int i = 0; i < n; i += 3) {
        unsigned v = (unsigned)b[i] << 16 | (i + 1 < n ? (unsigned)b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0);
        char q[4] = { tb[(v >> 18) & 63], tb[(v >> 12) & 63], i + 1 < n ? tb[(v >> 6) & 63] : '=', i + 2 < n ? tb[v & 63] : '=' };
        wput(w, q, 4);
    }
    wput(w, "\"", 1);
}

static int enum_name(Program* P, int cls, int v, int pol, char* out, int n) {
    ClassRT* K = &P->classes[cls];
    for (int i = 0; i < K->nenum; i++)
        if (K->enumVals[i] == v) { apply_policy(pol, pstr(P, K->enumStr[i]), out, n); return 1; }
    if (K->isFlags && v) {                  /* [Flags]: "Read, Write" */
        int rest = v, o = 0; out[0] = 0;
        for (int i = 0; i < K->nenum; i++) {
            int m = K->enumVals[i];
            if (m && (rest & m) == m) {
                char one[100]; apply_policy(pol, pstr(P, K->enumStr[i]), one, sizeof one);
                o += snprintf(out + o, n > o ? n - o : 0, "%s%s", o ? ", " : "", one);
                rest &= ~m;
            }
        }
        return rest == 0 && o > 0 && o < n;
    }
    return 0;
}

static void write_value(W* w, Value v, int tid);

static void not_supported(Ctx* c, int tid, const char* how) {
    char tn[300]; type_name(c->P, tid, tn, sizeof tn);
    ms_vm_fail_as(c->vm, "NotSupportedException", "%s of '%s' instances is not supported. Path: %s.", how, tn, c->path);
    c->failed = 1;
}

static void write_number(W* w, Value v, int asFloat) {
    char b[64];
    switch (v.t) {
        case V_INT: snprintf(b, sizeof b, "%d", (int)v.as.i); break;
        case V_LONG: snprintf(b, sizeof b, "%lld", (long long)v.as.l); break;
        case V_FLOAT: case V_DOUBLE: {
            double d = v.t == V_FLOAT ? v.as.f : v.as.d;
            if (isnan(d) || isinf(d)) {
                ms_vm_fail_as(w->c.vm, "ArgumentException", ".NET number values such as positive and negative infinity cannot be written as valid JSON. To make it work when using 'JsonSerializer', consider specifying 'JsonNumberHandling.AllowNamedFloatingPointLiterals' (see https://learn.microsoft.com/dotnet/api/system.text.json.serialization.jsonnumberhandling).");
                w->c.failed = 1; return;
            }
            if (v.t == V_FLOAT || asFloat) ms_fmt_float((float)d, b, sizeof b); else ms_fmt_double(d, b, sizeof b);
            break;
        }
        case V_CHAR: snprintf(b, sizeof b, "%d", (int)v.as.i); break;
        default: snprintf(b, sizeof b, "0");
    }
    wputs(w, b);
}

static void write_enum(W* w, int cls, int val) {
    char name[300];
    if ((w->c.flags & F_STRENUM) && enum_name(w->c.P, cls, val, F_ENUMPOL(w->c.flags), name, sizeof name)) wstring(w, name, (int)strlen(name));
    else { char b[24]; snprintf(b, sizeof b, "%d", val); wputs(w, b); }
}

/* the value of member m of obj (class of the object: rcls); 0 = a getter failed */
static int member_value(Ctx* c, Value obj, int rcls, Member* m, Value* out) {
    ObjInstance* in = (ObjInstance*)obj.as.o;
    if (m->kind == 1) { *out = in->fields[m->slot]; return 1; }
    RtProp* p = m->p;
    if (p->slot >= 0) { *out = in->fields[p->slot]; return 1; }
    int f = p->getSel >= 0 ? c->P->classes[rcls].vtable[p->getSel] : p->get;
    if (f < 0) { out->t = V_NULL; out->as.o = NULL; return 1; }
    if (vm_call_args(c->vm, f, &obj, 1, out) != 1) { c->failed = 1; return 0; }
    return 1;
}

static int is_default(Value v) {
    switch (v.t) {
        case V_NULL: return 1;
        case V_INT: case V_BOOL: case V_CHAR: return v.as.i == 0;
        case V_LONG: return v.as.l == 0;
        case V_FLOAT: return v.as.f == 0 && !signbit(v.as.f);
        case V_DOUBLE: return v.as.d == 0 && !signbit(v.as.d);
        default: return 0;
    }
}

static void write_object(W* w, Value v, int cls) {
    Ctx* c = &w->c;
    Program* P = c->P;
    int rcls = ((ObjInstance*)v.as.o)->cls;
    if (!P->classes[rcls].isa[cls]) cls = rcls;
    Member* ms = (Member*)malloc(sizeof(Member) * MAXMEM);
    if (!ms) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return; }
    int n = class_members(c, cls, ms, 1);
    wput(w, "{", 1);
    w->depth++;
    int first = 1;
    for (int i = 0; i < n && !c->failed; i++) {
        Member* m = &ms[i];
        Value mv;
        if (!member_value(c, v, rcls, m, &mv)) break;
        int ign = F_IGNORE(c->flags);
        if (ign == 3 && mv.t == V_NULL) continue;
        if (ign == 2 && is_default(mv)) continue;
        char name[300];
        member_json_name(c, m->kind ? m->f->jsonName : m->p->jsonName, m->kind ? m->f->name : m->p->name, name, sizeof name);
        if (!first) wput(w, ",", 1);
        first = 0;
        wnewline(w);
        wstring(w, name, (int)strlen(name));
        wputs(w, (c->flags & F_INDENT) ? ": " : ":");
        int old = path_push_name(c, name, (int)strlen(name));
        write_value(w, mv, m->kind ? m->f->type : m->p->type);
        path_pop(c, old);
    }
    free(ms);
    w->depth--;
    if (!first) wnewline(w);
    wput(w, "}", 1);
}

static void write_items(W* w, const Value* items, int n, int elem) {
    wput(w, "[", 1);
    w->depth++;
    for (int i = 0; i < n && !w->c.failed; i++) {
        if (i) wput(w, ",", 1);
        wnewline(w);
        int old = path_push_index(&w->c, i);
        write_value(w, items[i], elem);
        path_pop(&w->c, old);
    }
    w->depth--;
    if (n) wnewline(w);
    wput(w, "]", 1);
}

static void write_key(W* w, Value k, int ktid) {
    Ctx* c = &w->c;
    char b[300];
    RtType* kt = ktid >= 0 && ktid < c->P->ntypes ? &c->P->types[ktid] : NULL;
    if (k.t == V_OBJ && k.as.o->type == O_STRING) {
        apply_policy(F_DICTPOL(c->flags), ((ObjString*)k.as.o)->chars, b, sizeof b);
        wstring(w, b, (int)strlen(b));
        return;
    }
    if (kt && kt->kind == T_ENUM && k.t == V_INT) {
        if (!enum_name(c->P, kt->cls, k.as.i, F_ENUMPOL(c->flags), b, sizeof b)) snprintf(b, sizeof b, "%d", (int)k.as.i);
        wstring(w, b, (int)strlen(b));
        return;
    }
    if (k.t == V_OBJ && k.as.o->type == O_INSTANCE && c->P->classes[((ObjInstance*)k.as.o)->cls].kind == MS_CK_ENUM) {
        int ec = ((ObjInstance*)k.as.o)->cls, ev = ((ObjInstance*)k.as.o)->fields[0].as.i;
        if (!enum_name(c->P, ec, ev, 0, b, sizeof b)) snprintf(b, sizeof b, "%d", ev);
        wstring(w, b, (int)strlen(b));
        return;
    }
    switch (k.t) {
        case V_INT: snprintf(b, sizeof b, "%d", (int)k.as.i); break;
        case V_LONG: snprintf(b, sizeof b, "%lld", (long long)k.as.l); break;
        case V_BOOL: snprintf(b, sizeof b, k.as.i ? "True" : "False"); break;
        case V_CHAR: wchar16(w, k.as.i); return;
        case V_FLOAT: ms_fmt_float(k.as.f, b, sizeof b); break;
        case V_DOUBLE: ms_fmt_double(k.as.d, b, sizeof b); break;
        default: not_supported(c, ktid, "Serialization"); return;
    }
    wstring(w, b, (int)strlen(b));
}

static void write_dict(W* w, ObjDict* d, int ktid, int vtid) {
    Ctx* c = &w->c;
    wput(w, "{", 1);
    w->depth++;
    int first = 1;
    for (int i = 0; i < d->used && !c->failed; i++) {
        if (!d->entries[i].live) continue;
        if (!first) wput(w, ",", 1);
        first = 0;
        wnewline(w);
        int at = w->len;
        write_key(w, d->entries[i].key, ktid);
        if (c->failed) break;
        wputs(w, (c->flags & F_INDENT) ? ": " : ":");
        int old = path_push_name(c, w->buf + at + 1, w->len - at - ((c->flags & F_INDENT) ? 4 : 3));
        write_value(w, d->entries[i].val, vtid);
        path_pop(c, old);
    }
    w->depth--;
    if (!first) wnewline(w);
    wput(w, "}", 1);
}

/* value v of declared type tid (-1 or object: what v is) */
static void write_value(W* w, Value v, int tid) {
    Ctx* c = &w->c;
    if (c->failed) return;
    Program* P = c->P;
    RtType* t = tid >= 0 && tid < P->ntypes ? &P->types[tid] : NULL;
    int kind = t ? t->kind : T_OBJECT;
    if (kind == T_ANY || kind == T_NULL || kind == T_VOID) kind = T_OBJECT;
    if (v.t == V_NULL) { wputs(w, "null"); return; }
    switch (kind) {
        case T_INT: case T_BYTE: case T_SBYTE: case T_SHORT: case T_USHORT: case T_LONG: case T_DOUBLE:
            write_number(w, v, 0); return;
        case T_FLOAT: write_number(w, v, 1); return;
        case T_BOOL: wputs(w, v.as.i ? "true" : "false"); return;
        case T_CHAR: wchar16(w, v.as.i); return;
        case T_ENUM:
            if (v.t == V_OBJ && v.as.o->type == O_INSTANCE) v = ((ObjInstance*)v.as.o)->fields[0];
            write_enum(w, t->cls, v.as.i); return;
        case T_FUNC: not_supported(c, tid, "Serialization and deserialization"); return;
        default: break;
    }
    switch (v.t) {                          /* object (and the containers below): by what v holds */
        case V_INT: case V_LONG: case V_DOUBLE: write_number(w, v, 0); return;
        case V_FLOAT: write_number(w, v, 1); return;
        case V_BOOL: wputs(w, v.as.i ? "true" : "false"); return;
        case V_CHAR: wchar16(w, v.as.i); return;
        default: break;
    }
    if (v.t != V_OBJ) { wputs(w, "null"); return; }
    if (w->depth >= c->maxDepth) {
        ms_vm_fail_as(c->vm, "JsonException", "A possible object cycle was detected. This can either be due to a cycle or if the object depth is larger than the maximum allowed depth of %d. Consider using ReferenceHandler.Preserve on JsonSerializerOptions to support cycles. Path: %s.", c->maxDepth, c->path);
        c->failed = 1;
        return;
    }
    if (!push_root(c, v)) return;
    Obj* o = v.as.o;
    switch (o->type) {
        case O_STRING: wstring(w, ((ObjString*)o)->chars, ((ObjString*)o)->len); break;
        case O_BYTES: wbase64(w, ((ObjBytes*)o)->items, ((ObjBytes*)o)->len); break;
        case O_ARRAY: {
            ObjArray* a = (ObjArray*)o;
            if (a->rows || (t && t->kind == T_ARRAY && t->rank == 2)) { not_supported(c, tid, "Serialization and deserialization"); break; }
            write_items(w, a->items, a->len, t && kind != T_OBJECT ? t->elem : -1);
            break;
        }
        case O_LIST: write_items(w, ((ObjList*)o)->items, ((ObjList*)o)->len, t && kind != T_OBJECT ? t->elem : -1); break;
        case O_DICT: write_dict(w, (ObjDict*)o, t && t->kind == T_DICT ? t->key : -1, t && t->kind == T_DICT ? t->elem : -1); break;
        case O_INSTANCE: {
            ObjInstance* in = (ObjInstance*)o;
            ClassRT* K = &P->classes[in->cls];
            if (K->kind == MS_CK_ENUM) { write_enum(w, in->cls, in->fields[0].as.i); break; }
            int cls = (kind == T_CLASS || kind == T_STRUCT) && t->cls >= 0 ? t->cls : in->cls;
            write_object(w, v, cls);
            break;
        }
        case O_CLOSURE: not_supported(c, tid, "Serialization and deserialization"); break;
        default: not_supported(c, tid, "Serialization"); break;
    }
    ms_vm_pop_root(c->vm);
}

static int opt_depth(int flags) { return F_MAXDEPTH(flags) ? F_MAXDEPTH(flags) : 64; }

/* __Json.Write(value, type, flags) */
static Value n_write(VM* vm, Value* a) {
    W w; memset(&w, 0, sizeof w);
    w.c.vm = vm; w.c.P = vm->p; w.c.flags = a[2].as.i; w.c.maxDepth = opt_depth(w.c.flags);
    strcpy(w.c.path, "$"); w.c.plen = 1; w.c.sp0 = vm->sp;
    write_value(&w, a[0], a[1].as.i);
    vm->sp = w.c.sp0;
    Value r = vnone();
    if (!w.c.failed) {
        r = vm_make_string(vm, w.buf ? w.buf : "", w.len);
        if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    }
    free(w.buf);
    return r;
}

/* ================= reading ================= */
typedef struct {
    Ctx c;
    const char* s; int len, pos;
    int line, lineStart;                    /* for "LineNumber: 0 | BytePositionInLine: 5" */
    int depth;
    char* sb; int sblen, sbcap;             /* the last string read, decoded to UTF-8 */
} R;

static void rfail(R* r, int at, const char* fmt, ...) {
    if (r->c.failed) return;
    char m[300];
    va_list ap; va_start(ap, fmt); vsnprintf(m, sizeof m, fmt, ap); va_end(ap);
    int line = 0, ls = 0;
    for (int i = 0; i < at && i < r->len; i++) if (r->s[i] == '\n') { line++; ls = i + 1; }
    ms_vm_fail_as(r->c.vm, "JsonException", "%s Path: %s | LineNumber: %d | BytePositionInLine: %d.", m, r->c.path, line, at - ls);
    r->c.failed = 1;
}
static void convert_fail(R* r, int tid) {
    char tn[300]; type_name(r->c.P, tid, tn, sizeof tn);
    rfail(r, r->pos, "The JSON value could not be converted to %s.", tn);
}

static void skip_ws(R* r) {
    for (;;) {
        while (r->pos < r->len && (r->s[r->pos] == ' ' || r->s[r->pos] == '\t' || r->s[r->pos] == '\n' || r->s[r->pos] == '\r')) r->pos++;
        if ((r->c.flags & F_COMMENTS) && r->pos + 1 < r->len && r->s[r->pos] == '/') {
            if (r->s[r->pos + 1] == '/') { while (r->pos < r->len && r->s[r->pos] != '\n') r->pos++; continue; }
            if (r->s[r->pos + 1] == '*') {
                const char* e = strstr(r->s + r->pos + 2, "*/");
                if (!e) { rfail(r, r->len, "Expected end of comment, but instead reached end of data."); return; }
                r->pos = (int)(e - r->s) + 2; continue;
            }
        }
        return;
    }
}
static int peekc(R* r) { skip_ws(r); return r->pos < r->len ? (unsigned char)r->s[r->pos] : -1; }

static void bad_char(R* r, const char* after) {
    if (r->pos < r->len && r->s[r->pos] == '/' && !(r->c.flags & F_COMMENTS)) after = "is invalid after a value. Expected either ',', '}', or ']'.";   /* as .NET says for a comment */
    if (r->pos >= r->len) {
        if (r->depth > 0) rfail(r, r->len, "Expected depth to be zero at the end of the JSON payload. There is an open JSON object or array that should be closed.");
        else rfail(r, r->len, "The input does not contain any JSON tokens. Expected the input to start with a valid JSON token, when isFinalBlock is true.");
        return;
    }
    rfail(r, r->pos, "'%c' %s", r->s[r->pos], after);
}

static int sbput(R* r, const char* p, int n) {
    if (r->sblen + n + 1 > r->sbcap) {
        int ncap = r->sbcap ? r->sbcap * 2 : 64;
        while (ncap < r->sblen + n + 1) ncap *= 2;
        char* nb = (char*)realloc(r->sb, ncap);
        if (!nb) { ms_vm_fail(r->c.vm, "out of memory"); r->c.failed = 1; return 0; }
        r->sb = nb; r->sbcap = ncap;
    }
    memcpy(r->sb + r->sblen, p, n); r->sblen += n; r->sb[r->sblen] = 0;
    return 1;
}
static void sbcp(R* r, unsigned cp) {
    char u[4]; int n;
    if (cp < 0x80) { u[0] = (char)cp; n = 1; }
    else if (cp < 0x800) { u[0] = (char)(0xC0 | (cp >> 6)); u[1] = (char)(0x80 | (cp & 0x3F)); n = 2; }
    else if (cp < 0x10000) { u[0] = (char)(0xE0 | (cp >> 12)); u[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[2] = (char)(0x80 | (cp & 0x3F)); n = 3; }
    else { u[0] = (char)(0xF0 | (cp >> 18)); u[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); u[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[3] = (char)(0x80 | (cp & 0x3F)); n = 4; }
    sbput(r, u, n);
}
static int hex4(R* r, int at, unsigned* out) {
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        int ch = at + i < r->len ? r->s[at + i] : -1, d;
        if (ch >= '0' && ch <= '9') d = ch - '0';
        else if (ch >= 'a' && ch <= 'f') d = ch - 'a' + 10;
        else if (ch >= 'A' && ch <= 'F') d = ch - 'A' + 10;
        else { r->pos = at + i; rfail(r, at + i, "'%c' is not a hex digit following '\\' within a JSON string. The string should be correctly escaped.", ch < 0 ? '?' : ch); return 0; }
        v = v * 16 + d;
    }
    *out = v;
    return 1;
}
/* a string at r->pos (on '"') into r->sb */
static int read_string(R* r) {
    r->sblen = 0;
    if (!sbput(r, "", 0)) return 0;
    r->pos++;
    for (;;) {
        int st = r->pos;
        while (r->pos < r->len && r->s[r->pos] != '"' && r->s[r->pos] != '\\' && (unsigned char)r->s[r->pos] >= 0x20) r->pos++;
        if (r->pos > st && !sbput(r, r->s + st, r->pos - st)) return 0;
        if (r->pos >= r->len) { rfail(r, r->len, "Expected end of string, but instead reached end of data."); return 0; }
        int ch = (unsigned char)r->s[r->pos];
        if (ch == '"') { r->pos++; return 1; }
        if (ch < 0x20) { rfail(r, r->pos, "'0x%02X' is invalid within a JSON string. The string should be correctly escaped.", ch); return 0; }
        int e = r->pos + 1 < r->len ? r->s[r->pos + 1] : -1;
        r->pos += 2;
        switch (e) {
            case '"': sbput(r, "\"", 1); break; case '\\': sbput(r, "\\", 1); break; case '/': sbput(r, "/", 1); break;
            case 'b': sbput(r, "\b", 1); break; case 'f': sbput(r, "\f", 1); break; case 'n': sbput(r, "\n", 1); break;
            case 'r': sbput(r, "\r", 1); break; case 't': sbput(r, "\t", 1); break;
            case 'u': {
                unsigned u;
                if (!hex4(r, r->pos, &u)) return 0;
                r->pos += 4;
                if (u >= 0xD800 && u < 0xDC00 && r->pos + 1 < r->len && r->s[r->pos] == '\\' && r->s[r->pos + 1] == 'u') {
                    unsigned lo;
                    if (!hex4(r, r->pos + 2, &lo)) return 0;
                    if (lo >= 0xDC00 && lo < 0xE000) { r->pos += 6; u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); }
                }
                if (u >= 0xD800 && u < 0xE000) u = 0xFFFD;
                sbcp(r, u);
                break;
            }
            default:
                r->pos -= 1;
                rfail(r, r->pos, "'%c' is an invalid escapable character within a JSON string. The string should be correctly escaped.", e < 0 ? '?' : e);
                return 0;
        }
        if (r->c.failed) return 0;
    }
}

/* a number token at r->pos: its text in [*st, r->pos); isInt = no '.', no exponent */
static int read_number(R* r, int* st, int* isInt) {
    *st = r->pos; *isInt = 1;
    int p = r->pos;
    if (p < r->len && r->s[p] == '-') p++;
    if (p >= r->len || r->s[p] < '0' || r->s[p] > '9') {
        r->pos = p;
        if (p >= r->len) rfail(r, p, "Expected a digit ('0'-'9'), but instead reached end of data.");
        else rfail(r, p, "'%c' is invalid within a number, immediately after a sign character ('+' or '-'). Expected a digit ('0'-'9').", r->s[p]);
        return 0;
    }
    if (r->s[p] == '0' && p + 1 < r->len && r->s[p + 1] >= '0' && r->s[p + 1] <= '9') {
        r->pos = p + 1; rfail(r, p + 1, "Invalid leading zero before '%c'.", r->s[p + 1]); return 0;
    }
    while (p < r->len && r->s[p] >= '0' && r->s[p] <= '9') p++;
    if (p < r->len && r->s[p] == '.') {
        *isInt = 0; p++;
        if (p >= r->len || r->s[p] < '0' || r->s[p] > '9') { r->pos = p; rfail(r, p, "'%c' is invalid within a number, immediately after a decimal point ('.'). Expected a digit ('0'-'9').", p < r->len ? r->s[p] : '?'); return 0; }
        while (p < r->len && r->s[p] >= '0' && r->s[p] <= '9') p++;
    }
    if (p < r->len && (r->s[p] == 'e' || r->s[p] == 'E')) {
        *isInt = 0; p++;
        if (p < r->len && (r->s[p] == '+' || r->s[p] == '-')) p++;
        if (p >= r->len || r->s[p] < '0' || r->s[p] > '9') { r->pos = p; rfail(r, p, "'%c' is invalid within a number, immediately after a sign character ('-' or '+') or the exponent ('e' or 'E'). Expected a digit ('0'-'9').", p < r->len ? r->s[p] : '?'); return 0; }
        while (p < r->len && r->s[p] >= '0' && r->s[p] <= '9') p++;
    }
    if (p < r->len && !strchr(" \t\r\n,]}/", r->s[p])) {
        r->pos = p; rfail(r, p, "'%c' is invalid at the end of a number. Expected a delimiter.", r->s[p]); return 0;
    }
    r->pos = p;
    return 1;
}

/* true, false, null at r->pos */
static int read_literal(R* r, const char* lit) {
    int n = (int)strlen(lit), i = 0;
    while (i < n && r->pos + i < r->len && r->s[r->pos + i] == lit[i]) i++;
    if (i < n) {
        int e = r->pos + i < r->len ? r->pos + i + 1 : r->len;     /* the text read, with the character that differs */
        rfail(r, r->pos + i, "'%.*s' is an invalid JSON literal. Expected the literal '%s'.", e - r->pos, r->s + r->pos, lit);
        return 0;
    }
    r->pos += n;
    return 1;
}

static int enter(R* r) {
    if (++r->depth > r->c.maxDepth) {
        rfail(r, r->pos, "The maximum configured depth of %d has been exceeded. Cannot read next JSON %s.", r->c.maxDepth, r->s[r->pos] == '{' ? "object" : "array");
        return 0;
    }
    r->pos++;
    return 1;
}

/* after an item of an array / a member of an object: ',' or the closing bracket; 1 = more, 0 = closed, -1 = error */
static int next_item(R* r, char close) {
    int ch = peekc(r);
    if (ch == ',') {
        r->pos++;
        int n = peekc(r);
        if (n == close) {
            if (r->c.flags & F_TRAILING) { r->pos++; r->depth--; return 0; }
            rfail(r, r->pos, "The JSON %s contains a trailing comma at the end which is not supported in this mode. Change the reader options.", close == ']' ? "array" : "object");
            return -1;
        }
        return 1;
    }
    if (ch == close) { r->pos++; r->depth--; return 0; }
    if (ch < 0) { bad_char(r, ""); return -1; }
    bad_char(r, "is invalid after a value. Expected either ',', '}', or ']'.");
    return -1;
}

/* a member name and its ':' (into r->sb); 0 = error */
static int read_name(R* r) {
    if (peekc(r) != '"') { bad_char(r, "is an invalid start of a property name. Expected a '\"'."); return 0; }
    if (!read_string(r)) return 0;
    if (peekc(r) != ':') { bad_char(r, "is invalid after a property name. Expected a ':'."); return 0; }
    r->pos++;
    return 1;
}

static int skip_value(R* r) {
    int ch = peekc(r);
    if (ch == '{' || ch == '[') {
        char close = ch == '{' ? '}' : ']';
        if (!enter(r)) return 0;
        if (peekc(r) == close) { r->pos++; r->depth--; return 1; }
        for (;;) {
            if (close == '}' && !read_name(r)) return 0;
            if (!skip_value(r)) return 0;
            int m = next_item(r, close);
            if (m < 0) return 0;
            if (m == 0) return 1;
        }
    }
    if (ch == '"') return read_string(r);
    if (ch == '-' || (ch >= '0' && ch <= '9')) { int st, ii; return read_number(r, &st, &ii); }
    if (ch == 't') return read_literal(r, "true");
    if (ch == 'f') return read_literal(r, "false");
    if (ch == 'n') return read_literal(r, "null");
    bad_char(r, "is an invalid start of a value.");
    return 0;
}

static int read_value(R* r, int tid, Value* out);

static int is_ref_kind(int k) {
    return k == T_STRING || k == T_CLASS || k == T_ARRAY || k == T_LIST || k == T_DICT || k == T_SEQ || k == T_OBJECT ||
           k == T_ANY || k == T_FUNC;
}

/* a whole number into int / long / byte...: range lo..hi */
static int read_integer(R* r, int tid, long long lo, long long hi, long long* v) {
    int st, isInt;
    if (!read_number(r, &st, &isInt)) return 0;
    if (!isInt) { convert_fail(r, tid); return 0; }
    char b[40]; int n = r->pos - st;
    if (n >= (int)sizeof b) { convert_fail(r, tid); return 0; }
    memcpy(b, r->s + st, n); b[n] = 0;
    char* e; errno = 0;
    long long x = strtoll(b, &e, 10);
    if (errno || x < lo || x > hi) { convert_fail(r, tid); return 0; }
    *v = x;
    return 1;
}

static int enum_from_text(Program* P, int cls, const char* s, int pol, int* v) {
    ClassRT* K = &P->classes[cls];
    int total = 0, any = 0;
    const char* p = s;
    while (*p) {
        while (*p == ' ') p++;
        const char* q = p;
        while (*q && *q != ',') q++;
        const char* e = q;
        while (e > p && e[-1] == ' ') e--;
        int found = 0;
        for (int i = 0; i < K->nenum && !found; i++) {
            char nm[200]; apply_policy(pol, pstr(P, K->enumStr[i]), nm, sizeof nm);
            int l = (int)strlen(nm);
            if (l == e - p) {
                int eq = 1;
                for (int j = 0; j < l && eq; j++) {
                    int a = (unsigned char)nm[j], b = (unsigned char)p[j];
                    if (a >= 'A' && a <= 'Z') a += 32;
                    if (b >= 'A' && b <= 'Z') b += 32;
                    eq = a == b;
                }
                if (eq) { total |= K->enumVals[i]; found = 1; }
            }
        }
        if (!found) {
            char* end; long x = strtol(p, &end, 10);
            if (end == e && e > p) { total |= (int)x; found = 1; }
        }
        if (!found) return 0;
        any = 1;
        p = *q ? q + 1 : q;
        if (!K->isFlags && *q) return 0;
    }
    if (!any) return 0;
    *v = total;
    return 1;
}

static int base64_val(int ch) {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    return -1;
}

/* member of class cls named like r->sb (case-insensitive with the option); -1 none */
static int find_member(R* r, Member* ms, int n) {
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1 && !(r->c.flags & F_CI)) break;
        for (int i = 0; i < n; i++) {
            char name[300];
            member_json_name(&r->c, ms[i].kind ? ms[i].f->jsonName : ms[i].p->jsonName, ms[i].kind ? ms[i].f->name : ms[i].p->name, name, sizeof name);
            if (pass == 0 ? !strcmp(name, r->sb) : !strcasecmp_ascii(name, r->sb)) return i;
        }
    }
    return -1;
}

static int read_object(R* r, int tid, int cls, Value* out) {
    Ctx* c = &r->c;
    Program* P = c->P;
    ClassRT* K = &P->classes[cls];
    char tn[300];
    if (K->kind == MS_CK_INTERFACE || K->isAbstract) {
        type_name(P, tid, tn, sizeof tn);
        ms_vm_fail_as(c->vm, "NotSupportedException", "Deserialization of interface or abstract types is not supported. Type '%s'. Path: %s.", tn, c->path);
        c->failed = 1; return 0;
    }
    if (peekc(r) != '{') { convert_fail(r, tid); return 0; }
    Value obj;
    if (K->isStruct && K->ctor0 < 0) obj = ms_new_instance(c->vm, cls);
    else if (ms_class_can_create(P, cls)) {
        if (vm_new_object(c->vm, cls, &obj) != 1) { c->failed = 1; return 0; }
    } else {
        type_name(P, tid, tn, sizeof tn);
        ms_vm_fail_as(c->vm, "NotSupportedException", "Deserialization of types without a parameterless constructor is not supported. Type '%s'. Path: %s.", tn, c->path);
        c->failed = 1; return 0;
    }
    if (obj.t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
    if (!push_root(c, obj)) return 0;
    if (!enter(r)) return 0;
    Member* ms = (Member*)malloc(sizeof(Member) * MAXMEM);
    if (!ms) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
    int n = class_members(c, cls, ms, 0), ok = 1;
    if (peekc(r) == '}') { r->pos++; r->depth--; }
    else for (;;) {
        if (!read_name(r)) { ok = 0; break; }
        int mi = find_member(r, ms, n);
        if (mi < 0 || ms[mi].slot == -2) { if (!skip_value(r)) { ok = 0; break; } }
        else {
            Member* m = &ms[mi];
            char name[300]; snprintf(name, sizeof name, "%s", r->sb);
            int old = path_push_name(c, name, (int)strlen(name));
            Value v;
            if (!read_value(r, m->kind ? m->f->type : m->p->type, &v)) { ok = 0; break; }
            path_pop(c, old);
            if (m->kind) {
                if (!ms_set_field(c->vm, obj, m->slot, v)) { c->failed = 1; ok = 0; break; }
            } else {
                int f = m->p->setSel >= 0 ? K->vtable[m->p->setSel] : m->p->set;
                Value args[2] = { obj, v };
                if (f >= 0 && vm_call_args(c->vm, f, args, 2, NULL) != 1) { c->failed = 1; ok = 0; break; }
            }
        }
        int more = next_item(r, '}');
        if (more < 0) { ok = 0; break; }
        if (!more) break;
    }
    free(ms);
    if (!ok) return 0;
    *out = obj;
    return 1;
}

static int read_items(R* r, int elem, Value* list) {
    Ctx* c = &r->c;
    *list = ms_new_list(c->vm);
    if (list->t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
    if (!push_root(c, *list)) return 0;
    if (!enter(r)) return 0;
    if (peekc(r) == ']') { r->pos++; r->depth--; return 1; }
    for (int i = 0;; i++) {
        int old = path_push_index(c, i);
        Value v;
        if (!read_value(r, elem, &v)) return 0;
        path_pop(c, old);
        if (!ms_list_add(c->vm, *list, v)) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
        int more = next_item(r, ']');
        if (more < 0) return 0;
        if (!more) return 1;
    }
}

/* a dictionary key from its text, as type ktid */
static int key_from_text(R* r, int ktid, int dtid, Value* k) {
    Ctx* c = &r->c;
    RtType* kt = ktid >= 0 && ktid < c->P->ntypes ? &c->P->types[ktid] : NULL;
    int kind = kt ? kt->kind : T_OBJECT;
    const char* s = r->sb;
    char* e;
    switch (kind) {
        case T_STRING: case T_OBJECT: case T_ANY:
            *k = vm_make_string(c->vm, s, r->sblen);
            if (k->t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
            return 1;
        case T_INT: case T_BYTE: case T_SBYTE: case T_SHORT: case T_USHORT: case T_LONG: {
            errno = 0;
            long long x = strtoll(s, &e, 10);
            long long lo = kind == T_INT ? INT32_MIN : kind == T_BYTE ? 0 : kind == T_SBYTE ? -128 : kind == T_SHORT ? -32768 : kind == T_USHORT ? 0 : INT64_MIN;
            long long hi = kind == T_INT ? INT32_MAX : kind == T_BYTE ? 255 : kind == T_SBYTE ? 127 : kind == T_SHORT ? 32767 : kind == T_USHORT ? 65535 : INT64_MAX;
            if (!*s || *e || errno || x < lo || x > hi) break;
            *k = kind == T_LONG ? vlong(x) : vint((int)x);
            return 1;
        }
        case T_ENUM: {
            int v;
            if (!enum_from_text(c->P, kt->cls, s, 0, &v)) break;
            *k = vint(v);
            return 1;
        }
        case T_CHAR:
            if (r->sblen == 1) { *k = vchar(s[0]); return 1; }
            break;
        default: not_supported(c, dtid, "Deserialization"); return 0;
    }
    convert_fail(r, ktid);
    return 0;
}

static int read_dict(R* r, int tid, int ktid, int vtid, Value* out) {
    Ctx* c = &r->c;
    if (peekc(r) != '{') { convert_fail(r, tid); return 0; }
    Value d = ms_new_dict(c->vm);
    if (d.t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
    if (!push_root(c, d)) return 0;
    if (!enter(r)) return 0;
    if (peekc(r) == '}') { r->pos++; r->depth--; *out = d; return 1; }
    for (;;) {
        if (!read_name(r)) return 0;
        char name[300]; snprintf(name, sizeof name, "%s", r->sb);
        int old = path_push_name(c, name, (int)strlen(name));
        Value k;
        if (!key_from_text(r, ktid, tid, &k)) return 0;
        if (!push_root(c, k)) return 0;
        Value v;
        if (!read_value(r, vtid, &v)) return 0;
        path_pop(c, old);
        int ok = ms_dict_set(c->vm, d, k, v);         /* a key written twice: the last value, as in .NET */
        ms_vm_pop_root(c->vm);
        if (!ok) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
        int more = next_item(r, '}');
        if (more < 0) return 0;
        if (!more) break;
    }
    *out = d;
    return 1;
}

/* object: what the JSON holds (.NET gives a JsonElement; here int / long / double, string, bool, List<object>,
   Dictionary<string, object>) */
static int read_any(R* r, Value* out) {
    Ctx* c = &r->c;
    int ch = peekc(r);
    if (ch == '[' || ch == '{') {
        if (!(ch == '[' ? read_items(r, -1, out) : read_dict(r, -1, -1, -1, out))) return 0;
        ms_vm_pop_root(c->vm);
        return 1;
    }
    if (ch == '"') {
        if (!read_string(r)) return 0;
        *out = vm_make_string(c->vm, r->sb, r->sblen);
        if (out->t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
        return 1;
    }
    if (ch == '-' || (ch >= '0' && ch <= '9')) {
        int st, isInt;
        if (!read_number(r, &st, &isInt)) return 0;
        char b[400]; int n = r->pos - st < 399 ? r->pos - st : 399;
        memcpy(b, r->s + st, n); b[n] = 0;
        if (isInt) {
            errno = 0;
            long long x = strtoll(b, NULL, 10);
            if (!errno) { *out = x >= INT32_MIN && x <= INT32_MAX ? vint((int)x) : vlong(x); return 1; }
        }
        *out = vdouble(strtod(b, NULL));
        return 1;
    }
    if (ch == 't') { if (!read_literal(r, "true")) return 0; *out = vbool(1); return 1; }
    if (ch == 'f') { if (!read_literal(r, "false")) return 0; *out = vbool(0); return 1; }
    if (ch == 'n') { if (!read_literal(r, "null")) return 0; *out = vnone(); return 1; }
    bad_char(r, "is an invalid start of a value.");
    return 0;
}

static int read_value(R* r, int tid, Value* out) {
    Ctx* c = &r->c;
    if (c->failed) return 0;
    Program* P = c->P;
    RtType* t = tid >= 0 && tid < P->ntypes ? &P->types[tid] : NULL;
    int kind = t ? t->kind : T_OBJECT;
    int ch = peekc(r);
    if (ch < 0 || !(ch == '{' || ch == '[' || ch == '"' || ch == '-' || (ch >= '0' && ch <= '9') || ch == 't' || ch == 'f' || ch == 'n')) {
        bad_char(r, "is an invalid start of a value.");
        return 0;
    }
    if (kind == T_OBJECT || kind == T_ANY) return read_any(r, out);
    if (ch == 'n') {
        if (!read_literal(r, "null")) return 0;
        if (!is_ref_kind(kind)) { convert_fail(r, tid); return 0; }
        *out = vnone();
        return 1;
    }
    long long x;
    switch (kind) {
        case T_INT: if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break; if (!read_integer(r, tid, INT32_MIN, INT32_MAX, &x)) return 0; *out = vint((int)x); return 1;
        case T_BYTE: if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break; if (!read_integer(r, tid, 0, 255, &x)) return 0; *out = vint((int)x); return 1;
        case T_SBYTE: if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break; if (!read_integer(r, tid, -128, 127, &x)) return 0; *out = vint((int)x); return 1;
        case T_SHORT: if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break; if (!read_integer(r, tid, -32768, 32767, &x)) return 0; *out = vint((int)x); return 1;
        case T_USHORT: if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break; if (!read_integer(r, tid, 0, 65535, &x)) return 0; *out = vint((int)x); return 1;
        case T_LONG: if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break; if (!read_integer(r, tid, INT64_MIN, INT64_MAX, &x)) return 0; *out = vlong(x); return 1;
        case T_FLOAT: case T_DOUBLE: {
            if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break;
            int st, isInt;
            if (!read_number(r, &st, &isInt)) return 0;
            char b[400]; int n = r->pos - st;
            if (n >= (int)sizeof b) { convert_fail(r, tid); return 0; }
            memcpy(b, r->s + st, n); b[n] = 0;
            double d = strtod(b, NULL);
            if (kind == T_FLOAT) { float f = (float)d; if (isinf(f)) { convert_fail(r, tid); return 0; } *out = vfloat(f); }
            else { if (isinf(d)) { convert_fail(r, tid); return 0; } *out = vdouble(d); }
            return 1;
        }
        case T_BOOL:
            if (ch == 't') { if (!read_literal(r, "true")) return 0; *out = vbool(1); return 1; }
            if (ch == 'f') { if (!read_literal(r, "false")) return 0; *out = vbool(0); return 1; }
            break;
        case T_STRING:
            if (ch != '"') break;
            if (!read_string(r)) return 0;
            *out = vm_make_string(c->vm, r->sb, r->sblen);
            if (out->t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
            return 1;
        case T_CHAR: {
            if (ch != '"') break;
            if (!read_string(r)) return 0;
            const unsigned char* s = (const unsigned char*)r->sb;
            int cp = -1;
            if (r->sblen == 1) cp = s[0];
            else if (r->sblen == 2 && (s[0] & 0xE0) == 0xC0) cp = ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
            else if (r->sblen == 3 && (s[0] & 0xF0) == 0xE0) cp = ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
            if (cp < 0) { convert_fail(r, tid); return 0; }
            *out = vchar(cp);
            return 1;
        }
        case T_ENUM: {
            if (ch == '"') {
                if (!(c->flags & F_STRENUM)) break;
                if (!read_string(r)) return 0;
                int v;
                if (!enum_from_text(P, t->cls, r->sb, F_ENUMPOL(c->flags), &v)) { convert_fail(r, tid); return 0; }
                *out = vint(v);
                return 1;
            }
            if (!(ch == '-' || (ch >= '0' && ch <= '9'))) break;
            if (!read_integer(r, tid, INT32_MIN, INT32_MAX, &x)) return 0;
            *out = vint((int)x);
            return 1;
        }
        case T_CLASS: case T_STRUCT: {
            if (ch != '{') break;
            if (!read_object(r, tid, t->cls, out)) return 0;
            ms_vm_pop_root(c->vm);
            return 1;
        }
        case T_LIST: case T_SEQ: {
            if (ch != '[') break;
            if (!read_items(r, t->elem, out)) return 0;
            ms_vm_pop_root(c->vm);
            return 1;
        }
        case T_ARRAY: {
            if (t->rank == 2) { not_supported(c, tid, "Serialization and deserialization"); return 0; }
            RtType* et = t->elem >= 0 ? &P->types[t->elem] : NULL;
            if (et && et->kind == T_BYTE) {                 /* byte[]: base64 */
                if (ch != '"') break;
                if (!read_string(r)) return 0;
                int n = r->sblen;
                while (n > 0 && r->sb[n - 1] == '=') n--;
                if ((r->sblen % 4) != 0 || r->sblen - n > 2) { convert_fail(r, tid); return 0; }
                int outn = n * 3 / 4;
                uint8_t* bytes = (uint8_t*)malloc(outn ? outn : 1);
                if (!bytes) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
                unsigned acc = 0; int bits = 0, o = 0;
                for (int i = 0; i < n; i++) {
                    int v = base64_val((unsigned char)r->sb[i]);
                    if (v < 0) { free(bytes); convert_fail(r, tid); return 0; }
                    acc = acc << 6 | (unsigned)v; bits += 6;
                    if (bits >= 8) { bits -= 8; if (o < outn) bytes[o++] = (uint8_t)(acc >> bits); }
                }
                *out = vm_make_bytes(c->vm, bytes, o);
                free(bytes);
                if (out->t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
                return 1;
            }
            if (ch != '[') break;
            Value list;
            if (!read_items(r, t->elem, &list)) return 0;
            ObjList* l = (ObjList*)list.as.o;
            Value arr = vm_make_array(c->vm, l->len);
            if (arr.t == V_NULL) { ms_vm_fail(c->vm, "out of memory"); c->failed = 1; return 0; }
            memcpy(((ObjArray*)arr.as.o)->items, l->items, sizeof(Value) * (size_t)l->len);
            ms_vm_pop_root(c->vm);
            *out = arr;
            return 1;
        }
        case T_DICT: {
            if (ch != '{') break;
            if (!read_dict(r, tid, t->key, t->elem, out)) return 0;
            ms_vm_pop_root(c->vm);
            return 1;
        }
        default:
            not_supported(c, tid, "Deserialization");
            return 0;
    }
    /* the JSON has another kind of value: read it (so the position is after it, as in .NET) and fail */
    if (ch == '{' || ch == '[') r->pos++;
    else if (!skip_value(r)) return 0;
    convert_fail(r, tid);
    return 0;
}

/* __Json.Read(json, type, flags) */
static Value n_read(VM* vm, Value* a) {
    R r; memset(&r, 0, sizeof r);
    r.c.vm = vm; r.c.P = vm->p; r.c.flags = a[2].as.i; r.c.maxDepth = opt_depth(r.c.flags);
    strcpy(r.c.path, "$"); r.c.plen = 1; r.c.sp0 = vm->sp;
    if (a[0].t != V_OBJ) { ms_vm_fail_as(vm, "ArgumentNullException", "Value cannot be null. (Parameter 'json')"); return vnone(); }
    ObjString* js = (ObjString*)a[0].as.o;
    r.s = js->chars; r.len = js->len;
    if (r.len >= 3 && (unsigned char)r.s[0] == 0xEF && (unsigned char)r.s[1] == 0xBB && (unsigned char)r.s[2] == 0xBF) r.pos = 3;
    Value v = vnone();
    if (read_value(&r, a[1].as.i, &v)) {
        if (peekc(&r) >= 0 && !r.c.failed) bad_char(&r, "is invalid after a single JSON value. Expected end of data.");
    }
    vm->sp = r.c.sp0;
    free(r.sb);
    return r.c.failed ? vnone() : v;
}

/* ================= the C# side ================= */
static const char JSON_SRC[] =
    "public enum JsonIgnoreCondition { Never, Always, WhenWritingDefault, WhenWritingNull }\n"
    "public enum JsonCommentHandling { Disallow, Skip, Allow }\n"
    "public class JsonNamingPolicy\n"
    "{\n"
    "    internal int __kind;\n"
    "    JsonNamingPolicy(int kind) { __kind = kind; }\n"
    "    public static JsonNamingPolicy CamelCase { get; } = new JsonNamingPolicy(1);\n"
    "    public static JsonNamingPolicy SnakeCaseLower { get; } = new JsonNamingPolicy(2);\n"
    "    public static JsonNamingPolicy SnakeCaseUpper { get; } = new JsonNamingPolicy(3);\n"
    "    public static JsonNamingPolicy KebabCaseLower { get; } = new JsonNamingPolicy(4);\n"
    "    public static JsonNamingPolicy KebabCaseUpper { get; } = new JsonNamingPolicy(5);\n"
    "}\n"
    "public class JsonConverter { }\n"
    "public class JsonStringEnumConverter : JsonConverter\n"
    "{\n"
    "    internal JsonNamingPolicy __policy;\n"
    "    public JsonStringEnumConverter() { }\n"
    "    public JsonStringEnumConverter(JsonNamingPolicy namingPolicy) { __policy = namingPolicy; }\n"
    "    public JsonStringEnumConverter(JsonNamingPolicy namingPolicy, bool allowIntegerValues) { __policy = namingPolicy; }\n"
    "}\n"
    "public class JsonSerializerOptions\n"
    "{\n"
    "    public bool WriteIndented { get; set; }\n"
    "    public bool IncludeFields { get; set; }\n"
    "    public bool PropertyNameCaseInsensitive { get; set; }\n"
    "    public bool IgnoreReadOnlyProperties { get; set; }\n"
    "    public bool AllowTrailingCommas { get; set; }\n"
    "    public JsonCommentHandling ReadCommentHandling { get; set; }\n"
    "    public JsonNamingPolicy PropertyNamingPolicy { get; set; }\n"
    "    public JsonNamingPolicy DictionaryKeyPolicy { get; set; }\n"
    "    public JsonIgnoreCondition DefaultIgnoreCondition { get; set; }\n"
    "    public int MaxDepth { get; set; }\n"
    "    public List<JsonConverter> Converters { get; } = new List<JsonConverter>();\n"
    "    public JsonSerializerOptions() { }\n"
    "    public JsonSerializerOptions(JsonSerializerOptions options)\n"
    "    {\n"
    "        WriteIndented = options.WriteIndented; IncludeFields = options.IncludeFields;\n"
    "        PropertyNameCaseInsensitive = options.PropertyNameCaseInsensitive; IgnoreReadOnlyProperties = options.IgnoreReadOnlyProperties;\n"
    "        AllowTrailingCommas = options.AllowTrailingCommas; ReadCommentHandling = options.ReadCommentHandling;\n"
    "        PropertyNamingPolicy = options.PropertyNamingPolicy; DictionaryKeyPolicy = options.DictionaryKeyPolicy;\n"
    "        DefaultIgnoreCondition = options.DefaultIgnoreCondition; MaxDepth = options.MaxDepth;\n"
    "        foreach (JsonConverter c in options.Converters) Converters.Add(c);\n"
    "    }\n"
    "    public static JsonSerializerOptions Default { get; } = new JsonSerializerOptions();\n"
    "    internal int __Flags()\n"
    "    {\n"
    "        int f = (WriteIndented ? 1 : 0) | (IncludeFields ? 2 : 0) | (PropertyNameCaseInsensitive ? 4 : 0) | (IgnoreReadOnlyProperties ? 8 : 0)\n"
    "            | (AllowTrailingCommas ? 32 : 0) | (ReadCommentHandling == JsonCommentHandling.Skip ? 64 : 0);\n"
    "        if (ReadCommentHandling == JsonCommentHandling.Allow) throw new ArgumentOutOfRangeException(\"value\", \"Comments cannot be stored when deserializing objects, only the Skip and Disallow comment handling modes are supported.\");\n"
    "        if (PropertyNamingPolicy != null) f |= PropertyNamingPolicy.__kind << 8;\n"
    "        if (DictionaryKeyPolicy != null) f |= DictionaryKeyPolicy.__kind << 12;\n"
    "        if (DefaultIgnoreCondition == JsonIgnoreCondition.Always) throw new ArgumentException(\"The value cannot be 'JsonIgnoreCondition.Always'.\", \"value\");\n"
    "        f |= (int)DefaultIgnoreCondition << 16;\n"
    "        foreach (JsonConverter c in Converters)\n"
    "            if (c is JsonStringEnumConverter e) { f |= 16; if (e.__policy != null) f |= e.__policy.__kind << 20; }\n"
    "        if (MaxDepth < 0) throw new ArgumentOutOfRangeException(\"value\", \"Max depth must be positive.\");\n"
    "        f |= (MaxDepth > 255 ? 255 : MaxDepth) << 24;\n"
    "        return f;\n"
    "    }\n"
    "}\n"
    "public class JsonException : Exception\n"
    "{\n"
    "    public JsonException() : base(\"The JSON value could not be converted.\") { }\n"
    "    public JsonException(string message) : base(message) { }\n"
    "    public JsonException(string message, Exception innerException) : base(message, innerException) { }\n"
    "}\n"
    "public static class JsonSerializer\n"
    "{\n"
    "    static int __Opts(JsonSerializerOptions options) => options == null ? 0 : options.__Flags();\n"
    "    public static string Serialize<TValue>(TValue value, JsonSerializerOptions options = null)\n"
    "        => __Json.Write((object)value, __TypeId<TValue>(), __Opts(options));\n"
    "    public static TValue Deserialize<TValue>(string json, JsonSerializerOptions options = null)\n"
    "        => (TValue)__Json.Read(json, __TypeId<TValue>(), __Opts(options));\n"
    "}\n";

static const NativeDef json_natives[] = {
    {"__Json", "Write", 3, {T_OBJECT, I, I}, S, n_write},
    {"__Json", "Read", 3, {S, I, I}, T_OBJECT, n_read},
};

void lib_register_json(void) { MS_REGISTER(json_natives); ms_register_source(JSON_SRC); }
