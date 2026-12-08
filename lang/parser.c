/* MiniSharp - arena, lexer and recursive-descent parser. */
#include "ast.h"
#include "ms.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>

/* ================= arena ================= */
void* arena_alloc(Arena* a, size_t n) {
    n = (n + 7) & ~(size_t)7;
    if (!a->head || a->head->used + n > a->head->cap) {
        size_t cap = n > 16384 ? n : 16384;
        ArenaBlock* b = (ArenaBlock*)malloc(sizeof(ArenaBlock) + cap);
        if (!b) return NULL;
        b->next = a->head; b->used = 0; b->cap = cap;
        a->head = b;
    }
    void* p = a->head->data + a->head->used;
    a->head->used += n;
    memset(p, 0, n);
    return p;
}

void arena_free(Arena* a) {
    ArenaBlock* b = a->head;
    while (b) { ArenaBlock* n = b->next; free(b); b = n; }
    a->head = NULL;
}

void* arena_grow(Arena* a, void* old, int n, int* cap, size_t sz) {
    if (n < *cap) return old;
    int nc = *cap ? *cap * 2 : 4;
    void* nw = arena_alloc(a, (size_t)nc * sz);
    if (old && n) memcpy(nw, old, (size_t)n * sz);
    *cap = nc;
    return nw;
}

static void fail(ParseCtx* c, int line, const char* fmt, ...) __attribute__((noreturn));
static void fail(ParseCtx* c, int line, const char* fmt, ...) {
    char msg[200];
    va_list ap; va_start(ap, fmt); vsnprintf(msg, sizeof msg, fmt, ap); va_end(ap);
    snprintf(c->err, c->errlen, "line %d: %s", line, msg);
    longjmp(*c->jb, 1);
}

/* ================= lexer ================= */
static const struct { const char* s; int k; } keywords[] = {
    {"class", TK_CLASS}, {"static", TK_STATIC}, {"void", TK_VOID}, {"int", TK_KINT},
    {"float", TK_KFLOAT}, {"double", TK_KDOUBLE}, {"long", TK_KLONG}, {"bool", TK_KBOOL}, {"string", TK_KSTRING},
    {"var", TK_VAR}, {"if", TK_IF}, {"else", TK_ELSE}, {"while", TK_WHILE}, {"for", TK_FOR},
    {"do", TK_DO}, {"return", TK_RETURN}, {"new", TK_NEW}, {"true", TK_TRUE}, {"false", TK_FALSE},
    {"null", TK_NULL}, {"break", TK_BREAK}, {"continue", TK_CONTINUE}, {"this", TK_THIS},
    {"public", TK_PUBLIC}, {"private", TK_PRIVATE}, {"using", TK_USING}, {"namespace", TK_NAMESPACE},
    {"const", TK_CONST}, {"readonly", TK_READONLY}, {"protected", TK_PROTECTED}, {"internal", TK_INTERNAL},
    {"char", TK_KCHAR}, {"foreach", TK_FOREACH}, {"in", TK_IN}, {"switch", TK_SWITCH}, {"case", TK_CASE},
    {"default", TK_DEFAULT}, {"out", TK_OUT}, {"ref", TK_REF},
    {"abstract", TK_ABSTRACT}, {"virtual", TK_VIRTUAL}, {"override", TK_OVERRIDE}, {"sealed", TK_SEALED},
    {"interface", TK_INTERFACE}, {"base", TK_BASE}, {"is", TK_IS}, {"as", TK_AS},
    {"enum", TK_ENUM}, {"struct", TK_STRUCT},
    {"try", TK_TRY}, {"catch", TK_CATCH}, {"finally", TK_FINALLY}, {"throw", TK_THROW}, {"byte", TK_KBYTE},
    {"sbyte", TK_KSBYTE}, {"short", TK_KSHORT}, {"ushort", TK_KUSHORT},
};

/* $"...{x}...": end of the literal starting at p (p[0] == '$'), or NULL if it is not closed on this line.
   skip_hole: p is just after the '{' of a hole; returns just after its '}'. */
static const char* skip_interp(const char* p);
static const char* skip_hole(const char* p) {
    int depth = 0;
    for (;;) {
        char ch = *p;
        if (!ch || ch == '\n') return NULL;
        if (ch == '"') {
            p++;
            while (*p && *p != '"' && *p != '\n') { if (*p == '\\' && p[1]) p++; p++; }
            if (*p != '"') return NULL;
            p++; continue;
        }
        if (ch == '$' && p[1] == '"') { p = skip_interp(p); if (!p) return NULL; continue; }
        if (ch == '\'') { p++; if (*p == '\\' && p[1]) p++; if (*p && *p != '\n') p++; if (*p == '\'') p++; continue; }
        if (ch == '{') depth++;
        else if (ch == '}') { if (depth == 0) return p + 1; depth--; }
        p++;
    }
}
static const char* skip_interp(const char* p) {
    p += 2;
    for (;;) {
        if (!*p || *p == '\n') return NULL;
        if (*p == '\\' && p[1]) { p += 2; continue; }
        if (*p == '"') return p + 1;
        if (*p == '{' && p[1] == '{') { p += 2; continue; }
        if (*p == '{') { p = skip_hole(p + 1); if (!p) return NULL; continue; }
        p++;
    }
}

/* Lexes src up to its end (or up to 'end', for the holes of $"..."), counting lines from 'line'. */
/* An escape sequence; s points after the backslash. Returns the character (a UTF-16 unit for \uXXXX and \xX..X, a
   code point for \UXXXXXXXX) and sets *adv to the characters read after the backslash; -1 = not an escape of C#. */
static int hexdig(char ch) {
    return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
}
static int escape_seq(const char* s, int* adv) {
    *adv = 1;
    switch (*s) {
        case 'n': return '\n'; case 't': return '\t'; case 'r': return '\r'; case '0': return 0;
        case '\\': return '\\'; case '"': return '"'; case '\'': return '\'';
        case 'a': return 7; case 'b': return 8; case 'f': return 12; case 'v': return 11;
        case 'u': case 'U': case 'x': {
            int max = *s == 'U' ? 8 : 4, need = *s == 'x' ? 1 : max, v = 0, n = 0;
            while (n < max && hexdig(s[1 + n]) >= 0) { v = v * 16 + hexdig(s[1 + n]); n++; }
            if (n < need || (*s == 'U' && v > 0x10FFFF)) return -1;
            *adv = 1 + n;
            return v;
        }
        default: return -1;
    }
}
/* the escape at s (after a backslash) as UTF-8 into out; a surrogate pair 😀 is one character. Returns the
   bytes written (0 = not an escape); *adv = characters of the source read after the first backslash */
static int escape_utf8(const char* s, char* out, int* adv) {
    int cp = escape_seq(s, adv);
    if (cp < 0) return 0;
    if (cp >= 0xD800 && cp < 0xDC00 && s[*adv] == '\\' && s[*adv + 1] == 'u') {
        int a2, lo = escape_seq(s + *adv + 1, &a2);
        if (lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); *adv += 1 + a2; }
    }
    if (cp >= 0xD800 && cp < 0xE000) cp = 0xFFFD;      /* half of a pair alone is not a character in UTF-8 */
    return ms_utf8_encode(cp, out);
}

static Token* lex(ParseCtx* c, const char* src, const char* end, int line, int* ntok) {
    Token* toks = NULL; int n = 0, cap = 0;
    const char* p = src;
    for (;;) {
        for (;;) {
            if (*p == '\n') { line++; p++; }
            else if (*p == ' ' || *p == '\t' || *p == '\r') p++;
            else if (p[0] == '/' && p[1] == '/') { while (*p && *p != '\n') p++; }
            else if (p[0] == '/' && p[1] == '*') {
                p += 2;
                while (*p && !(p[0] == '*' && p[1] == '/')) { if (*p == '\n') line++; p++; }
                if (*p) p += 2;
            } else break;
        }
        toks = (Token*)arena_grow(c->A, toks, n, &cap, sizeof(Token));
        Token* t = &toks[n++];
        memset(t, 0, sizeof *t);
        t->start = p; t->line = line;
        char ch = *p;
        if (!ch || (end && p >= end)) { t->kind = TK_EOF; break; }

        if (ch == 0x1C) { p++; t->kind = TK_FILESEP; t->len = 1; continue; }   /* project.c: the next file starts here */
        if (isalpha((unsigned char)ch) || ch == '_') {
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            t->len = (int)(p - t->start);
            t->kind = TK_IDENT;
            for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++)
                if ((int)strlen(keywords[i].s) == t->len && !memcmp(keywords[i].s, t->start, t->len)) {
                    t->kind = keywords[i].k; break;
                }
            continue;
        }
        if (isdigit((unsigned char)ch) || (ch == '.' && isdigit((unsigned char)p[1]))) {
            if (ch == '0' && (p[1] == 'x' || p[1] == 'X')) {
                p += 2;
                uint32_t v = 0; int digits = 0;
                while (isxdigit((unsigned char)*p)) {
                    v = v * 16 + (uint32_t)(isdigit((unsigned char)*p) ? *p - '0' : (tolower((unsigned char)*p) - 'a' + 10));
                    p++; digits++;
                }
                if (!digits) fail(c, line, "bad hex number");
                t->kind = TK_INT; t->ival = (int32_t)v;
            } else {
                const char* s = p; int isf = 0;
                while (isdigit((unsigned char)*p)) p++;
                if (*p == '.' && isdigit((unsigned char)p[1])) { isf = 1; p++; while (isdigit((unsigned char)*p)) p++; }
                if (*p == 'e' || *p == 'E') {
                    const char* q = p + 1;
                    if (*q == '+' || *q == '-') q++;
                    if (isdigit((unsigned char)*q)) { isf = 1; p = q; while (isdigit((unsigned char)*p)) p++; }
                }
                char buf[64]; int L = (int)(p - s); if (L > 63) L = 63;
                memcpy(buf, s, L); buf[L] = 0;
                int suf = 0, isl = 0;
                if (*p == 'f' || *p == 'F') { isf = 1; suf = 'f'; p++; }
                else if (*p == 'd' || *p == 'D') { isf = 1; suf = 'd'; p++; }
                else if (*p == 'm' || *p == 'M') fail(c, line, "decimal (the 'm' suffix) is not supported; use double");
                else if (!isf && (*p == 'L' || *p == 'l')) { isl = 1; p++; }
                if (isf) { t->kind = TK_FLOAT; t->ival = suf; t->fval = suf == 'f' ? (double)strtof(buf, NULL) : strtod(buf, NULL); }
                else {
                    errno = 0;
                    unsigned long long v = strtoull(buf, NULL, 10);
                    if (errno || v > 9223372036854775808ULL) fail(c, line, "integer literal too big");
                    if (isl || v > 2147483648ULL) { t->kind = TK_LONG; t->lval = (int64_t)v; }   /* 9223372036854775808 only after '-' */
                    else { t->kind = TK_INT; t->ival = (int32_t)(uint32_t)v; }
                }
            }
            t->len = (int)(p - t->start);
            continue;
        }
        if (ch == '"') {
            p++;
            while (*p && *p != '"') {
                if (*p == '\n') fail(c, line, "unterminated string");
                if (*p == '\\' && p[1]) p++;
                p++;
            }
            if (!*p) fail(c, line, "unterminated string");
            p++;
            t->kind = TK_STRING; t->len = (int)(p - t->start);
            continue;
        }
        if (ch == '$' && p[1] == '"') {
            const char* e = skip_interp(p);
            if (!e) fail(c, line, "unterminated string $\"...\" (or a '{' without '}' in it)");
            p = e;
            t->kind = TK_INTERP; t->len = (int)(p - t->start);
            continue;
        }
        if (ch == '\'') {
            p++;
            int v;
            if (*p == '\\') {
                int adv;
                v = escape_seq(p + 1, &adv);
                if (v < 0 || v > 0xFFFF) fail(c, line, "unknown escape '\\%c' in a character literal", p[1]);
                p += adv;
            } else if ((unsigned char)*p >= 0x80) {        /* 'ę': one character of 2..4 bytes in UTF-8 */
                int adv;
                v = ms_utf8_decode(p, (int)strlen(p), &adv);
                p += adv - 1;
            } else v = (unsigned char)*p;
            p++;
            if (*p != '\'') fail(c, line, "bad character literal (a char holds one character; for text use \"...\")");
            p++;
            t->kind = TK_CHAR; t->ival = v; t->len = (int)(p - t->start);
            continue;
        }
        #define TWO(a, b, k2, k1) case a: if (p[1] == b) { t->kind = k2; p += 2; } else { t->kind = k1; p++; } break;
        switch (ch) {
            case '(': t->kind = TK_LPAREN; p++; break;
            case ')': t->kind = TK_RPAREN; p++; break;
            case '{': t->kind = TK_LBRACE; p++; break;
            case '}': t->kind = TK_RBRACE; p++; break;
            case '[': t->kind = TK_LBRACK; p++; break;
            case ']': t->kind = TK_RBRACK; p++; break;
            case ';': t->kind = TK_SEMI; p++; break;
            case ',': t->kind = TK_COMMA; p++; break;
            case '.': t->kind = TK_DOT; p++; break;
            case '?':
                if (p[1] == '?') { t->kind = TK_QQ; p += 2; }
                else if (p[1] == '.' && !isdigit((unsigned char)p[2])) { t->kind = TK_QDOT; p += 2; }   /* a ?.5f : 1 stays a '?' */
                else { t->kind = TK_QUESTION; p++; }
                break;
            case ':': t->kind = TK_COLON; p++; break;
            case '+':
                if (p[1] == '+') { t->kind = TK_INC; p += 2; }
                else if (p[1] == '=') { t->kind = TK_PLUSEQ; p += 2; }
                else { t->kind = TK_PLUS; p++; }
                break;
            case '-':
                if (p[1] == '-') { t->kind = TK_DEC; p += 2; }
                else if (p[1] == '=') { t->kind = TK_MINUSEQ; p += 2; }
                else { t->kind = TK_MINUS; p++; }
                break;
            TWO('*', '=', TK_STAREQ, TK_STAR)
            TWO('/', '=', TK_SLASHEQ, TK_SLASH)
            TWO('%', '=', TK_PERCENTEQ, TK_PERCENT)
            TWO('!', '=', TK_NE, TK_BANG)
            case '=':
                if (p[1] == '=') { t->kind = TK_EQ; p += 2; }
                else if (p[1] == '>') { t->kind = TK_ARROW; p += 2; }
                else { t->kind = TK_ASSIGN; p++; }
                break;
            TWO('>', '=', TK_GE, TK_GT)         /* '>>' stays two tokens so List<List<int>> works */
            TWO('^', '=', TK_CARETEQ, TK_CARET)
            case '<':
                if (p[1] == '<') { if (p[2] == '=') { t->kind = TK_SHLEQ; p += 3; } else { t->kind = TK_SHL; p += 2; } }
                else if (p[1] == '=') { t->kind = TK_LE; p += 2; }
                else { t->kind = TK_LT; p++; }
                break;
            case '&':
                if (p[1] == '&') { t->kind = TK_AND; p += 2; } else if (p[1] == '=') { t->kind = TK_AMPEQ; p += 2; } else { t->kind = TK_AMP; p++; }
                break;
            case '|':
                if (p[1] == '|') { t->kind = TK_OR; p += 2; } else if (p[1] == '=') { t->kind = TK_PIPEEQ; p += 2; } else { t->kind = TK_PIPE; p++; }
                break;
            case '~': t->kind = TK_TILDE; p++; break;
            default: fail(c, line, "unexpected character '%c'", ch);
        }
        #undef TWO
        t->len = (int)(p - t->start);
    }
    *ntok = n;
    return toks;
}

Token* ms_lex(ParseCtx* c, const char* src, int* ntok) { return lex(c, src, NULL, 1, ntok); }

/* ================= parser ================= */
typedef struct {
    ParseCtx* c; Token* t; int pos, n; int sawYield, inInterface, nlambdas, nusing, fedepth;   /* fedepth: foreach (var (a, b) in ..) nesting */
    ClassDecl* pend; int npend, cappend;    /* enums declared inside a class: added after it as top-level ones */
    const char* jname; int jlen;            /* the name in the last [JsonPropertyName("x")] */
} P;

static Token* peek(P* p) { return &p->t[p->pos]; }
static Token* peekn(P* p, int k) { int i = p->pos + k; return &p->t[i < p->n ? i : p->n - 1]; }
static Token* next(P* p) { Token* t = &p->t[p->pos]; if (t->kind != TK_EOF) p->pos++; return t; }
static int at(P* p, int k) { return peek(p)->kind == k; }
static int accept(P* p, int k) { if (at(p, k)) { p->pos++; return 1; } return 0; }

static const char* tokname(int k) {
    switch (k) {
        case TK_EOF: return "end of file"; case TK_IDENT: return "name";
        case TK_LPAREN: return "'('"; case TK_RPAREN: return "')'";
        case TK_LBRACE: return "'{'"; case TK_RBRACE: return "'}'";
        case TK_LBRACK: return "'['"; case TK_RBRACK: return "']'";
        case TK_SEMI: return "';'"; case TK_COMMA: return "','";
        case TK_COLON: return "':'"; case TK_ASSIGN: return "'='";
        case TK_GT: return "'>'"; case TK_IN: return "'in'";
        default: return "token";
    }
}

static Token* expect(P* p, int k) {
    if (!at(p, k)) {
        Token* t = peek(p);
        if (t->kind == TK_EOF || t->kind == TK_FILESEP) fail(p->c, t->kind == TK_EOF ? t->line : t->line - 1, "expected %s but reached end of file", tokname(k));
        fail(p->c, t->line, "expected %s, found '%.*s'", tokname(k), t->len, t->start);
    }
    return next(p);
}

static void* nw(P* p, size_t sz) { return arena_alloc(p->c->A, sz); }
static Expr* mkexpr(P* p, int k, int line) { Expr* e = (Expr*)nw(p, sizeof(Expr)); e->k = k; e->line = line; return e; }
static Stmt* mkstmt(P* p, int k, int line) { Stmt* s = (Stmt*)nw(p, sizeof(Stmt)); s->k = k; s->line = line; return s; }

/* ---------- source spans: every node remembers the text [s0, s1) it was parsed from ---------- */
static const char* prev_end(P* p) { Token* t = &p->t[p->pos > 0 ? p->pos - 1 : 0]; return t->start + t->len; }
static Expr* espan(P* p, Expr* e, int tok) { e->s0 = p->t[tok].start; e->s1 = prev_end(p); return e; }
static Stmt* sspan(P* p, Stmt* s, int tok) { s->s0 = p->t[tok].start; s->s1 = prev_end(p); return s; }
/* A wrapper gives the node it returns the span of all tokens its parse function read. The outermost wrapper wins,
   so '(a + b)' keeps its parentheses; that text parses to the same tree, which is all the span promises. */
static Expr* parse_expr_(P* p);
static Expr* parse_ternary_(P* p);
static Expr* parse_coalesce_(P* p);
static Expr* parse_binary_(P* p, int minprec);
static Expr* parse_unary_(P* p);
static Expr* parse_arg_(P* p);
static Stmt* parse_stmt_(P* p);
static Stmt* parse_block_(P* p);
static Stmt* parse_simple_(P* p);
static Expr* parse_expr(P* p) { int st = p->pos; return espan(p, parse_expr_(p), st); }
static Expr* parse_ternary(P* p) { int st = p->pos; return espan(p, parse_ternary_(p), st); }
static Expr* parse_coalesce(P* p) { int st = p->pos; return espan(p, parse_coalesce_(p), st); }
static Expr* parse_binary(P* p, int minprec) { int st = p->pos; return espan(p, parse_binary_(p, minprec), st); }
static Expr* parse_unary(P* p) { int st = p->pos; return espan(p, parse_unary_(p), st); }
static Expr* parse_arg(P* p) {                 /* also a named argument 'dy: 1' (the span is the value's) */
    Token* id = NULL;
    if (peek(p)->kind == TK_IDENT && peekn(p, 1)->kind == TK_COLON) { id = next(p); next(p); }
    int st = p->pos;
    Expr* e = espan(p, parse_arg_(p), st);
    if (id) { e->argName = id->start; e->argNameLen = id->len; }
    return e;
}
static Stmt* parse_stmt(P* p) { int st = p->pos; return sspan(p, parse_stmt_(p), st); }
static Stmt* parse_block(P* p) { int st = p->pos; return sspan(p, parse_block_(p), st); }
static Stmt* parse_simple(P* p) { int st = p->pos; return sspan(p, parse_simple_(p), st); }

/* "first, x, y" in the parts of 'for': a chain E_SEQ(E_SEQ(first, x), y), run left to right */
static Expr* parse_seq(P* p, Expr* first) {
    while (at(p, TK_COMMA)) {
        int line = first->line;
        next(p);
        Expr* s = mkexpr(p, E_SEQ, line);
        s->a = first;
        s->b = parse_expr(p);
        first = s;
    }
    return first;
}

static int is_small_kw(int k) { return k == TK_KBYTE || k == TK_KSBYTE || k == TK_KSHORT || k == TK_KUSHORT; }
static int is_type_kw(int k) { return k == TK_KINT || k == TK_KFLOAT || k == TK_KLONG || k == TK_KDOUBLE || k == TK_KBOOL || k == TK_KSTRING || k == TK_KCHAR || is_small_kw(k) || k == TK_VOID; }

static TypeNode* parse_type(P* p);

/* <A, B, ...> after a generic type's name (the '<' is already read) */
static void parse_type_args(P* p, TypeNode* tn) {
    int cap = 0;
    do {
        tn->args = (TypeNode**)arena_grow(p->c->A, tn->args, tn->nargs, &cap, sizeof(TypeNode*));
        tn->args[tn->nargs++] = parse_type(p);
    } while (accept(p, TK_COMMA));
    expect(p, TK_GT);
    tn->arg = tn->args[0];
    tn->arg2 = tn->nargs > 1 ? tn->args[1] : NULL;
}

/* [,] after a type: a rectangular array T[,]; only of a type that is not an array itself, and nothing after it */
static void parse_rect(P* p, TypeNode* tn) {
    if (!(at(p, TK_LBRACK) && peekn(p, 1)->kind == TK_COMMA)) return;
    int line = peek(p)->line;
    if (peekn(p, 2)->kind != TK_RBRACK) fail(p->c, line, "only arrays with two dimensions [,] are supported");
    if (tn->dims) fail(p->c, line, "an array of arrays cannot have [,]; use T[,] or T[][]");
    p->pos += 3;
    tn->dims = 1; tn->rect = 1;
    if (at(p, TK_LBRACK)) fail(p->c, line, "an array of T[,] is not supported; use T[,] alone");
}

/* after a type name: <T> (generic argument) and [] pairs */
static void parse_type_suffix(P* p, TypeNode* tn) {
    if (tn->base == TK_IDENT && accept(p, TK_LT)) parse_type_args(p, tn);
    while (at(p, TK_LBRACK) && peekn(p, 1)->kind == TK_RBRACK) { p->pos += 2; tn->dims++; }
    parse_rect(p, tn);
}

/* (int, string) or (int x, string name): a tuple type, at its '(' (already read: t); 2 to 7 elements */
static TypeNode* parse_tuple_type(P* p, Token* t, int suffix) {
    TypeNode* tn = (TypeNode*)nw(p, sizeof(TypeNode));
    tn->base = TK_LPAREN; tn->name = t->start; tn->line = t->line;
    int cap = 0, ncap = 0, lcap = 0;
    do {
        tn->args = (TypeNode**)arena_grow(p->c->A, tn->args, tn->nargs, &cap, sizeof(TypeNode*));
        tn->enames = (const char**)arena_grow(p->c->A, tn->enames, tn->nargs, &ncap, sizeof(const char*));
        tn->enlens = (int*)arena_grow(p->c->A, tn->enlens, tn->nargs, &lcap, sizeof(int));
        TypeNode* et = parse_type(p);
        if (et->base == TK_VOID && !et->dims) fail(p->c, et->line, "an element of a tuple cannot be void");
        tn->args[tn->nargs] = et;
        tn->enames[tn->nargs] = NULL; tn->enlens[tn->nargs] = 0;
        if (at(p, TK_IDENT)) { Token* id = next(p); tn->enames[tn->nargs] = id->start; tn->enlens[tn->nargs] = id->len; }
        tn->nargs++;
    } while (accept(p, TK_COMMA));
    expect(p, TK_RPAREN);
    if (tn->nargs < 2) fail(p->c, t->line, "a tuple type needs at least two elements: (int, string)");
    if (tn->nargs > 7) fail(p->c, t->line, "a tuple can have at most 7 elements here; use a class or a struct");
    tn->nlen = (int)(prev_end(p) - tn->name);
    if (!suffix) return tn;                     /* new (int, int)[n]: the [] are the array's */
    while (at(p, TK_LBRACK) && peekn(p, 1)->kind == TK_RBRACK) { p->pos += 2; tn->dims++; }
    parse_rect(p, tn);
    return tn;
}

static TypeNode* parse_type(P* p) {
    Token* t = next(p);
    if (t->kind == TK_LPAREN) return parse_tuple_type(p, t, 1);
    if (!is_type_kw(t->kind) && t->kind != TK_IDENT)
        fail(p->c, t->line, "expected a type, found '%.*s'", t->len, t->start);
    TypeNode* tn = (TypeNode*)nw(p, sizeof(TypeNode));
    tn->base = t->kind; tn->name = t->start; tn->nlen = t->len; tn->line = t->line;
    /* Player.State: an enum declared in a class (the name keeps the whole text; the compiler uses the last part) */
    while (t->kind == TK_IDENT && at(p, TK_DOT) && peekn(p, 1)->kind == TK_IDENT) {
        next(p);
        Token* u = next(p);
        tn->nlen = (int)(u->start + u->len - tn->name);
    }
    parse_type_suffix(p, tn);
    return tn;
}

/* index just after a type starting at token i, or -1 if no type starts there */
static int skip_type(P* p, int i) {
    int k = p->t[i].kind;
    if (k == TK_LPAREN) {                       /* (int, string) / (int x, string s): a tuple type, two elements or more */
        int n = 0;
        i++;
        for (;;) {
            i = skip_type(p, i);
            if (i < 0) return -1;
            if (p->t[i].kind == TK_IDENT) i++;
            n++;
            if (p->t[i].kind != TK_COMMA) break;
            i++;
        }
        if (n < 2 || p->t[i].kind != TK_RPAREN) return -1;
        i++;
        while (p->t[i].kind == TK_LBRACK && p->t[i + 1].kind == TK_RBRACK) i += 2;
        return i;
    }
    if (!is_type_kw(k) && k != TK_IDENT) return -1;
    i++;
    while (k == TK_IDENT && p->t[i].kind == TK_DOT && p->t[i + 1].kind == TK_IDENT) i += 2;
    if (k == TK_IDENT && p->t[i].kind == TK_LT) {
        i = skip_type(p, i + 1);
        while (i >= 0 && p->t[i].kind == TK_COMMA) i = skip_type(p, i + 1);
        if (i < 0 || p->t[i].kind != TK_GT) return -1;
        i++;
    }
    while (p->t[i].kind == TK_LBRACK && p->t[i + 1].kind == TK_RBRACK) i += 2;
    if (p->t[i].kind == TK_LBRACK && p->t[i + 1].kind == TK_COMMA) {        /* T[,] (T[,,] too, refused later) */
        int j = i + 1;
        while (p->t[j].kind == TK_COMMA) j++;
        if (p->t[j].kind == TK_RBRACK) i = j + 1;
    }
    return i;
}

/* Does a type followed by an identifier start here? (used to detect declarations) */
static int looks_like_decl(P* p) {
    int i = p->pos;
    if (p->t[i].kind == TK_VAR) return p->t[i + 1].kind == TK_IDENT;
    i = skip_type(p, i);
    return i >= 0 && p->t[i].kind == TK_IDENT;
}

const char* operator_method_name(int tok) {
    switch (tok) {
        case TK_PLUS: return "operator +"; case TK_MINUS: return "operator -"; case TK_STAR: return "operator *";
        case TK_SLASH: return "operator /"; case TK_PERCENT: return "operator %";
        case TK_EQ: return "operator =="; case TK_NE: return "operator !="; case TK_LT: return "operator <";
        case TK_GT: return "operator >"; case TK_LE: return "operator <="; case TK_GE: return "operator >=";
        case TK_AMP: return "operator &"; case TK_PIPE: return "operator |"; case TK_CARET: return "operator ^";
        case TK_SHL: return "operator <<"; case TK_SHR: return "operator >>";
        case TK_BANG: return "operator !"; case TK_TILDE: return "operator ~";
    }
    return NULL;
}

/* Current operator; '>' '>' written together is a shift, '>' '>=' together is '>>='. *ntok = tokens it uses */
static int optok(P* p, int* ntok) {
    Token* t = peek(p);
    *ntok = 1;
    if (t->kind == TK_GT) {
        Token* u = peekn(p, 1);
        if (u->start == t->start + 1 && (u->kind == TK_GT || u->kind == TK_GE)) { *ntok = 2; return u->kind == TK_GT ? TK_SHR : TK_SHREQ; }
    }
    return t->kind;
}

static Expr* parse_expr(P* p);
static int at_lambda(P* p);
static Expr* parse_lambda(P* p);

static Expr* parse_unary(P* p);
static int looks_like_decl(P* p);
static TypeNode* parse_type(P* p);

static Expr* parse_arg_(P* p) {
    Token* t = peek(p);
    if (accept(p, TK_REF)) {                    /* ref x */
        Expr* e = mkexpr(p, E_OUT, t->line);
        e->op = 1; e->a = parse_unary(p);
        return e;
    }
    if (!accept(p, TK_OUT)) return parse_expr(p);
    Expr* e = mkexpr(p, E_OUT, t->line);
    if (accept(p, TK_VAR) || looks_like_decl(p)) {
        if (p->t[p->pos - 1].kind != TK_VAR) e->tn = parse_type(p);
        Token* id = expect(p, TK_IDENT);
        e->prefix = 1; e->name = id->start; e->nlen = id->len;
    } else e->a = parse_unary(p);
    return e;
}

static Expr** parse_args(P* p, int* nargs) {
    Expr** args = NULL; int n = 0, cap = 0;
    expect(p, TK_LPAREN);
    if (!at(p, TK_RPAREN)) {
        do {
            args = (Expr**)arena_grow(p->c->A, args, n, &cap, sizeof(Expr*));
            args[n++] = parse_arg(p);
        } while (accept(p, TK_COMMA));
    }
    expect(p, TK_RPAREN);
    *nargs = n;
    return args;
}

static char* unescape(P* p, Token* t, int* outlen) {
    char* s = (char*)nw(p, (size_t)t->len + 1);
    int n = 0;
    for (int i = 1; i < t->len - 1; i++) {
        char ch = t->start[i];
        if (ch == '\\') {
            int adv, k = escape_utf8(t->start + i + 1, s + n, &adv);
            if (!k) fail(p->c, t->line, "unknown escape '\\%c'", t->start[i + 1]);
            n += k; i += adv;
            continue;
        }
        s[n++] = ch;
    }
    s[n] = 0;
    *outlen = n;
    return s;
}

/* $"Score: {score} / {max}" -> parts "Score: ", score, " / ", max. The holes are lexed again from the same
   source text, so their expressions have real spans. */
static Expr* parse_interp(P* p, Token* t) {
    Expr* e = mkexpr(p, E_INTERP, t->line);
    int cap = 0;
    const char* s = t->start + 2, *end = t->start + t->len - 1;
    char* buf = (char*)nw(p, (size_t)t->len + 1); int n = 0;
    #define FLUSH() if (n) { \
            Expr* piece = mkexpr(p, E_STRING, t->line); buf[n] = 0; piece->name = buf; piece->nlen = n; piece->prefix = 1; \
            e->args = (Expr**)arena_grow(p->c->A, e->args, e->nargs, &cap, sizeof(Expr*)); e->args[e->nargs++] = piece; \
            buf = (char*)nw(p, (size_t)t->len + 1); n = 0; }
    while (s < end) {
        if ((s[0] == '{' && s[1] == '{') || (s[0] == '}' && s[1] == '}')) { buf[n++] = *s; s += 2; continue; }
        if (*s == '}') fail(p->c, t->line, "a '}' inside $\"...\" is written '}}'");
        if (*s == '\\') {
            int adv, k = escape_utf8(s + 1, buf + n, &adv);
            if (!k) fail(p->c, t->line, "unknown escape '\\%c'", s[1]);
            n += k; s += 1 + adv;
            continue;
        }
        if (*s != '{') { buf[n++] = *s++; continue; }
        FLUSH();
        const char* hs = s + 1, *he = skip_hole(hs) - 1;          /* he: the closing '}' */
        int d = 0;                                                /* {x:F2} and {x,5}: a ':' or ',' outside brackets */
        const char* xe = he, *alignAt = NULL, *fmtAt = NULL;
        for (const char* q = hs; q < he; q++) {
            if (*q == '"' || *q == '\'' || (*q == '$' && q[1] == '"')) break;   /* a string in the hole: keep it simple */
            if (*q == '(' || *q == '[' || *q == '{') d++;
            else if (*q == ')' || *q == ']' || *q == '}') d--;
            else if (d == 0 && *q == ',' && !alignAt) { alignAt = q + 1; xe = q; }
            else if (d == 0 && *q == '?' && q[1] != '.' && q[1] != '?' && q[-1] != '?' && !alignAt)
                fail(p->c, t->line, "a condition in $\"...\" needs parentheses: {(a ? b : c)} (a ':' there starts a format like {x:F2})");
            else if (d == 0 && *q == ':') { fmtAt = q + 1; if (!alignAt) xe = q; break; }
        }
        int align = 0;
        if (alignAt) {
            char* ae;
            align = (int)strtol(alignAt, &ae, 10);
            while (*ae == ' ') ae++;
            if (ae == alignAt || (ae != he && !(fmtAt && ae == fmtAt - 1)))
                fail(p->c, t->line, "{x,N} in $\"...\" needs a whole number N, e.g. {name,10} or {score,-5}");
        }
        int nt; Token* toks = lex(p->c, hs, xe, t->line, &nt);
        if (nt == 1) fail(p->c, t->line, "empty {} in $\"...\"; write {{}} for the braces themselves");
        P sub; memset(&sub, 0, sizeof sub);
        sub.c = p->c; sub.t = toks; sub.n = nt; sub.inInterface = p->inInterface;
        Expr* h = parse_expr(&sub);
        if (!at(&sub, TK_EOF)) fail(p->c, t->line, "unexpected '%.*s' in {...} of $\"...\"", peek(&sub)->len, peek(&sub)->start);
        p->nlambdas += sub.nlambdas;
        p->sawYield |= sub.sawYield;
        if (alignAt || fmtAt) {                                   /* string.__Fmt(x, "F2", align) */
            Expr* call = mkexpr(p, E_CALL, t->line);
            Expr* mem = mkexpr(p, E_MEMBER, t->line);
            mem->a = mkexpr(p, E_NAME, t->line); mem->a->name = "string"; mem->a->nlen = 6;
            mem->name = "__Fmt"; mem->nlen = 5;
            call->a = mem;
            Expr* fs = mkexpr(p, E_STRING, t->line);
            fs->name = fmtAt ? fmtAt : ""; fs->nlen = fmtAt ? (int)(he - fmtAt) : 0;
            Expr* al = mkexpr(p, E_INT, t->line); al->ival = align;
            call->args = (Expr**)nw(p, 3 * sizeof(Expr*));
            call->args[0] = h; call->args[1] = fs; call->args[2] = al; call->nargs = 3;
            h = call;
        }
        e->args = (Expr**)arena_grow(p->c->A, e->args, e->nargs, &cap, sizeof(Expr*));
        e->args[e->nargs++] = h;
        s = he + 1;
    }
    FLUSH();
    #undef FLUSH
    return e;
}

static void parse_rect_rows(P* p, Expr* e);
/* { A = 1, B = x } after new X(...): an object initializer */
static Expr* parse_obj_init(P* p, Expr* ne) {
    if (!at(p, TK_LBRACE)) return ne;
    int st = p->pos;
    Token* lb = next(p);
    Expr* e = mkexpr(p, E_OBJINIT, lb->line);
    e->a = ne;
    Expr** items = NULL; int n = 0, cap = 0;
    /* a collection initializer: new HashSet<int> { 1, 2 } / new Map { { "a", 1 } } = Add(1); Add(2) / Add("a", 1)
       (prefix = 1; each item an E_CALL of Add with no object yet, the compiler puts the new object there) */
    if (!at(p, TK_RBRACE) && !(at(p, TK_IDENT) && peekn(p, 1)->kind == TK_ASSIGN)) {
        e->prefix = 1;
        while (!at(p, TK_RBRACE)) {
            Expr* call = mkexpr(p, E_CALL, peek(p)->line);
            Expr* mem = mkexpr(p, E_MEMBER, call->line);
            mem->name = "Add"; mem->nlen = 3;
            call->a = mem;
            Expr** cargs = NULL; int cn = 0, ccap = 0;
            if (accept(p, TK_LBRACE)) {
                do {
                    cargs = (Expr**)arena_grow(p->c->A, cargs, cn, &ccap, sizeof(Expr*));
                    cargs[cn++] = parse_expr(p);
                } while (accept(p, TK_COMMA));
                expect(p, TK_RBRACE);
            } else {
                cargs = (Expr**)arena_grow(p->c->A, cargs, cn, &ccap, sizeof(Expr*));
                cargs[cn++] = parse_expr(p);
            }
            call->args = cargs; call->nargs = cn;
            items = (Expr**)arena_grow(p->c->A, items, n, &cap, sizeof(Expr*));
            items[n++] = call;
            if (!accept(p, TK_COMMA)) break;
        }
        expect(p, TK_RBRACE);
        e->args = items; e->nargs = n;
        return e;
    }
    while (!at(p, TK_RBRACE)) {
        Token* nt = next(p);
        if (nt->kind != TK_IDENT || !at(p, TK_ASSIGN))
            fail(p->c, nt->line, "expected 'Name = value' in an object initializer, e.g. new Point { X = 1, Y = 2 }");
        next(p);
        Expr* as = mkexpr(p, E_ASSIGN, nt->line);
        as->op = TK_ASSIGN;
        as->a = mkexpr(p, E_NAME, nt->line); as->a->name = nt->start; as->a->nlen = nt->len;
        as->b = parse_expr(p);
        items = (Expr**)arena_grow(p->c->A, items, n, &cap, sizeof(Expr*));
        items[n++] = as;
        if (!accept(p, TK_COMMA)) break;
    }
    expect(p, TK_RBRACE);
    e->args = items; e->nargs = n;
    (void)st;
    return e;
}

static Expr* parse_new(P* p, int line) {
    if (at(p, TK_LBRACK) && peekn(p, 1)->kind == TK_RBRACK) {          /* new[] { 1, 2, 3 }: the type comes from the items */
        p->pos += 2;
        Expr* e = mkexpr(p, E_NEWARR, line);
        e->prefix = 1;
        expect(p, TK_LBRACE);
        Expr** items = NULL; int n = 0, cap = 0;
        while (!at(p, TK_RBRACE)) {
            items = (Expr**)arena_grow(p->c->A, items, n, &cap, sizeof(Expr*));
            items[n++] = parse_expr(p);
            if (!accept(p, TK_COMMA)) break;
        }
        expect(p, TK_RBRACE);
        if (!n) fail(p->c, line, "'new[] { }' needs at least one item to know its type; write new int[] { }");
        e->args = items; e->nargs = n;
        return e;
    }
    Token* t = next(p);
    TypeNode* tn;
    if (t->kind == TK_LPAREN) {                 /* new (int, string)[4], new (int, int)[] { (1, 2) } */
        tn = parse_tuple_type(p, t, 0);
        if (!at(p, TK_LBRACK)) fail(p->c, line, "a tuple is made without 'new': (1, \"a\")");
        goto array;
    }
    if (!is_type_kw(t->kind) && t->kind != TK_IDENT) fail(p->c, t->line, "expected a type after 'new'");
    if (t->kind == TK_VOID) fail(p->c, t->line, "cannot create 'void'");
    tn = (TypeNode*)nw(p, sizeof(TypeNode));
    tn->base = t->kind; tn->name = t->start; tn->nlen = t->len; tn->line = t->line;
    while (t->kind == TK_IDENT && at(p, TK_DOT) && peekn(p, 1)->kind == TK_IDENT) {   /* new Lib.Item() */
        next(p);
        Token* u = next(p);
        tn->nlen = (int)(u->start + u->len - tn->name);
    }
    if (t->kind == TK_IDENT && at(p, TK_LT)) {
        /* new List<T>(), new List<T>(capacity), new List<T> { a, b } */
        next(p);
        parse_type_args(p, tn);
        if (at(p, TK_LBRACK)) goto array;       /* new List<int>[4], new Func<int, int>[] { ... } */
        int last = tn->nlen;                    /* the name without its namespace */
        while (last > 0 && tn->name[last - 1] != '.') last--;
        const char* bn = tn->name + last; int bl = tn->nlen - last;
        if (!((bl == 4 && !memcmp(bn, "List", 4)) || (bl == 10 && !memcmp(bn, "Dictionary", 10)))) {
            /* new Stack<int>(...): a generic class of the program */
            if (!at(p, TK_LPAREN) && !at(p, TK_LBRACE)) fail(p->c, line, "expected '(' after 'new %.*s<...>'", t->len, t->start);
            Expr* e = mkexpr(p, E_NEW, line);
            e->tn = tn;
            if (at(p, TK_LPAREN)) e->args = parse_args(p, &e->nargs);
            return parse_obj_init(p, e);
        }
        Expr* e = mkexpr(p, E_NEWLIST, line);
        e->tn = tn;
        if (at(p, TK_LPAREN)) {
            int n; Expr** a = parse_args(p, &n);
            if (n > 1) fail(p->c, line, "'new %.*s<...>' takes at most one argument (the capacity)", t->len, t->start);
            if (n == 1) e->a = a[0];
        } else if (!at(p, TK_LBRACE)) fail(p->c, line, "expected '(' or '{' after 'new %.*s<...>'", t->len, t->start);
        if (accept(p, TK_LBRACE)) {
            Expr** items = NULL; int n = 0, cap = 0;
            while (!at(p, TK_RBRACE)) {
                items = (Expr**)arena_grow(p->c->A, items, n, &cap, sizeof(Expr*));
                Token* it = peek(p);
                int ist = p->pos;
                if (accept(p, TK_LBRACE)) {                 /* { key, value } */
                    Expr* pr = mkexpr(p, E_PAIR, it->line);
                    pr->a = parse_expr(p); expect(p, TK_COMMA); pr->b = parse_expr(p);
                    expect(p, TK_RBRACE);
                    items[n++] = espan(p, pr, ist);
                } else if (accept(p, TK_LBRACK)) {          /* [key] = value */
                    Expr* pr = mkexpr(p, E_PAIR, it->line);
                    pr->a = parse_expr(p); expect(p, TK_RBRACK); expect(p, TK_ASSIGN); pr->b = parse_expr(p);
                    pr->prefix = 1;
                    items[n++] = espan(p, pr, ist);
                } else items[n++] = parse_expr(p);
                if (!accept(p, TK_COMMA)) break;
            }
            expect(p, TK_RBRACE);
            e->args = items; e->nargs = n;
        }
        return e;
    }
    if (at(p, TK_LPAREN) || (at(p, TK_LBRACE) && t->kind == TK_IDENT)) {
        if (t->kind != TK_IDENT) fail(p->c, line, "cannot use 'new' with a built-in type like that");
        Expr* e = mkexpr(p, E_NEW, line);
        e->tn = tn;
        if (at(p, TK_LPAREN)) e->args = parse_args(p, &e->nargs);
        return parse_obj_init(p, e);
    }
    if (!at(p, TK_LBRACK)) fail(p->c, line, "expected '(' or '[' after 'new %.*s'", t->len, t->start);
array:;
    Expr* e = mkexpr(p, E_NEWARR, line);
    e->tn = tn;                        /* tn->dims = extra dimensions of the element type */
    next(p);
    if (at(p, TK_COMMA) && peekn(p, 1)->kind == TK_RBRACK) {         /* new int[,] { { 1, 2 }, { 3, 4 } } */
        p->pos += 2;
        if (tn->dims) fail(p->c, line, "an array of arrays cannot have [,]; use T[,] or T[][]");
        e->op = 2; e->prefix = 1;
        parse_rect_rows(p, e);
        return e;
    }
    if (accept(p, TK_RBRACK)) {
        while (at(p, TK_LBRACK) && peekn(p, 1)->kind == TK_RBRACK) { p->pos += 2; tn->dims++; }
        /* initializer list: new int[] { 1, 2, 3 } */
        e->prefix = 1;
        expect(p, TK_LBRACE);
        Expr** items = NULL; int n = 0, cap = 0;
        if (!at(p, TK_RBRACE)) {
            do {
                if (at(p, TK_RBRACE)) break;
                items = (Expr**)arena_grow(p->c->A, items, n, &cap, sizeof(Expr*));
                items[n++] = parse_expr(p);
            } while (accept(p, TK_COMMA));
        }
        expect(p, TK_RBRACE);
        e->args = items; e->nargs = n;
        return e;
    }
    e->a = parse_expr(p);
    if (accept(p, TK_COMMA)) {                                       /* new int[rows, cols] */
        if (tn->dims) fail(p->c, line, "an array of arrays cannot have [,]; use T[,] or T[][]");
        e->op = 2;
        e->c = parse_expr(p);
        if (at(p, TK_COMMA)) fail(p->c, line, "only arrays with two dimensions [,] are supported");
        expect(p, TK_RBRACK);
        if (at(p, TK_LBRACK)) fail(p->c, line, "an array of T[,] is not supported; use T[,] alone");
        return e;
    }
    expect(p, TK_RBRACK);
    while (at(p, TK_LBRACK) && peekn(p, 1)->kind == TK_RBRACK) { p->pos += 2; tn->dims++; }
    return e;
}

/* { { 1, 2 }, { 3, 4 } } for a T[,]: the items row after row in e->args, rows in e->fval, columns in e->ival;
   every row must have the same length */
static void parse_rect_rows(P* p, Expr* e) {
    expect(p, TK_LBRACE);
    Expr** items = NULL; int n = 0, cap = 0, rows = 0, cols = -1;
    while (!at(p, TK_RBRACE)) {
        Token* rt = expect(p, TK_LBRACE);
        int k = 0;
        while (!at(p, TK_RBRACE)) {
            items = (Expr**)arena_grow(p->c->A, items, n, &cap, sizeof(Expr*));
            items[n++] = parse_expr(p);
            k++;
            if (!accept(p, TK_COMMA)) break;
        }
        expect(p, TK_RBRACE);
        if (cols >= 0 && k != cols) fail(p->c, rt->line, "every row of a [,] array must have the same length (%d, not %d)", cols, k);
        cols = k; rows++;
        if (!accept(p, TK_COMMA)) break;
    }
    expect(p, TK_RBRACE);
    e->args = items; e->nargs = n;
    e->fval = (float)rows; e->ival = cols < 0 ? 0 : cols;
}

/* Max<int, string>(...): the type arguments of a generic method call (at '<'; the caller saw '>' '(' after them) */
static void parse_call_targs(P* p, Expr* e) {
    TypeNode tn; memset(&tn, 0, sizeof tn);
    expect(p, TK_LT);
    parse_type_args(p, &tn);
    e->targs = tn.args; e->ntargs = tn.nargs;
}

/* One element of a tuple in parentheses: 'name: value', a declaration for a deconstruction ('int a', 'var a': E_OUT with
   op = 2) or a value. *n / *l: the written name, or NULL. */
static Expr* parse_tuple_elem(P* p, const char** n, int* l) {
    *n = NULL; *l = 0;
    Token* t = peek(p);
    if (t->kind == TK_IDENT && peekn(p, 1)->kind == TK_COLON) { *n = t->start; *l = t->len; p->pos += 2; return parse_expr(p); }
    int isVar = t->kind == TK_VAR && peekn(p, 1)->kind == TK_IDENT;
    int te = isVar ? p->pos + 1 : skip_type(p, p->pos);
    if (te >= 0 && p->t[te].kind == TK_IDENT && (p->t[te + 1].kind == TK_COMMA || p->t[te + 1].kind == TK_RPAREN)) {
        int st = p->pos;
        Expr* d = mkexpr(p, E_OUT, t->line);
        d->op = 2; d->prefix = 1;
        if (isVar) next(p); else d->tn = parse_type(p);
        Token* id = expect(p, TK_IDENT);
        d->name = id->start; d->nlen = id->len;
        return espan(p, d, st);
    }
    return parse_expr(p);
}
/* (a, b, ...) after its first element (already parsed, with its name): the rest, up to and with ')' */
static Expr* parse_tuple_rest(P* p, Expr* first, const char* n0, int l0, int line) {
    Expr* e = mkexpr(p, E_TUPLE, line);
    int cap = 0, ncap = 0, lcap = 0;
    const char* n = n0; int l = l0;
    Expr* x = first;
    for (;;) {
        e->args = (Expr**)arena_grow(p->c->A, e->args, e->nargs, &cap, sizeof(Expr*));
        e->enames = (const char**)arena_grow(p->c->A, e->enames, e->nargs, &ncap, sizeof(const char*));
        e->enlens = (int*)arena_grow(p->c->A, e->enlens, e->nargs, &lcap, sizeof(int));
        e->args[e->nargs] = x; e->enames[e->nargs] = n; e->enlens[e->nargs] = l;
        e->nargs++;
        if (!accept(p, TK_COMMA)) break;
        x = parse_tuple_elem(p, &n, &l);
    }
    expect(p, TK_RPAREN);
    if (e->nargs < 2) fail(p->c, line, "a tuple needs at least two elements: (a, b)");
    if (e->nargs > 7) fail(p->c, line, "a tuple can have at most 7 elements here; use a class or a struct");
    return e;
}
/* 'var (a, b)' of a deconstruction 'var (a, b) = t;' (at 'var'): a tuple of 'var' declarations */
static Expr* parse_var_tuple(P* p) {
    Token* v = next(p);
    expect(p, TK_LPAREN);
    Expr* e = mkexpr(p, E_TUPLE, v->line);
    int cap = 0, ncap = 0, lcap = 0;
    do {
        Token* id = expect(p, TK_IDENT);
        Expr* d = mkexpr(p, E_OUT, id->line);
        d->op = 2; d->prefix = 1; d->name = id->start; d->nlen = id->len;
        d->s0 = id->start; d->s1 = id->start + id->len;
        e->args = (Expr**)arena_grow(p->c->A, e->args, e->nargs, &cap, sizeof(Expr*));
        e->enames = (const char**)arena_grow(p->c->A, e->enames, e->nargs, &ncap, sizeof(const char*));
        e->enlens = (int*)arena_grow(p->c->A, e->enlens, e->nargs, &lcap, sizeof(int));
        e->args[e->nargs] = d; e->enames[e->nargs] = NULL; e->enlens[e->nargs] = 0;
        e->nargs++;
    } while (accept(p, TK_COMMA));
    expect(p, TK_RPAREN);
    if (e->nargs < 2) fail(p->c, v->line, "'var (...)' needs at least two names: var (a, b) = t;");
    return e;
}

static Expr* parse_primary_(P* p);
static Expr* parse_primary(P* p) {
    int st = p->pos, paren = at(p, TK_LPAREN);
    Expr* e = parse_primary_(p);
    return paren ? e : espan(p, e, st);
}
static Expr* parse_primary_(P* p) {
    Token* t = next(p);
    Expr* e;
    switch (t->kind) {
        case TK_INT: e = mkexpr(p, E_INT, t->line); e->ival = t->ival; return e;
        case TK_FLOAT: e = mkexpr(p, E_FLOAT, t->line); e->fval = t->fval; e->op = t->ival; return e;
        case TK_LONG: e = mkexpr(p, E_LONG, t->line); e->lval = t->lval; return e;
        case TK_CHAR: e = mkexpr(p, E_CHAR, t->line); e->ival = t->ival; return e;
        case TK_TRUE: e = mkexpr(p, E_BOOL, t->line); e->ival = 1; return e;
        case TK_FALSE: e = mkexpr(p, E_BOOL, t->line); e->ival = 0; return e;
        case TK_NULL: return mkexpr(p, E_NULL, t->line);
        case TK_THIS: return mkexpr(p, E_THIS, t->line);
        case TK_BASE:
            if (!at(p, TK_DOT) && !at(p, TK_LBRACK)) fail(p->c, t->line, "'base' must be followed by '.', e.g. base.Update()");
            return mkexpr(p, E_BASE, t->line);
        case TK_STRING: {
            e = mkexpr(p, E_STRING, t->line);
            int L; e->name = unescape(p, t, &L); e->nlen = L;
            return e;
        }
        case TK_IDENT:
            e = mkexpr(p, E_NAME, t->line); e->name = t->start; e->nlen = t->len;
            if (at(p, TK_LT)) {                         /* Stack<int>.Count: a generic class before '.' */
                int j = skip_type(p, p->pos - 1);
                if (j > 0 && p->t[j - 1].kind == TK_GT && p->t[j].kind == TK_DOT) {
                    p->pos--;
                    TypeNode* tn = parse_type(p);
                    if (tn->dims || !tn->nargs) fail(p->c, t->line, "expected a generic class before '.'");
                    e->nlen = (int)(prev_end(p) - t->start);
                    e->tn = tn;
                    p->c->gnames = (TypeNode**)arena_grow(p->c->A, p->c->gnames, p->c->ngnames, &p->c->gcap, sizeof(TypeNode*));
                    p->c->gnames[p->c->ngnames++] = tn;
                } else if (j > 0 && p->t[j - 1].kind == TK_GT && p->t[j].kind == TK_LPAREN) parse_call_targs(p, e);   /* Max<int>(...) */
            }
            return e;
        case TK_INTERP: return parse_interp(p, t);
        case TK_NEW: return parse_new(p, t->line);
        case TK_THROW: e = mkexpr(p, E_THROW, t->line); e->a = parse_expr(p); return e;   /* x ?? throw new E() */
        case TK_DEFAULT:                                /* default(T), or 'default' alone: T x = default; */
            e = mkexpr(p, E_DEFAULT, t->line);
            if (accept(p, TK_LPAREN)) { e->tn = parse_type(p); expect(p, TK_RPAREN); }
            return e;
        case TK_LPAREN: {                           /* (a + b), or a tuple (a, b) / (x: 1, y: 2) / (int a, var b) = ... */
            const char* n; int l;
            int st = p->pos;
            e = parse_tuple_elem(p, &n, &l);
            if (!n && e->k != E_OUT && accept(p, TK_RPAREN)) return e;
            e = parse_tuple_rest(p, e, n, l, t->line);
            e->s0 = p->t[st - 1].start; e->s1 = prev_end(p);
            return e;
        }
        case TK_KINT: case TK_KFLOAT: case TK_KBOOL: case TK_KSTRING: case TK_KCHAR: case TK_KBYTE: case TK_KSBYTE: case TK_KSHORT: case TK_KUSHORT:
        case TK_KLONG: case TK_KDOUBLE:
            /* int.Parse(s), char.IsDigit(c), string.IsNullOrEmpty(s): the type works like a built-in class */
            if (at(p, TK_DOT)) {
                e = mkexpr(p, E_NAME, t->line);
                e->name = t->start; e->nlen = t->len;
                return e;
            }
            fail(p->c, t->line, "unexpected type name '%.*s' here", t->len, t->start);
        default:
            if (t->kind == TK_EOF) fail(p->c, t->line, "unexpected end of file in expression");
            fail(p->c, t->line, "unexpected '%.*s' in expression", t->len, t->start);
    }
    return NULL;
}

static Expr* parse_postfix(P* p) {
    int st = p->pos;
    Expr* e = parse_primary(p);
    for (;;) {
        Token* t = peek(p);
        if (t->kind == TK_DOT || t->kind == TK_QDOT) {
            next(p);
            Token* id = expect(p, TK_IDENT);
            Expr* m = mkexpr(p, E_MEMBER, id->line);
            m->a = e; m->name = id->start; m->nlen = id->len;
            m->prefix = t->kind == TK_QDOT;
            if (at(p, TK_LT)) {                         /* obj.Max<int>(...), Util.Max<int>(...) */
                int j = skip_type(p, p->pos - 1);
                if (j > 0 && p->t[j - 1].kind == TK_GT && p->t[j].kind == TK_LPAREN) parse_call_targs(p, m);
            }
            e = m;
        } else if (t->kind == TK_LPAREN) {
            Expr* c = mkexpr(p, E_CALL, t->line);
            c->a = e;
            c->args = parse_args(p, &c->nargs);
            e = c;
        } else if (t->kind == TK_LBRACK) {
            next(p);
            Expr* ix = mkexpr(p, E_INDEX, t->line);
            ix->a = e; ix->b = parse_expr(p);
            if (accept(p, TK_COMMA)) {                  /* t[i, j] of a T[,] */
                ix->c = parse_expr(p);
                if (at(p, TK_COMMA)) fail(p->c, t->line, "only arrays with two dimensions [,] are supported");
            }
            expect(p, TK_RBRACK);
            e = ix;
        } else if (t->kind == TK_INC || t->kind == TK_DEC) {
            next(p);
            Expr* u = mkexpr(p, E_INCDEC, t->line);
            u->op = t->kind; u->a = e; u->prefix = 0;
            e = u;
        } else break;
        espan(p, e, st);
    }
    return e;
}

static Expr* parse_unary_(P* p) {
    Token* t = peek(p);
    if (t->kind == TK_MINUS || t->kind == TK_BANG || t->kind == TK_PLUS || t->kind == TK_TILDE) {
        next(p);
        Expr* operand = parse_unary(p);
        if (t->kind == TK_PLUS) return operand;
        if (t->kind == TK_MINUS && operand->k == E_INT) { operand->ival = (int32_t)(0u - (uint32_t)operand->ival); return operand; }
        if (t->kind == TK_MINUS && operand->k == E_FLOAT) { operand->fval = -operand->fval; return operand; }
        if (t->kind == TK_MINUS && operand->k == E_LONG) { operand->lval = (int64_t)(0ull - (uint64_t)operand->lval); return operand; }
        Expr* e = mkexpr(p, E_UNARY, t->line);
        e->op = t->kind; e->a = operand;
        return e;
    }
    if (t->kind == TK_INC || t->kind == TK_DEC) {
        next(p);
        Expr* e = mkexpr(p, E_INCDEC, t->line);
        e->op = t->kind; e->a = parse_unary(p); e->prefix = 1;
        return e;
    }
    /* cast: (int)x, (float)x */
    if (t->kind == TK_LPAREN) {
        int k = peekn(p, 1)->kind;
        if ((k == TK_KINT || k == TK_KFLOAT || k == TK_KCHAR || k == TK_KLONG || k == TK_KDOUBLE || is_small_kw(k)) && peekn(p, 2)->kind == TK_RPAREN) {
            p->pos += 3;
            Expr* e = mkexpr(p, E_CAST, t->line);
            e->op = k; e->a = parse_unary(p);
            return e;
        }
        if ((k == TK_KSTRING || k == TK_KBOOL) && peekn(p, 2)->kind == TK_RPAREN) {     /* (string)o, (bool)o */
            p->pos++;
            Expr* e = mkexpr(p, E_CAST, t->line);
            e->tn = parse_type(p);
            expect(p, TK_RPAREN);
            e->a = parse_unary(p);
            return e;
        }
        /* (List<int>)x, (IEnumerable<char>)s, (int[])o: a generic or array type in parentheses before an operand */
        int te = skip_type(p, p->pos + 1);
        if (te > p->pos + 2 && p->t[te].kind == TK_RPAREN && (p->t[te - 1].kind == TK_GT || p->t[te - 1].kind == TK_RBRACK)) {
            int n = p->t[te + 1].kind;
            if (n == TK_IDENT || n == TK_THIS || n == TK_BASE || n == TK_NEW || n == TK_LPAREN || n == TK_STRING || n == TK_INTERP ||
                n == TK_NULL || n == TK_INT || n == TK_FLOAT || n == TK_LONG || n == TK_CHAR) {
                p->pos++;
                Expr* e = mkexpr(p, E_CAST, t->line);
                e->tn = parse_type(p);
                expect(p, TK_RPAREN);
                e->a = parse_unary(p);
                return e;
            }
        }
        /* (Enemy)x: a name in parentheses followed by something that starts an operand, as in C# */
        int j = 2;                                  /* (Lib.Item)x: a full name */
        while (k == TK_IDENT && peekn(p, j)->kind == TK_DOT && peekn(p, j + 1)->kind == TK_IDENT) j += 2;
        if (k == TK_IDENT && peekn(p, j)->kind == TK_RPAREN) {
            int n = peekn(p, j + 1)->kind;
            if (j > 2 && n == TK_LPAREN) n = TK_EOF;    /* (a.f)(x): a call through a field, not a cast */
            if (n == TK_IDENT || n == TK_THIS || n == TK_BASE || n == TK_NEW || n == TK_LPAREN || n == TK_INT || n == TK_FLOAT || n == TK_LONG ||
                n == TK_STRING || n == TK_INTERP || n == TK_CHAR || n == TK_TRUE || n == TK_FALSE || n == TK_NULL || n == TK_BANG || n == TK_TILDE) {
                p->pos++;
                Expr* e = mkexpr(p, E_CAST, t->line);
                e->tn = parse_type(p);
                expect(p, TK_RPAREN);
                e->a = parse_unary(p);
                return e;
            }
        }
    }
    return parse_postfix(p);
}

static int binprec(int k) {
    switch (k) {
        case TK_OR: return 1;
        case TK_AND: return 2;
        case TK_PIPE: return 3;
        case TK_CARET: return 4;
        case TK_AMP: return 5;
        case TK_EQ: case TK_NE: return 6;
        case TK_LT: case TK_LE: case TK_GT: case TK_GE: case TK_IS: case TK_AS: return 7;
        case TK_SHL: case TK_SHR: return 8;
        case TK_PLUS: case TK_MINUS: return 9;
        case TK_STAR: case TK_SLASH: case TK_PERCENT: return 10;
        default: return 0;
    }
}

/* ---------- patterns: x is Boss b, case > 5 and < 10:, Kot { Imie: "Tom" } k => ... ---------- */
static int is_word(Token* t, const char* w) { int l = (int)strlen(w); return t->kind == TK_IDENT && t->len == l && !memcmp(t->start, w, l); }
static Expr* parse_pattern(P* p, int cprec);
/* can this token continue an expression after a name? (then 'Dir.Up + 1' is a constant, not a type) */
static int continues_expr(int k) {
    return k == TK_PLUS || k == TK_MINUS || k == TK_STAR || k == TK_SLASH || k == TK_PERCENT || k == TK_SHL || k == TK_LPAREN ||
           k == TK_LBRACK || k == TK_DOT || k == TK_PIPE || k == TK_CARET || k == TK_INC || k == TK_DEC;
}
static Expr* parse_props(P* p, Expr* e, int cprec) {     /* { Name: pattern, ... } (at '{'); e->op = PK_PROPS */
    expect(p, TK_LBRACE);
    int cap = 0;
    while (!at(p, TK_RBRACE)) {
        Token* id = expect(p, TK_IDENT);
        expect(p, TK_COLON);
        Expr* pr = mkexpr(p, E_PAIR, id->line);
        pr->name = id->start; pr->nlen = id->len;
        pr->a = parse_pattern(p, cprec);
        e->args = (Expr**)arena_grow(p->c->A, e->args, e->nargs, &cap, sizeof(Expr*));
        e->args[e->nargs++] = pr;
        if (!accept(p, TK_COMMA)) break;
    }
    expect(p, TK_RBRACE);
    Token* n = peek(p);
    if (n->kind == TK_IDENT && !is_word(n, "when") && !is_word(n, "and") && !is_word(n, "or")) { next(p); e->name = n->start; e->nlen = n->len; }
    return e;
}
static Expr* parse_pat_primary(P* p, int cprec) {
    Token* t = peek(p);
    Expr* e = mkexpr(p, E_PAT, t->line);
    if (is_word(t, "not")) { next(p); e->op = PK_NOT; e->a = parse_pat_primary(p, cprec); return e; }
    if (at(p, TK_LPAREN) && !at_lambda(p)) {
        int save = p->pos;
        next(p);
        Expr* in = parse_pattern(p, cprec);
        if (accept(p, TK_RPAREN) && !continues_expr(peek(p)->kind)) return in;
        p->pos = save;                                  /* (1 + 2) * 3: a constant */
    }
    if (at(p, TK_LBRACE)) { e->op = PK_PROPS; return parse_props(p, e, cprec); }
    if (t->kind == TK_LT || t->kind == TK_LE || t->kind == TK_GT || t->kind == TK_GE) {
        next(p);
        e->op = PK_REL; e->ival = t->kind;
        e->a = parse_binary(p, 8);
        return e;
    }
    if (t->kind == TK_VAR && peekn(p, 1)->kind == TK_IDENT) {
        next(p);
        Token* id = next(p);
        if (id->len == 1 && id->start[0] == '_') { e->op = PK_DISCARD; return e; }
        e->op = PK_VAR; e->name = id->start; e->nlen = id->len;
        return e;
    }
    if (t->kind == TK_IDENT && t->len == 1 && t->start[0] == '_' && !continues_expr(peekn(p, 1)->kind)) { next(p); e->op = PK_DISCARD; return e; }
    int te = skip_type(p, p->pos);
    if (te >= 0 && t->kind != TK_NULL) {
        Token* n = &p->t[te];
        int plain = te == p->pos + 1 || (t->kind == TK_IDENT && p->t[te - 1].kind == TK_IDENT);   /* a name (Lib.Item), no <> or [] */
        if (n->kind == TK_IDENT && !is_word(n, "when") && !is_word(n, "and") && !is_word(n, "or")) {     /* Boss b */
            e->op = PK_TYPE; e->tn = parse_type(p);
            Token* id = next(p);
            if (!(id->len == 1 && id->start[0] == '_')) { e->name = id->start; e->nlen = id->len; }
            return e;
        }
        if (n->kind == TK_LBRACE) { e->op = PK_PROPS; e->tn = parse_type(p); return parse_props(p, e, cprec); }   /* Boss { Hp: 0 } */
        if (!continues_expr(n->kind) && !(t->kind == TK_IDENT && n->kind == TK_LT)) {
            if (!plain || is_type_kw(t->kind)) { e->op = PK_TYPE; e->tn = parse_type(p); return e; }   /* int, List<int>, T[] */
            int st = p->pos;                            /* Boss (a type) or Dir.Up (a constant): the compiler knows */
            e->op = PK_NAME;
            e->a = parse_binary(p, cprec);
            int end = p->pos;
            p->pos = st;
            e->tn = parse_type(p);
            if (p->pos != end) { p->pos = end; e->op = PK_CONST; e->tn = NULL; }
            return e;
        }
    }
    e->op = PK_CONST;
    e->a = parse_binary(p, cprec);
    return e;
}
static Expr* parse_pat_and(P* p, int cprec) {
    Expr* l = parse_pat_primary(p, cprec);
    while (is_word(peek(p), "and")) {
        Token* t = next(p);
        Expr* e = mkexpr(p, E_PAT, t->line);
        e->op = PK_AND; e->a = l; e->b = parse_pat_primary(p, cprec);
        l = e;
    }
    return l;
}
/* cprec: how much of an expression a constant takes (after 'is' not '==' and '&&': x is 5 && ok) */
static Expr* parse_pattern(P* p, int cprec) {
    Expr* l = parse_pat_and(p, cprec);
    while (is_word(peek(p), "or")) {
        Token* t = next(p);
        Expr* e = mkexpr(p, E_PAT, t->line);
        e->op = PK_OR; e->a = l; e->b = parse_pat_and(p, cprec);
        l = e;
    }
    return l;
}
/* subject switch { pattern [when cond] => value, ... } (at 'switch') */
static Expr* parse_switch_expr(P* p, Expr* subject) {
    Token* t = next(p);
    Expr* e = mkexpr(p, E_SWITCH, t->line);
    e->a = subject;
    expect(p, TK_LBRACE);
    int cap = 0;
    while (!at(p, TK_RBRACE)) {
        Expr* arm = mkexpr(p, E_PAIR, peek(p)->line);
        arm->a = parse_pattern(p, 3);
        if (is_word(peek(p), "when")) { next(p); arm->a->c = parse_expr(p); }
        expect(p, TK_ARROW);
        arm->b = at(p, TK_THROW) ? NULL : parse_expr(p);
        if (!arm->b) {                                  /* _ => throw new ArgumentException() */
            Token* th = next(p);
            arm->b = mkexpr(p, E_THROW, th->line);
            arm->b->a = parse_expr(p);
        }
        e->args = (Expr**)arena_grow(p->c->A, e->args, e->nargs, &cap, sizeof(Expr*));
        e->args[e->nargs++] = arm;
        if (!accept(p, TK_COMMA)) break;
    }
    expect(p, TK_RBRACE);
    if (!e->nargs) fail(p->c, t->line, "a switch expression needs at least one arm: pattern => value");
    return e;
}

static Expr* parse_binary_(P* p, int minprec) {
    int st = p->pos;
    Expr* left = parse_unary(p);
    while (at(p, TK_SWITCH)) left = espan(p, parse_switch_expr(p, left), st);     /* x switch { ... } */
    for (;;) {
        Token* t = peek(p);
        int ntok, k = optok(p, &ntok);
        int prec = binprec(k);
        if (!prec || prec < minprec) break;
        p->pos += ntok;
        if (k == TK_IS || k == TK_AS) {          /* the right side is a type: a is Enemy, a is Enemy e, a is null, a is not null */
            Expr* e = mkexpr(p, k == TK_IS ? E_IS : E_AS, t->line);
            e->a = left;
            if (k == TK_IS) e->b = parse_pattern(p, 8);         /* x is Boss b, x is null, x is > 5 and < 10 */
            else e->tn = parse_type(p);
            left = espan(p, e, st);
            continue;
        }
        Expr* right = parse_binary(p, prec + 1);
        Expr* e = mkexpr(p, (k == TK_AND || k == TK_OR) ? E_LOGIC : E_BINARY, t->line);
        e->op = k; e->a = left; e->b = right;
        left = espan(p, e, st);
    }
    return left;
}

/* a ?? b (right to left, between || and ?:) */
static Expr* parse_coalesce_(P* p) {
    Expr* left = parse_binary(p, 1);
    if (!at(p, TK_QQ)) return left;
    Token* t = next(p);
    Expr* e = mkexpr(p, E_COALESCE, t->line);
    e->a = left;
    e->b = at_lambda(p) ? parse_lambda(p) : parse_coalesce(p);
    return e;
}

static Expr* parse_ternary_(P* p) {
    Expr* cond = parse_coalesce(p);
    if (at(p, TK_QUESTION)) {
        Token* t = next(p);
        Expr* e = mkexpr(p, E_COND, t->line);
        e->a = cond;
        e->b = parse_expr(p);
        expect(p, TK_COLON);
        e->c = parse_ternary(p);
        return e;
    }
    return cond;
}

static Stmt* parse_block(P* p);

/* x => ..., (x, y) => ..., (int x) => ..., () => ...; the body is an expression or a block */
static Expr* parse_lambda_(P* p);
static Expr* parse_lambda(P* p) { int st = p->pos; return espan(p, parse_lambda_(p), st); }
static Expr* parse_lambda_(P* p) {
    Token* t = peek(p);
    Expr* e = mkexpr(p, E_LAMBDA, t->line);
    int cap = 0;
    if (accept(p, TK_IDENT)) {
        e->params = (Param*)arena_grow(p->c->A, e->params, 0, &cap, sizeof(Param));
        e->params[0].name = t->start; e->params[0].nlen = t->len;
        e->nparams = 1;
    } else {
        expect(p, TK_LPAREN);
        if (!at(p, TK_RPAREN)) {
            do {
                e->params = (Param*)arena_grow(p->c->A, e->params, e->nparams, &cap, sizeof(Param));
                Param* pa = &e->params[e->nparams++];
                memset(pa, 0, sizeof *pa);
                if (looks_like_decl(p)) pa->tn = parse_type(p);
                Token* id = expect(p, TK_IDENT);
                pa->name = id->start; pa->nlen = id->len;
            } while (accept(p, TK_COMMA));
        }
        expect(p, TK_RPAREN);
    }
    expect(p, TK_ARROW);
    p->nlambdas++;
    if (at(p, TK_LBRACE)) {
        int saw = p->sawYield;
        p->sawYield = 0;
        e->body = parse_block(p);
        if (p->sawYield) fail(p->c, t->line, "a lambda cannot use 'yield'");
        p->sawYield = saw;
    } else e->a = parse_expr(p);
    return e;
}

/* does a lambda start here? */
static int at_lambda(P* p) {
    if (at(p, TK_IDENT)) return peekn(p, 1)->kind == TK_ARROW;
    if (!at(p, TK_LPAREN)) return 0;
    int d = 0;
    for (int i = p->pos; i < p->n; i++) {
        int k = p->t[i].kind;
        if (k == TK_LPAREN) d++;
        else if (k == TK_RPAREN && --d == 0) return i + 1 < p->n && p->t[i + 1].kind == TK_ARROW;
        else if (k == TK_SEMI || k == TK_LBRACE || k == TK_RBRACE || k == TK_EOF) return 0;
    }
    return 0;
}

static Expr* parse_expr_(P* p) {
    if (at_lambda(p)) return parse_lambda(p);
    Expr* left = parse_ternary(p);
    int ntok, k = optok(p, &ntok);
    if (k == TK_ASSIGN || k == TK_PLUSEQ || k == TK_MINUSEQ || k == TK_STAREQ || k == TK_SLASHEQ || k == TK_PERCENTEQ ||
        k == TK_AMPEQ || k == TK_PIPEEQ || k == TK_CARETEQ || k == TK_SHLEQ || k == TK_SHREQ) {
        Token* t = peek(p);
        p->pos += ntok;
        Expr* e = mkexpr(p, E_ASSIGN, t->line);
        e->op = k; e->a = left; e->b = parse_expr(p);
        return e;
    }
    return left;
}

/* ---------- statements ---------- */
static Stmt* parse_stmt(P* p);

static Stmt* using_lower(P* p, Stmt* u);

static Stmt* parse_block_(P* p) {
    Token* t = expect(p, TK_LBRACE);
    Stmt* b = mkstmt(p, S_BLOCK, t->line);
    int cap = 0;
    Stmt* usingVar = NULL;                  /* 'using var x = e;': the rest of the block is its body */
    Stmt* usings[32]; int nus = 0;
    while (!at(p, TK_RBRACE)) {
        if (at(p, TK_EOF)) fail(p->c, t->line, "block opened here is never closed with '}'");
        Stmt* s = parse_stmt(p);
        if (usingVar) {
            usingVar->body->list = (Stmt**)arena_grow(p->c->A, usingVar->body->list, usingVar->body->n, &cap, sizeof(Stmt*));
            usingVar->body->list[usingVar->body->n++] = s;
            if (s->k == S_USING && s->isDefault) {      /* using var a = ..; using var b = ..; - b's body is the rest */
                if (nus == 32) fail(p->c, s->line, "too many 'using var' in one block");
                usingVar = usings[nus++] = s; cap = 0;
            }
            continue;
        }
        b->list = (Stmt**)arena_grow(p->c->A, b->list, b->n, &cap, sizeof(Stmt*));
        b->list[b->n++] = s;
        if (s->k == S_USING && s->isDefault) { usingVar = usings[nus++] = s; cap = 0; }
    }
    next(p);
    for (int i = nus - 1; i >= 0; i--) using_lower(p, usings[i]);
    return b;
}

/* The value after '=' in a declaration of a variable or a field of type tn (NULL: 'var').
   'int[] t = { 1, 2 };' is short for 'new int[] { 1, 2 }' (E_NEWARR with prefix = 2, so the printer keeps it short). */
static Expr* parse_init(P* p, TypeNode* tn) {
    if (!at(p, TK_LBRACE)) return parse_expr(p);
    int st = p->pos, line = peek(p)->line;
    if (!tn) fail(p->c, line, "'var' cannot be initialized with { ... }; write the type (int[] t = { 1, 2 };) or new int[] { 1, 2 }");
    if (tn->dims == 0) fail(p->c, line, "{ ... } as an initial value works only for arrays (int[] t = { 1, 2 };)");
    if (tn->rect) {                             /* int[,] t = { { 1, 2 }, { 3, 4 } }; */
        TypeNode* el = (TypeNode*)nw(p, sizeof(TypeNode));
        *el = *tn; el->dims = 0; el->rect = 0;
        Expr* e = mkexpr(p, E_NEWARR, line);
        e->tn = el; e->prefix = 2; e->op = 2;
        parse_rect_rows(p, e);
        return espan(p, e, st);
    }
    next(p);
    TypeNode* el = (TypeNode*)nw(p, sizeof(TypeNode));
    *el = *tn; el->dims--;
    Expr* e = mkexpr(p, E_NEWARR, line);
    e->tn = el; e->prefix = 2;
    Expr** items = NULL; int n = 0, cap = 0;
    while (!at(p, TK_RBRACE)) {
        items = (Expr**)arena_grow(p->c->A, items, n, &cap, sizeof(Expr*));
        items[n++] = parse_expr(p);
        if (!accept(p, TK_COMMA)) break;
    }
    expect(p, TK_RBRACE);
    e->args = items; e->nargs = n;
    return espan(p, e, st);
}

static Stmt* parse_var_decl(P* p) {
    Token* t = peek(p);
    Stmt* s = mkstmt(p, S_VAR, t->line);
    if (accept(p, TK_VAR)) s->tn = NULL;
    else s->tn = parse_type(p);
    if (s->tn && s->tn->base == TK_VOID && s->tn->dims == 0) fail(p->c, t->line, "a variable cannot be 'void'");
    Token* id = expect(p, TK_IDENT);
    s->name = id->start; s->nlen = id->len;
    if (accept(p, TK_ASSIGN)) s->e = parse_init(p, s->tn);
    else if (!s->tn) fail(p->c, t->line, "'var' needs an initial value");
    /* int a = 1, b, c = 3;  -> chained through 'els' */
    Stmt* last = s;
    while (accept(p, TK_COMMA)) {
        if (!s->tn) fail(p->c, t->line, "'var' cannot declare several variables at once");
        Stmt* n = mkstmt(p, S_VAR, peek(p)->line);
        n->tn = s->tn;
        int nst = p->pos;
        Token* nid = expect(p, TK_IDENT);
        n->name = nid->start; n->nlen = nid->len;
        if (accept(p, TK_ASSIGN)) n->e = parse_init(p, n->tn);
        sspan(p, n, nst);
        last->els = n; last = n;
    }
    return s;
}

static Stmt* parse_simple_(P* p) {
    /* declaration or expression, without the trailing ';' */
    if (at(p, TK_VAR) && peekn(p, 1)->kind == TK_LPAREN) {     /* var (a, b) = t; */
        Token* t = peek(p);
        int st = p->pos;
        Stmt* s = mkstmt(p, S_EXPR, t->line);
        Expr* lhs = espan(p, parse_var_tuple(p), st);
        Token* eq = expect(p, TK_ASSIGN);
        Expr* e = mkexpr(p, E_ASSIGN, eq->line);
        e->op = TK_ASSIGN; e->a = lhs; e->b = parse_expr(p);
        s->e = espan(p, e, st);
        return s;
    }
    if (looks_like_decl(p)) return parse_var_decl(p);
    Token* t = peek(p);
    Stmt* s = mkstmt(p, S_EXPR, t->line);
    s->e = parse_expr(p);
    return s;
}

/* using (...): lowered to try / finally (s->els), see S_USING. Each declared variable gets its own try, the last one
   innermost, so they are disposed in reverse order as in C#. 'using (expr)' keeps the value in a hidden variable. */
static Expr* name_expr(P* p, const char* n, int l, int line) { Expr* e = mkexpr(p, E_NAME, line); e->name = n; e->nlen = l; return e; }
static Stmt* using_one(P* p, Stmt* decl, Stmt* body, int line) {
    Expr* ne = mkexpr(p, E_BINARY, line);
    ne->op = TK_NE; ne->a = name_expr(p, decl->name, decl->nlen, line); ne->b = mkexpr(p, E_NULL, line);
    Expr* m = mkexpr(p, E_MEMBER, line);
    m->a = name_expr(p, decl->name, decl->nlen, line); m->name = "Dispose"; m->nlen = 7;
    Expr* call = mkexpr(p, E_CALL, line); call->a = m;
    Stmt* cs = mkstmt(p, S_EXPR, line); cs->e = call;
    Stmt* iff = mkstmt(p, S_IF, line); iff->e = ne; iff->body = cs;
    Stmt* fin = mkstmt(p, S_BLOCK, line);
    fin->list = (Stmt**)nw(p, sizeof(Stmt*)); fin->list[0] = iff; fin->n = 1;
    Stmt* tr = mkstmt(p, S_TRY, line); tr->body = body; tr->els = fin;
    Stmt* blk = mkstmt(p, S_BLOCK, line);
    blk->list = (Stmt**)nw(p, sizeof(Stmt*) * 2); blk->list[0] = decl; blk->list[1] = tr; blk->n = 2;
    return blk;
}
static Stmt* using_lower(P* p, Stmt* u) {
    Stmt* decls[16]; int n = 0;
    if (u->init) {
        for (Stmt* d = u->init; d; d = d->els) {
            if (n == 16) fail(p->c, u->line, "too many variables in one 'using'");
            if (!d->e) fail(p->c, d->line, "a variable of 'using' needs a value: using (var f = ...)");
            Stmt* one = mkstmt(p, S_VAR, d->line);       /* the same declaration without the chain */
            one->tn = d->tn; one->name = d->name; one->nlen = d->nlen; one->e = d->e;
            decls[n++] = one;
        }
    } else {
        char* nm = (char*)nw(p, 24);
        snprintf(nm, 24, "$using%d", ++p->nusing);
        Stmt* one = mkstmt(p, S_VAR, u->line);
        one->name = nm; one->nlen = (int)strlen(nm); one->e = u->e;
        decls[n++] = one;
    }
    Stmt* body = u->body;
    if (body->k != S_BLOCK) {                   /* the try block needs a block */
        Stmt* b = mkstmt(p, S_BLOCK, body->line);
        b->list = (Stmt**)nw(p, sizeof(Stmt*)); b->list[0] = body; b->n = 1;
        body = b;
    }
    for (int i = n - 1; i >= 0; i--) body = using_one(p, decls[i], body, u->line);
    u->els = body;
    return u;
}

static Stmt* parse_stmt_(P* p) {
    Token* t = peek(p);
    Stmt* s;
    switch (t->kind) {
        case TK_USING:
            next(p);
            s = mkstmt(p, S_USING, t->line);
            if (at(p, TK_VAR) || looks_like_decl(p)) {      /* using var f = File.OpenRead(n); */
                s->isDefault = 1;
                s->init = parse_var_decl(p);
                expect(p, TK_SEMI);
                s->body = mkstmt(p, S_BLOCK, t->line);      /* filled by parse_block_ with the rest of the block */
                return s;
            }
            expect(p, TK_LPAREN);
            if (at(p, TK_VAR) || looks_like_decl(p)) s->init = parse_var_decl(p);
            else s->e = parse_expr(p);
            expect(p, TK_RPAREN);
            s->body = parse_stmt(p);
            return using_lower(p, s);
        case TK_LBRACE: return parse_block(p);
        case TK_CONST:          /* local const: treated as an ordinary variable */
            next(p);
            if (!looks_like_decl(p)) fail(p->c, t->line, "expected a declaration after 'const'");
            s = parse_var_decl(p);
            expect(p, TK_SEMI);
            return s;
        case TK_SEMI: next(p); return mkstmt(p, S_BLOCK, t->line);
        case TK_IF:
            next(p);
            s = mkstmt(p, S_IF, t->line);
            expect(p, TK_LPAREN); s->e = parse_expr(p); expect(p, TK_RPAREN);
            s->body = parse_stmt(p);
            if (accept(p, TK_ELSE)) s->els = parse_stmt(p);
            return s;
        case TK_WHILE:
            next(p);
            s = mkstmt(p, S_WHILE, t->line);
            expect(p, TK_LPAREN); s->e = parse_expr(p); expect(p, TK_RPAREN);
            s->body = parse_stmt(p);
            return s;
        case TK_DO:
            next(p);
            s = mkstmt(p, S_DO, t->line);
            s->body = parse_stmt(p);
            expect(p, TK_WHILE);
            expect(p, TK_LPAREN); s->e = parse_expr(p); expect(p, TK_RPAREN);
            expect(p, TK_SEMI);
            return s;
        case TK_FOR:
            next(p);
            s = mkstmt(p, S_FOR, t->line);
            expect(p, TK_LPAREN);
            if (!at(p, TK_SEMI)) s->init = parse_simple(p);
            if (s->init && s->init->k == S_EXPR) s->init->e = parse_seq(p, s->init->e);   /* for (a = 0, b = 9; ...) */
            expect(p, TK_SEMI);
            if (!at(p, TK_SEMI)) s->e = parse_expr(p);
            expect(p, TK_SEMI);
            if (!at(p, TK_RPAREN)) s->step = parse_seq(p, parse_expr(p));             /* ...; a++, b--) */
            expect(p, TK_RPAREN);
            s->body = parse_stmt(p);
            return s;
        case TK_FOREACH: {
            next(p);
            s = mkstmt(p, S_FOREACH, t->line);
            expect(p, TK_LPAREN);
            Expr* dec = NULL;                       /* foreach (var (a, b) in xs) / foreach ((int a, string b) in xs) */
            int dst = p->pos;
            if (at(p, TK_VAR) && peekn(p, 1)->kind == TK_LPAREN) dec = espan(p, parse_var_tuple(p), dst);
            else if (at(p, TK_LPAREN) && !(skip_type(p, p->pos) >= 0 && p->t[skip_type(p, p->pos)].kind == TK_IDENT)) {
                Token* lp = next(p);
                const char* n; int l;
                Expr* first = parse_tuple_elem(p, &n, &l);
                dec = espan(p, parse_tuple_rest(p, first, n, l, lp->line), dst);
            }
            if (dec) {                              /* the loop's own variable is hidden: $fe<nesting>, the same for every parse */
                char* hn = (char*)nw(p, 24);
                s->nlen = snprintf(hn, 24, "$fe%d", p->fedepth);
                s->name = hn;
            } else {
                if (!accept(p, TK_VAR)) s->tn = parse_type(p);
                Token* id = expect(p, TK_IDENT);
                s->name = id->start; s->nlen = id->len;
            }
            expect(p, TK_IN);
            s->e = parse_expr(p);
            expect(p, TK_RPAREN);
            p->fedepth += dec != NULL;
            s->body = parse_stmt(p);
            p->fedepth -= dec != NULL;
            if (dec) {
                /* body = { (a, b) = __fe; body }; isDefault marks it (the printer writes what was written) */
                Stmt* b = mkstmt(p, S_BLOCK, s->line);
                Stmt* d = mkstmt(p, S_EXPR, s->line);
                Expr* as = mkexpr(p, E_ASSIGN, s->line);
                as->op = TK_ASSIGN; as->a = dec; as->b = name_expr(p, s->name, s->nlen, s->line);
                d->e = as;
                b->list = (Stmt**)nw(p, sizeof(Stmt*) * 2);
                b->list[0] = d; b->list[1] = s->body; b->n = 2;
                s->body = b; s->isDefault = 1;
            }
            return s;
        }
        case TK_SWITCH: {
            next(p);
            s = mkstmt(p, S_SWITCH, t->line);
            expect(p, TK_LPAREN); s->e = parse_expr(p); expect(p, TK_RPAREN);
            expect(p, TK_LBRACE);
            int scap = 0;
            while (!at(p, TK_RBRACE)) {
                if (!at(p, TK_CASE) && !at(p, TK_DEFAULT)) {
                    Token* u = peek(p);
                    if (u->kind == TK_EOF) fail(p->c, t->line, "'switch' opened here is never closed with '}'");
                    fail(p->c, u->line, "expected 'case' or 'default', found '%.*s'", u->len, u->start);
                }
                int secst = p->pos;
                Stmt* sec = mkstmt(p, S_CASE, peek(p)->line);
                int lcap = 0;
                /* stacked labels share one section: case 1: case 2: ... */
                while (at(p, TK_CASE) || at(p, TK_DEFAULT)) {
                    if (accept(p, TK_DEFAULT)) sec->isDefault = 1;
                    else {
                        next(p);
                        sec->labels = (Expr**)arena_grow(p->c->A, sec->labels, sec->nlabels, &lcap, sizeof(Expr*));
                        Expr* lab = parse_pattern(p, 3);        /* case 5:, case Boss b when b.Hp > 0:, case > 10: */
                        if (is_word(peek(p), "when")) { next(p); lab->c = parse_expr(p); }
                        sec->labels[sec->nlabels++] = lab;
                    }
                    expect(p, TK_COLON);
                }
                int bcap = 0;
                while (!at(p, TK_CASE) && !at(p, TK_DEFAULT) && !at(p, TK_RBRACE) && !at(p, TK_EOF)) {
                    sec->list = (Stmt**)arena_grow(p->c->A, sec->list, sec->n, &bcap, sizeof(Stmt*));
                    sec->list[sec->n++] = parse_stmt(p);
                }
                sspan(p, sec, secst);
                s->list = (Stmt**)arena_grow(p->c->A, s->list, s->n, &scap, sizeof(Stmt*));
                s->list[s->n++] = sec;
            }
            next(p);
            return s;
        }
        case TK_RETURN:
            next(p);
            s = mkstmt(p, S_RETURN, t->line);
            if (!at(p, TK_SEMI)) s->e = parse_expr(p);
            expect(p, TK_SEMI);
            return s;
        case TK_THROW:
            next(p);
            s = mkstmt(p, S_THROW, t->line);
            if (!at(p, TK_SEMI)) s->e = parse_expr(p);
            expect(p, TK_SEMI);
            return s;
        case TK_TRY: {
            next(p);
            s = mkstmt(p, S_TRY, t->line);
            if (!at(p, TK_LBRACE)) fail(p->c, t->line, "'try' needs a block: try { ... }");
            s->body = parse_block(p);
            int ccap = 0;
            while (at(p, TK_CATCH)) {
                int cst = p->pos;
                Token* ct = next(p);
                Stmt* cc = mkstmt(p, S_CATCH, ct->line);
                if (accept(p, TK_LPAREN)) {
                    cc->tn = parse_type(p);
                    if (at(p, TK_IDENT)) { Token* id = next(p); cc->name = id->start; cc->nlen = id->len; }
                    expect(p, TK_RPAREN);
                }
                Token* w = peek(p);
                if (w->kind == TK_IDENT && w->len == 4 && !memcmp(w->start, "when", 4)) {   /* catch (E e) when (cond) */
                    next(p);
                    expect(p, TK_LPAREN); cc->e = parse_expr(p); expect(p, TK_RPAREN);
                }
                if (!at(p, TK_LBRACE)) fail(p->c, ct->line, "'catch' needs a block: catch (Exception e) { ... }");
                cc->body = parse_block(p);
                sspan(p, cc, cst);
                s->list = (Stmt**)arena_grow(p->c->A, s->list, s->n, &ccap, sizeof(Stmt*));
                s->list[s->n++] = cc;
            }
            if (accept(p, TK_FINALLY)) {
                if (!at(p, TK_LBRACE)) fail(p->c, t->line, "'finally' needs a block: finally { ... }");
                s->els = parse_block(p);
            }
            if (!s->n && !s->els) fail(p->c, t->line, "'try' needs a 'catch' or a 'finally' after its block");
            return s;
        }
        case TK_CATCH: fail(p->c, t->line, "'catch' without 'try' before it");
        case TK_FINALLY: fail(p->c, t->line, "'finally' without 'try' before it");
        case TK_BREAK: next(p); expect(p, TK_SEMI); return mkstmt(p, S_BREAK, t->line);
        case TK_CONTINUE: next(p); expect(p, TK_SEMI); return mkstmt(p, S_CONTINUE, t->line);
        default:
            /* 'yield' is a contextual keyword, as in C#: only 'yield return' / 'yield break' */
            if (t->kind == TK_IDENT && t->len == 5 && !memcmp(t->start, "yield", 5) &&
                (peekn(p, 1)->kind == TK_RETURN || peekn(p, 1)->kind == TK_BREAK)) {
                next(p);
                p->sawYield = 1;
                if (accept(p, TK_BREAK)) { expect(p, TK_SEMI); return mkstmt(p, S_YIELDBREAK, t->line); }
                next(p);
                s = mkstmt(p, S_YIELD, t->line);
                s->e = parse_expr(p);
                expect(p, TK_SEMI);
                return s;
            }
            s = parse_simple(p);
            expect(p, TK_SEMI);
            return s;
    }
}

/* ---------- classes ---------- */
/* [Order(-10)] before a class (like DefaultExecutionOrder in Unity); [In] / [Out] before a field (ports of a graph
   node). Several in one [ ] or one after another. Returns FA_* flags; *order gets the number of Order. */
/* attributes of .NET that change nothing in how a program runs here (hints for tools, the debugger, serializers,
   other assemblies): read and dropped, so C# code that has them compiles. Written with or without "Attribute". */
static const char* const IGNORED_ATTRS[] = {
    "InternalsVisibleTo", "Serializable", "NonSerialized", "Obsolete", "MethodImpl", "DebuggerDisplay",
    "DebuggerStepThrough", "DebuggerHidden", "DebuggerBrowsable", "DebuggerNonUserCode", "CLSCompliant", "ComVisible",
    "Guid", "SuppressMessage", "Pure", "NotNull", "MaybeNull", "AllowNull", "DisallowNull", "NotNullWhen",
    "MaybeNullWhen", "NotNullIfNotNull", "DoesNotReturn", "MemberNotNull", "CallerMemberName", "StructLayout",
    "SkipLocalsInit", "ExcludeFromCodeCoverage", "GeneratedCode", "CompilerGenerated", "EditorBrowsable",
    "Description", "DefaultMember", "DataContract", "DataMember", "IgnoreDataMember", "XmlIgnore", "XmlElement",
    "XmlAttribute", "XmlRoot", "TargetFramework", "NeutralResourcesLanguage",
};
static int ignored_attr(const char* s, int len) {
    if (len > 9 && !memcmp(s + len - 9, "Attribute", 9)) len -= 9;
    if (len > 8 && !memcmp(s, "Assembly", 8)) return 1;           /* AssemblyTitle, AssemblyVersion... */
    for (size_t i = 0; i < sizeof IGNORED_ATTRS / sizeof IGNORED_ATTRS[0]; i++)
        if ((int)strlen(IGNORED_ATTRS[i]) == len && !memcmp(IGNORED_ATTRS[i], s, len)) return 1;
    return 0;
}
/* the arguments of an ignored attribute: '( ... )' with anything inside */
static void skip_attr_args(P* p) {
    if (!accept(p, TK_LPAREN)) return;
    int depth = 1;
    while (depth > 0) {
        Token* t = next(p);
        if (t->kind == TK_EOF) fail(p->c, t->line, "missing ')' after the attribute's arguments");
        if (t->kind == TK_LPAREN) depth++;
        else if (t->kind == TK_RPAREN) depth--;
    }
}

/* the attribute name, written with or without "Attribute" */
static int attr_is(Token* id, const char* name) {
    int n = (int)strlen(name);
    return (id->len == n || (id->len == n + 9 && !memcmp(id->start + n, "Attribute", 9))) && !memcmp(id->start, name, n);
}
static int parse_attributes(P* p, int* order) {
    int attrs = 0;
    while (at(p, TK_LBRACK)) {
        next(p);
        /* a target: [return: ...], [field: ...], [assembly: ...] (the last only at top level, see parse_program) */
        if ((at(p, TK_IDENT) || at(p, TK_RETURN)) && peekn(p, 1)->kind == TK_COLON) { next(p); next(p); }
        do {
            Token* id = expect(p, TK_IDENT);
            int len = id->len; const char* st = id->start;
            while (at(p, TK_DOT) && peekn(p, 1)->kind == TK_IDENT) { next(p); id = next(p); }   /* System.Serializable */
            if (id->start != st) { st = id->start; len = id->len; }
            if (ignored_attr(st, len)) { skip_attr_args(p); continue; }
            if (id->len == 5 && !memcmp(id->start, "Order", 5)) {
                expect(p, TK_LPAREN);
                int neg = accept(p, TK_MINUS);
                Token* n = next(p);
                if (n->kind != TK_INT) fail(p->c, n->line, "[Order(...)] needs a whole number, e.g. [Order(-10)]");
                *order = neg ? -n->ival : n->ival;
                expect(p, TK_RPAREN);
                attrs |= FA_ORDER;
            } else if (id->len == 2 && !memcmp(id->start, "In", 2)) attrs |= FA_IN;
            else if (id->len == 3 && !memcmp(id->start, "Out", 3)) attrs |= FA_OUT;
            else if (id->len == 5 && !memcmp(id->start, "Flags", 5)) attrs |= FA_FLAGS;
            else if (attr_is(id, "JsonIgnore")) { attrs |= FA_JSONIGNORE; skip_attr_args(p); }
            else if (attr_is(id, "JsonInclude")) attrs |= FA_JSONINCLUDE;
            else if (attr_is(id, "JsonPropertyName")) {
                expect(p, TK_LPAREN);
                Token* s = expect(p, TK_STRING);
                p->jname = unescape(p, s, &p->jlen);
                expect(p, TK_RPAREN);
                attrs |= FA_JSONNAME;
            }
            else fail(p->c, id->line, "attribute [%.*s] is not supported (there are [Order(n)], [Flags], [In], [Out], [JsonIgnore], [JsonInclude], [JsonPropertyName(\"name\")])", id->len, id->start);
        } while (accept(p, TK_COMMA));
        expect(p, TK_RBRACK);
    }
    return attrs;
}

/* the type parameters of a generic class or method: 'T, U>' (the '<' is already read) */
static void type_params(P* p, const char*** tps, int** tpl, int* ntp, const char* owner, int olen, const char* what) {
    int cap = 0, cap2 = 0;
    do {
        Token* tp = expect(p, TK_IDENT);
        for (int i = 0; i < *ntp; i++)
            if ((*tpl)[i] == tp->len && !memcmp((*tps)[i], tp->start, tp->len))
                fail(p->c, tp->line, "type parameter '%.*s' is listed twice", tp->len, tp->start);
        if (tp->len == olen && !memcmp(tp->start, owner, olen))
            fail(p->c, tp->line, "a type parameter cannot have the name of its %s", what);
        *tps = (const char**)arena_grow(p->c->A, *tps, *ntp, &cap, sizeof(const char*));
        *tpl = (int*)arena_grow(p->c->A, *tpl, *ntp, &cap2, sizeof(int));
        (*tps)[*ntp] = tp->start; (*tpl)[*ntp] = tp->len; (*ntp)++;
    } while (accept(p, TK_COMMA));
    expect(p, TK_GT);
}

/* 'where T : class, IFoo, new()' after the type parameters (one 'where' for each parameter). The result: NULL when
   there is no 'where', else ntp constraints. The compiler checks them for each set of type arguments (a class or
   method is made for each set, so its code is checked with them too). */
static TpCons* parse_where(P* p, const char** tps, const int* tpl, int ntp, const char* owner, int olen) {
    TpCons* tc = NULL;
    for (;;) {
        Token* w = peek(p);
        if (!(w->kind == TK_IDENT && w->len == 5 && !memcmp(w->start, "where", 5) && peekn(p, 1)->kind == TK_IDENT)) return tc;
        next(p);
        Token* tp = expect(p, TK_IDENT);
        int found = -1;
        for (int i = 0; i < ntp; i++) if (tpl[i] == tp->len && !memcmp(tps[i], tp->start, tp->len)) found = i;
        if (found < 0) fail(p->c, tp->line, "'%.*s' is not a type parameter of '%.*s'", tp->len, tp->start, olen, owner);
        if (!tc) {
            tc = (TpCons*)arena_alloc(p->c->A, sizeof(TpCons) * (size_t)ntp);
            memset(tc, 0, sizeof(TpCons) * (size_t)ntp);
        }
        TpCons* k = &tc[found];
        if (k->line) fail(p->c, tp->line, "'%.*s' already has a 'where'; write all its constraints in one: where %.*s : A, B",
                          tp->len, tp->start, tp->len, tp->start);
        k->line = tp->line;
        expect(p, TK_COLON);
        int cap = 0, n = 0;
        do {
            Token* t = peek(p);
            int kw = t->kind == TK_IDENT && ((t->len == 9 && !memcmp(t->start, "unmanaged", 9)) || (t->len == 7 && !memcmp(t->start, "notnull", 7)))
                     && (peekn(p, 1)->kind == TK_COMMA || peekn(p, 1)->kind == TK_LBRACE || peekn(p, 1)->kind == TK_SEMI ||
                         peekn(p, 1)->kind == TK_ARROW || (peekn(p, 1)->kind == TK_IDENT && peekn(p, 1)->len == 5 && !memcmp(peekn(p, 1)->start, "where", 5)));
            if (at(p, TK_CLASS) || at(p, TK_STRUCT) || kw) {
                if (n) fail(p->c, t->line, "'%.*s' must be the first constraint of '%.*s'", t->len, t->start, tp->len, tp->start);
                next(p);
                k->flags |= t->kind == TK_CLASS ? TC_CLASS : t->kind == TK_STRUCT ? TC_STRUCT : t->start[0] == 'u' ? TC_UNMANAGED : TC_NOTNULL;
            } else if (accept(p, TK_NEW)) {
                expect(p, TK_LPAREN); expect(p, TK_RPAREN);
                if (k->flags & (TC_STRUCT | TC_UNMANAGED)) fail(p->c, t->line, "'new()' cannot be used with 'struct' (a struct always has it)");
                k->flags |= TC_NEW;
                if (at(p, TK_COMMA)) fail(p->c, t->line, "'new()' must be the last constraint of '%.*s'", tp->len, tp->start);
            } else {
                TypeNode* ty = parse_type(p);
                if (ty->base != TK_IDENT || ty->dims) fail(p->c, ty->line, "a constraint must be a class, an interface or a type parameter");
                k->types = (TypeNode**)arena_grow(p->c->A, k->types, k->ntypes, &cap, sizeof(TypeNode*));
                k->types[k->ntypes++] = ty;
            }
            n++;
        } while (accept(p, TK_COMMA));
    }
}

static Stmt* arrow_body(P* p, int isVoid);
static void parse_method_rest(P* p, MethodDecl* m) {
    expect(p, TK_LPAREN);
    int pcap = 0;
    if (!at(p, TK_RPAREN)) {
        do {
            m->params = (Param*)arena_grow(p->c->A, m->params, m->nparams, &pcap, sizeof(Param));
            Param* pa = &m->params[m->nparams++];
            if (at(p, TK_THIS)) {                   /* static int Twice(this int x): an extension method */
                if (m->nparams != 1) fail(p->c, peek(p)->line, "'this' can only be written before the first parameter");
                next(p);
                m->isExt = 1;
            }
            pa->mode = accept(p, TK_REF) ? PM_REF : accept(p, TK_OUT) ? PM_OUT : PM_NONE;
            if (!pa->mode && at(p, TK_IDENT) && peek(p)->len == 6 && !memcmp(peek(p)->start, "params", 6) &&
                (peekn(p, 1)->kind == TK_IDENT || is_type_kw(peekn(p, 1)->kind))) {   /* params int[] xs */
                next(p);
                pa->isParams = 1;
            }
            pa->tn = parse_type(p);
            if (pa->isParams && (pa->tn->dims != 1 || pa->tn->rect)) fail(p->c, pa->tn->line, "a 'params' parameter must be an array, e.g. params int[] numbers");
            if (pa->tn->base == TK_VOID && pa->tn->dims == 0) fail(p->c, pa->tn->line, "a parameter cannot be 'void'");
            Token* pn = expect(p, TK_IDENT);
            pa->name = pn->start; pa->nlen = pn->len;
            if (accept(p, TK_ASSIGN)) {                                 /* int b = 10: may be left out in a call */
                if (pa->mode) fail(p->c, pn->line, "a %s parameter cannot have a default value", pa->mode == PM_REF ? "'ref'" : "'out'");
                pa->def = parse_expr(p);
            }
            else if (m->nparams > 1 && m->params[m->nparams - 2].def)
                fail(p->c, pn->line, "parameter '%.*s' needs a default value too: the parameters with one must come last", pn->len, pn->start);
        } while (accept(p, TK_COMMA));
        for (int i = 0; i < m->nparams - 1; i++)
            if (m->params[i].isParams) fail(p->c, m->params[i].tn->line, "the 'params' parameter must be the last one");
    }
    expect(p, TK_RPAREN);
    if (m->isCtor && accept(p, TK_COLON)) {
        Token* b = next(p);
        if (b->kind != TK_BASE && b->kind != TK_THIS) fail(p->c, b->line, "expected 'base(...)' or 'this(...)' after ':'");
        m->thisCall = b->kind == TK_THIS;
        Expr* call = mkexpr(p, E_CALL, b->line);
        call->args = parse_args(p, &call->nargs);
        m->baseCall = call;
    }
    if (m->ntp) m->tpc = parse_where(p, m->tps, m->tpl, m->ntp, m->name, m->nlen);
    if (accept(p, TK_SEMI)) {
        if (m->kind != MK_ABSTRACT) fail(p->c, m->line, "method '%.*s' needs a body { ... } (only abstract and interface methods end with ';')", m->nlen, m->name);
        return;
    }
    if (m->kind == MK_ABSTRACT) fail(p->c, m->line, "%s method '%.*s' cannot have a body; end it with ';'", p->inInterface ? "an interface" : "an abstract", m->nlen, m->name);
    p->sawYield = 0;
    if (at(p, TK_ARROW)) {                      /* int Area() => w * h;  void Hit() => hp--; */
        m->body = arrow_body(p, m->isCtor || (m->ret->base == TK_VOID && m->ret->dims == 0));
        m->exprBody = 1;
        return;
    }
    m->body = parse_block(p);
    m->isIter = p->sawYield;
}
/* enum Dir { Up, Down = 4, Left, }  (the 'enum' is already read; an optional ';' after it is left to the caller) */
static void parse_enum(P* p, ClassDecl* cd) {
    Token* id = expect(p, TK_IDENT);
    cd->name = id->start; cd->nlen = id->len; cd->line = id->line; cd->isEnum = 1;
    if (accept(p, TK_COLON)) {
        Token* b = next(p);
        if (b->kind != TK_KINT) fail(p->c, b->line, "an enum here can only be based on int");
    }
    expect(p, TK_LBRACE);
    int fcap = 0;
    while (!at(p, TK_RBRACE)) {
        int st = p->pos;
        Token* m = peek(p);
        if (m->kind == TK_EOF) fail(p->c, cd->line, "enum '%.*s' is never closed with '}'", cd->nlen, cd->name);
        if (m->kind != TK_IDENT) fail(p->c, m->line, "expected the name of an enum member, found '%.*s'", m->len, m->start);
        next(p);
        cd->fields = (FieldDecl*)arena_grow(p->c->A, cd->fields, cd->nfields, &fcap, sizeof(FieldDecl));
        FieldDecl* f = &cd->fields[cd->nfields++];
        memset(f, 0, sizeof *f);
        f->line = m->line; f->isStatic = 1; f->readOnly = 1; f->name = m->start; f->nlen = m->len;
        if (accept(p, TK_ASSIGN)) f->init = parse_expr(p);
        f->s0 = p->t[st].start; f->s1 = prev_end(p);
        if (!accept(p, TK_COMMA)) break;
    }
    expect(p, TK_RBRACE);
}

/* an access modifier at the current token (0: none). Two of them: 'protected internal' is AC_INTERNAL,
   'private protected' is AC_PROTECTED (both are allowed in C#); a word written twice or another pair is an error. */
static int parse_access(P* p, int* acc) {
    Token* m = peek(p);
    int a = m->kind == TK_PUBLIC ? AC_PUBLIC : m->kind == TK_PRIVATE ? AC_PRIVATE : m->kind == TK_PROTECTED ? AC_PROTECTED :
            m->kind == TK_INTERNAL ? AC_INTERNAL : AC_NONE;
    if (!a) return 0;
    next(p);
    if (*acc) {
        int pi = (*acc == AC_PROTECTED && a == AC_INTERNAL) || (*acc == AC_INTERNAL && a == AC_PROTECTED);
        int pp = (*acc == AC_PRIVATE && a == AC_PROTECTED) || (*acc == AC_PROTECTED && a == AC_PRIVATE);
        if (!pi && !pp) fail(p->c, m->line, "use only one of 'public', 'private', 'protected' and 'internal'");
        a = pi ? AC_INTERNAL : AC_PROTECTED;
    }
    *acc = a;
    return 1;
}

/* made-up body of '=> expr' (a method, a property or an accessor): { return expr; } or { expr; } */
static Stmt* arrow_body(P* p, int isVoid) {
    Token* t = expect(p, TK_ARROW);
    Stmt* body = mkstmt(p, S_BLOCK, t->line);
    Stmt* one = mkstmt(p, isVoid ? S_EXPR : S_RETURN, t->line);
    one->e = parse_expr(p);
    if (one->e->k == E_THROW) { one->k = S_THROW; one->e = one->e->a; }     /* => throw new NotImplementedException(); */
    expect(p, TK_SEMI);
    body->list = (Stmt**)nw(p, sizeof(Stmt*));
    body->list[0] = one; body->n = 1;
    return body;
}

/* the rest of a property after its type and name: '{ get; set; }', '{ get { ... } set => ...; }' or '=> expr;' */
static void parse_property(P* p, PropDecl* pr) {
    int what = pr->kind == MK_ABSTRACT;                    /* abstract and interface properties: accessors without bodies */
    if (at(p, TK_ARROW)) {
        if (what) fail(p->c, pr->line, "%s property has no body; write it as %.*s { get; }", p->inInterface ? "an interface" : "an abstract", pr->nlen, pr->name);
        pr->hasGet = 1; pr->getBody = arrow_body(p, 0); pr->getExpr = 1; pr->arrow = 1;
        return;
    }
    expect(p, TK_LBRACE);
    while (!at(p, TK_RBRACE)) {
        int acc = 0;
        Token* am = peek(p);
        while (parse_access(p, &acc)) {}                    /* 'private set;' */
        Token* a = peek(p);
        int isGet = a->kind == TK_IDENT && a->len == 3 && !memcmp(a->start, "get", 3);
        int isSet = a->kind == TK_IDENT && ((a->len == 3 && !memcmp(a->start, "set", 3)) || (a->len == 4 && !memcmp(a->start, "init", 4)));
        if (!isGet && !isSet) {
            if (a->kind == TK_EOF) fail(p->c, pr->line, "property '%.*s' is never closed with '}'", pr->nlen, pr->name);
            fail(p->c, a->line, "expected 'get' or 'set' in property '%.*s', found '%.*s'", pr->nlen, pr->name, a->len, a->start);
        }
        next(p);
        if (isGet ? pr->hasGet : pr->hasSet) fail(p->c, a->line, "'%s' is written twice in property '%.*s'", isGet ? "get" : "set", pr->nlen, pr->name);
        Stmt* body = NULL; int ex = 0;
        if (accept(p, TK_SEMI)) {}
        else if (at(p, TK_ARROW)) { body = arrow_body(p, isSet); ex = 1; }
        else {
            p->sawYield = 0;
            body = parse_block(p);
            if (p->sawYield) fail(p->c, a->line, "a property cannot use 'yield'");
        }
        if (body && what) fail(p->c, a->line, "%s property has no bodies: { get; set; }", p->inInterface ? "an interface" : "an abstract");
        if (acc && p->inInterface) acc = 0;                 /* interface members are public */
        if (acc) {
            if ((isGet ? pr->hasSet : pr->hasGet) && (isGet ? pr->setAccess : pr->getAccess))
                fail(p->c, am->line, "only one of 'get' and 'set' can have its own access modifier");
            if (acc == pr->access || acc == AC_PUBLIC || (acc == AC_INTERNAL && !pr->access))
                fail(p->c, am->line, "'%.*s' of property '%.*s' can only be more hidden than the property (e.g. 'private set;')", a->len, a->start, pr->nlen, pr->name);
            if (pr->access == AC_PRIVATE || (pr->access == AC_PROTECTED && acc != AC_PRIVATE))
                fail(p->c, am->line, "property '%.*s' is already %s, so its '%.*s' cannot be more hidden", pr->nlen, pr->name,
                     pr->access == AC_PRIVATE ? "private" : "protected", a->len, a->start);
        }
        if (isGet) { pr->hasGet = 1; pr->getBody = body; pr->getExpr = ex; pr->getAccess = acc; }
        else { pr->hasSet = 1; pr->setBody = body; pr->setExpr = ex; pr->setAccess = acc; }
    }
    next(p);
    if (!pr->hasGet && !pr->hasSet) fail(p->c, pr->line, "property '%.*s' needs 'get' or 'set'", pr->nlen, pr->name);
    int bodies = pr->getBody || pr->setBody;
    if (!what && bodies && ((pr->hasGet && !pr->getBody) || (pr->hasSet && !pr->setBody)))
        fail(p->c, pr->line, "property '%.*s': write a body for every accessor, or for none ({ get; set; })", pr->nlen, pr->name);
    if (!what && !bodies && !pr->hasGet) fail(p->c, pr->line, "an automatic property needs 'get': { get; set; }");
    if ((pr->getAccess || pr->setAccess) && !(pr->hasGet && pr->hasSet))
        fail(p->c, pr->line, "property '%.*s': an access modifier on 'get' or 'set' needs both of them in the property", pr->nlen, pr->name);
    if (accept(p, TK_ASSIGN)) {
        if (what || bodies) fail(p->c, pr->line, "only an automatic property { get; set; } can have an initial value");
        pr->init = parse_init(p, pr->tn);
        expect(p, TK_SEMI);
    }
}

static void parse_class(P* p, ClassDecl* cd) {
    Token* id = expect(p, TK_IDENT);
    cd->name = id->start; cd->nlen = id->len; cd->line = id->line;
    if (accept(p, TK_LT)) type_params(p, &cd->tps, &cd->tpl, &cd->ntp, cd->name, cd->nlen, "class");   /* class Stack<T, U> */
    if (accept(p, TK_COLON)) {
        int bcap = 0;
        do {
            cd->bases = (TypeNode**)arena_grow(p->c->A, cd->bases, cd->nbases, &bcap, sizeof(TypeNode*));
            TypeNode* b = parse_type(p);
            if (b->base != TK_IDENT || b->dims) fail(p->c, b->line, "a class can only derive from a class or an interface");
            cd->bases[cd->nbases++] = b;
        } while (accept(p, TK_COMMA));
    }
    cd->tpc = parse_where(p, cd->tps, cd->tpl, cd->ntp, cd->name, cd->nlen);
    const char* what = cd->isInterface ? "interface" : cd->isStruct ? "struct" : "class";
    p->inInterface = cd->isInterface;
    expect(p, TK_LBRACE);
    int fcap = 0, mcap = 0, pcap = 0;
    while (!at(p, TK_RBRACE)) {
        if (at(p, TK_EOF)) fail(p->c, cd->line, "%s '%.*s' is never closed with '}'", what, cd->nlen, cd->name);
        int isStatic = 0, kind = cd->isInterface ? MK_ABSTRACT : MK_NONE, readOnly = 0, access = 0;
        int mst = p->pos;
        p->jname = NULL; p->jlen = 0;
        int morder = 0, mattrs = parse_attributes(p, &morder);
        if (mattrs & FA_ORDER) fail(p->c, p->t[mst].line, "[Order(n)] goes before a class, not before its members");
        Token* mod = peek(p);
        for (;;) {
            Token* m = peek(p);
            if (accept(p, TK_STATIC)) isStatic = 1;
            else if (accept(p, TK_CONST)) { isStatic = 1; readOnly = 2; }        /* const fields are static (2: written as const) */
            else if (accept(p, TK_READONLY)) readOnly = 1;
            else if (parse_access(p, &access) || accept(p, TK_SEALED)) {}
            else if (m->kind == TK_IDENT && m->len == 5 && !memcmp(m->start, "event", 5) && peekn(p, 1)->kind == TK_IDENT) next(p);   /* 'event Action x;' is a delegate field */
            else if (accept(p, TK_VIRTUAL) || accept(p, TK_OVERRIDE) || accept(p, TK_ABSTRACT)) {
                if (cd->isInterface) fail(p->c, m->line, "interface members cannot be '%.*s'", m->len, m->start);
                if (kind != MK_NONE) fail(p->c, m->line, "use only one of 'virtual', 'override' and 'abstract'");
                kind = m->kind == TK_VIRTUAL ? MK_VIRTUAL : m->kind == TK_OVERRIDE ? MK_OVERRIDE : MK_ABSTRACT;
            }
            else break;
        }
        if (kind == MK_ABSTRACT && !cd->isAbstract && !cd->isInterface)
            fail(p->c, mod->line, "class '%.*s' has an abstract method, so it must be 'abstract class'", cd->nlen, cd->name);
        if (kind != MK_NONE && !cd->isInterface && isStatic) fail(p->c, mod->line, "a static method cannot be virtual, override or abstract");
        if (cd->isInterface && isStatic) fail(p->c, mod->line, "interfaces cannot have static members here");
        if (cd->isInterface) access = AC_NONE;              /* interface members are public */
        Token* t = peek(p);
        if (accept(p, TK_SEMI)) continue;               /* the optional ';' after a nested enum */
        if ((mattrs & FA_FLAGS) && t->kind != TK_ENUM) fail(p->c, t->line, "[Flags] goes before an enum");
        if (t->kind == TK_ENUM) {                       /* an enum inside a class works like one outside it */
            if (isStatic || readOnly || kind != MK_NONE) fail(p->c, t->line, "an enum cannot be static, const, virtual, override or abstract");
            if (mattrs & ~FA_FLAGS) fail(p->c, t->line, "[In] and [Out] go before a field (a port of a node), not before an enum");
            next(p);
            ClassDecl ed; memset(&ed, 0, sizeof ed);
            ed.isFlags = !!(mattrs & FA_FLAGS);
            parse_enum(p, &ed);
            ed.s0 = p->t[mst].start; ed.s1 = prev_end(p);
            p->pend = (ClassDecl*)arena_grow(p->c->A, p->pend, p->npend, &p->cappend, sizeof(ClassDecl));
            p->pend[p->npend++] = ed;
            continue;
        }
        /* constructor */
        if (t->kind == TK_IDENT && t->len == cd->nlen && !memcmp(t->start, cd->name, t->len) && peekn(p, 1)->kind == TK_LPAREN) {
            if (isStatic) fail(p->c, t->line, "static constructors are not supported");
            if (cd->isStatic) fail(p->c, t->line, "static class '%.*s' cannot have a constructor (no object of it is ever made)", cd->nlen, cd->name);
            if (cd->isInterface) fail(p->c, t->line, "an interface cannot have a constructor");
            if (kind != MK_NONE) fail(p->c, t->line, "a constructor cannot be virtual, override or abstract");
            if (mattrs) fail(p->c, t->line, "[In] and [Out] go before a field (a port of a node), not before a constructor");
            next(p);
            cd->methods = (MethodDecl*)arena_grow(p->c->A, cd->methods, cd->nmethods, &mcap, sizeof(MethodDecl));
            MethodDecl* m = &cd->methods[cd->nmethods++];
            memset(m, 0, sizeof *m);
            m->line = t->line; m->isCtor = 1; m->name = t->start; m->nlen = t->len; m->access = access;
            parse_method_rest(p, m);
            m->s0 = p->t[mst].start; m->s1 = prev_end(p);
            continue;
        }
        if (t->kind == TK_CLASS || t->kind == TK_INTERFACE || t->kind == TK_STRUCT) fail(p->c, t->line, "nested classes are not supported (only enums can be declared inside a class)");
        if (t->kind == TK_IDENT && peekn(p, 1)->kind == TK_IDENT && peekn(p, 1)->len == 8 && !memcmp(peekn(p, 1)->start, "operator", 8) &&
            ((t->len == 8 && !memcmp(t->start, "implicit", 8)) || (t->len == 8 && !memcmp(t->start, "explicit", 8)))) {
            int impl = t->start[0] == 'i';              /* public static implicit operator float(Meter m) => m.v; */
            next(p); Token* opw = next(p);
            if (cd->isInterface) fail(p->c, opw->line, "an interface cannot declare operators");
            if (!isStatic || access != AC_PUBLIC) fail(p->c, opw->line, "an operator must be declared 'public static'");
            if (kind != MK_NONE) fail(p->c, opw->line, "an operator cannot be virtual, override or abstract");
            if (mattrs) fail(p->c, opw->line, "[In] and [Out] go before a field (a port of a node), not before an operator");
            TypeNode* tn = parse_type(p);
            if (tn->base == TK_VOID && tn->dims == 0) fail(p->c, opw->line, "a conversion operator cannot convert to void");
            const char* mname = impl ? OP_IMPLICIT_NAME : OP_EXPLICIT_NAME;
            cd->methods = (MethodDecl*)arena_grow(p->c->A, cd->methods, cd->nmethods, &mcap, sizeof(MethodDecl));
            MethodDecl* m = &cd->methods[cd->nmethods++];
            memset(m, 0, sizeof *m);
            m->line = opw->line; m->isStatic = 1; m->ret = tn; m->name = mname; m->nlen = (int)strlen(mname); m->access = access;
            m->opTok = impl ? OPTOK_IMPLICIT : OPTOK_EXPLICIT;
            parse_method_rest(p, m);
            if (m->nparams != 1) fail(p->c, m->line, "a conversion operator takes one parameter (the value to convert)");
            if (m->params[0].mode || m->params[0].def) fail(p->c, m->line, "parameters of an operator cannot be 'ref', 'out' or have a default value");
            if (m->isIter) fail(p->c, m->line, "an operator cannot use 'yield'");
            m->s0 = p->t[mst].start; m->s1 = prev_end(p);
            continue;
        }
        TypeNode* tn = parse_type(p);
        Token* opw = peek(p);
        if (opw->kind == TK_IDENT && opw->len == 8 && !memcmp(opw->start, "operator", 8)) {     /* public static V2 operator +(V2 a, V2 b) */
            next(p);
            int ntok, op = optok(p, &ntok);
            Token* ot = peek(p);
            const char* mname = operator_method_name(op);
            if (!mname) fail(p->c, ot->line, "operator '%.*s' cannot be overloaded here (only + - * / %% == != < > <= >= & | ^ << >> ! ~)", ot->len, ot->start);
            p->pos += ntok;
            if (cd->isInterface) fail(p->c, opw->line, "an interface cannot declare operators");
            if (!isStatic || access != AC_PUBLIC) fail(p->c, opw->line, "an operator must be declared 'public static'");
            if (kind != MK_NONE) fail(p->c, opw->line, "an operator cannot be virtual, override or abstract");
            if (mattrs) fail(p->c, opw->line, "[In] and [Out] go before a field (a port of a node), not before an operator");
            if (tn->base == TK_VOID && tn->dims == 0) fail(p->c, opw->line, "an operator must return a value, not void");
            cd->methods = (MethodDecl*)arena_grow(p->c->A, cd->methods, cd->nmethods, &mcap, sizeof(MethodDecl));
            MethodDecl* m = &cd->methods[cd->nmethods++];
            memset(m, 0, sizeof *m);
            m->line = opw->line; m->isStatic = 1; m->ret = tn; m->name = mname; m->nlen = (int)strlen(mname); m->access = access; m->opTok = op;
            parse_method_rest(p, m);
            int unary = op == TK_BANG || op == TK_TILDE, either = op == TK_MINUS;
            if (either ? (m->nparams != 1 && m->nparams != 2) : m->nparams != (unary ? 1 : 2))
                fail(p->c, m->line, "operator '%s' takes %s", mname + 9, either ? "one parameter (-x) or two (a - b)" : unary ? "one parameter" : "two parameters");
            for (int q = 0; q < m->nparams; q++)
                if (m->params[q].mode || m->params[q].def) fail(p->c, m->line, "parameters of an operator cannot be 'ref', 'out' or have a default value");
            if (m->isIter) fail(p->c, m->line, "an operator cannot use 'yield'");
            m->s0 = p->t[mst].start; m->s1 = prev_end(p);
            continue;
        }
        if (at(p, TK_THIS) && peekn(p, 1)->kind == TK_LBRACK) {      /* an indexer: public T this[int i] { get ...; set ...; } */
            Token* th = next(p);
            next(p);
            if (isStatic) fail(p->c, th->line, "an indexer cannot be static");
            if (tn->base == TK_VOID && tn->dims == 0) fail(p->c, th->line, "an indexer cannot be 'void'");
            Param* ps = NULL; int np = 0, pc = 0;
            do {
                ps = (Param*)arena_grow(p->c->A, ps, np, &pc, sizeof(Param));
                Param* pa = &ps[np++];
                memset(pa, 0, sizeof *pa);
                pa->tn = parse_type(p);
                Token* pn = expect(p, TK_IDENT);
                pa->name = pn->start; pa->nlen = pn->len;
            } while (accept(p, TK_COMMA));
            expect(p, TK_RBRACK);
            if (np > 2) fail(p->c, th->line, "an indexer can have at most two parameters: this[int x, int y]");
            PropDecl tmp; memset(&tmp, 0, sizeof tmp);
            tmp.line = th->line; tmp.tn = tn; tmp.name = "this"; tmp.nlen = 4; tmp.kind = kind; tmp.access = access;
            parse_property(p, &tmp);
            if (!cd->isInterface && kind != MK_ABSTRACT && ((tmp.hasGet && !tmp.getBody) || (tmp.hasSet && !tmp.setBody)))
                fail(p->c, th->line, "an indexer needs bodies: this[int i] { get { ... } set { ... } } or => expression");
            for (int acc = 0; acc < 2; acc++) {
                if (acc == 0 ? !tmp.hasGet : !tmp.hasSet) continue;
                cd->methods = (MethodDecl*)arena_grow(p->c->A, cd->methods, cd->nmethods, &mcap, sizeof(MethodDecl));
                MethodDecl* m = &cd->methods[cd->nmethods++];
                memset(m, 0, sizeof *m);
                m->line = th->line; m->kind = kind;
                m->access = (acc == 0 ? tmp.getAccess : tmp.setAccess) ? (acc == 0 ? tmp.getAccess : tmp.setAccess) : access;
                m->name = acc == 0 ? "get_Item" : "set_Item"; m->nlen = 8;
                m->indexer = (acc == 0 ? 1 : 2) | (tmp.arrow ? 4 : 0); m->propAccess = access;
                m->exprBody = acc == 0 ? tmp.getExpr : tmp.setExpr;
                if (acc == 0) { m->ret = tn; m->params = ps; m->nparams = np; m->body = tmp.getBody; }
                else {
                    TypeNode* vt = (TypeNode*)nw(p, sizeof(TypeNode));
                    vt->base = TK_VOID; vt->line = th->line;
                    m->ret = vt;
                    m->params = (Param*)nw(p, sizeof(Param) * (size_t)(np + 1));
                    memcpy(m->params, ps, sizeof(Param) * (size_t)np);
                    memset(&m->params[np], 0, sizeof(Param));
                    m->params[np].tn = tn; m->params[np].name = "value"; m->params[np].nlen = 5;
                    m->nparams = np + 1; m->body = tmp.setBody;
                }
                m->s0 = p->t[mst].start; m->s1 = prev_end(p);
            }
            continue;
        }
        Token* name = expect(p, TK_IDENT);
        /* explicit interface implementation 'IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();': the one of
           the non-generic IEnumerable / IEnumerator (which C# makes you write next to IEnumerable<T>) is not needed
           here and is left out; any other becomes a public method with the member's name */
        int explicitDrop = 0;
        while (at(p, TK_DOT) && peekn(p, 1)->kind == TK_IDENT) {
            if ((name->len == 11 && !memcmp(name->start, "IEnumerable", 11)) || (name->len == 11 && !memcmp(name->start, "IEnumerator", 11)))
                explicitDrop = peekn(p, 2)->kind != TK_DOT;
            next(p);
            name = expect(p, TK_IDENT);
            access = AC_PUBLIC;
        }
        if (explicitDrop) {
            if (!at(p, TK_LPAREN)) {                    /* object IEnumerator.Current => Current; */
                PropDecl tmp; memset(&tmp, 0, sizeof tmp);
                tmp.line = name->line; tmp.tn = tn; tmp.name = name->start; tmp.nlen = name->len;
                parse_property(p, &tmp);
                continue;
            }
            MethodDecl tmp; memset(&tmp, 0, sizeof tmp);
            tmp.line = name->line; tmp.ret = tn; tmp.name = name->start; tmp.nlen = name->len;
            parse_method_rest(p, &tmp);
            continue;
        }
        if (cd->isStatic && !isStatic)
            fail(p->c, name->line, "'%.*s' must be static: '%.*s' is a static class (write 'static' before it, or remove 'static' from the class)",
                 name->len, name->start, cd->nlen, cd->name);
        if (at(p, TK_LPAREN) || at(p, TK_LT)) {
            if (mattrs) fail(p->c, name->line, "[In] and [Out] go before a field (a port of a node), not before a method");
            cd->methods = (MethodDecl*)arena_grow(p->c->A, cd->methods, cd->nmethods, &mcap, sizeof(MethodDecl));
            MethodDecl* m = &cd->methods[cd->nmethods++];
            memset(m, 0, sizeof *m);
            m->line = name->line; m->isStatic = isStatic; m->ret = tn; m->name = name->start; m->nlen = name->len; m->kind = kind; m->access = access;
            if (accept(p, TK_LT)) type_params(p, &m->tps, &m->tpl, &m->ntp, m->name, m->nlen, "method");    /* T Max<T>(T a, T b) */
            parse_method_rest(p, m);
            m->s0 = p->t[mst].start; m->s1 = prev_end(p);
            continue;
        }
        if (at(p, TK_LBRACE) || at(p, TK_ARROW)) {
            if (mattrs & ~FA_JSON) fail(p->c, name->line, "[In] and [Out] go before a field (a port of a node), not before a property");
            if (readOnly) fail(p->c, name->line, "a property cannot be const or readonly (leave out 'set' instead)");
            if (tn->base == TK_VOID && tn->dims == 0) fail(p->c, name->line, "a property cannot be 'void'");
            cd->props = (PropDecl*)arena_grow(p->c->A, cd->props, cd->nprops, &pcap, sizeof(PropDecl));
            PropDecl* pr = &cd->props[cd->nprops++];
            memset(pr, 0, sizeof *pr);
            pr->line = name->line; pr->isStatic = isStatic; pr->kind = kind; pr->tn = tn; pr->name = name->start; pr->nlen = name->len; pr->access = access;
            pr->attrs = mattrs; pr->jname = p->jname; pr->jlen = p->jlen;
            parse_property(p, pr);
            pr->s0 = p->t[mst].start; pr->s1 = prev_end(p);
            continue;
        }
        if (cd->isInterface) fail(p->c, name->line, "interfaces can only have methods and properties (no fields)");
        if (kind != MK_NONE) fail(p->c, name->line, "a field cannot be virtual, override or abstract");
        if (tn->base == TK_VOID && tn->dims == 0) fail(p->c, name->line, "a field cannot be 'void'");
        int ffirst = cd->nfields;
        for (;;) {
            cd->fields = (FieldDecl*)arena_grow(p->c->A, cd->fields, cd->nfields, &fcap, sizeof(FieldDecl));
            FieldDecl* f = &cd->fields[cd->nfields++];
            f->line = name->line; f->isStatic = isStatic; f->tn = tn; f->name = name->start; f->nlen = name->len; f->attrs = mattrs; f->readOnly = readOnly; f->access = access;
            f->jname = p->jname; f->jlen = p->jlen;
            f->init = accept(p, TK_ASSIGN) ? parse_init(p, tn) : NULL;
            if (!accept(p, TK_COMMA)) break;
            name = expect(p, TK_IDENT);
        }
        expect(p, TK_SEMI);
        for (int i = ffirst; i < cd->nfields; i++) { cd->fields[i].s0 = p->t[mst].start; cd->fields[i].s1 = prev_end(p); }  /* 'int a, b;' share one span */
    }
    next(p);
    p->inInterface = 0;
}

/* A.B.C after 'namespace' or 'using': the name without spaces, in the arena */
static NsName parse_dotted(P* p) {
    Token* first = expect(p, TK_IDENT);
    int len = first->len;
    for (int i = p->pos; p->t[i].kind == TK_DOT && p->t[i + 1].kind == TK_IDENT; i += 2) len += 1 + p->t[i + 1].len;
    char* s = (char*)nw(p, len + 1);
    memcpy(s, first->start, first->len);
    int at0 = first->len;
    while (accept(p, TK_DOT)) {
        Token* u = expect(p, TK_IDENT);
        s[at0++] = '.'; memcpy(s + at0, u->start, u->len); at0 += u->len;
    }
    s[at0] = 0;
    NsName r = { s, at0, NULL, 0 };
    return r;
}

ProgramAST* ms_parse(ParseCtx* c, Token* toks, int ntok) {
    P p; memset(&p, 0, sizeof p);
    p.c = c; p.t = toks; p.n = ntok;
    ProgramAST* prog = (ProgramAST*)arena_alloc(c->A, sizeof(ProgramAST));
    int cap = 0, nsDepth = 0;
    /* namespaces: ns = the current one ("" = global); a block 'namespace X { ... }' saves the outer state */
    NsName ns = { "", 0, NULL, 0 }, fileNs = { "", 0, NULL, 0 };
    NsName* usings = NULL; int nus = 0, capus = 0;
    struct { NsName ns; int nus; } outer[32];
    while (!at(&p, TK_EOF)) {
        if (accept(&p, TK_FILESEP)) {   /* the next file of a project: its own 'using' and namespace */
            if (nsDepth > 0) fail(c, peek(&p)->line - 1, "expected '}' to close the namespace before the end of the file");
            ns.s = ""; ns.l = 0; fileNs = ns; nus = 0;
            continue;
        }
        if (accept(&p, TK_USING)) {
            if (accept(&p, TK_STATIC)) {   /* 'using static X;': ignored */
                while (!at(&p, TK_SEMI) && !at(&p, TK_EOF)) next(&p);
                expect(&p, TK_SEMI);
                continue;
            }
            if (at(&p, TK_IDENT) && peekn(&p, 1)->kind == TK_ASSIGN) {   /* 'using G = Lib.Monsters;': an alias */
                Token* an = next(&p);
                next(&p);
                NsName u = parse_dotted(&p);
                if (at(&p, TK_LT)) fail(c, peek(&p)->line, "an alias of a generic type ('using %.*s = %s<...>;') is not supported; write the type in full", an->len, an->start, u.s);
                expect(&p, TK_SEMI);
                u.alias = an->start; u.alen = an->len;
                usings = (NsName*)arena_grow(c->A, usings, nus, &capus, sizeof(NsName));
                usings[nus++] = u;
                continue;
            }
            NsName u = parse_dotted(&p);
            expect(&p, TK_SEMI);
            usings = (NsName*)arena_grow(c->A, usings, nus, &capus, sizeof(NsName));
            usings[nus++] = u;
            continue;
        }
        if (accept(&p, TK_NAMESPACE)) {   /* 'namespace A.B;' (the rest of the file) or 'namespace A.B { ... }' */
            int line = p.t[p.pos - 1].line;
            NsName nm = parse_dotted(&p);
            NsName full = nm;
            if (ns.l) {                   /* nested: Outer.Inner */
                char* s = (char*)nw(&p, ns.l + 1 + nm.l + 1);
                memcpy(s, ns.s, ns.l); s[ns.l] = '.'; memcpy(s + ns.l + 1, nm.s, nm.l + 1);
                full.s = s; full.l = ns.l + 1 + nm.l;
            }
            if (accept(&p, TK_SEMI)) {
                if (nsDepth > 0 || fileNs.l) fail(c, line, "'namespace %s;' must be the only namespace of the file, outside any '{ }'", nm.s);
                fileNs = full; ns = full;
                continue;
            }
            expect(&p, TK_LBRACE);
            if (nsDepth >= 32) fail(c, line, "namespaces nested too deep");
            outer[nsDepth].ns = ns; outer[nsDepth].nus = nus;
            nsDepth++;
            ns = full;
            continue;
        }
        if (nsDepth > 0 && accept(&p, TK_RBRACE)) { nsDepth--; ns = outer[nsDepth].ns; nus = outer[nsDepth].nus; continue; }
        if (accept(&p, TK_SEMI)) continue;          /* 'enum E { A, B };' */
        int isAbstract = 0, isStatic = 0, cst = p.pos, order = 0;
        /* [assembly: InternalsVisibleTo("...")] / [module: ...]: about the whole program, nothing follows */
        if (at(&p, TK_LBRACK) && peekn(&p, 1)->kind == TK_IDENT && peekn(&p, 2)->kind == TK_COLON &&
            ((peekn(&p, 1)->len == 8 && !memcmp(peekn(&p, 1)->start, "assembly", 8)) ||
             (peekn(&p, 1)->len == 6 && !memcmp(peekn(&p, 1)->start, "module", 6)))) {
            if (parse_attributes(&p, &order)) fail(c, toks[cst].line, "only attributes without meaning here can be [assembly: ...]");
            continue;
        }
        int attrs = parse_attributes(&p, &order);
        if (attrs & (FA_IN | FA_OUT)) fail(c, toks[cst].line, "[In] and [Out] go before a field (a port of a node); before a class only [Order(n)]");
        for (;;) {
            if (accept(&p, TK_PUBLIC) || accept(&p, TK_PRIVATE) || accept(&p, TK_PROTECTED) || accept(&p, TK_INTERNAL) ||
                accept(&p, TK_SEALED) || accept(&p, TK_READONLY)) {}
            else if (accept(&p, TK_STATIC)) isStatic = 1;
            else if (accept(&p, TK_ABSTRACT)) isAbstract = 1;
            else break;
        }
        Token* t = peek(&p);
        if (t->kind != TK_CLASS && t->kind != TK_INTERFACE && t->kind != TK_STRUCT && t->kind != TK_ENUM)
            fail(c, t->line, "expected 'class', 'struct', 'interface' or 'enum' at top level, found '%.*s'", t->len, t->start);
        if (t->kind == TK_INTERFACE && isAbstract) fail(c, t->line, "an interface is already abstract");
        if ((t->kind == TK_STRUCT || t->kind == TK_ENUM) && isAbstract) fail(c, t->line, "a %s cannot be abstract", t->kind == TK_ENUM ? "enum" : "struct");
        if (isStatic && t->kind != TK_CLASS) fail(c, t->line, "only a class can be static");
        if (isStatic && isAbstract) fail(c, t->line, "a class cannot be both static and abstract");
        if ((attrs & FA_FLAGS) && t->kind != TK_ENUM) fail(c, t->line, "[Flags] goes before an enum");
        if ((attrs & FA_ORDER) && t->kind == TK_ENUM) fail(c, t->line, "[Order(n)] goes before a class, not before an enum");
        next(&p);
        prog->classes = (ClassDecl*)arena_grow(c->A, prog->classes, prog->nclasses, &cap, sizeof(ClassDecl));
        ClassDecl* cd = &prog->classes[prog->nclasses++];
        memset(cd, 0, sizeof *cd);
        cd->isAbstract = isAbstract; cd->isInterface = t->kind == TK_INTERFACE; cd->isStruct = t->kind == TK_STRUCT; cd->order = order;
        cd->isFlags = !!(attrs & FA_FLAGS); cd->isStatic = isStatic;
        if (t->kind == TK_ENUM) parse_enum(&p, cd); else parse_class(&p, cd);
        cd->s0 = toks[cst].start; cd->s1 = prev_end(&p);
        cd->ns = ns;
        if (nus) {                                  /* its own copy: a later block may reuse the slots */
            cd->usings = (NsName*)nw(&p, sizeof(NsName) * nus);
            memcpy(cd->usings, usings, sizeof(NsName) * nus);
            cd->nusings = nus;
        }
        for (int i = 0; i < p.npend; i++) {         /* enums declared inside this class */
            prog->classes = (ClassDecl*)arena_grow(c->A, prog->classes, prog->nclasses, &cap, sizeof(ClassDecl));
            ClassDecl* ed = &prog->classes[prog->nclasses++];
            *ed = p.pend[i];
            ed->ns = cd->ns; ed->usings = cd->usings; ed->nusings = cd->nusings;
        }
        p.npend = 0;
    }
    if (nsDepth > 0) fail(c, peek(&p)->line, "expected '}' to close the namespace but reached end of file");
    prog->nlambdas = p.nlambdas;
    return prog;
}
