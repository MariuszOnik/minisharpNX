/* MiniSharpNX Studio - the readers of Fallout Tactics' formats, see ft_formats.h. */
#include "ft_formats.h"
#include <cstring>
#include <cstdlib>
#include <algorithm>
extern "C" {
char* stbi_zlib_decode_malloc_guesssize_headerflag(const char* buffer, int len, int initial_size, int* outlen, int parse_header);
}

namespace {
struct Rd {                             /* bounds-checked little-endian reading */
    const uint8_t* d; size_t n, at = 0; bool bad = false;
    Rd(const uint8_t* d_, size_t n_) : d(d_), n(n_) {}
    bool need(size_t k) { if (at + k > n) bad = true; return !bad; }
    int u8() { return need(1) ? d[at++] : 0; }
    int i16() { if (!need(2)) return 0; int v = (int16_t)(d[at] | d[at + 1] << 8); at += 2; return v; }
    int i32() { if (!need(4)) return 0; int v = (int)(d[at] | d[at + 1] << 8 | d[at + 2] << 16 | (uint32_t)d[at + 3] << 24); at += 4; return v; }
    void skip(size_t k) { if (need(k)) at += k; }
    bool sig(const char* s, size_t k) { if (!need(k) || memcmp(d + at, s, k) != 0) { bad = true; return false; } at += k; return true; }
    std::string text() { int k = i32(); if (k < 0 || !need((size_t)k)) return ""; std::string t((const char*)d + at, (size_t)k); at += k; return t; }
};
/* a palette: count, then B, G, R, unused -> 256 colors of R, G, B */
bool palette(Rd& r, uint8_t* pal) {
    memset(pal, 0, 256 * 3);
    int n = r.i32();
    if (n < 0 || n > 256 || !r.need((size_t)n * 4)) return false;
    for (int i = 0; i < n; i++) { pal[i * 3 + 2] = (uint8_t)r.u8(); pal[i * 3 + 1] = (uint8_t)r.u8(); pal[i * 3] = (uint8_t)r.u8(); r.u8(); }
    return true;
}
}

const char* ft_event_name(int id) {
    switch (id) {
        case FT_EV_STOP: return "stop";
        case FT_EV_TIME: return "czas";
        case FT_EV_REPEAT: return "powtorz";
        case FT_EV_JUMP: return "skok";
        case FT_EV_OVERLAY: return "nakladka";
        case FT_EV_STEP_LEFT: return "krok L";
        case FT_EV_STEP_RIGHT: return "krok P";
        case FT_EV_HIT: return "trafienie";
        case FT_EV_FIRE: return "strzal";
        case FT_EV_SOUND: return "dzwiek";
        case FT_EV_PICKUP: return "podniesienie";
    }
    return "zdarzenie";
}
int ft_event_params(int id) {
    if (id == FT_EV_STOP || id == FT_EV_JUMP || id == FT_EV_TIME) return 1;
    if (id == FT_EV_FIRE) return 3;
    return 0;
}

bool ft_zar_decode(const uint8_t* d, size_t n, size_t* used, const uint8_t* pal, std::vector<uint8_t>& px, int* w, int* h,
                   std::string* why) {
    Rd r(d, n);
    if (!r.sig("<zar>\0", 6)) { *why = "to nie obrazek <zar>"; return false; }
    r.skip(2);                                          /* the type (0x33 / 0x34), unused */
    int W = r.i32(), H = r.i32();
    if (r.bad || W <= 0 || H <= 0 || W > 8192 || H > 8192) { *why = "dziwny rozmiar <zar>"; return false; }
    uint8_t own[256 * 3];
    bool hasOwn = r.u8() != 0;
    if (hasOwn) { if (!palette(r, own)) { *why = "zla paleta <zar>"; return false; } pal = own; }
    if (!pal) { *why = "<zar> bez wlasnej palety (taki jest tylko w .spr)"; return false; }
    int value = r.i32();
    int def = hasOwn ? (value & 255) : 0;               /* the color of kind 3: from the header only with an own palette */
    px.assign((size_t)W * H * 4, 0);
    int pos = 0, all = W * H;
    while (pos < all && !r.bad) {
        int cmd = r.u8(), k = cmd >> 2, kind = cmd & 3;
        if (pos + k > all) { *why = "za duzo pikseli w <zar>"; return false; }
        if (kind != 0)
            for (int i = 0; i < k; i++) {
                int c = kind == 3 ? def : r.u8();
                int a = kind == 1 ? 255 : r.u8();
                uint8_t* o = &px[(size_t)(pos + i) * 4];
                o[0] = pal[c * 3]; o[1] = pal[c * 3 + 1]; o[2] = pal[c * 3 + 2]; o[3] = (uint8_t)a;
            }
        pos += k;
    }
    if (r.bad) { *why = "uciety <zar>"; return false; }
    if (used) *used = r.at;
    *w = W; *h = H;
    return true;
}

bool ft_spr_open(FtSpr& s, std::string* why) {
    Rd r(s.data.data(), s.data.size());
    s.anims.clear(); s.colls.clear();
    if (!r.sig("<sprite>\0", 9)) { *why = "to nie sprajt <sprite>"; return false; }
    r.i16();
    s.boxZ = r.u8(); s.boxY = r.u8(); s.boxX = r.u8();
    s.offX = r.i32(); s.offY = r.i32();
    r.skip(3);
    int na = r.i32();
    if (r.bad || na < 0 || na > 10000) { *why = "zepsuty naglowek .spr"; return false; }
    for (int i = 0; i < na && !r.bad; i++) {
        int entries = r.i16();
        r.i16();
        std::vector<int> d(entries > 0 ? entries : 0);
        for (int& v : d) v = r.i16();
        r.skip((size_t)(entries > 0 ? entries : 0) * 4);     /* a second table, unused (FreeFT does not read it either) */
        FtAnim a;
        for (int e = 0; e < (int)d.size(); e++) {
            FtStep st; st.id = d[e];
            int k = st.id < 0 ? ft_event_params(st.id) : 0;
            for (int j = 0; j < k && e + 1 + j < (int)d.size(); j++) st.p[j] = d[e + 1 + j];
            e += k;
            a.steps.push_back(st);
        }
        a.name = r.text();
        a.coll = r.i16();
        s.anims.push_back(a);
    }
    int nc = r.i32();
    if (r.bad || nc < 0 || nc > 10000) { *why = "zepsuty spis kolekcji .spr"; return false; }
    for (int c = 0; c < nc && !r.bad; c++) {
        if (!r.sig("<spranim>\0" "1\0", 12)) break;
        FtColl k;
        k.off = (uint32_t)r.i32();
        k.name = r.text();
        k.frames = r.i32(); k.dirs = r.i32();
        if (k.frames <= 0 || k.dirs <= 0 || k.frames * k.dirs > 100000) { r.bad = true; break; }
        k.rectL.resize(k.frames * k.dirs); k.rectT.resize(k.frames * k.dirs);
        for (int i = 0; i < k.frames * k.dirs; i++) { k.rectL[i] = r.i32(); k.rectT[i] = r.i32(); r.skip(8); }
        s.colls.push_back(k);
    }
    if (r.bad) { *why = "zepsuty plik .spr"; return false; }
    for (size_t c = 0; c < s.colls.size(); c++) s.colls[c].end = c + 1 < s.colls.size() ? s.colls[c + 1].off : (uint32_t)s.data.size();
    for (FtAnim& a : s.anims) if (a.coll < 0 || a.coll >= (int)s.colls.size()) a.coll = -1;
    return true;
}

bool ft_spr_decode(FtSpr& s, int c, std::string* why) {
    if (c < 0 || c >= (int)s.colls.size()) { *why = "nie ma kolekcji " + std::to_string(c); return false; }
    FtColl& k = s.colls[c];
    if (k.decoded) return true;
    if (k.off >= s.data.size() || k.end > s.data.size() || k.end <= k.off) { *why = "zle polozenie kolekcji " + k.name; return false; }
    Rd r(s.data.data() + k.off, k.end - k.off);
    if (!r.sig("<spranim_img>\0", 14)) { *why = "brak <spranim_img> w " + k.name; return false; }
    int type = r.i16();
    bool packed = type == '2';
    if (type != '1' && !packed) { *why = "nieznany typ kolekcji " + std::to_string(type); return false; }
    std::vector<uint8_t> plain;
    const uint8_t* p; size_t pn;
    if (packed) {
        int size = r.i32();
        int got = 0;
        char* u = stbi_zlib_decode_malloc_guesssize_headerflag((const char*)r.d + r.at, (int)(r.n - r.at), size > 0 ? size : 65536, &got, 1);
        if (!u) { *why = "nie rozpakowuje kolekcji " + k.name; return false; }
        plain.assign((uint8_t*)u, (uint8_t*)u + got);
        free(u);
        p = plain.data(); pn = plain.size();
    } else { p = r.d + r.at; pn = r.n - r.at; }

    Rd ir(p, pn);
    uint8_t pals[4][256 * 3];
    for (int l = 0; l < 4; l++) if (!palette(ir, pals[l])) { *why = "zla paleta w " + k.name; return false; }
    int perLayer = k.frames * k.dirs, total = perLayer * 4;
    struct Pic { int x, y, w, h; std::vector<uint8_t> px; };
    std::vector<Pic> pics(total);
    for (int i = 0; i < total && !ir.bad; i++) {
        int kind = ir.u8();
        if (kind == '<') break;                         /* the next collection starts */
        if (kind != 1) continue;                        /* 0 = empty */
        int x = ir.i32(), y = ir.i32();
        int layer = packed ? i / perLayer : i % 4;
        size_t used = 0;
        Pic& pc = pics[i];
        if (!ft_zar_decode(p + ir.at, pn - ir.at, &used, pals[layer], pc.px, &pc.w, &pc.h, why)) { *why += " (" + k.name + ")"; return false; }
        ir.at += used;
        pc.x = x; pc.y = y;
    }
    auto get = [&](int f, int d, int l) -> Pic& { return packed ? pics[l * perLayer + d * k.frames + f] : pics[(f * k.dirs + d) * 4 + l]; };
    /* the cell: the bounding box of all the pictures */
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30);
    for (const Pic& pc : pics) if (!pc.px.empty()) { x0 = std::min(x0, pc.x); y0 = std::min(y0, pc.y); x1 = std::max(x1, pc.x + pc.w); y1 = std::max(y1, pc.y + pc.h); }
    if (x1 < x0) { x0 = y0 = 0; x1 = y1 = 1; }
    k.minX = x0; k.minY = y0; k.cellW = x1 - x0; k.cellH = y1 - y0;
    int sw = k.cellW * k.frames, sh = k.cellH * k.dirs;
    k.strip.assign((size_t)sw * sh * 4, 0);
    for (int d = 0; d < k.dirs; d++)
        for (int f = 0; f < k.frames; f++)
            for (int l = 0; l < 4; l++) {                /* 0 the shadow first, then the rest over it */
                const Pic& pc = get(f, d, l);
                if (pc.px.empty()) continue;
                int ox = f * k.cellW + pc.x - x0, oy = d * k.cellH + pc.y - y0;
                for (int y = 0; y < pc.h; y++)
                    for (int x = 0; x < pc.w; x++) {
                        const uint8_t* sp = &pc.px[((size_t)y * pc.w + x) * 4];
                        int a = sp[3];
                        if (!a) continue;
                        uint8_t* t = &k.strip[((size_t)(oy + y) * sw + ox + x) * 4];
                        int ta = t[3] * (255 - a) / 255, oa = a + ta;
                        for (int j = 0; j < 3; j++) t[j] = (uint8_t)((sp[j] * a + t[j] * ta) / oa);
                        t[3] = (uint8_t)oa;
                    }
            }
    k.decoded = true;
    return true;
}

void ft_spr_forget(FtSpr& s, int c) {
    if (c < 0 || c >= (int)s.colls.size()) return;
    s.colls[c].decoded = false;
    std::vector<uint8_t>().swap(s.colls[c].strip);
}
