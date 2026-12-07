/* MiniSharp - number formats like .NET (invariant culture): x.ToString("F2"), $"{x:F2}", {x,5}, string.Format,
 * and StringBuilder (C# text). Standard formats: F N D X E P G (with a digit count: F2, X4, D3); custom ones made of
 * 0 # , . (e.g. "0.00", "#,##0", "000"). */
#include "libvalue.h"
#include "lib.h"
#include "vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

typedef struct { char* s; int n, cap; } Buf;
static void bput(Buf* b, const char* s, int n) {
    if (n < 0) n = (int)strlen(s);
    if (b->n + n + 1 > b->cap) {
        int cap = (b->n + n + 1) * 2;
        char* t = (char*)realloc(b->s, (size_t)cap);
        if (!t) return;
        b->s = t; b->cap = cap;
    }
    memcpy(b->s + b->n, s, (size_t)n);
    b->n += n;
    b->s[b->n] = 0;
}

static int is_intval(Value v) { return v.t == V_INT || v.t == V_LONG || v.t == V_CHAR; }
static int is_num(Value v) { return v.t == V_INT || v.t == V_LONG || v.t == V_FLOAT || v.t == V_DOUBLE; }
static double num_d(Value v) { return v.t == V_INT ? v.as.i : v.t == V_LONG ? (double)v.as.l : v.t == V_FLOAT ? v.as.f : v.as.d; }
static long long num_l(Value v) { return v.t == V_LONG ? v.as.l : v.as.i; }

/* digits "1234567.891" -> "1,234,567.891" (the part before the point grouped by three) */
static void group(char* s, int cap) {
    char* p = s + (*s == '-');
    int ilen = 0;
    while (isdigit((unsigned char)p[ilen])) ilen++;
    int commas = (ilen - 1) / 3;
    if (commas <= 0) return;
    int len = (int)strlen(s);
    if (len + commas >= cap) return;
    memmove(p + ilen + commas, p + ilen, (size_t)(len - (p - s) - ilen + 1));
    int src = ilen - 1, dst = ilen + commas - 1, k = 0;
    while (src >= 0) {
        p[dst--] = p[src--];
        if (++k % 3 == 0 && src >= 0) p[dst--] = ',';
    }
}

/* fixed with 'dec' decimals (F2 of -0.001 is -0.00, as in .NET Core 3.0+); nozero: without that '-' (custom formats) */
static void fixed_(double d, int dec, char* out, int cap, int nozero) {
    snprintf(out, (size_t)cap, "%.*f", dec, d);
    if (nozero && out[0] == '-') {
        int zero = 1;
        for (const char* q = out + 1; *q; q++) if (*q >= '1' && *q <= '9') { zero = 0; break; }
        if (zero) memmove(out, out + 1, strlen(out));
    }
}

/* custom format: 0 = a digit always written, # = a digit if needed, ',' before the point = groups of three */
static int custom(double d, const char* f, char* out, int cap) {
    for (const char* q = f; *q; q++) if (!strchr("0#,.", *q)) return 0;
    const char* dot = strchr(f, '.');
    int minInt = 0, minDec = 0, maxDec = 0, grp = 0;
    for (const char* q = f; *q && q != dot; q++) { if (*q == '0') minInt++; if (*q == ',') grp = 1; }
    if (dot) for (const char* q = dot + 1; *q; q++) { if (*q == '0') { minDec++; maxDec++; } else if (*q == '#') maxDec++; }
    fixed_(d, maxDec, out, cap, 1);
    char* p = strchr(out, '.');
    if (p) {                                   /* drop the # decimals that are 0 */
        int len = (int)strlen(out), keep = (int)(p - out) + 1 + minDec;
        while (len > keep && out[len - 1] == '0') out[--len] = 0;
        if (out[len - 1] == '.') out[--len] = 0;
    }
    char* s = out + (out[0] == '-');
    int ilen = 0;
    while (isdigit((unsigned char)s[ilen])) ilen++;
    if (ilen == 1 && s[0] == '0' && minInt == 0) { memmove(s, s + 1, strlen(s)); ilen = 0; }   /* "#.##" of 0.5 = ".5" */
    if (ilen < minInt) {
        int pad = minInt - ilen, len = (int)strlen(out);
        if (len + pad >= cap) return 1;
        memmove(s + pad, s, strlen(s) + 1);
        memset(s, '0', (size_t)pad);
    }
    if (grp) group(out, cap);
    if (out[0] == '-' && !out[1]) out[0] = 0;
    return 1;
}

/* v as text in format f ("" = the usual text); 0 = bad format */
static int format_value(VM* vm, Value v, const char* f, char* out, int cap) {
    out[0] = 0;
    if (!*f || !is_num(v)) { ms_value_to_text(vm, v, out, cap); return 1; }
    char k = (char)toupper((unsigned char)f[0]);
    int hasDigits = isdigit((unsigned char)f[1]) != 0, digits = atoi(f + 1);
    int standard = strchr("FNDXEPGC", k) && (f[1] == 0 || (hasDigits && (int)strspn(f + 1, "0123456789") == (int)strlen(f + 1)));
    if (!standard) {
        if (custom(num_d(v), f, out, cap)) return 1;
        return 0;
    }
    if (digits > 40) digits = 40;
    switch (k) {
        case 'F': fixed_(num_d(v), hasDigits ? digits : 2, out, cap, 0); return 1;
        case 'N': fixed_(num_d(v), hasDigits ? digits : 2, out, cap, 0); group(out, cap); return 1;
        case 'P': {
            fixed_(num_d(v) * 100, hasDigits ? digits : 2, out, cap, 0);
            size_t l = strlen(out);
            snprintf(out + l, (size_t)cap - l, " %%");
            group(out, cap);
            return 1;
        }
        case 'D': {
            if (!is_intval(v)) return 0;
            long long x = num_l(v);
            unsigned long long a = x < 0 ? 0ull - (unsigned long long)x : (unsigned long long)x;
            snprintf(out, (size_t)cap, "%s%0*llu", x < 0 ? "-" : "", hasDigits ? digits : 1, a);
            return 1;
        }
        case 'X': {
            if (!is_intval(v)) return 0;
            unsigned long long a = v.t == V_LONG ? (unsigned long long)v.as.l : (unsigned long long)(uint32_t)v.as.i;
            snprintf(out, (size_t)cap, f[0] == 'x' ? "%0*llx" : "%0*llX", hasDigits ? digits : 1, a);
            return 1;
        }
        case 'E': {
            char t[64];
            snprintf(t, sizeof t, f[0] == 'e' ? "%.*e" : "%.*E", hasDigits ? digits : 6, num_d(v));
            char* e = strpbrk(t, "eE");
            if (!e) { snprintf(out, (size_t)cap, "%s", t); return 1; }
            int ex = atoi(e + 1);
            *e = 0;
            snprintf(out, (size_t)cap, "%s%c%c%03d", t, f[0] == 'e' ? 'e' : 'E', ex < 0 ? '-' : '+', ex < 0 ? -ex : ex);
            return 1;
        }
        default: ms_value_to_text(vm, v, out, cap); return 1;   /* G, C: the usual text */
    }
}

static int utf8_len(const char* s) { int n = 0; for (; *s; s++) if (((unsigned char)*s & 0xC0) != 0x80) n++; return n; }

/* append v formatted (f, alignment) to b; 0 = bad format (the error is set) */
static int append_fmt(VM* vm, Buf* b, Value v, const char* f, int align) {
    char t[400];
    if (!format_value(vm, v, f, t, sizeof t)) { ms_vm_fail(vm, "Format: '%.20s' is not a valid format here", f); return 0; }
    int w = align < 0 ? -align : align, len = utf8_len(t);
    if (align > 0) for (int i = len; i < w; i++) bput(b, " ", 1);
    bput(b, t, -1);
    if (align < 0) for (int i = len; i < w; i++) bput(b, " ", 1);
    return 1;
}

static Value done(VM* vm, Buf* b, int ok) {
    Value r = ok ? vm_make_string(vm, b->s ? b->s : "", b->n) : vnone();
    free(b->s);
    if (ok && r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}

/* $"{x,align:format}" and x.ToString(format) */
static Value n_fmt(VM* vm, Value* a) {
    Buf b = {0};
    int ok = append_fmt(vm, &b, a[0], vstr(a[1]), a[2].as.i);
    return done(vm, &b, ok);
}

/* string.Format("{0} has {1,5:F2}", a, b...) */
static Value format_n(VM* vm, Value* a, int n) {
    const char* s = vstr(a[0]);
    Buf b = {0};
    bput(&b, "", 0);
    while (*s) {
        if (s[0] == '{' && s[1] == '{') { bput(&b, "{", 1); s += 2; continue; }
        if (s[0] == '}' && s[1] == '}') { bput(&b, "}", 1); s += 2; continue; }
        if (*s == '}') { free(b.s); ms_vm_fail(vm, "Format: a single '}' in the format string (write '}}')"); return vnone(); }
        if (*s != '{') {
            const char* e = s;
            while (*e && *e != '{' && *e != '}') e++;
            bput(&b, s, (int)(e - s));
            s = e;
            continue;
        }
        s++;
        if (!isdigit((unsigned char)*s)) { free(b.s); ms_vm_fail(vm, "Format: expected a number after '{', e.g. {0}"); return vnone(); }
        int idx = (int)strtol(s, (char**)&s, 10), align = 0;
        if (*s == ',') { s++; align = (int)strtol(s, (char**)&s, 10); }
        char f[32]; int fl = 0;
        if (*s == ':') { s++; while (*s && *s != '}' && fl < 31) f[fl++] = *s++; }
        f[fl] = 0;
        if (*s != '}') { free(b.s); ms_vm_fail(vm, "Format: '{' without its '}'"); return vnone(); }
        s++;
        if (idx >= n) { free(b.s); ms_vm_fail(vm, "Format: index {%d} is outside the %d argument%s", idx, n, n == 1 ? "" : "s"); return vnone(); }
        if (!append_fmt(vm, &b, a[1 + idx], f, align)) { free(b.s); return vnone(); }
    }
    return done(vm, &b, 1);
}
#define FMTN(k) static Value n_format##k(VM* vm, Value* a) { return format_n(vm, a, k); }
FMTN(1) FMTN(2) FMTN(3) FMTN(4) FMTN(5) FMTN(6) FMTN(7) FMTN(8) FMTN(9)

static const NativeDef format[] = {
    {"string", "__Fmt", 3, {A, S, I}, S, n_fmt},
    {"string", "Format", 2, {S, A}, S, n_format1},
    {"string", "Format", 3, {S, A, A}, S, n_format2},
    {"string", "Format", 4, {S, A, A, A}, S, n_format3},
    {"string", "Format", 5, {S, A, A, A, A}, S, n_format4},
    {"string", "Format", 6, {S, A, A, A, A, A}, S, n_format5},
    {"string", "Format", 7, {S, A, A, A, A, A, A}, S, n_format6},
    {"string", "Format", 8, {S, A, A, A, A, A, A, A}, S, n_format7},
    {"string", "Format", 9, {S, A, A, A, A, A, A, A, A}, S, n_format8},
    {"string", "Format", 10, {S, A, A, A, A, A, A, A, A, A}, S, n_format9},
};

/* StringBuilder: text built from pieces; ToString joins them once */
static const char SB_SRC[] =
    "class StringBuilder\n"
    "{\n"
    "    List<string> parts = new List<string>();\n"
    "    int length;\n"
    "    public StringBuilder() { }\n"
    "    public StringBuilder(string s) { Append(s); }\n"
    "    public int Length => length;\n"
    "    public StringBuilder Append<T>(T x) { string s = \"\" + x; parts.Add(s); length += s.Length; return this; }\n"
    "    public StringBuilder Append(char c, int count) { for (int i = 0; i < count; i++) Append(c); return this; }\n"
    "    public StringBuilder AppendLine() => Append(\"\\n\");\n"
    "    public StringBuilder AppendLine<T>(T x) { Append(x); return Append(\"\\n\"); }\n"
    "    public StringBuilder Insert<T>(int index, T x) { string s = ToString(); parts.Clear(); length = 0; return Append(s.Substring(0, index)).Append(x).Append(s.Substring(index)); }\n"
    "    public StringBuilder Clear() { parts.Clear(); length = 0; return this; }\n"
    "    public override string ToString()\n"
    "    {\n"
    "        if (parts.Count > 1) { string all = string.Join(\"\", parts); parts.Clear(); parts.Add(all); }\n"
    "        return parts.Count == 0 ? \"\" : parts[0];\n"
    "    }\n"
    "}\n";

void lib_register_format(void) { MS_REGISTER(format); ms_register_source(SB_SRC); }
