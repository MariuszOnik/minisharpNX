/* MiniSharp - AST printer (see printer.h). Style: 4-space indent, '{' on the same line,
   parentheses only where operator precedence needs them. Printing a parsed program and parsing
   the text again gives the same tree; tests/unit/test_printer.c checks that on every test file.
   Moved from the old src/printer.c (931ad08); new: access modifiers, static class, const/readonly,
   using and namespace, ms_format. */
#include "printer.h"
#include "ms.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ---------- buffer ---------- */
void ms_buf_free(MsBuf* b) { free(b->p); b->p = NULL; b->n = b->cap = 0; }

static void put(MsBuf* b, const char* s, int len) {
    if (b->oom) return;
    if (b->n + len + 1 > b->cap) {
        int cap = b->cap ? b->cap : 256;
        while (b->n + len + 1 > cap) cap *= 2;
        char* p = (char*)realloc(b->p, (size_t)cap);
        if (!p) { b->oom = 1; return; }
        b->p = p; b->cap = cap;
    }
    memcpy(b->p + b->n, s, (size_t)len);
    b->n += len;
    b->p[b->n] = 0;
}
void ms_buf_add(MsBuf* b, const char* s, int len) { put(b, s, len < 0 ? (int)strlen(s) : len); }
static void puts_(MsBuf* b, const char* s) { put(b, s, (int)strlen(s)); }
static void putc_(MsBuf* b, char c) { put(b, &c, 1); }
static void indent(MsBuf* b, int level) { for (int i = 0; i < level; i++) puts_(b, "    "); }

/* ---------- types ---------- */
static void print_type_base(MsBuf* b, TypeNode* tn) {    /* name and <args>, without [] */
    if (tn->base == TK_LPAREN) {                            /* (int x, string) */
        putc_(b, '(');
        for (int i = 0; i < tn->nargs; i++) {
            if (i) puts_(b, ", ");
            ms_print_type(b, tn->args[i]);
            if (tn->enames[i]) { putc_(b, ' '); put(b, tn->enames[i], tn->enlens[i]); }
        }
        putc_(b, ')');
        return;
    }
    put(b, tn->name, tn->nlen);
    if (tn->nargs) {
        putc_(b, '<');
        for (int i = 0; i < tn->nargs; i++) { if (i) puts_(b, ", "); ms_print_type(b, tn->args[i]); }
        putc_(b, '>');
    }
}
static void print_dims(MsBuf* b, int dims) { for (int i = 0; i < dims; i++) puts_(b, "[]"); }
void ms_print_type(MsBuf* b, TypeNode* tn) {
    print_type_base(b, tn);
    if (tn->rect) puts_(b, "[,]"); else print_dims(b, tn->dims);
}

/* ---------- expressions ---------- */
/* precedence, lowest first: assignment / lambda, ?:, ??, binary operators (4..13), unary and casts, postfix and primary */
enum { P_ASSIGN = 1, P_COND = 2, P_COALESCE = 3, P_BINARY = 3, P_UNARY = 14, P_POSTFIX = 15 };

static int binprec(int op) {      /* same table as the parser */
    switch (op) {
        case TK_OR: return 1;
        case TK_AND: return 2;
        case TK_PIPE: return 3;
        case TK_CARET: return 4;
        case TK_AMP: return 5;
        case TK_EQ: case TK_NE: return 6;
        case TK_LT: case TK_LE: case TK_GT: case TK_GE: return 7;
        case TK_SHL: case TK_SHR: return 8;
        case TK_PLUS: case TK_MINUS: return 9;
        default: return 10;       /* * / % */
    }
}

static const char* opstr(int op) {
    switch (op) {
        case TK_OR: return "||"; case TK_AND: return "&&"; case TK_PIPE: return "|"; case TK_CARET: return "^"; case TK_AMP: return "&";
        case TK_EQ: return "=="; case TK_NE: return "!="; case TK_LT: return "<"; case TK_LE: return "<="; case TK_GT: return ">"; case TK_GE: return ">=";
        case TK_SHL: return "<<"; case TK_SHR: return ">>";
        case TK_PLUS: return "+"; case TK_MINUS: return "-"; case TK_STAR: return "*"; case TK_SLASH: return "/"; case TK_PERCENT: return "%";
        case TK_BANG: return "!"; case TK_TILDE: return "~"; case TK_INC: return "++"; case TK_DEC: return "--";
        case TK_ASSIGN: return "="; case TK_PLUSEQ: return "+="; case TK_MINUSEQ: return "-="; case TK_STAREQ: return "*="; case TK_SLASHEQ: return "/=";
        case TK_PERCENTEQ: return "%="; case TK_AMPEQ: return "&="; case TK_PIPEEQ: return "|="; case TK_CARETEQ: return "^=";
        case TK_SHLEQ: return "<<="; case TK_SHREQ: return ">>=";
        case TK_KINT: return "int"; case TK_KFLOAT: return "float"; case TK_KLONG: return "long"; case TK_KDOUBLE: return "double"; case TK_KCHAR: return "char"; case TK_KBYTE: return "byte"; case TK_KSBYTE: return "sbyte"; case TK_KSHORT: return "short"; case TK_KUSHORT: return "ushort";
        default: return "?";
    }
}

static int negative_literal(Expr* e) {
    return (e->k == E_INT && e->ival < 0) || (e->k == E_FLOAT && signbit(e->fval)) || (e->k == E_LONG && e->lval < 0);
}

static int prec(Expr* e) {
    switch (e->k) {
        case E_ASSIGN: case E_LAMBDA: return P_ASSIGN;
        case E_COND: return P_COND;
        case E_COALESCE: return P_COALESCE;
        case E_BINARY: case E_LOGIC: return P_BINARY + binprec(e->op);
        case E_IS: case E_AS: return P_BINARY + 7;
        case E_SWITCH: return P_UNARY;
        case E_UNARY: case E_CAST: return P_UNARY;
        case E_INCDEC: return e->prefix ? P_UNARY : P_POSTFIX;
        case E_INT: case E_FLOAT: case E_LONG: return negative_literal(e) ? P_UNARY : P_POSTFIX;   /* -5 is written with a unary minus */
        default: return P_POSTFIX;
    }
}

static void expr(MsBuf* b, Expr* e, int minprec, int level);
static void stmt(MsBuf* b, Stmt* s, int level);
static void block(MsBuf* b, Stmt* s, int level);

/* does the printed text of e start with '-' or '+' ? (then a unary operator or a named cast before it needs parentheses) */
static int starts_with_sign(Expr* e) {
    return negative_literal(e) || (e->k == E_UNARY && e->op == TK_MINUS) || (e->k == E_INCDEC && e->prefix);
}

static void print_float(MsBuf* b, double f, int suffix) {
    char s[48];
    for (int digits = 1; digits <= 17; digits++) {         /* shortest text that reads back as the same number */
        snprintf(s, sizeof s, "%.*g", digits, f);
        if (suffix == 'f' ? strtof(s, NULL) == (float)f : strtod(s, NULL) == f) break;
    }
    puts_(b, s);
    if (!strpbrk(s, ".e") && suffix != 'f' && suffix != 'd') puts_(b, ".0");
    if (suffix) putc_(b, (char)suffix);
}

static void print_char_escaped(MsBuf* b, int ch, char quote) {
    switch (ch) {
        case '\n': puts_(b, "\\n"); return;
        case '\t': puts_(b, "\\t"); return;
        case '\r': puts_(b, "\\r"); return;
        case 0: puts_(b, "\\0"); return;
        case '\\': puts_(b, "\\\\"); return;
    }
    if (ch == quote) { putc_(b, '\\'); putc_(b, quote); return; }
    if (ch >= 0x80 && quote == '\'') {          /* a char literal holds a code point: back to UTF-8 */
        char u[4];
        int n = ms_utf8_encode(ch, u);
        for (int i = 0; i < n; i++) putc_(b, u[i]);
        return;
    }
    putc_(b, (char)ch);
}

static void args(MsBuf* b, Expr** a, int n, int level) {
    for (int i = 0; i < n; i++) {
        if (i) puts_(b, ", ");
        if (a[i]->argName) { put(b, a[i]->argName, a[i]->argNameLen); puts_(b, ": "); }
        expr(b, a[i], P_ASSIGN, level);
    }
}

/* <int, string> after the name of a generic method that is called: Max<int>(...) */
static void targs(MsBuf* b, Expr* e) {
    for (int i = 0; i < e->ntargs; i++) { puts_(b, i ? ", " : "<"); ms_print_type(b, e->targs[i]); }
    if (e->ntargs) putc_(b, '>');
}

static void expr(MsBuf* b, Expr* e, int minprec, int level) {
    int paren = prec(e) < minprec;
    if (paren) putc_(b, '(');
    char num[32];
    switch (e->k) {
        case E_INT: snprintf(num, sizeof num, "%ld", (long)e->ival); puts_(b, num); break;
        case E_FLOAT: print_float(b, e->fval, e->op); break;
        case E_LONG: snprintf(num, sizeof num, "%lldL", (long long)e->lval); puts_(b, num); break;
        case E_BOOL: puts_(b, e->ival ? "true" : "false"); break;
        case E_NULL: puts_(b, "null"); break;
        case E_THIS: puts_(b, "this"); break;
        case E_BASE: puts_(b, "base"); break;
        case E_NAME: put(b, e->name, e->nlen); targs(b, e); break;
        case E_CHAR: putc_(b, '\''); print_char_escaped(b, e->ival, '\''); putc_(b, '\''); break;
        case E_STRING:
            putc_(b, '"');
            for (int i = 0; i < e->nlen; i++) print_char_escaped(b, (unsigned char)e->name[i], '"');
            putc_(b, '"');
            break;
        case E_INTERP:
            puts_(b, "$\"");
            for (int i = 0; i < e->nargs; i++) {
                Expr* part = e->args[i];
                if (part->k == E_STRING && part->prefix) {
                    for (int j = 0; j < part->nlen; j++) {
                        char ch = part->name[j];
                        if (ch == '{' || ch == '}') putc_(b, ch);       /* {{ and }} */
                        print_char_escaped(b, (unsigned char)ch, '"');
                    }
                } else { putc_(b, '{'); expr(b, part, P_COALESCE, level); putc_(b, '}'); }   /* a ?: needs parentheses here */
            }
            putc_(b, '"');
            break;
        case E_MEMBER:
            expr(b, e->a, P_POSTFIX, level);
            puts_(b, e->prefix ? "?." : ".");
            put(b, e->name, e->nlen);
            targs(b, e);
            break;
        case E_CALL: expr(b, e->a, P_POSTFIX, level); putc_(b, '('); args(b, e->args, e->nargs, level); putc_(b, ')'); break;
        case E_INDEX:
            expr(b, e->a, P_POSTFIX, level); putc_(b, '['); expr(b, e->b, P_ASSIGN, level);
            if (e->c) { puts_(b, ", "); expr(b, e->c, P_ASSIGN, level); }     /* t[i, j] */
            putc_(b, ']');
            break;
        case E_INCDEC:
            if (e->prefix) {
                puts_(b, opstr(e->op));
                expr(b, e->a, starts_with_sign(e->a) ? P_POSTFIX : P_UNARY, level);    /* ++(-x) is not --x */
            } else { expr(b, e->a, P_POSTFIX, level); puts_(b, opstr(e->op)); }
            break;
        case E_UNARY:
            puts_(b, opstr(e->op));
            expr(b, e->a, starts_with_sign(e->a) ? P_POSTFIX : P_UNARY, level);        /* -(-x) is not --x */
            break;
        case E_CAST:
            putc_(b, '(');
            if (e->tn) ms_print_type(b, e->tn); else puts_(b, opstr(e->op));
            putc_(b, ')');
            /* '(Enemy)-x' does not parse as a cast in C#, so a named cast keeps the operand in parentheses then */
            expr(b, e->a, e->tn && starts_with_sign(e->a) ? P_POSTFIX : P_UNARY, level);
            break;
        case E_BINARY: case E_LOGIC: {
            int p = prec(e);
            expr(b, e->a, p, level);
            putc_(b, ' '); puts_(b, opstr(e->op)); putc_(b, ' ');
            expr(b, e->b, p + 1, level);
            break;
        }
        case E_IS: case E_AS:
            expr(b, e->a, prec(e), level);
            puts_(b, e->k == E_IS ? " is " : " as ");
            if (e->k == E_IS) expr(b, e->b, P_ASSIGN, level); else ms_print_type(b, e->tn);
            break;
        case E_PAT:
            switch (e->op) {
                case PK_CONST: expr(b, e->a, P_BINARY + 8, level); break;
                case PK_REL: puts_(b, opstr(e->ival)); putc_(b, ' '); expr(b, e->a, P_BINARY + 8, level); break;
                case PK_TYPE: ms_print_type(b, e->tn); if (e->name) { putc_(b, ' '); put(b, e->name, e->nlen); } break;
                case PK_NAME: ms_print_type(b, e->tn); break;
                case PK_VAR: puts_(b, "var "); put(b, e->name, e->nlen); break;
                case PK_DISCARD: putc_(b, '_'); break;
                case PK_AND: case PK_OR: {
                    const char* w = e->op == PK_AND ? " and " : " or ";
                    for (int side = 0; side < 2; side++) {
                        Expr* x = side ? e->b : e->a;
                        int paren = e->op == PK_AND && x->k == E_PAT && x->op == PK_OR;
                        if (side) puts_(b, w);
                        if (paren) putc_(b, '(');
                        expr(b, x, P_ASSIGN, level);
                        if (paren) putc_(b, ')');
                    }
                    break;
                }
                case PK_NOT: {
                    int paren = e->a->k == E_PAT && (e->a->op == PK_AND || e->a->op == PK_OR);
                    puts_(b, paren ? "not (" : "not "); expr(b, e->a, P_ASSIGN, level); if (paren) putc_(b, ')');
                    break;
                }
                case PK_PROPS:
                    if (e->tn) { ms_print_type(b, e->tn); putc_(b, ' '); }
                    puts_(b, e->nargs ? "{ " : "{");
                    for (int i = 0; i < e->nargs; i++) {
                        if (i) puts_(b, ", ");
                        put(b, e->args[i]->name, e->args[i]->nlen); puts_(b, ": ");
                        expr(b, e->args[i]->a, P_ASSIGN, level);
                    }
                    puts_(b, " }");
                    if (e->name) { putc_(b, ' '); put(b, e->name, e->nlen); }
                    break;
            }
            if (e->c) { puts_(b, " when "); expr(b, e->c, P_ASSIGN, level); }
            break;
        case E_SWITCH:
            expr(b, e->a, P_UNARY, level);
            puts_(b, " switch { ");
            for (int i = 0; i < e->nargs; i++) {
                if (i) puts_(b, ", ");
                expr(b, e->args[i]->a, P_ASSIGN, level);
                puts_(b, " => ");
                Expr* v = e->args[i]->b;
                if (v->k == E_THROW) { puts_(b, "throw "); expr(b, v->a, P_ASSIGN, level); }
                else expr(b, v, P_ASSIGN, level);
            }
            puts_(b, " }");
            break;
        case E_SEQ:                                 /* for (a = 0, b = 9; ...; a++, b--) */
            expr(b, e->a, P_ASSIGN, level);
            puts_(b, ", ");
            expr(b, e->b, P_ASSIGN, level);
            break;
        case E_COALESCE:
            expr(b, e->a, P_COALESCE + 1, level);
            puts_(b, " ?? ");
            expr(b, e->b, e->b->k == E_LAMBDA ? P_ASSIGN : P_COALESCE, level);
            break;
        case E_COND:
            expr(b, e->a, P_COALESCE, level);
            puts_(b, " ? "); expr(b, e->b, P_ASSIGN, level);
            puts_(b, " : "); expr(b, e->c, P_COND, level);
            break;
        case E_ASSIGN:
            expr(b, e->a, P_COND, level);
            putc_(b, ' '); puts_(b, opstr(e->op)); putc_(b, ' ');
            expr(b, e->b, P_ASSIGN, level);
            break;
        case E_NEW: puts_(b, "new "); ms_print_type(b, e->tn); putc_(b, '('); args(b, e->args, e->nargs, level); putc_(b, ')'); break;
        case E_OBJINIT:
            expr(b, e->a, P_POSTFIX, level);
            puts_(b, " { ");
            for (int i = 0; i < e->nargs; i++) {
                if (i) puts_(b, ", ");
                if (e->prefix == 1) {          /* collection initializer: the Add's arguments */
                    Expr* call = e->args[i];
                    if (call->nargs == 1) expr(b, call->args[0], P_ASSIGN, level);
                    else { puts_(b, "{ "); args(b, call->args, call->nargs, level); puts_(b, " }"); }
                } else expr(b, e->args[i], P_ASSIGN, level);
            }
            puts_(b, " }");
            break;
        case E_NEWLIST:
            puts_(b, "new "); ms_print_type(b, e->tn);
            if (e->a || !e->args) { putc_(b, '('); if (e->a) expr(b, e->a, P_ASSIGN, level); putc_(b, ')'); }
            if (e->args) { puts_(b, " { "); args(b, e->args, e->nargs, level); puts_(b, " }"); }
            break;
        case E_NEWARR:
            if (e->op == 2) {               /* T[,]: new T[r, c], new T[,] { { .. } }, or short { { .. } } */
                if (e->prefix != 2) { puts_(b, "new "); print_type_base(b, e->tn); }
                if (!e->prefix) {
                    putc_(b, '['); expr(b, e->a, P_ASSIGN, level); puts_(b, ", "); expr(b, e->c, P_ASSIGN, level); putc_(b, ']');
                    break;
                }
                if (e->prefix == 1) puts_(b, "[,] ");
                puts_(b, e->fval > 0 ? "{ " : "{");
                for (int r = 0; r < (int)e->fval; r++) {
                    if (r) puts_(b, ", ");
                    puts_(b, e->ival ? "{ " : "{");
                    args(b, e->args + r * e->ival, e->ival, level);
                    puts_(b, " }");
                }
                puts_(b, " }");
                break;
            }
            if (e->prefix == 2) {           /* int[] t = { 1, 2 }; */
                puts_(b, e->nargs ? "{ " : "{");
                args(b, e->args, e->nargs, level);
                puts_(b, " }");
                break;
            }
            if (!e->tn) { puts_(b, "new[] { "); args(b, e->args, e->nargs, level); puts_(b, " }"); break; }
            puts_(b, "new "); print_type_base(b, e->tn);
            if (e->prefix) {
                puts_(b, "[]"); print_dims(b, e->tn->dims);
                puts_(b, e->nargs ? " { " : " {");
                args(b, e->args, e->nargs, level);
                puts_(b, " }");
            } else {
                putc_(b, '['); expr(b, e->a, P_ASSIGN, level); putc_(b, ']');
                print_dims(b, e->tn->dims);
            }
            break;
        case E_PAIR:
            if (e->prefix) { putc_(b, '['); expr(b, e->a, P_ASSIGN, level); puts_(b, "] = "); expr(b, e->b, P_ASSIGN, level); }
            else { puts_(b, "{ "); expr(b, e->a, P_ASSIGN, level); puts_(b, ", "); expr(b, e->b, P_ASSIGN, level); puts_(b, " }"); }
            break;
        case E_TUPLE:
            putc_(b, '(');
            for (int i = 0; i < e->nargs; i++) {
                if (i) puts_(b, ", ");
                if (e->enames[i]) { put(b, e->enames[i], e->enlens[i]); puts_(b, ": "); }
                expr(b, e->args[i], P_ASSIGN, level);
            }
            putc_(b, ')');
            break;
        case E_OUT:
            if (e->op != 2) puts_(b, e->op ? "ref " : "out ");     /* op 2: a declaration in a deconstruction (int a, var b) */
            if (e->prefix) {
                if (e->tn) ms_print_type(b, e->tn); else puts_(b, "var");
                putc_(b, ' '); put(b, e->name, e->nlen);
            } else expr(b, e->a, P_UNARY, level);
            break;
        case E_THROW: puts_(b, "throw "); expr(b, e->a, P_ASSIGN, level); break;
        case E_DEFAULT: puts_(b, "default"); if (e->tn) { putc_(b, '('); ms_print_type(b, e->tn); putc_(b, ')'); } break;
        case E_LAMBDA:
            if (e->nparams == 1 && !e->params[0].tn) put(b, e->params[0].name, e->params[0].nlen);
            else {
                putc_(b, '(');
                for (int i = 0; i < e->nparams; i++) {
                    if (i) puts_(b, ", ");
                    if (e->params[i].tn) { ms_print_type(b, e->params[i].tn); putc_(b, ' '); }
                    put(b, e->params[i].name, e->params[i].nlen);
                }
                putc_(b, ')');
            }
            puts_(b, " => ");
            if (e->body) block(b, e->body, level); else expr(b, e->a, P_ASSIGN, level);
            break;
        default: puts_(b, "/* ? */"); break;
    }
    if (paren) putc_(b, ')');
}

void ms_print_expr(MsBuf* b, Expr* e) { expr(b, e, P_ASSIGN, 0); }
const char* ms_op_text(int op) { return opstr(op); }

/* ---------- statements ---------- */
static void block(MsBuf* b, Stmt* s, int level) {     /* '{' here, '}' on its own line */
    if (!s->n) { puts_(b, "{ }"); return; }
    puts_(b, "{\n");
    for (int i = 0; i < s->n; i++) { indent(b, level + 1); stmt(b, s->list[i], level + 1); putc_(b, '\n'); }
    indent(b, level); putc_(b, '}');
}

/* body of if / while / for: a block stays on this line, anything else goes on the next line, one level deeper */
static void body(MsBuf* b, Stmt* s, int level) {
    if (s->k == S_BLOCK) { putc_(b, ' '); block(b, s, level); }
    else { putc_(b, '\n'); indent(b, level + 1); stmt(b, s, level + 1); }
}

/* the expression of a '=> ...' body (its one made-up statement): 'throw x' for an S_THROW */
static void arrow_expr(MsBuf* b, Stmt* one, int level) {
    if (one->k == S_THROW) puts_(b, "throw ");
    expr(b, one->e, P_ASSIGN, level);
}

static void var_decl(MsBuf* b, Stmt* s, int level) {   /* without ';' (also used in for (...)) */
    if (s->tn) ms_print_type(b, s->tn); else puts_(b, "var");
    for (Stmt* v = s; v; v = v->els) {
        puts_(b, v == s ? " " : ", ");
        put(b, v->name, v->nlen);
        if (v->e) { puts_(b, " = "); expr(b, v->e, P_ASSIGN, level); }
    }
}

static void stmt(MsBuf* b, Stmt* s, int level) {
    switch (s->k) {
        case S_BLOCK: block(b, s, level); break;
        case S_VAR: var_decl(b, s, level); putc_(b, ';'); break;
        case S_EXPR: expr(b, s->e, P_ASSIGN, level); putc_(b, ';'); break;
        case S_IF:
            /* Parsed code never has an if without else as the body of an if with else (the else would move),
               so no braces need adding here. */
            puts_(b, "if ("); expr(b, s->e, P_ASSIGN, level); putc_(b, ')');
            body(b, s->body, level);
            if (s->els) {
                if (s->body->k == S_BLOCK) putc_(b, ' '); else { putc_(b, '\n'); indent(b, level); }
                puts_(b, "else");
                if (s->els->k == S_IF) { putc_(b, ' '); stmt(b, s->els, level); }
                else body(b, s->els, level);
            }
            break;
        case S_WHILE: puts_(b, "while ("); expr(b, s->e, P_ASSIGN, level); putc_(b, ')'); body(b, s->body, level); break;
        case S_DO:
            puts_(b, "do"); body(b, s->body, level);
            if (s->body->k == S_BLOCK) putc_(b, ' '); else { putc_(b, '\n'); indent(b, level); }
            puts_(b, "while ("); expr(b, s->e, P_ASSIGN, level); puts_(b, ");");
            break;
        case S_FOR:
            puts_(b, "for (");
            if (s->init) { if (s->init->k == S_VAR) var_decl(b, s->init, level); else expr(b, s->init->e, P_ASSIGN, level); }
            puts_(b, s->e ? "; " : ";");
            if (s->e) expr(b, s->e, P_ASSIGN, level);
            puts_(b, s->step ? "; " : ";");
            if (s->step) expr(b, s->step, P_ASSIGN, level);
            putc_(b, ')');
            body(b, s->body, level);
            break;
        case S_FOREACH:
            puts_(b, "foreach (");
            if (s->isDefault) {         /* foreach ((var a, var b) in xs): the parser made body = { (a, b) = __fe; body } */
                expr(b, s->body->list[0]->e->a, P_ASSIGN, level); puts_(b, " in ");
                expr(b, s->e, P_ASSIGN, level); putc_(b, ')');
                body(b, s->body->list[1], level);
                break;
            }
            if (s->tn) ms_print_type(b, s->tn); else puts_(b, "var");
            putc_(b, ' '); put(b, s->name, s->nlen); puts_(b, " in ");
            expr(b, s->e, P_ASSIGN, level); putc_(b, ')');
            body(b, s->body, level);
            break;
        case S_SWITCH:
            puts_(b, "switch ("); expr(b, s->e, P_ASSIGN, level); puts_(b, ") {\n");
            for (int i = 0; i < s->n; i++) {
                Stmt* sec = s->list[i];
                for (int j = 0; j < sec->nlabels; j++) { indent(b, level + 1); puts_(b, "case "); expr(b, sec->labels[j], P_ASSIGN, level + 1); puts_(b, ":\n"); }
                if (sec->isDefault) { indent(b, level + 1); puts_(b, "default:\n"); }
                for (int j = 0; j < sec->n; j++) { indent(b, level + 2); stmt(b, sec->list[j], level + 2); putc_(b, '\n'); }
            }
            indent(b, level); putc_(b, '}');
            break;
        case S_RETURN:
            puts_(b, "return");
            if (s->e) { putc_(b, ' '); expr(b, s->e, P_ASSIGN, level); }
            putc_(b, ';');
            break;
        case S_BREAK: puts_(b, "break;"); break;
        case S_CONTINUE: puts_(b, "continue;"); break;
        case S_YIELD: puts_(b, "yield return "); expr(b, s->e, P_ASSIGN, level); putc_(b, ';'); break;
        case S_YIELDBREAK: puts_(b, "yield break;"); break;
        case S_THROW:
            puts_(b, "throw");
            if (s->e) { putc_(b, ' '); expr(b, s->e, P_ASSIGN, level); }
            putc_(b, ';');
            break;
        case S_TRY:
            puts_(b, "try "); block(b, s->body, level);
            for (int i = 0; i < s->n; i++) {
                Stmt* cc = s->list[i];
                puts_(b, " catch");
                if (cc->tn) {
                    puts_(b, " ("); ms_print_type(b, cc->tn);
                    if (cc->name) { putc_(b, ' '); put(b, cc->name, cc->nlen); }
                    putc_(b, ')');
                }
                if (cc->e) { puts_(b, " when ("); expr(b, cc->e, P_ASSIGN, level); putc_(b, ')'); }
                putc_(b, ' '); block(b, cc->body, level);
            }
            if (s->els) { puts_(b, " finally "); block(b, s->els, level); }
            break;
        case S_USING:
            if (s->isDefault) {                     /* using var x = e; and then the rest of the block */
                puts_(b, "using "); var_decl(b, s->init, level); putc_(b, ';');
                for (int i = 0; i < s->body->n; i++) { putc_(b, '\n'); indent(b, level); stmt(b, s->body->list[i], level); }
                break;
            }
            puts_(b, "using (");
            if (s->init) var_decl(b, s->init, level); else expr(b, s->e, P_ASSIGN, level);
            putc_(b, ')');
            body(b, s->body, level);
            break;
        default: puts_(b, "/* ? */"); break;
    }
}

void ms_print_stmt(MsBuf* b, Stmt* s, int level) { stmt(b, s, level); }


/* ---------- classes ---------- */
/* ci = indent level of the class itself (1 inside 'namespace X { }'), its members are one deeper */
static void access(MsBuf* b, int ac) {
    static const char* names[] = { "", "public ", "private ", "protected ", "internal " };
    if (ac > AC_NONE && ac <= AC_INTERNAL) puts_(b, names[ac]);
}

static void modifiers(MsBuf* b, ClassDecl* cd, int ac, int isStatic, int kind) {
    access(b, ac);
    if (isStatic) puts_(b, "static ");
    if (!cd->isInterface) {
        if (kind == MK_VIRTUAL) puts_(b, "virtual ");
        else if (kind == MK_OVERRIDE) puts_(b, "override ");
        else if (kind == MK_ABSTRACT) puts_(b, "abstract ");
    }
}

static void params(MsBuf* b, Param* p, int n, int ext) {
    putc_(b, '(');
    for (int i = 0; i < n; i++) {
        if (i) puts_(b, ", ");
        if (!i && ext) puts_(b, "this ");
        if (p[i].mode) puts_(b, p[i].mode == PM_REF ? "ref " : "out ");
        if (p[i].isParams) puts_(b, "params ");
        ms_print_type(b, p[i].tn); putc_(b, ' '); put(b, p[i].name, p[i].nlen);
        if (p[i].def) { puts_(b, " = "); expr(b, p[i].def, P_ASSIGN, 0); }
    }
    putc_(b, ')');
}

/* ' where T : class, IFoo, new()' for each type parameter that has constraints */
static void where_(MsBuf* b, const char** tps, const int* tpl, int ntp, TpCons* tc) {
    for (int i = 0; tc && i < ntp; i++) {
        TpCons* k = &tc[i];
        if (!k->line) continue;
        puts_(b, " where "); put(b, tps[i], tpl[i]); puts_(b, " : ");
        int n = 0;
        if (k->flags & TC_CLASS) { puts_(b, "class"); n++; }
        if (k->flags & TC_STRUCT) { puts_(b, "struct"); n++; }
        if (k->flags & TC_UNMANAGED) { puts_(b, "unmanaged"); n++; }
        if (k->flags & TC_NOTNULL) { puts_(b, "notnull"); n++; }
        for (int q = 0; q < k->ntypes; q++) { if (n++) puts_(b, ", "); ms_print_type(b, k->types[q]); }
        if (k->flags & TC_NEW) { if (n++) puts_(b, ", "); puts_(b, "new()"); }
    }
}

static void method(MsBuf* b, ClassDecl* cd, MethodDecl* m, int ci) {
    int ml = ci + 1;
    indent(b, ml);
    modifiers(b, cd, m->access, m->isStatic, m->kind);
    if (m->opTok == OPTOK_IMPLICIT || m->opTok == OPTOK_EXPLICIT) {     /* implicit operator float */
        puts_(b, m->opTok == OPTOK_IMPLICIT ? "implicit operator " : "explicit operator ");
        ms_print_type(b, m->ret);
    } else {
        if (!m->isCtor) { ms_print_type(b, m->ret); putc_(b, ' '); }
        put(b, m->name, m->nlen);
    }
    for (int i = 0; i < m->ntp; i++) { puts_(b, i ? ", " : "<"); put(b, m->tps[i], m->tpl[i]); }
    if (m->ntp) putc_(b, '>');
    params(b, m->params, m->nparams, m->isExt);
    where_(b, m->tps, m->tpl, m->ntp, m->tpc);
    if (m->baseCall) { puts_(b, m->thisCall ? " : this(" : " : base("); args(b, m->baseCall->args, m->baseCall->nargs, ml); putc_(b, ')'); }
    if (!m->body) puts_(b, ";");
    else if (m->exprBody) { puts_(b, " => "); arrow_expr(b, m->body->list[0], ml); putc_(b, ';'); }
    else { putc_(b, ' '); block(b, m->body, ml); }
    putc_(b, '\n');
}

static void accessor(MsBuf* b, int ac, const char* name, Stmt* body, int ex, int ml) {
    putc_(b, ' '); access(b, ac); puts_(b, name);
    if (!body) putc_(b, ';');
    else if (ex) { puts_(b, " => "); arrow_expr(b, body->list[0], ml); putc_(b, ';'); }
    else { putc_(b, ' '); block(b, body, ml); }
}

/* [JsonIgnore] [JsonInclude] [JsonPropertyName("x")] before a field or property */
static void json_attrs(MsBuf* b, int attrs, const char* jname, int jlen) {
    if (attrs & FA_JSONIGNORE) puts_(b, "[JsonIgnore] ");
    if (attrs & FA_JSONINCLUDE) puts_(b, "[JsonInclude] ");
    if (attrs & FA_JSONNAME) {
        puts_(b, "[JsonPropertyName(\"");
        for (int i = 0; i < jlen; i++) print_char_escaped(b, (unsigned char)jname[i], '"');
        puts_(b, "\")] ");
    }
}

static void property(MsBuf* b, ClassDecl* cd, PropDecl* p, int ci) {
    int ml = ci + 1;
    indent(b, ml);
    json_attrs(b, p->attrs, p->jname, p->jlen);
    modifiers(b, cd, p->access, p->isStatic, p->kind);
    ms_print_type(b, p->tn); putc_(b, ' '); put(b, p->name, p->nlen);
    if (p->arrow) { puts_(b, " => "); arrow_expr(b, p->getBody->list[0], ml); puts_(b, ";\n"); return; }
    puts_(b, " {");
    if (p->hasGet) accessor(b, p->getAccess, "get", p->getBody, p->getExpr, ml);
    if (p->hasSet) accessor(b, p->setAccess, "set", p->setBody, p->setExpr, ml);
    puts_(b, " }");
    if (p->init) { puts_(b, " = "); expr(b, p->init, P_ASSIGN, ml); putc_(b, ';'); }
    putc_(b, '\n');
}

static void field(MsBuf* b, FieldDecl* f, int ci) {
    indent(b, ci + 1);
    if (f->attrs & FA_IN) puts_(b, "[In] ");
    if (f->attrs & FA_OUT) puts_(b, "[Out] ");
    json_attrs(b, f->attrs, f->jname, f->jlen);
    access(b, f->access);
    if (f->readOnly == 2) puts_(b, "const ");                  /* const is static by itself */
    else {
        if (f->isStatic) puts_(b, "static ");
        if (f->readOnly) puts_(b, "readonly ");
    }
    ms_print_type(b, f->tn); putc_(b, ' '); put(b, f->name, f->nlen);
    if (f->init) { puts_(b, " = "); expr(b, f->init, P_ASSIGN, ci + 1); }
    puts_(b, ";\n");
}

static void class_decl(MsBuf* b, ClassDecl* cd, int ci) {
    if (cd->isEnum) {
        if (cd->isFlags) { indent(b, ci); puts_(b, "[Flags]\n"); }
        indent(b, ci); puts_(b, "enum "); put(b, cd->name, cd->nlen); puts_(b, " {");
        for (int i = 0; i < cd->nfields; i++) {
            puts_(b, i ? ", " : " ");
            put(b, cd->fields[i].name, cd->fields[i].nlen);
            if (cd->fields[i].init) { puts_(b, " = "); expr(b, cd->fields[i].init, P_ASSIGN, ci + 1); }
        }
        puts_(b, cd->nfields ? " }\n" : "}\n");
        return;
    }
    if (cd->order) { char o[40]; snprintf(o, sizeof o, "[Order(%d)]\n", cd->order); indent(b, ci); puts_(b, o); }
    indent(b, ci);
    if (cd->isStatic) puts_(b, "static ");
    if (cd->isAbstract) puts_(b, "abstract ");
    puts_(b, cd->isInterface ? "interface " : cd->isStruct ? "struct " : "class ");
    put(b, cd->name, cd->nlen);
    for (int i = 0; i < cd->ntp; i++) { puts_(b, i ? ", " : "<"); put(b, cd->tps[i], cd->tpl[i]); }
    if (cd->ntp) putc_(b, '>');
    for (int i = 0; i < cd->nbases; i++) { puts_(b, i ? ", " : " : "); ms_print_type(b, cd->bases[i]); }
    where_(b, cd->tps, cd->tpl, cd->ntp, cd->tpc);
    puts_(b, " {\n");
    for (int i = 0; i < cd->nfields; i++) field(b, &cd->fields[i], ci);
    if (cd->nfields && cd->nprops) putc_(b, '\n');
    for (int i = 0; i < cd->nprops; i++) property(b, cd, &cd->props[i], ci);
    if ((cd->nfields || cd->nprops) && cd->nmethods) putc_(b, '\n');
    for (int i = 0; i < cd->nmethods; i++) {
        MethodDecl* m = &cd->methods[i];
        if (i) putc_(b, '\n');
        if (!m->indexer) { method(b, cd, m, ci); continue; }
        /* this[...]: its get_Item and set_Item (made by the parser, one after the other) printed together */
        MethodDecl* g = (m->indexer & 3) == 1 ? m : NULL;
        MethodDecl* st = (m->indexer & 3) == 2 ? m : (i + 1 < cd->nmethods && (cd->methods[i + 1].indexer & 3) == 2) ? &cd->methods[++i] : NULL;
        int ml = ci + 1, np = g ? g->nparams : st->nparams - 1;
        indent(b, ml);
        modifiers(b, cd, m->propAccess, 0, m->kind);
        ms_print_type(b, g ? g->ret : st->params[np].tn);
        puts_(b, " this[");
        Param* ps = g ? g->params : st->params;
        for (int q = 0; q < np; q++) { if (q) puts_(b, ", "); ms_print_type(b, ps[q].tn); putc_(b, ' '); put(b, ps[q].name, ps[q].nlen); }
        putc_(b, ']');
        if (m->indexer & 4) { puts_(b, " => "); arrow_expr(b, g->body->list[0], ml); puts_(b, ";\n"); continue; }
        puts_(b, " {");
        if (g) accessor(b, g->access != m->propAccess ? g->access : 0, "get", g->body, g->exprBody, ml);
        if (st) accessor(b, st->access != m->propAccess ? st->access : 0, "set", st->body, st->exprBody, ml);
        puts_(b, " }\n");
    }
    indent(b, ci); puts_(b, "}\n");
}

static int same_name(NsName a, NsName b) {
    return a.l == b.l && (!a.l || !memcmp(a.s, b.s, (size_t)a.l)) &&
           a.alen == b.alen && (!a.alen || !memcmp(a.alias, b.alias, (size_t)a.alen));
}

/* usings i.. of a class (the ones beyond the shared ones) are the same as of another class */
static int same_usings(ClassDecl* a, ClassDecl* b, int from) {
    if (a->nusings != b->nusings) return 0;
    for (int i = from; i < a->nusings; i++) if (!same_name(a->usings[i], b->usings[i])) return 0;
    return 1;
}

static void usings(MsBuf* b, ClassDecl* cd, int from, int to, int level) {    /* cd->usings[from..to) */
    for (int i = from; i < to; i++) {
        indent(b, level); puts_(b, "using ");
        if (cd->usings[i].alen) { put(b, cd->usings[i].alias, cd->usings[i].alen); puts_(b, " = "); }   /* using G = Lib; */
        put(b, cd->usings[i].s, cd->usings[i].l); puts_(b, ";\n");
    }
}

/* 'using' of the file at the top (the ones every class shares), then the classes; neighbours in the same
   namespace go into one 'namespace X { }' block, with the usings written inside it at the top of the block */
void ms_print_program(MsBuf* b, ProgramAST* prog) {
    if (!prog->nclasses) return;
    ClassDecl* c0 = &prog->classes[0];
    int shared = c0->nusings;
    for (int c = 1; c < prog->nclasses; c++) {
        ClassDecl* cd = &prog->classes[c];
        int k = 0;
        while (k < shared && k < cd->nusings && same_name(c0->usings[k], cd->usings[k])) k++;
        shared = k;
    }
    usings(b, c0, 0, shared, 0);
    if (shared) putc_(b, '\n');
    for (int c = 0; c < prog->nclasses; ) {
        ClassDecl* cd = &prog->classes[c];
        int end = c + 1;
        while (end < prog->nclasses && same_name(prog->classes[end].ns, cd->ns) && same_usings(&prog->classes[end], cd, shared)) end++;
        if (c) putc_(b, '\n');
        if (cd->ns.l) {
            puts_(b, "namespace "); put(b, cd->ns.s, cd->ns.l); puts_(b, " {\n");
            usings(b, cd, shared, cd->nusings, 1);
            if (cd->nusings > shared) putc_(b, '\n');
        }
        for (int i = c; i < end; i++) { if (i > c) putc_(b, '\n'); class_decl(b, &prog->classes[i], cd->ns.l ? 1 : 0); }
        if (cd->ns.l) puts_(b, "}\n");
        c = end;
    }
}

ProgramAST* ms_parse_text(Arena* A, const char* src, char* err, int errlen) {
    jmp_buf jb;
    ParseCtx c = { A, &jb, err, errlen, NULL, 0, 0 };
    if (setjmp(jb)) return NULL;
    int n; Token* t = ms_lex(&c, src, &n);
    /* not 'return ms_parse(...)': as a tail call this frame (the setjmp target) would be gone before a longjmp */
    ProgramAST* volatile pr = ms_parse(&c, t, n);
    return pr;
}

char* ms_format(const char* src, char* err, int errlen) {
    Arena A = { 0 };
    ProgramAST* pr = ms_parse_text(&A, src, err, errlen);
    if (!pr) { arena_free(&A); return NULL; }
    MsBuf b = { 0 };
    ms_print_program(&b, pr);
    arena_free(&A);
    if (b.oom) { ms_buf_free(&b); snprintf(err, (size_t)errlen, "out of memory"); return NULL; }
    if (!b.p) { b.p = (char*)malloc(1); if (b.p) b.p[0] = 0; }
    return b.p;
}
