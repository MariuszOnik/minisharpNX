/* MiniSharpNX Studio - a small JSON reader and string escaping (iso.json, the OpenAI answers).
 * Objects, arrays, numbers, strings (with \uXXXX and surrogate pairs -> UTF-8), true / false / null. */
#ifndef MS_JSON_MINI_H
#define MS_JSON_MINI_H

#include <string>
#include <vector>
#include <utility>
#include <cstring>
#include <cstdlib>
#include <cstdio>

struct JVal {
    int t = 0;                          /* 0 null, 1 number, 2 string, 3 array, 4 object, 5 bool */
    double n = 0; std::string s;
    std::vector<JVal> a;
    std::vector<std::pair<std::string, JVal>> o;
    const JVal* get(const char* k) const { for (auto& p : o) if (p.first == k) return &p.second; return nullptr; }
    double num(const char* k, double def) const { const JVal* v = get(k); return v && v->t == 1 ? v->n : def; }
    std::string str(const char* k) const { const JVal* v = get(k); return v && v->t == 2 ? v->s : std::string(); }
};

inline void json_utf8(std::string& out, unsigned c) {
    if (c < 0x80) out += (char)c;
    else if (c < 0x800) { out += (char)(0xC0 | c >> 6); out += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { out += (char)(0xE0 | c >> 12); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
    else { out += (char)(0xF0 | c >> 18); out += (char)(0x80 | (c >> 12 & 63)); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
}

struct JParse {
    const char* p;
    void ws() { while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; }
    unsigned hex4() {
        unsigned c = 0;
        for (int i = 0; i < 4 && *p; i++, p++)
            c = c * 16 + (*p >= 'a' ? *p - 'a' + 10 : *p >= 'A' ? *p - 'A' + 10 : *p - '0');
        return c;
    }
    bool str(std::string& out) {
        if (*p != '"') return false;
        p++;
        while (*p && *p != '"') {
            if (*p == '\\' && p[1]) {
                p++;
                char e = *p++;
                if (e == 'u') {
                    unsigned c = hex4();
                    if (c >= 0xD800 && c < 0xDC00 && p[0] == '\\' && p[1] == 'u') { p += 2; c = 0x10000 + ((c - 0xD800) << 10) + (hex4() - 0xDC00); }
                    json_utf8(out, c);
                } else out += e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e == 'b' ? '\b' : e == 'f' ? '\f' : e;
            }
            else out += *p++;
        }
        if (*p != '"') return false;
        p++;
        return true;
    }
    bool val(JVal& v) {
        ws();
        if (*p == '{') {
            v.t = 4; p++; ws();
            if (*p == '}') { p++; return true; }
            for (;;) {
                ws(); std::string k;
                if (!str(k)) return false;
                ws(); if (*p != ':') return false; p++;
                JVal x; if (!val(x)) return false;
                v.o.push_back({ k, x });
                ws();
                if (*p == ',') { p++; continue; }
                if (*p == '}') { p++; return true; }
                return false;
            }
        }
        if (*p == '[') {
            v.t = 3; p++; ws();
            if (*p == ']') { p++; return true; }
            for (;;) {
                JVal x; if (!val(x)) return false;
                v.a.push_back(x);
                ws();
                if (*p == ',') { p++; continue; }
                if (*p == ']') { p++; return true; }
                return false;
            }
        }
        if (*p == '"') { v.t = 2; return str(v.s); }
        if (!strncmp(p, "true", 4)) { v.t = 5; v.n = 1; p += 4; return true; }
        if (!strncmp(p, "false", 5)) { v.t = 5; p += 5; return true; }
        if (!strncmp(p, "null", 4)) { p += 4; return true; }
        char* e; v.n = strtod(p, &e);
        if (e == p) return false;
        v.t = 1; p = e;
        return true;
    }
};

inline bool json_parse(const std::string& text, JVal& out) { JParse jp{ text.c_str() }; return jp.val(out); }

/* "text" with quotes, ready to put into JSON (UTF-8 stays as it is) */
inline std::string json_quote(const std::string& s) {
    std::string o = "\"";
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x80) {        /* a whole UTF-8 letter; a broken one (e.g. a file in the Windows code page) = '?' */
            int n = c >= 0xF0 && c < 0xF8 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : -1;
            bool ok = n > 0;
            for (int k = 1; ok && k <= n; k++) ok = i + k < s.size() && ((unsigned char)s[i + k] & 0xC0) == 0x80;
            if (ok) { o.append(s, i, n + 1); i += n; } else o += '?';
            continue;
        }
        if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else if (c == '\t') o += "\\t";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}

#endif
