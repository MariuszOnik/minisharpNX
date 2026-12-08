/* MiniSharp - int / float / char helpers (Parse, MaxValue, IsDigit…), from natives.c of 931ad08. */
#include "libvalue.h"
#include "lib.h"
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <math.h>
#include <errno.h>

/* 0 ok, 1 not a number, 2 outside int */
static int parse_int(const char* s, int32_t* out) {
    char* end;
    long long v = strtoll(s, &end, 10);     /* not strtol: long is 32 bits on 3DS/Windows, 64 on Switch/Linux */
    while (isspace((unsigned char)*end)) end++;
    if (!*s || *end) return 1;
    if (v > 2147483647LL || v < -2147483648LL) return 2;
    *out = (int32_t)v;
    return 0;
}
static int parse_float(const char* s, float* out) {
    char* end;
    float v = strtof(s, &end);
    while (isspace((unsigned char)*end)) end++;
    if (!*s || *end) return 1;
    *out = v;
    return 0;
}
static int parse_long(const char* s, int64_t* out) {
    char* end;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    while (isspace((unsigned char)*end)) end++;
    if (!*s || *end) return 1;
    if (errno == ERANGE) return 2;
    *out = (int64_t)v;
    return 0;
}
static int parse_double(const char* s, double* out) {
    char* end;
    double v = strtod(s, &end);
    while (isspace((unsigned char)*end)) end++;
    if (!*s || *end) return 1;
    *out = v;
    return 0;
}
static Value n_longparse(VM* vm, Value* a) {
    const char* s = vstr(a[0]); int64_t v = 0;
    int r = parse_long(s, &v);
    if (r == 1) { ms_vm_fail(vm, "long.Parse: '%.40s' is not a whole number", s); return vnone(); }
    if (r == 2) { ms_vm_fail(vm, "long.Parse: '%.40s' is outside long", s); return vnone(); }
    return vlong(v);
}
static Value n_doubleparse(VM* vm, Value* a) {
    const char* s = vstr(a[0]); double v = 0;
    if (parse_double(s, &v)) { ms_vm_fail(vm, "double.Parse: '%.40s' is not a number", s); return vnone(); }
    return vdouble(v);
}
static Value n_longcan(VM* vm, Value* a) { (void)vm; int64_t v; return vbool(a[0].t == V_OBJ && !parse_long(vstr(a[0]), &v)); }
static Value n_longval(VM* vm, Value* a) { (void)vm; int64_t v = 0; return vlong(a[0].t == V_OBJ && !parse_long(vstr(a[0]), &v) ? v : 0); }
static Value n_doublecan(VM* vm, Value* a) { (void)vm; double v; return vbool(a[0].t == V_OBJ && !parse_double(vstr(a[0]), &v)); }
static Value n_doubleval(VM* vm, Value* a) { (void)vm; double v = 0; return vdouble(a[0].t == V_OBJ && !parse_double(vstr(a[0]), &v) ? v : 0); }
static Value n_lcmpto(VM* vm, Value* a) { (void)vm; return vint(a[0].as.l < a[1].as.l ? -1 : a[0].as.l > a[1].as.l); }
static Value n_lequals(VM* vm, Value* a) { (void)vm; return vbool(a[0].as.l == a[1].as.l); }
static Value n_dcmpto(VM* vm, Value* a) {
    (void)vm; double x = a[0].as.d, y = a[1].as.d;
    if (x != x) return vint(y != y ? 0 : -1);
    if (y != y) return vint(1);
    return vint(x < y ? -1 : x > y);
}
static Value n_dequals(VM* vm, Value* a) { (void)vm; double x = a[0].as.d, y = a[1].as.d; return vbool(x == y || (x != x && y != y)); }
static Value n_disnan(VM* vm, Value* a) { (void)vm; return vbool(isnan(a[0].as.d)); }
static Value n_disinf(VM* vm, Value* a) { (void)vm; return vbool(isinf(a[0].as.d)); }
static Value n_fisnan(VM* vm, Value* a) { (void)vm; return vbool(isnan(a[0].as.f)); }
static Value n_fisinf(VM* vm, Value* a) { (void)vm; return vbool(isinf(a[0].as.f)); }
static Value n_intparse(VM* vm, Value* a) {
    const char* s = vstr(a[0]); int32_t v = 0;
    int r = parse_int(s, &v);
    if (r == 1) { ms_vm_fail(vm, "int.Parse: '%.40s' is not a whole number", s); return vnone(); }
    if (r == 2) { ms_vm_fail(vm, "int.Parse: '%.40s' is outside int", s); return vnone(); }
    return vint(v);
}
static Value small_parse(VM* vm, Value* a, const char* type, int lo, int hi) {
    const char* s = vstr(a[0]); int32_t v = 0;
    int r = parse_int(s, &v);
    if (r == 1) { ms_vm_fail(vm, "%s.Parse: '%.40s' is not a whole number", type, s); return vnone(); }
    if (r == 2 || v < lo || v > hi) { ms_vm_fail(vm, "%s.Parse: '%.40s' is outside %s (%d..%d)", type, s, type, lo, hi); return vnone(); }
    return vint(v);
}
static Value n_byteparse(VM* vm, Value* a) { return small_parse(vm, a, "byte", 0, 255); }
static Value n_sbyteparse(VM* vm, Value* a) { return small_parse(vm, a, "sbyte", -128, 127); }
static Value n_shortparse(VM* vm, Value* a) { return small_parse(vm, a, "short", -32768, 32767); }
static Value n_ushortparse(VM* vm, Value* a) { return small_parse(vm, a, "ushort", 0, 65535); }
static Value n_floatparse(VM* vm, Value* a) {
    const char* s = vstr(a[0]); float v = 0;
    if (parse_float(s, &v)) { ms_vm_fail(vm, "float.Parse: '%.40s' is not a number", s); return vnone(); }
    return vfloat(v);
}
/* int.TryParse(s, out n) / float.TryParse: the compiler calls "#int".CanParse (the bool) and then "#int".TryParse
   (the value, 0 when it is not a number) and stores the value in n. '#' hides them from code and hints. */
static Value n_intcan(VM* vm, Value* a) { (void)vm; int32_t v; return vbool(a[0].t == V_OBJ && !parse_int(vstr(a[0]), &v)); }
static Value n_intval(VM* vm, Value* a) { (void)vm; int32_t v = 0; return vint(a[0].t == V_OBJ && !parse_int(vstr(a[0]), &v) ? v : 0); }
static Value n_floatcan(VM* vm, Value* a) { (void)vm; float v; return vbool(a[0].t == V_OBJ && !parse_float(vstr(a[0]), &v)); }
static Value n_floatval(VM* vm, Value* a) { (void)vm; float v = 0; return vfloat(a[0].t == V_OBJ && !parse_float(vstr(a[0]), &v) ? v : 0); }
static Value n_isdigit(VM* vm, Value* a) { (void)vm; return vbool(a[0].as.i < 128 && isdigit(a[0].as.i)); }
/* letters beyond ASCII too: Polish, other Latin, Greek, Cyrillic (lang/text.c) */
static Value n_isletter(VM* vm, Value* a) { (void)vm; return vbool(ms_char_is_letter(a[0].as.i)); }
static Value n_iswhite(VM* vm, Value* a) { (void)vm; return vbool(ms_char_is_space(a[0].as.i)); }
static Value n_ctoupper(VM* vm, Value* a) { (void)vm; return vchar(ms_char_upper(a[0].as.i)); }
static Value n_ctolower(VM* vm, Value* a) { (void)vm; return vchar(ms_char_lower(a[0].as.i)); }

/* x.CompareTo(y) and x.Equals(y) on int, float, char, bool (".int"...: a[0] is x) and string.Compare / CompareTo */
static Value n_cmpto(VM* vm, Value* a) { (void)vm; return vint(ms_value_compare(a[0], a[1])); }
static Value n_icmpto(VM* vm, Value* a) { (void)vm; return vint(a[0].as.i < a[1].as.i ? -1 : a[0].as.i > a[1].as.i); }
static Value n_fcmpto(VM* vm, Value* a) {      /* as in .NET: NaN is less than every number and equal to itself */
    (void)vm; float x = a[0].as.f, y = a[1].as.f;
    if (x != x) return vint(y != y ? 0 : -1);
    if (y != y) return vint(1);
    return vint(x < y ? -1 : x > y);
}
static Value n_iequals(VM* vm, Value* a) { (void)vm; return vbool(a[0].as.i == a[1].as.i); }
static Value n_fequals(VM* vm, Value* a) { (void)vm; float x = a[0].as.f, y = a[1].as.f; return vbool(x == y || (x != x && y != y)); }
static Value n_sequals(VM* vm, Value* a) {
    (void)vm;
    if (a[1].t != V_OBJ) return vbool(0);
    ObjString* x = (ObjString*)a[0].as.o; ObjString* y = (ObjString*)a[1].as.o;
    return vbool(x->len == y->len && !memcmp(x->chars, y->chars, (size_t)x->len));
}
static Value n_scompare(VM* vm, Value* a) { (void)vm; return vint(ms_value_compare(a[0], a[1])); }
static Value n_sequals2(VM* vm, Value* a) {
    (void)vm;
    if (a[0].t != V_OBJ || a[1].t != V_OBJ) return vbool(a[0].t != V_OBJ && a[1].t != V_OBJ);
    return n_sequals(vm, a);
}

static const NativeDef convert[] = {
    {".int", "CompareTo", 2, {I, I}, I, n_icmpto},
    {".int", "Equals", 2, {I, I}, B, n_iequals},
    {".float", "CompareTo", 2, {F, F}, I, n_fcmpto},
    {".float", "Equals", 2, {F, F}, B, n_fequals},
    {".char", "CompareTo", 2, {CH, CH}, I, n_icmpto},
    {".char", "Equals", 2, {CH, CH}, B, n_iequals},
    {".bool", "CompareTo", 2, {B, B}, I, n_icmpto},
    {".bool", "Equals", 2, {B, B}, B, n_iequals},
    {".string", "CompareTo", 2, {S, S}, I, n_cmpto},
    {".string", "Equals", 2, {S, S}, B, n_sequals},
    {"string", "Compare", 2, {S, S}, I, n_scompare},
    {"string", "Equals", 2, {S, S}, B, n_sequals2},
    {"int", "Parse", 1, {S}, I, n_intparse},
    {"float", "Parse", 1, {S}, F, n_floatparse},
    {"byte", "Parse", 1, {S}, BY, n_byteparse},
    {"sbyte", "Parse", 1, {S}, SB, n_sbyteparse},
    {"short", "Parse", 1, {S}, SH, n_shortparse},
    {"ushort", "Parse", 1, {S}, US, n_ushortparse},
    {"#int", "CanParse", 1, {S}, B, n_intcan},
    {"#int", "TryParse", 1, {S}, I, n_intval},
    {"#float", "CanParse", 1, {S}, B, n_floatcan},
    {"#float", "TryParse", 1, {S}, F, n_floatval},
    {".long", "CompareTo", 2, {LG, LG}, I, n_lcmpto},
    {".long", "Equals", 2, {LG, LG}, B, n_lequals},
    {".double", "CompareTo", 2, {DB, DB}, I, n_dcmpto},
    {".double", "Equals", 2, {DB, DB}, B, n_dequals},
    {"long", "Parse", 1, {S}, LG, n_longparse},
    {"double", "Parse", 1, {S}, DB, n_doubleparse},
    {"#long", "CanParse", 1, {S}, B, n_longcan},
    {"#long", "TryParse", 1, {S}, LG, n_longval},
    {"#double", "CanParse", 1, {S}, B, n_doublecan},
    {"#double", "TryParse", 1, {S}, DB, n_doubleval},
    {"double", "IsNaN", 1, {DB}, B, n_disnan},
    {"double", "IsInfinity", 1, {DB}, B, n_disinf},
    {"float", "IsNaN", 1, {F}, B, n_fisnan},
    {"float", "IsInfinity", 1, {F}, B, n_fisinf},
    {"char", "IsDigit", 1, {CH}, B, n_isdigit},
    {"char", "IsLetter", 1, {CH}, B, n_isletter},
    {"char", "IsWhiteSpace", 1, {CH}, B, n_iswhite},
    {"char", "ToUpper", 1, {CH}, CH, n_ctoupper},
    {"char", "ToLower", 1, {CH}, CH, n_ctolower},
};
static const ConstDef convert_consts[] = {
    {"int", "MaxValue", 0, 2147483647, 0}, {"int", "MinValue", 0, (-2147483647 - 1), 0},
    {"byte", "MaxValue", 0, 255, 0}, {"byte", "MinValue", 0, 0, 0},
    {"sbyte", "MaxValue", 0, 127, 0}, {"sbyte", "MinValue", 0, -128, 0},
    {"short", "MaxValue", 0, 32767, 0}, {"short", "MinValue", 0, -32768, 0},
    {"ushort", "MaxValue", 0, 65535, 0}, {"ushort", "MinValue", 0, 0, 0},
    {"long", "MaxValue", 3, INT64_MAX, 0}, {"long", "MinValue", 3, INT64_MIN, 0},
    {"double", "MaxValue", 2, 0, 1.7976931348623157e308}, {"double", "MinValue", 2, 0, -1.7976931348623157e308},
    {"double", "Epsilon", 2, 0, 4.9406564584124654e-324}, {"double", "NaN", 2, 0, NAN},
    {"double", "PositiveInfinity", 2, 0, INFINITY}, {"double", "NegativeInfinity", 2, 0, -INFINITY},
    {"float", "MaxValue", 1, 0, 3.40282347e38}, {"float", "MinValue", 1, 0, -3.40282347e38},
    {"float", "Epsilon", 1, 0, 1.401298e-45}, {"float", "NaN", 1, 0, NAN},
    {"float", "PositiveInfinity", 1, 0, INFINITY}, {"float", "NegativeInfinity", 1, 0, -INFINITY},
};
/* the interfaces of System that int, float, string... have built in (x.CompareTo(y) is compiled for them; see
   where T : IComparable<T> in lang/comp_generic.c); a class of the program implements them as any interface */
static const char CMP_SRC[] =
    "interface IComparable<T> { int CompareTo(T other); }\n"
    "interface IEquatable<T> { bool Equals(T other); }\n"
    /* CultureInfo (System.Globalization): only the order of texts depends on it (ms_set_culture, lang/vm.c);
       numbers are always written and read with a dot, as with the invariant culture */
    "class CultureInfo\n"
    "{\n"
    "    public string Name { get; }\n"
    "    public CultureInfo(string name) { Name = name; }\n"
    "    public static CultureInfo InvariantCulture { get; } = new CultureInfo(\"\");\n"
    "    public static CultureInfo GetCultureInfo(string name) => new CultureInfo(name);\n"
    "    public static CultureInfo CurrentCulture { get => new CultureInfo(CultureInfo.__Get()); set { CultureInfo.__Set(value.Name); } }\n"
    "    public static CultureInfo CurrentUICulture { get => CurrentCulture; set { CurrentCulture = value; } }\n"
    "    public static CultureInfo DefaultThreadCurrentCulture { get => CurrentCulture; set { if (value != null) CurrentCulture = value; } }\n"
    "    public override string ToString() => Name;\n"
    "}\n";

static Value n_culture_get(VM* vm, Value* a) {
    (void)a; const char* s = ms_get_culture();
    Value v = vm_make_string(vm, s, (int)strlen(s));
    if (v.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return v;
}
static Value n_culture_set(VM* vm, Value* a) { (void)vm; ms_set_culture(vstr(a[0])); return vnone(); }
static const NativeDef culture[] = {
    {"CultureInfo", "__Get", 0, {0}, S, n_culture_get},
    {"CultureInfo", "__Set", 1, {S}, VD, n_culture_set},
};

void lib_register_convert(void) {
    MS_REGISTER(convert); MS_REGISTER(culture); MS_REGISTER_CONSTS(convert_consts); ms_register_source(CMP_SRC);
}
