/* MiniSharp - a light index of the project's code for the editor (see codeindex.h).
 * It reads the text, not the AST: class bodies give the members, and a name's type comes from
 * the nearest declaration ("Ship s", "var s = new Ship()", "foreach (var b in bullets)").
 * Built-in classes (Console, Math, string...) come from the registered tables (ms_register). */
#include "codeindex.h"
#include "ms.h"
#include "vm.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEPTH 6

static int is_id0(int c) { return isalpha(c) || c == '_'; }
static int is_id(int c) { return isalnum(c) || c == '_'; }

static const char* MODIFIERS[] = { "public", "private", "protected", "internal", "static", "const", "readonly",
                                   "override", "virtual", "sealed", "abstract", NULL };
/* words that can come before a name without being its type */
static const char* NOT_TYPES[] = { "return", "new", "in", "else", "case", "out", "ref", "using", "namespace", "class", "interface",
                                   "yield", "throw", "is", "as", "goto", NULL };

static int in_list(const char** list, const char* s, int n) {
    for (int i = 0; list[i]; i++) if ((int)strlen(list[i]) == n && !memcmp(list[i], s, n)) return 1;
    return 0;
}

/* a class body starts at text t, position start; its end is set at the matching '}'. -1 = no memory */
static int add_range(CodeIndex* ci, int cls, int t, int start, int end) {
    if (ci->nranges == ci->capranges) {
        int cap = ci->capranges ? ci->capranges * 2 : 64;
        CIRange* r = (CIRange*)realloc(ci->ranges, sizeof(CIRange) * cap);
        if (!r) return -1;
        ci->ranges = r; ci->capranges = cap;
    }
    CIRange* r = &ci->ranges[ci->nranges];
    r->cls = cls; r->text = t; r->start = start; r->end = end;
    return ci->nranges++;
}

static int add_class(CodeIndex* ci, const char* name, int nlen, const char* ns) {
    if (ci->nclasses == ci->capclasses) {
        int cap = ci->capclasses ? ci->capclasses * 2 : 64;
        if (cap > 1024) return -1;
        CIClass* c = (CIClass*)realloc(ci->cls, sizeof(CIClass) * cap);
        if (!c) return -1;
        ci->cls = c; ci->capclasses = cap;
    }
    CIClass* k = &ci->cls[ci->nclasses];
    snprintf(k->name, sizeof k->name, "%.*s", nlen, name);
    snprintf(k->ns, sizeof k->ns, "%s", ns);
    k->bases[0] = 0; k->isEnum = 0;
    return ci->nclasses++;
}

/* remembers namespace ns and the ones around it */
static void add_ns(CodeIndex* ci, const char* ns) {
    char buf[48];
    snprintf(buf, sizeof buf, "%s", ns);
    for (int l = (int)strlen(buf); l > 0; ) {
        buf[l] = 0;
        int dup = 0;
        for (int i = 0; i < ci->nns && !dup; i++) dup = !strcmp(ci->nss[i], buf);
        if (!dup && ci->nns < 32) snprintf(ci->nss[ci->nns++], 48, "%s", buf);
        while (l > 0 && buf[l - 1] != '.') l--;
        if (l > 0) l--;
    }
}

/* "World.Item" -> "Item", "List<World.Item>" -> "List<Item>": the index knows classes by their short names */
static void strip_ns(char* type) {
    char* o = type;
    for (const char* p = type; *p; ) {
        if (is_id0((unsigned char)*p)) {
            const char* e = p;
            while (is_id((unsigned char)*e)) e++;
            if (*e == '.' && is_id0((unsigned char)e[1])) { p = e + 1; continue; }   /* a namespace or outer class part */
            while (p < e) *o++ = *p++;
            continue;
        }
        *o++ = *p++;
    }
    *o = 0;
}

static void add_member(CodeIndex* ci, int cls, const char* type, const char* name, int nlen, const char* sig, int isMethod, int access) {
    if (ci->n == ci->cap) {
        int cap = ci->cap ? ci->cap * 2 : 64;
        CIMember* m = (CIMember*)realloc(ci->m, sizeof(CIMember) * cap);
        if (!m) return;
        ci->m = m; ci->cap = cap;
    }
    CIMember* m = &ci->m[ci->n++];
    snprintf(m->cls, sizeof m->cls, "%s", ci->cls[cls].name);
    snprintf(m->name, sizeof m->name, "%.*s", nlen, name);
    snprintf(m->type, sizeof m->type, "%s", type);
    snprintf(m->sig, sizeof m->sig, "%s", sig);
    m->isMethod = (char)isMethod;
    m->access = (char)access;
}

static int skip_string(const char* s, int p) {
    char q = s[p++];
    while (s[p] && s[p] != q && s[p] != '\n') p += s[p] == '\\' && s[p + 1] ? 2 : 1;
    return s[p] == q ? p + 1 : p;
}

/* "<...>" from s[p] == '<'; returns the position after the matching '>' */
static int skip_generic(const char* s, int p) {
    int d = 0;
    for (; s[p]; p++) {
        if (s[p] == '<') d++;
        else if (s[p] == '>' && --d == 0) return p + 1;
        else if (!is_id(s[p]) && s[p] != ',' && s[p] != ' ' && s[p] != '[' && s[p] != ']') return p;
    }
    return p;
}

/* a type at s[p]: Name, A.Name, Name<...>, Name[] ...; returns its end or p if none */
static int read_type(const char* s, int p) {
    if (!is_id0((unsigned char)s[p])) return p;
    while (is_id((unsigned char)s[p]) || (s[p] == '.' && is_id0((unsigned char)s[p + 1]))) p++;
    if (s[p] == '<') p = skip_generic(s, p);
    while (s[p] == '[' && s[p + 1] == ']') p += 2;
    if (s[p] == '[' && s[p + 1] == ',' && s[p + 2] == ']') p += 3;     /* T[,] */
    return p;
}

static int skip_sp(const char* s, int p) { while (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r') p++; return p; }

/* access after modifier word w: private, protected (also "private protected"); others keep it */
static int mod_access(const char* w, int n, int access) {
    if (n == 7 && !memcmp(w, "private", 7) && access == CI_PUBLIC) return CI_PRIVATE;
    if (n == 9 && !memcmp(w, "protected", 9)) return CI_PROTECTED;
    return access;
}

/* one member declaration in a class body starting at s[p] (after the modifiers that gave 'access');
 * returns where its head ends (';', '{' or '=') */
static int member(CodeIndex* ci, int cls, const char* s, int p, int access) {
    /* the head without comments, on one line */
    char head[300];
    int n = 0, par = 0, q = p;
    while (s[q]) {
        char c = s[q];
        if (c == '/' && s[q + 1] == '/') { while (s[q] && s[q] != '\n') q++; continue; }
        if (c == '/' && s[q + 1] == '*') { q += 2; while (s[q] && !(s[q] == '*' && s[q + 1] == '/')) q++; if (s[q]) q += 2; continue; }
        if (par == 0 && (c == ';' || c == '{' || c == '=' || c == '}')) break;
        if (c == '(') par++;
        if (c == ')') par--;
        if (n < (int)sizeof head - 1) head[n++] = (c == '\n' || c == '\r' || c == '\t') ? ' ' : c;
        q++;
    }
    head[n] = 0;
    int i = skip_sp(head, 0);
    for (;;) {                                  /* modifiers */
        int e = i;
        while (is_id((unsigned char)head[e])) e++;
        if (e > i && in_list(MODIFIERS, head + i, e - i)) {
            access = mod_access(head + i, e - i, access);
            i = skip_sp(head, e);
        }
        else break;
    }
    if (!strncmp(head + i, "class ", 6) || !strncmp(head + i, "interface ", 10) || !strncmp(head + i, "struct ", 7) || !strncmp(head + i, "enum ", 5)) return q;
    int ts = i, te = read_type(head, i);
    if (te == ts) return q;
    char type[48];
    snprintf(type, sizeof type, "%.*s", te - ts, head + ts);
    strip_ns(type);
    i = skip_sp(head, te);
    if (head[i] == '(') return q;               /* constructor */
    int ns = i;
    while (is_id((unsigned char)head[i])) i++;
    int nlen = i - ns;
    if (!nlen) return q;
    if (nlen == 8 && !strncmp(head + ns, "operator", 8)) return q;     /* 'V2 operator +(...)': not a member to suggest */
    i = skip_sp(head, i);
    char sig[160];
    if (head[i] == '(') {                       /* method: "void Hit(int dmg)" */
        int e = i, d = 0;
        for (; head[e]; e++) { if (head[e] == '(') d++; else if (head[e] == ')' && --d == 0) { e++; break; } }
        snprintf(sig, sizeof sig, "%s %.*s%.*s", type, nlen, head + ns, e - i, head + i);
        add_member(ci, cls, type, head + ns, nlen, sig, 1, access);
        return q;
    }
    for (;;) {                                  /* fields: "float x, y" */
        snprintf(sig, sizeof sig, "%s %.*s", type, nlen, head + ns);
        add_member(ci, cls, type, head + ns, nlen, sig, 0, access);
        if (head[i] != ',') break;
        i = skip_sp(head, i + 1);
        ns = i;
        while (is_id((unsigned char)head[i])) i++;
        nlen = i - ns;
        if (!nlen) break;
        i = skip_sp(head, i);
    }
    if (s[q] != '=') return q;
    /* "float x = 200, y;": more names after an initializer */
    for (int r = q + 1, d = 0; s[r] && s[r] != ';'; r++) {
        if (s[r] == '"' || s[r] == '\'') { r = skip_string(s, r) - 1; continue; }
        if (strchr("([{", s[r])) d++;
        else if (strchr(")]}", s[r])) { if (--d < 0) break; }
        else if (s[r] == ',' && d == 0) {
            int a = skip_sp(s, r + 1), b = a;
            while (is_id((unsigned char)s[b])) b++;
            if (b == a) break;
            snprintf(sig, sizeof sig, "%s %.*s", type, b - a, s + a);
            add_member(ci, cls, type, s + a, b - a, sig, 0, access);
        }
    }
    return q;
}

static void scan(CodeIndex* ci, int t) {
    const char* s = ci->texts[t];
    int depth = 0, stackDepth[16], stackCls[16], stackRange[16], nstack = 0, pending = -1, atStart = 0, acc = CI_PUBLIC;
    char ns[48] = "";                           /* the namespace here; a block 'namespace X { }' saves the outer one */
    int nsDepth[8], nsLen[8], nns = 0, nsPending = -1;
    for (int p = 0; s[p]; ) {
        char c = s[p];
        int inBody = nstack && depth == stackDepth[nstack - 1];
        if (!atStart) acc = CI_PUBLIC;          /* modifiers count only right before a member */
        if (c == '/' && s[p + 1] == '/') { while (s[p] && s[p] != '\n') p++; continue; }
        if (c == '/' && s[p + 1] == '*') { p += 2; while (s[p] && !(s[p] == '*' && s[p + 1] == '/')) p++; if (s[p]) p += 2; continue; }
        if (c == '"' || c == '\'') { p = skip_string(s, p); atStart = 0; continue; }
        if (c == '{') {
            depth++;
            if (nsPending >= 0) {
                if (nns < 8) { nsDepth[nns] = depth; nsLen[nns] = nsPending; nns++; }
                nsPending = -1;
            }
            if (pending >= 0 && nstack < 16) {
                stackDepth[nstack] = depth; stackCls[nstack] = pending;
                stackRange[nstack] = add_range(ci, pending, t, p + 1, (int)strlen(s));
                nstack++;
                pending = -1;
            }
            atStart = nstack && depth == stackDepth[nstack - 1];
            p++; continue;
        }
        if (c == '}') {
            if (nstack && depth == stackDepth[nstack - 1]) {
                nstack--;
                if (stackRange[nstack] >= 0) ci->ranges[stackRange[nstack]].end = p;
            }
            if (nns && depth == nsDepth[nns - 1]) ns[nsLen[--nns]] = 0;
            depth--;
            atStart = nstack && depth == stackDepth[nstack - 1];
            p++; continue;
        }
        if (c == ';') { atStart = inBody; p++; continue; }
        if (isspace((unsigned char)c)) { p++; continue; }
        if (c == '[' && atStart) { while (s[p] && s[p] != ']') p++; continue; }     /* [attribute] */
        if (is_id0((unsigned char)c)) {
            int e = p;
            while (is_id((unsigned char)s[e])) e++;
            if (atStart && in_list(MODIFIERS, s + p, e - p)) { acc = mod_access(s + p, e - p, acc); p = e; continue; }     /* 'public enum X' inside a class */
            if (!nstack && e - p == 9 && !memcmp(s + p, "namespace", 9)) {          /* namespace A.B { or namespace A.B; */
                int a = skip_sp(s, e), b = a;
                while (is_id((unsigned char)s[b]) || (s[b] == '.' && is_id0((unsigned char)s[b + 1]))) b++;
                int len = (int)strlen(ns), z = skip_sp(s, b);
                if (b > a) {
                    if (s[z] == '{') nsPending = len;                                /* restored at its '}' */
                    snprintf(ns + len, sizeof ns - len, "%s%.*s", len ? "." : "", b - a, s + a);
                    add_ns(ci, ns);
                }
                p = b; atStart = 0; continue;
            }
            int isEnum = e - p == 4 && !memcmp(s + p, "enum", 4);
            if ((e - p == 5 && !memcmp(s + p, "class", 5)) || (e - p == 9 && !memcmp(s + p, "interface", 9)) ||
                (e - p == 6 && !memcmp(s + p, "struct", 6)) || isEnum) {
                int ns2 = skip_sp(s, e), ne = ns2;
                while (is_id((unsigned char)s[ne])) ne++;
                int k = ne > ns2 ? add_class(ci, s + ns2, ne - ns2, ns) : -1;
                if (k >= 0) {
                    ci->cls[k].isEnum = (char)isEnum;
                    pending = k;
                    int b = skip_sp(s, ne);
                    if (s[b] == ':') {                  /* class Boss : Enemy, IHealable */
                        int n = 0;
                        for (b = skip_sp(s, b + 1); is_id0((unsigned char)s[b]); ) {
                            int be = b;
                            while (is_id((unsigned char)s[be]) || (s[be] == '.' && is_id0((unsigned char)s[be + 1]))) be++;
                            int bs = be;                    /* World.Creature -> Creature */
                            while (bs > b && s[bs - 1] != '.') bs--;
                            char* bk = ci->cls[k].bases;
                            int w = snprintf(bk + n, sizeof ci->cls[k].bases - n, "%s%.*s", n ? " " : "", be - bs, s + bs);
                            if (w > 0 && w < (int)sizeof ci->cls[k].bases - n) n += w;
                            b = skip_sp(s, be);
                            if (s[b] != ',') break;
                            b = skip_sp(s, b + 1);
                        }
                        ne = b;
                    }
                }
                p = ne; atStart = 0; continue;
            }
            if (atStart && inBody && ci->cls[stackCls[nstack - 1]].isEnum) {      /* enum Dir { Up, Down = 4 }: each name is a member */
                int k = stackCls[nstack - 1];
                char sig[80];
                snprintf(sig, sizeof sig, "%s %.*s", ci->cls[k].name, e - p, s + p);
                add_member(ci, k, ci->cls[k].name, s + p, e - p, sig, 0, CI_PUBLIC);
                for (p = e; s[p] && s[p] != ',' && s[p] != '}'; p++) {}     /* skip '= value' */
                if (s[p] == ',') p++;
                continue;
            }
            if (atStart && inBody) { p = member(ci, stackCls[nstack - 1], s, p, acc); acc = CI_PUBLIC; atStart = 0; continue; }
            p = e; atStart = 0; continue;
        }
        atStart = 0;
        p++;
    }
}

/* drops the library's classes (from index ncls on) that the project declares itself, with their members (from nm on);
   the library texts' ranges (from nr on) go too: the cursor is never in them, and they would point at moved classes */
static void drop_shadowed(CodeIndex* ci, int ncls, int nm, int nr) {
    ci->nranges = nr;
    int k = ncls;
    for (int i = ncls; i < ci->nclasses; i++) {
        int own = 0;
        for (int j = 0; j < ncls && !own; j++) own = !strcmp(ci->cls[j].name, ci->cls[i].name);
        if (!own) ci->cls[k++] = ci->cls[i];
    }
    ci->nclasses = k;
    k = nm;
    for (int i = nm; i < ci->n; i++) {
        int own = 0;
        for (int j = 0; j < ncls && !own; j++) own = !strcmp(ci->cls[j].name, ci->m[i].cls);
        if (!own) ci->m[k++] = ci->m[i];
    }
    ci->n = k;
}

void ci_build(CodeIndex* ci, const char** texts, int ntexts) {
    ci->n = 0; ci->nclasses = 0; ci->nns = 0;
    ci->nranges = 0;
    /* the C# classes of modules too (IsoWorld...): all of them for the API list (no texts), else those the program
       turns on with 'using Name;' */
    const char* mods[MS_MAX_MODULES];
    int nmods = 0;
    for (int i = 0; i < ms_module_count(); i++) {
        const MsModule* m = ms_module_at(i);
        if (!m->source) continue;
        int on = ntexts == 0;
        char u[80];
        snprintf(u, sizeof u, "using %s;", m->name);
        for (int t = 0; t < ntexts && !on; t++) if (texts[t] && strstr(texts[t], u)) on = 1;
        if (on) mods[nmods++] = m->source;
    }
    int total = ntexts + ms_nsources + nmods;
    const char** all = (const char**)realloc(ci->all, sizeof(char*) * (total > 0 ? total : 1));
    if (!all) total = ntexts;
    else {
        ci->all = all;
        for (int t = 0; t < ntexts; t++) all[t] = texts[t];
        for (int t = 0; t < ms_nsources; t++) all[ntexts + t] = ms_sources[t];
        for (int t = 0; t < nmods; t++) all[ntexts + ms_nsources + t] = mods[t];
        texts = all;
    }
    ci->texts = texts; ci->ntexts = total;
    for (int t = 0; t < ntexts; t++) scan(ci, t);
    int ncls = ci->nclasses, nm = ci->n, nr = ci->nranges;
    for (int t = ntexts; t < total; t++) scan(ci, t);
    drop_shadowed(ci, ncls, nm, nr);
}

void ci_free(CodeIndex* ci) { free(ci->m); free(ci->cls); free(ci->ranges); free(ci->all); memset(ci, 0, sizeof *ci); }

const char* ci_class_at(const CodeIndex* ci, int t, int pos) {
    const char* best = NULL;
    int bestStart = -1;
    for (int i = 0; i < ci->nranges; i++) {
        const CIRange* r = &ci->ranges[i];
        if (r->text == t && pos >= r->start && pos <= r->end && r->start > bestStart) { best = ci->cls[r->cls].name; bestStart = r->start; }
    }
    return best;
}

/* ---------- types ---------- */
static int is_user_class(const CodeIndex* ci, const char* s, int n) {
    for (int i = 0; i < ci->nclasses; i++) if ((int)strlen(ci->cls[i].name) == n && !memcmp(ci->cls[i].name, s, n)) return 1;
    return 0;
}
static int is_ns(const CodeIndex* ci, const char* s, int n) {
    for (int i = 0; i < ci->nns; i++) if ((int)strlen(ci->nss[i]) == n && !memcmp(ci->nss[i], s, n)) return 1;
    return 0;
}
/* start of the a.b.c chain of names that ends with the name starting at s[ns] */
static int chain_start(const char* s, int ns) {
    while (ns > 1 && s[ns - 1] == '.' && is_id((unsigned char)s[ns - 2])) {
        ns--;
        while (ns > 0 && is_id((unsigned char)s[ns - 1])) ns--;
    }
    return ns;
}
static int is_builtin_class(const char* s, int n) {
    for (int i = 0; i < ms_nnatives; i++) if ((int)strlen(ms_natives[i].cls) == n && !memcmp(ms_natives[i].cls, s, n)) return 1;
    for (int i = 0; i < ms_nconsts; i++) if ((int)strlen(ms_consts[i].cls) == n && !memcmp(ms_consts[i].cls, s, n)) return 1;
    return 0;
}

static int has_word(const char* list, const char* w) {
    int n = (int)strlen(w);
    for (const char* p = list; (p = strstr(p, w)) != NULL; p++)
        if ((p == list || p[-1] == ' ') && (p[n] == ' ' || !p[n])) return 1;
    return 0;
}

/* the classes a member of 'type' can come from: the class itself, then its base classes and interfaces */
/* the length of a type's name without its type arguments: "Stack<int>" -> 5 */
static int name_len(const char* s, int len) {
    const char* lt = memchr(s, '<', len);
    return lt ? (int)(lt - s) : len;
}

static int lineage(const CodeIndex* ci, const char* type, const char** out, int max) {
    int n = 0;
    if (max > 0) out[n++] = type;
    for (int q = 0; q < n && n < max; q++) {
        int k = -1, ql = name_len(out[q], (int)strlen(out[q]));
        for (int i = 0; i < ci->nclasses; i++)
            if ((int)strlen(ci->cls[i].name) == ql && !memcmp(ci->cls[i].name, out[q], ql)) { k = i; break; }
        if (k < 0) continue;
        if (q == 0 && out[0] != ci->cls[k].name) out[0] = ci->cls[k].name;     /* Stack<int>: its members are Stack's */
        for (const char* b = ci->cls[k].bases; *b && n < max; ) {
            const char* e = strchr(b, ' ');
            int len = e ? (int)(e - b) : (int)strlen(b);
            int bl = name_len(b, len);
            for (int i = 0; i < ci->nclasses; i++)
                if ((int)strlen(ci->cls[i].name) == bl && !memcmp(ci->cls[i].name, b, bl)) {
                    int dup = 0;
                    for (int j = 0; j < n; j++) dup |= !strcmp(out[j], ci->cls[i].name);
                    if (!dup && n < max) out[n++] = ci->cls[i].name;
                }
            b += len + (e ? 1 : 0);
        }
    }
    return n;
}

/* "Dictionary<string, List<int>>" -> the n-th type argument */
static int type_arg(const char* type, int n, char* out, int cap) {
    const char* p = strchr(type, '<');
    if (!p) return 0;
    p++;
    for (int k = 0; ; k++) {
        while (*p == ' ') p++;
        const char* s = p;
        int d = 0;
        while (*p && !(d == 0 && (*p == ',' || *p == '>'))) { if (*p == '<') d++; if (*p == '>') d--; p++; }
        if (k == n) { snprintf(out, cap, "%.*s", (int)(p - s), s); return 1; }
        if (*p != ',') return 0;
        p++;
    }
}

static int element_type(const char* base, char* out, int cap) {
    int n = (int)strlen(base);
    if (n > 2 && !strcmp(base + n - 2, "[]")) { snprintf(out, cap, "%.*s", n - 2, base); return 1; }
    if (n > 3 && !strcmp(base + n - 3, "[,]")) { snprintf(out, cap, "%.*s", n - 3, base); return 1; }
    if (!strncmp(base, "List<", 5)) return type_arg(base, 0, out, cap);
    if (!strcmp(base, "string")) { snprintf(out, cap, "char"); return 1; }
    if (!strncmp(base, "Dictionary<", 11)) { snprintf(out, cap, "KeyValuePair%s", base + 10); return 1; }
    return 0;
}

static const char* code_name(int k) {
    switch (k) { case T_INT: return "int"; case T_FLOAT: return "float"; case T_LONG: return "long"; case T_DOUBLE: return "double"; case T_BOOL: return "bool";
                 case T_STRING: return "string"; case T_CHAR: return "char"; case T_BYTE: return "byte"; case T_SBYTE: return "sbyte"; case T_SHORT: return "short"; case T_USHORT: return "ushort"; case T_BYTEARR: return "byte[]"; default: return NULL; }
}

static int type_of_member(const CodeIndex* ci, const char* owner, const char* name, char* out, int cap) {
    const char* from[16];
    int nf = lineage(ci, owner, from, 16);
    for (int f = 0; f < nf; f++)
        for (int i = 0; i < ci->n; i++)
            if (!strcmp(ci->m[i].cls, from[f]) && !strcmp(ci->m[i].name, name)) { snprintf(out, cap, "%s", ci->m[i].type); return 1; }
    if (!strcmp(name, "Count") || !strcmp(name, "Length") || !strcmp(name, "IndexOf")) { snprintf(out, cap, "int"); return 1; }
    if (!strncmp(owner, "KeyValuePair<", 13)) return type_arg(owner, !strcmp(name, "Key") ? 0 : 1, out, cap);
    if (!strncmp(owner, "Dictionary<", 11) && (!strcmp(name, "Keys") || !strcmp(name, "Values"))) {
        char a[48];
        if (!type_arg(owner, !strcmp(name, "Keys") ? 0 : 1, a, sizeof a)) return 0;
        snprintf(out, cap, "List<%s>", a);
        return 1;
    }
    const char* cls = !strcmp(owner, "string") ? ".string" : owner;
    for (int i = 0; i < ms_nnatives; i++)
        if (!strcmp(ms_natives[i].cls, cls) && !strcmp(ms_natives[i].name, name) && code_name(ms_natives[i].ret)) {
            snprintf(out, cap, "%s", code_name(ms_natives[i].ret));
            return 1;
        }
    return 0;
}

static int resolve_end(const CodeIndex* ci, int t, int end, char* type, int cap, int depth);

/* s[o] starts a whole-word use of a name; is it its declaration? then its type */
static int decl_at(const CodeIndex* ci, int t, int o, int nlen, char* type, int cap, int depth) {
    const char* s = ci->texts[t];
    int a = skip_sp(s, o + nlen);
    int isIn = s[a] == 'i' && s[a + 1] == 'n' && !is_id((unsigned char)s[a + 2]);
    if (!isIn && !strchr("=;,)", s[a])) return 0;
    if (s[a] == '=' && s[a + 1] == '=') return 0;
    /* the type just before it */
    int p = o;
    while (p > 0 && (s[p - 1] == ' ' || s[p - 1] == '\t')) p--;
    int te = p;
    if (p >= 3 && s[p - 1] == ']' && s[p - 2] == ',' && s[p - 3] == '[') p -= 3;      /* int[,] t */
    while (p >= 2 && s[p - 1] == ']' && s[p - 2] == '[') p -= 2;
    if (p > 0 && s[p - 1] == '>') {
        int d = 0;
        while (p > 0) { p--; if (s[p] == '>') d++; else if (s[p] == '<' && --d == 0) break; }
    }
    int ts = p;
    while (ts > 0 && is_id((unsigned char)s[ts - 1])) ts--;
    if (ts == p || !is_id0((unsigned char)s[ts]) || in_list(NOT_TYPES, s + ts, p - ts)) return 0;
    int full = chain_start(s, ts);              /* World.Item x */
    if (full > 0 && s[full - 1] == '.') return 0;
    if (p - ts != 3 || memcmp(s + ts, "var", 3)) { snprintf(type, cap, "%.*s", te - full, s + full); strip_ns(type); return 1; }
    /* var: from what it is given */
    if (isIn) {                                 /* foreach (var b in bullets) */
        int c = a + 2, d = 0;
        for (; s[c]; c++) { if (s[c] == '(') d++; else if (s[c] == ')') { if (d == 0) break; d--; } }
        char coll[48];
        return resolve_end(ci, t, c, coll, sizeof coll, depth + 1) && element_type(coll, type, cap);
    }
    if (s[a] != '=') return 0;
    int v = skip_sp(s, a + 1);
    if (!strncmp(s + v, "new ", 4)) {
        int ns = skip_sp(s, v + 4), ne = read_type(s, ns);
        if (ne == ns) return 0;
        if (s[ne] == '[') {                     /* new int[3] -> int[]; new int[2, 3] / new int[,] { .. } -> int[,] */
            int q = ne + 1, d = 0, rect = 0;
            for (; s[q] && !(s[q] == ']' && d == 0); q++) {
                if (s[q] == '(' || s[q] == '[') d++;
                else if (s[q] == ')' || s[q] == ']') d--;
                else if (s[q] == ',' && d == 0) rect = 1;
            }
            snprintf(type, cap, rect ? "%.*s[,]" : "%.*s[]", ne - ns, s + ns);
        }
        else snprintf(type, cap, "%.*s", ne - ns, s + ns);
        strip_ns(type);
        return 1;
    }
    if (s[v] == '"') { snprintf(type, cap, "string"); return 1; }
    int e = v, d = 0;                           /* the initializer ends at ';' */
    for (; s[e] && !(d == 0 && (s[e] == ';' || s[e] == ',')); e++) { if (strchr("([{", s[e])) d++; if (strchr(")]}", s[e])) d--; }
    return resolve_end(ci, t, e, type, cap, depth + 1);
}

/* the declaration of 'name' closest before 'before' in text t */
static int find_decl(const CodeIndex* ci, int t, int before, const char* name, char* type, int cap, int depth) {
    const char* s = ci->texts[t];
    int n = (int)strlen(name);
    for (int p = before - n; p >= 0; p--) {
        if (memcmp(s + p, name, n) || (p > 0 && is_id((unsigned char)s[p - 1])) || is_id((unsigned char)s[p + n])) continue;
        if (decl_at(ci, t, p, n, type, cap, depth)) return 1;
    }
    return 0;
}

/* the value named s[ns..ne): a variable, field, class or (isCall) method */
static int name_type(const CodeIndex* ci, int t, int ns, int ne, char* type, int cap, int depth) {
    const char* s = ci->texts[t];
    char name[48];
    snprintf(name, sizeof name, "%.*s", ne - ns, s + ns);
    int q = ns, cs = chain_start(s, ns);
    if (is_ns(ci, s + cs, ne - cs)) { snprintf(type, cap, "namespace %.*s", ne - cs, s + cs); return 1; }   /* World.Monsters */
    if (cs < ns && is_ns(ci, s + cs, ns - 1 - cs) && is_user_class(ci, s + ns, ne - ns)) { snprintf(type, cap, "%s", name); return 1; }   /* World.Item */
    while (q > 0 && s[q - 1] == ' ') q--;
    if (q > 0 && s[q - 1] == '.') {             /* owner.name */
        char owner[48];
        return resolve_end(ci, t, q - 1, owner, sizeof owner, depth + 1) && type_of_member(ci, owner, name, type, cap);
    }
    if (!strcmp(name, "this")) {
        const char* c = ci_class_at(ci, t, ns);
        if (c) snprintf(type, cap, "%s", c);
        return c != NULL;
    }
    if (!strcmp(name, "base")) {                /* the first name after ':' */
        const char* c = ci_class_at(ci, t, ns);
        for (int i = 0; c && i < ci->nclasses; i++)
            if (!strcmp(ci->cls[i].name, c) && ci->cls[i].bases[0]) {
                int len = (int)strcspn(ci->cls[i].bases, " ");
                snprintf(type, cap, "%.*s", len, ci->cls[i].bases);
                return 1;
            }
        return 0;
    }
    if (is_user_class(ci, s + ns, ne - ns) || is_builtin_class(s + ns, ne - ns)) { snprintf(type, cap, "%s", name); return 1; }
    if (find_decl(ci, t, ns, name, type, cap, depth)) return 1;
    const char* c = ci_class_at(ci, t, ns);     /* a field or method of this class or a base class */
    return c && type_of_member(ci, c, name, type, cap);
}

static int resolve_end(const CodeIndex* ci, int t, int end, char* type, int cap, int depth) {
    if (depth > MAX_DEPTH) return 0;
    const char* s = ci->texts[t];
    int p = end;
    while (p > 0 && (s[p - 1] == ' ' || s[p - 1] == '\t')) p--;
    if (p == 0) return 0;
    char c = s[p - 1];
    if (c == ']' || c == ')') {
        char open = c == ']' ? '[' : '(';
        int o = p - 1, d = 0;
        for (; o >= 0; o--) { if (s[o] == c) d++; else if (s[o] == open && --d == 0) break; }
        if (o < 0) return 0;
        if (c == ']') {
            char base[48];
            return resolve_end(ci, t, o, base, sizeof base, depth + 1) && element_type(base, type, cap);
        }
        int ne = o;                             /* a call: the method's return type */
        while (ne > 0 && s[ne - 1] == ' ') ne--;
        int ns = ne;
        while (ns > 0 && is_id((unsigned char)s[ns - 1])) ns--;
        return ns < ne && name_type(ci, t, ns, ne, type, cap, depth);
    }
    if (c == '"') { snprintf(type, cap, "string"); return 1; }
    if (!is_id((unsigned char)c)) return 0;
    int ns = p;
    while (ns > 0 && is_id((unsigned char)s[ns - 1])) ns--;
    if (isdigit((unsigned char)s[ns])) return 0;
    return name_type(ci, t, ns, p, type, cap, depth);
}

int ci_type_before(const CodeIndex* ci, int t, int dot, char* type, int cap) {
    return resolve_end(ci, t, dot, type, cap, 0);
}

/* may code in class 'viewer' (NULL = outside classes) use member m? The same rule as the compiler's can_access */
static int visible(const CodeIndex* ci, const CIMember* m, const char* viewer) {
    if (m->access == CI_PUBLIC) return 1;
    if (!viewer) return 0;
    if (m->access == CI_PRIVATE) return !strcmp(m->cls, viewer);
    const char* from[16];
    int nf = lineage(ci, viewer, from, 16);
    for (int f = 0; f < nf; f++) if (!strcmp(from[f], m->cls)) return 1;
    return 0;
}

void ci_member_names(const CodeIndex* ci, const char* type, const char* viewer, char* out, int cap) {
    int n = 0;
    out[0] = 0;
#define ADD(s) do { int l_ = snprintf(out + n, cap - n, "%s ", (s)); if (l_ > 0 && l_ < cap - n) n += l_; } while (0)
    if (!strncmp(type, "List<", 5)) { ADD("Add Count RemoveAt Clear Contains IndexOf Insert Remove AddRange Find FindAll FindIndex FindLast FindLastIndex Exists TrueForAll RemoveAll ForEach Sort Reverse"); return; }
    if (!strncmp(type, "Dictionary<", 11)) { ADD("ContainsKey TryGetValue Add Remove Count Keys Values Clear ContainsValue"); return; }
    if (!strncmp(type, "KeyValuePair<", 13)) { ADD("Key Value"); return; }
    if (!strncmp(type, "namespace ", 10)) {     /* its classes and the namespaces inside it */
        const char* nsn = type + 10;
        int nl = (int)strlen(nsn);
        for (int i = 0; i < ci->nclasses; i++) if (!strcmp(ci->cls[i].ns, nsn) && !has_word(out, ci->cls[i].name)) ADD(ci->cls[i].name);
        for (int i = 0; i < ci->nns; i++)
            if (!strncmp(ci->nss[i], nsn, nl) && ci->nss[i][nl] == '.' && !strchr(ci->nss[i] + nl + 1, '.') && !has_word(out, ci->nss[i] + nl + 1))
                ADD(ci->nss[i] + nl + 1);
        return;
    }
    if (!strncmp(type, "Func<", 5) || !strncmp(type, "Action", 6) || !strncmp(type, "Predicate<", 10) || !strncmp(type, "Comparison<", 11)) { ADD("Invoke"); return; }
    int tl = (int)strlen(type);
    if (tl > 2 && !strcmp(type + tl - 2, "[]")) { ADD("Length GetLength"); return; }
    if (tl > 3 && !strcmp(type + tl - 3, "[,]")) { ADD("Length GetLength"); return; }
    if (!strcmp(type, "string")) ADD("Length");
    const char* from[16];
    int nf = lineage(ci, type, from, 16);
    for (int f = 0; f < nf; f++)
        for (int i = 0; i < ci->n; i++)
            if (!strcmp(ci->m[i].cls, from[f]) && visible(ci, &ci->m[i], viewer) && !has_word(out, ci->m[i].name)) ADD(ci->m[i].name);   /* an override once */
    const char* cls = !strcmp(type, "string") ? ".string" : type;
    for (int i = 0; i < ms_nnatives; i++)
        if (!strcmp(ms_natives[i].cls, cls) && strncmp(ms_natives[i].name, "__", 2) && !has_word(out, ms_natives[i].name))
            ADD(ms_natives[i].name);                                   /* "__X": helpers of a source class, not shown */
    for (int i = 0; i < ms_nconsts; i++) if (!strcmp(ms_consts[i].cls, type)) ADD(ms_consts[i].name);
#undef ADD
}

int ci_complete(const CodeIndex* ci, int t, int cursor, int* start, char out[][CI_WORD], int max) {
    const char* s = ci->texts[t];
    int ws = cursor;
    while (ws > 0 && is_id((unsigned char)s[ws - 1])) ws--;
    *start = ws;
    if (ws == 0 || s[ws - 1] != '.') return -1;
    char type[48], names[2048];
    if (!ci_type_before(ci, t, ws - 1, type, sizeof type)) return -1;
    ci_member_names(ci, type, ci_class_at(ci, t, cursor), names, sizeof names);
    int plen = cursor - ws, n = 0;
    for (const char* p = names; *p && n < max; ) {
        const char* e = strchr(p, ' ');
        int len = e ? (int)(e - p) : (int)strlen(p);
        int ok = len > plen && len < CI_WORD;
        for (int i = 0; ok && i < plen; i++) ok = tolower((unsigned char)p[i]) == tolower((unsigned char)s[ws + i]);
        if (ok) { memcpy(out[n], p, len); out[n][len] = 0; n++; }
        p += len + (e ? 1 : 0);
    }
    return n;
}

int ci_member_detail(const CodeIndex* ci, const char* type, const char* name, char* out, int cap) {
    out[0] = 0;
    /* the collections' members listed by ci_member_names: the values among them, the rest are methods */
    static const char* VALUES[][2] = { { "List<", "Count" }, { "Dictionary<", "Count" }, { "Dictionary<", "Keys" },
                                       { "Dictionary<", "Values" }, { "KeyValuePair<", "Key" }, { "KeyValuePair<", "Value" } };
    static const char* COLL[] = { "List<", "Dictionary<", "KeyValuePair<", "Func<", "Action", "Predicate<", "Comparison<" };
    for (size_t i = 0; i < sizeof COLL / sizeof COLL[0]; i++)
        if (!strncmp(type, COLL[i], strlen(COLL[i]))) {
            for (size_t v = 0; v < sizeof VALUES / sizeof VALUES[0]; v++)
                if (!strcmp(VALUES[v][0], COLL[i]) && !strcmp(VALUES[v][1], name)) {
                    snprintf(out, cap, "%s", !strcmp(name, "Count") ? "int" : "");
                    return 2;
                }
            return 1;
        }
    int tl = (int)strlen(type);
    if (!strcmp(name, "Length") && (!strcmp(type, "string") || (tl > 2 && type[tl - 1] == ']'))) { snprintf(out, cap, "int"); return 2; }
    if (!strcmp(name, "GetLength") && tl > 2 && type[tl - 1] == ']') { snprintf(out, cap, "int"); return 1; }
    const char* from[16];
    int nf = lineage(ci, type, from, 16);
    for (int f = 0; f < nf; f++)
        for (int i = 0; i < ci->n; i++)
            if (!strcmp(ci->m[i].cls, from[f]) && !strcmp(ci->m[i].name, name)) {
                snprintf(out, cap, "%s", ci->m[i].type);
                return ci->m[i].isMethod ? 1 : 2;
            }
    return 0;
}

const char* ci_signature(const CodeIndex* ci, const char* type, const char* name) {
    const char* from[16];
    int nf = lineage(ci, type, from, 16);
    for (int f = 0; f < nf; f++)
        for (int i = 0; i < ci->n; i++)
            if (ci->m[i].isMethod && !strcmp(ci->m[i].cls, from[f]) && !strcmp(ci->m[i].name, name)) return ci->m[i].sig;
    return NULL;
}
