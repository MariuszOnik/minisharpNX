/* MiniSharpNX Studio - the editor of isometric sprites' sorting boxes, see studio_iso.h. */
#include "studio_iso.h"
#include "touch.h"
#include "json_mini.h"
#include <SDL.h>
#include "imgui.h"
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <dirent.h>
#include <sys/stat.h>
extern "C" {
#include "image.h"
#include "iso_sort.h"
}

namespace {

/* ---------- the data (iso.json) ---------- */
struct Spr { int cell = 0; float ax = 0, ay = 0, dx = 0, dy = 0, z = 0, sx = 1, sy = 1, sz = 1; };
struct Img {
    std::string file;
    int cw = 0, ch = 0;                 /* the cell; = the picture's size: one sprite */
    float scale = 1;                    /* the game draws the picture this many times bigger ("Skala") */
    std::vector<Spr> spr;
    SDL_Texture* tex = nullptr;
    int w = 0, h = 0;
    std::vector<uint8_t> alpha;         /* w * h: for "how much is outside the box" and Dopasuj */
};
struct Meta { float tile = 66, ratio = 0.5f, angle = 45, unitZ = 36; std::vector<Img> imgs; };

enum Mode { M_BOX, M_CELLS, M_NUMBERS, M_PREVIEW };

SDL_Renderer* g_ren;
IsoSort* g_iso;                         /* only for the projection (iso_to_screen) */
std::string g_appDir, g_dir, g_status;
std::vector<std::string> g_dirs;        /* folders with pictures, for the list */
Meta g_m;
int g_img, g_cell, g_mode = M_BOX;
bool g_dirty, g_hasClip;
Spr g_clip;
float g_scale = 3, g_panX, g_panY;      /* the view: zoom and offset of the cell's middle from the canvas' middle */
bool g_fit = true;
int g_drag = -1;                        /* the handle being dragged */
Spr g_dragStart;
ImVec2 g_dragFrom;

const int ALPHA_MIN = 40;               /* a pixel with more alpha than this is "seen" */

bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool ends_png(const std::string& n) {
    if (n.size() < 4) return false;
    std::string e = n.substr(n.size() - 4);
    for (char& c : e) c = (char)tolower((unsigned char)c);
    return e == ".png";
}
std::vector<std::string> list_dir(const std::string& dir, bool dirs) {
    std::vector<std::string> v;
    if (DIR* d = opendir(dir.c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            if (is_dir(dir + "/" + n) == dirs && (dirs || ends_png(n))) v.push_back(n);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end());
    return v;
}
void find_dirs(const std::string& dir, int depth) {
    if (!list_dir(dir, false).empty()) g_dirs.push_back(dir);
    if (depth < 3) for (const std::string& n : list_dir(dir, true)) find_dirs(dir + "/" + n, depth + 1);
}

std::string json_path() { return g_dir + "/iso.json"; }
std::string num(float v) {             /* like the C# JSON: 66, 0.5, -0.94 */
    char b[32];
    float r = std::round(v * 100) / 100;
    snprintf(b, sizeof b, "%g", (double)r);
    if (!strcmp(b, "-0")) return "0";
    return b;
}
float r2(float v) { return std::round(v * 100) / 100; }

void free_textures() {
    for (Img& i : g_m.imgs) if (i.tex) SDL_DestroyTexture(i.tex);
    g_m.imgs.clear();
}

int cols(const Img& i) { return std::max(1, i.w / std::max(1, i.cw)); }
int cells(const Img& i) { return cols(i) * std::max(1, i.h / std::max(1, i.ch)); }

const Spr* find_spr(const Img& im, int k) {
    for (const Spr& s : im.spr) if (s.cell == k) return &s;
    return nullptr;
}

/* the data of cell k; a new one gets a copy of the nearest earlier one or a tile's slab (as in IsoObrys) */
Spr& data(Img& im, int k) {
    for (Spr& s : im.spr) if (s.cell == k) return s;
    Spr n; const Spr* from = nullptr;
    for (const Spr& s : im.spr) if (s.cell < k && (!from || s.cell > from->cell)) from = &s;
    if (from) n = *from;
    else {
        n.ax = (float)(im.cw / 2); n.ay = std::round(im.ch * 0.73f);
        n.sx = n.sy = 1;
        n.sz = r2((im.ch - n.ay) * im.scale / g_m.unitZ);
        n.z = -n.sz;
    }
    n.cell = k;
    im.spr.push_back(n);
    return im.spr.back();
}

void load(const std::string& dir) {
    free_textures();
    g_dir = dir; g_img = g_cell = 0; g_dirty = false; g_fit = true; g_mode = M_BOX;
    g_m = Meta();
    std::string text;
    if (FILE* f = fopen(json_path().c_str(), "rb")) {
        char b[4096]; size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) text.append(b, n);
        fclose(f);
    }
    if (!text.empty()) {
        JVal root; JParse jp{ text.c_str() };
        if (jp.val(root) && root.t == 4) {
            g_m.tile = (float)root.num("Kafel", 66); g_m.ratio = (float)root.num("Proporcja", 0.5);
            g_m.angle = (float)root.num("Kat", 45); g_m.unitZ = (float)root.num("JednostkaZ", 36);
            if (const JVal* a = root.get("Obrazy"))
                for (const JVal& o : a->a) {
                    Img im;
                    if (const JVal* f = o.get("Plik")) im.file = f->s;
                    im.cw = (int)o.num("KomorkaSzer", 0); im.ch = (int)o.num("KomorkaWys", 0);
                    im.scale = (float)o.num("Skala", 1);
                    if (im.scale <= 0) im.scale = 1;
                    if (const JVal* ss = o.get("Sprajty"))
                        for (const JVal& s : ss->a) {
                            Spr p;
                            p.cell = (int)s.num("Komorka", 0);
                            p.ax = (float)s.num("KotwicaX", 0); p.ay = (float)s.num("KotwicaY", 0);
                            p.dx = (float)s.num("DX", 0); p.dy = (float)s.num("DY", 0); p.z = (float)s.num("Z", 0);
                            p.sx = (float)s.num("SX", 1); p.sy = (float)s.num("SY", 1); p.sz = (float)s.num("SZ", 1);
                            im.spr.push_back(p);
                        }
                    g_m.imgs.push_back(im);
                }
            g_status = "wczytano iso.json";
        } else g_status = "iso.json: nie umiem go przeczytac";
    } else g_status = "nowy iso.json (jeszcze nie zapisany)";
    if (g_m.tile <= 0) g_m.tile = 66;
    if (g_m.ratio <= 0) g_m.ratio = 0.5f;
    if (g_m.unitZ <= 0) g_m.unitZ = 36;
    /* the pictures of the folder: known ones keep their data, new ones come as single sprites, missing ones go */
    std::vector<std::string> files = list_dir(dir, false);
    for (const std::string& f : files) {
        bool known = false;
        for (Img& i : g_m.imgs) if (i.file == f) known = true;
        if (!known) { Img i; i.file = f; g_m.imgs.push_back(i); }
    }
    for (size_t i = g_m.imgs.size(); i-- > 0;)
        if (std::find(files.begin(), files.end(), g_m.imgs[i].file) == files.end()) g_m.imgs.erase(g_m.imgs.begin() + i);
    for (Img& i : g_m.imgs) {
        const char* why = nullptr;
        unsigned char* px = image_load_file((dir + "/" + i.file).c_str(), &i.w, &i.h, &why);
        if (px) {
            i.alpha.resize((size_t)i.w * i.h);
            for (size_t p = 0; p < i.alpha.size(); p++) i.alpha[p] = px[p * 4 + 3];
        }
        if (px && g_ren) {
            i.tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, i.w, i.h);
            if (i.tex) {
                SDL_UpdateTexture(i.tex, nullptr, px, i.w * 4);
                SDL_SetTextureBlendMode(i.tex, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(i.tex, SDL_ScaleModeNearest);
            }
        }
        if (px) image_free_pixels(px);
        if (i.cw <= 0 || i.cw > i.w) i.cw = std::max(1, i.w);
        if (i.ch <= 0 || i.ch > i.h) i.ch = std::max(1, i.h);
    }
}

void save() {
    std::string s = "{\n";
    s += "  \"Kafel\": " + num(g_m.tile) + ",\n  \"Proporcja\": " + num(g_m.ratio) + ",\n  \"Kat\": " + num(g_m.angle) +
         ",\n  \"JednostkaZ\": " + num(g_m.unitZ) + ",\n  \"Obrazy\": [";
    for (size_t i = 0; i < g_m.imgs.size(); i++) {
        Img& im = g_m.imgs[i];
        int n = cells(im);
        std::vector<Spr> v;
        for (const Spr& p : im.spr) if (p.cell < n) v.push_back(p);
        std::sort(v.begin(), v.end(), [](const Spr& a, const Spr& b) { return a.cell < b.cell; });
        im.spr = v;
        s += i ? ",\n" : "\n";
        s += "    {\n      \"Plik\": \"" + im.file + "\",\n      \"KomorkaSzer\": " + std::to_string(im.cw) +
             ",\n      \"KomorkaWys\": " + std::to_string(im.ch) + ",\n      \"Skala\": " + num(im.scale) + ",\n      \"Sprajty\": [";
        for (size_t k = 0; k < v.size(); k++) {
            const Spr& p = v[k];
            s += k ? ",\n" : "\n";
            s += "        {\n          \"Komorka\": " + std::to_string(p.cell) +
                 ",\n          \"KotwicaX\": " + num(p.ax) + ",\n          \"KotwicaY\": " + num(p.ay) +
                 ",\n          \"DX\": " + num(p.dx) + ",\n          \"DY\": " + num(p.dy) + ",\n          \"Z\": " + num(p.z) +
                 ",\n          \"SX\": " + num(p.sx) + ",\n          \"SY\": " + num(p.sy) + ",\n          \"SZ\": " + num(p.sz) +
                 "\n        }";
        }
        s += v.empty() ? "]\n    }" : "\n      ]\n    }";
    }
    s += g_m.imgs.empty() ? "]\n}\n" : "\n  ]\n}\n";
    FILE* f = fopen(json_path().c_str(), "wb");
    if (f) { fwrite(s.data(), 1, s.size(), f); fclose(f); g_dirty = false; g_status = "zapisano " + json_path(); }
    else g_status = "nie moge zapisac " + json_path();
}

/* ---------- does the picture fit in the box? ----------
 * Everything in base pixels of the game (the picture already times its Skala), relative to the anchor = the sprite's
 * point (x, y, 0). The box seen on the screen is the convex hull of its 8 corners; a seen pixel (its middle) outside
 * that hull is a pixel the sorting does not know about: there another object may cover it or be covered (flicker). */
struct P2 { float x, y; };

float cross(P2 o, P2 a, P2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }

std::vector<P2> hull(std::vector<P2> p) {       /* monotone chain */
    std::sort(p.begin(), p.end(), [](const P2& a, const P2& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    p.erase(std::unique(p.begin(), p.end(), [](const P2& a, const P2& b) { return a.x == b.x && a.y == b.y; }), p.end());
    if (p.size() < 3) return p;
    std::vector<P2> h(2 * p.size());
    size_t k = 0;
    for (size_t i = 0; i < p.size(); i++) {
        while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 0) k--;
        h[k++] = p[i];
    }
    for (size_t i = p.size() - 1, t = k + 1; i-- > 0;) {
        while (k >= t && cross(h[k - 2], h[k - 1], p[i]) <= 0) k--;
        h[k++] = p[i];
    }
    h.resize(k - 1);
    return h;
}

std::vector<P2> box_hull(const Spr& s) {
    std::vector<P2> c;
    for (int i = 0; i < 8; i++) {
        P2 q;
        iso_to_screen(g_iso, s.dx + ((i & 1) ? s.sx : 0), s.dy + ((i & 2) ? s.sy : 0), s.z + ((i & 4) ? s.sz : 0), &q.x, &q.y);
        c.push_back(q);
    }
    return hull(c);
}

/* how far p is outside the hull (0 = inside; 0.5 px of slack for rounding) */
float outside(const std::vector<P2>& h, P2 p) {
    float worst = 0;
    for (size_t i = 0; i < h.size(); i++) {
        P2 a = h[i], b = h[(i + 1) % h.size()];
        float len = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
        if (len < 1e-6f) continue;
        float d = -cross(a, b, p) / len - 0.5f;
        if (d > worst) worst = d;
    }
    return worst;
}

/* the seen pixels of cell k (their middles), in base px relative to the cell's top-left corner */
std::vector<P2> seen(const Img& im, int k) {
    std::vector<P2> v;
    if (im.alpha.empty()) return v;
    int c = cols(im), x0 = (k % c) * im.cw, y0 = (k / c) * im.ch;
    for (int j = 0; j < im.ch && y0 + j < im.h; j++)
        for (int i = 0; i < im.cw && x0 + i < im.w; i++)
            if (im.alpha[(size_t)(y0 + j) * im.w + x0 + i] > ALPHA_MIN) v.push_back({ (i + 0.5f) * im.scale, (j + 0.5f) * im.scale });
    return v;
}

/* the seen pixels of cell k outside the box of s; out = where (cell px), may be NULL */
int count_outside(const Img& im, int k, const Spr& s, std::vector<P2>* out) {
    std::vector<P2> h = box_hull(s);
    int n = 0;
    float ax = s.ax * im.scale, ay = s.ay * im.scale;
    for (const P2& p : seen(im, k))
        if (outside(h, { p.x - ax, p.y - ay }) > 0) { n++; if (out) out->push_back({ p.x / im.scale, p.y / im.scale }); }
    return n;
}

/* the counts for the grid of cells: computed again only when something they depend on changed */
struct Count { bool ok = false; Spr s; float scale, tile, ratio, angle, unitZ; int n; };
std::vector<std::vector<Count>> g_counts;      /* [picture][cell] */

int cached_outside(int img, int k, const Spr& s) {
    if ((int)g_counts.size() <= img) g_counts.resize(img + 1);
    std::vector<Count>& v = g_counts[img];
    if ((int)v.size() <= k) v.resize(k + 1);
    Count& c = v[k];
    const Img& im = g_m.imgs[img];
    if (!c.ok || memcmp(&c.s, &s, sizeof s) || c.scale != im.scale || c.tile != g_m.tile || c.ratio != g_m.ratio ||
        c.angle != g_m.angle || c.unitZ != g_m.unitZ) {
        c.ok = true; c.s = s; c.scale = im.scale; c.tile = g_m.tile; c.ratio = g_m.ratio; c.angle = g_m.angle; c.unitZ = g_m.unitZ;
        c.n = count_outside(im, k, s, nullptr);
    }
    return c.n;
}

/* Dopasuj: the smallest change that puts the whole picture into the box. The bottom of the box (Z) and the anchor X
 * stay; the anchor Y moves (the nearest place that works), the height grows or shrinks to just cover the picture,
 * and when no anchor is enough, the box gets longer in x or y (around its middle) - the way the picture sticks out.
 * Only the convex hull of the seen pixels is tested: if it is in the (convex) box, every pixel is. */
float excess(const std::vector<P2>& pic, const Spr& s, float ay, float S) {
    std::vector<P2> h = box_hull(s);
    float sum = 0;
    for (const P2& p : pic) sum += outside(h, { p.x - s.ax * S, p.y - ay * S });
    return sum;
}

/* the anchor Y nearest to s.ay with nothing outside (box made very tall); -1e9 = none */
float best_ay(const std::vector<P2>& pic, Spr s, float S, float* err) {
    s.sz = 1000;
    float best = -1e9f, bestErr = 1e30f;
    for (int d = 0; d <= 60; d++)
        for (int sg = -1; sg <= 1; sg += 2) {
            if (d == 0 && sg > 0) continue;
            float ay = s.ay + sg * d;
            float e = excess(pic, s, ay, S);
            if (e <= 0) { *err = 0; return ay; }
            if (e < bestErr) { bestErr = e; best = ay; }
        }
    *err = bestErr;
    (void)best;
    return -1e9f;
}

bool fit(Img& im, int k, Spr& s, std::string* what) {
    std::vector<P2> px = seen(im, k);
    if (px.empty()) { if (what) *what = "pusta komorka"; return false; }
    std::vector<P2> pic = hull(px);
    float S = im.scale, err;
    Spr t = s;
    float ay = best_ay(pic, t, S, &err);
    for (int step = 0; ay < -1e8f && step < 150; step++) {     /* longer in x or in y: whichever helps more */
        Spr gx = t, gy = t;
        gx.sx = r2(gx.sx + 0.02f); gx.dx = r2(gx.dx - 0.01f);
        gy.sy = r2(gy.sy + 0.02f); gy.dy = r2(gy.dy - 0.01f);
        float ex, ey;
        float ax_ = best_ay(pic, gx, S, &ex), ay_ = best_ay(pic, gy, S, &ey);
        if (ex <= ey) { t = gx; ay = ax_; } else { t = gy; ay = ay_; }
    }
    if (ay < -1e8f) { if (what) *what = "nie umiem dopasowac (obrazek bardzo duzy?)"; return false; }
    /* of the anchors that work, the one with the lowest box (a tie: the nearest to the old anchor) */
    auto lowest = [&](float a) {
        Spr q = t;
        q.sz = 1000;
        if (excess(pic, q, a, S) > 0) return 1e30f;
        float lo = 0, hi = 1000;
        for (int i = 0; i < 40; i++) {
            q.sz = (lo + hi) / 2;
            if (excess(pic, q, a, S) <= 0) hi = q.sz; else lo = q.sz;
        }
        return hi;
    };
    float bestH = 1e30f;
    for (int d = 0; d <= 60; d++)
        for (int sg = -1; sg <= 1; sg += 2) {
            if (d == 0 && sg > 0) continue;
            float a = s.ay + sg * d, hgt = lowest(a);
            if (hgt < bestH - 0.005f) { bestH = hgt; ay = a; }
        }
    t.ay = ay;
    t.sz = std::ceil(bestH * 100 - 0.001f) / 100;
    while (excess(pic, t, t.ay, S) > 0) t.sz = r2(t.sz + 0.01f);
    if (what) {
        char b[160];
        snprintf(b, sizeof b, "dopasowano: kotwica Y %s, pudelko %s x %s x %s", num(t.ay).c_str(), num(t.sx).c_str(), num(t.sy).c_str(), num(t.sz).c_str());
        *what = b;
    }
    s = t;
    g_dirty = true;
    return true;
}

/* ---------- drawing ---------- */
/* a point of the world (relative to the sprite's point (x, y, 0)) on the screen: origin = where the anchor is */
ImVec2 W(ImVec2 origin, float scale, float x, float y, float z) {
    float sx, sy;
    iso_to_screen(g_iso, x, y, z, &sx, &sy);
    return ImVec2(origin.x + sx * scale, origin.y + sy * scale);
}

void dashed(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float th) {
    float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
    int n = (int)(len / 8) + 1;
    for (int i = 0; i < n; i += 2) {
        float t0 = (float)i / n, t1 = (float)(i + 1) / n;
        dl->AddLine(ImVec2(a.x + dx * t0, a.y + dy * t0), ImVec2(a.x + dx * t1, a.y + dy * t1), c, th);
    }
}

/* cell k with its top-left corner at topLeft, `scale` screen px per cell px */
void draw_cell(ImDrawList* dl, const Img& im, int k, ImVec2 topLeft, float scale) {
    if (!im.tex) return;
    int c = cols(im);
    float u0 = (float)((k % c) * im.cw) / im.w, v0 = (float)((k / c) * im.ch) / im.h;
    float u1 = u0 + (float)im.cw / im.w, v1 = v0 + (float)im.ch / im.h;
    dl->AddImage((ImTextureID)(intptr_t)im.tex, topLeft, ImVec2(topLeft.x + im.cw * scale, topLeft.y + im.ch * scale),
                 ImVec2(u0, v0), ImVec2(u1, v1));
}

/* the handles: 0 anchor, 1 move (middle of the bottom), 2 size x, 3 size y, 4 height (top), 5 bottom (top stays) */
ImU32 HANDLE_COL[6] = { IM_COL32(255, 60, 60, 255), IM_COL32(255, 255, 255, 255), IM_COL32(255, 160, 40, 255),
                        IM_COL32(80, 200, 255, 255), IM_COL32(120, 255, 120, 255), IM_COL32(200, 120, 255, 255) };

void handles(const Spr& s, ImVec2 o, float sc, ImVec2* h) {
    h[0] = W(o, sc, 0, 0, 0);
    h[1] = W(o, sc, s.dx + s.sx / 2, s.dy + s.sy / 2, s.z);
    h[2] = W(o, sc, s.dx + s.sx, s.dy + s.sy / 2, s.z);
    h[3] = W(o, sc, s.dx + s.sx / 2, s.dy + s.sy, s.z);
    h[4] = W(o, sc, s.dx + s.sx / 2, s.dy + s.sy / 2, s.z + s.sz);
    h[5] = W(o, sc, s.dx, s.dy, s.z);
}

/* a mouse move (screen px) as a change along the screen direction dir (screen px for one unit) */
float along(ImVec2 d, ImVec2 dir) {
    float l2 = dir.x * dir.x + dir.y * dir.y;
    return l2 > 1e-6f ? (d.x * dir.x + d.y * dir.y) / l2 : 0;
}

/* the big view: the cell (times its Skala), the tile, the box with handles, the pixels outside the box in red */
void canvas(Img& im, Spr& s, ImVec2 size) {
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("plotno", size, ImGuiButtonFlags_MouseButtonLeft);
    bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    dl->PushClipRect(p0, p1, true);
    dl->AddRectFilled(p0, p1, IM_COL32(34, 37, 44, 255));
    float S = im.scale, cwS = im.cw * S, chS = im.ch * S;      /* the cell in base px */
    if (g_fit) { g_scale = std::max(0.25f, std::min((size.x - 40) / cwS, (size.y - 40) / chS)); g_panX = g_panY = 0; g_fit = false; }
    float ps = g_scale * S;                                     /* screen px per cell px */
    ImVec2 tl(p0.x + size.x / 2 + g_panX - cwS * g_scale / 2, p0.y + size.y / 2 + g_panY - chS * g_scale / 2);
    dl->AddRectFilled(tl, ImVec2(tl.x + im.cw * ps, tl.y + im.ch * ps), IM_COL32(70, 76, 88, 255));
    draw_cell(dl, im, g_cell, tl, ps);
    dl->AddRect(tl, ImVec2(tl.x + im.cw * ps, tl.y + im.ch * ps), IM_COL32(140, 140, 140, 255));
    /* the pixels outside the box */
    std::vector<P2> out;
    count_outside(im, g_cell, s, &out);
    float q = std::max(1.0f, ps);
    for (const P2& p : out)
        dl->AddRectFilled(ImVec2(tl.x + p.x * ps - q / 2, tl.y + p.y * ps - q / 2), ImVec2(tl.x + p.x * ps + q / 2, tl.y + p.y * ps + q / 2),
                          IM_COL32(255, 40, 40, 200));
    ImVec2 o(tl.x + s.ax * ps, tl.y + s.ay * ps);
    /* the tile (x, y) at height 0 */
    ImVec2 k0 = W(o, g_scale, 0, 0, 0), k1 = W(o, g_scale, 1, 0, 0), k2 = W(o, g_scale, 1, 1, 0), k3 = W(o, g_scale, 0, 1, 0);
    dl->AddQuadFilled(k0, k1, k2, k3, IM_COL32(0, 255, 255, 40));
    dl->AddQuad(k0, k1, k2, k3, IM_COL32(0, 255, 255, 200), 1.5f);
    /* the box; the back bottom corner (highest on the screen) has its edges hidden: dashed */
    ImVec2 r[8];
    for (int i = 0; i < 8; i++)
        r[i] = W(o, g_scale, s.dx + ((i & 1) ? s.sx : 0), s.dy + ((i & 2) ? s.sy : 0), s.z + ((i & 4) ? s.sz : 0));
    int back = 0;
    for (int i = 1; i < 4; i++) if (r[i].y < r[back].y) back = i;
    static const int E[24] = { 0, 1, 0, 2, 0, 4, 1, 3, 1, 5, 2, 3, 2, 6, 3, 7, 4, 5, 4, 6, 5, 7, 6, 7 };
    for (int i = 0; i < 24; i += 2) {
        if (E[i] == back || E[i + 1] == back) dashed(dl, r[E[i]], r[E[i + 1]], IM_COL32(255, 150, 40, 230), 2);
        else dl->AddLine(r[E[i]], r[E[i + 1]], IM_COL32(255, 235, 0, 255), 3);
    }
    /* handles: big, for a finger */
    ImVec2 h[6];
    handles(s, o, g_scale, h);
    float hr = ImGui::GetFontSize() * 0.75f;
    ImGuiIO& io = ImGui::GetIO();
    int over = -1;
    if (hovered || active) {
        float best = hr * 2.6f * hr * 2.6f;
        for (int i = 5; i >= 0; i--) {
            if (i == 1) continue;
            float dx = io.MousePos.x - h[i].x, dy = io.MousePos.y - h[i].y;
            if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; over = i; }
        }
    }
    if (ImGui::IsItemActivated()) { g_drag = over >= 0 ? over : 6; g_dragStart = s; g_dragFrom = io.MousePos; }
    if (active && g_drag >= 0) {
        ImVec2 d(io.MousePos.x - g_dragFrom.x, io.MousePos.y - g_dragFrom.y);
        ImVec2 ox = ImVec2(W(o, g_scale, 1, 0, 0).x - k0.x, W(o, g_scale, 1, 0, 0).y - k0.y);
        ImVec2 oy = ImVec2(W(o, g_scale, 0, 1, 0).x - k0.x, W(o, g_scale, 0, 1, 0).y - k0.y);
        float zpx = g_m.unitZ * g_scale;    /* screen px of one unit up */
        const Spr& a = g_dragStart;
        switch (g_drag) {
            case 0: s.ax = std::round(a.ax + d.x / ps); s.ay = std::round(a.ay + d.y / ps); break;
            case 1: {   /* in the floor's plane: solve d = u * ox + v * oy */
                float det = ox.x * oy.y - ox.y * oy.x;
                if (std::fabs(det) > 1e-6f) {
                    float u = (d.x * oy.y - d.y * oy.x) / det, v = (ox.x * d.y - ox.y * d.x) / det;
                    s.dx = r2(a.dx + u); s.dy = r2(a.dy + v);
                }
            } break;
            case 2: s.sx = std::max(0.0f, r2(a.sx + along(d, ox))); break;
            case 3: s.sy = std::max(0.0f, r2(a.sy + along(d, oy))); break;
            case 4: s.sz = std::max(0.0f, r2(a.sz - d.y / zpx)); break;
            case 5: { float top = a.z + a.sz; s.z = std::min(top, r2(a.z - d.y / zpx)); s.sz = r2(top - s.z); } break;
            case 6: g_panX += io.MouseDelta.x; g_panY += io.MouseDelta.y; break;   /* empty place: the view moves */
        }
        if (g_drag <= 5) g_dirty = true;
    }
    if (!active) g_drag = -1;
    for (int i = 0; i < 6; i++) {
        if (i == 1) continue;           /* moving the box: Liczby -> DX / DY (a handle there would cover the anchor) */
        bool lit = i == over || i == g_drag;
        if (i == 0) {
            float l = hr * 1.3f;
            dl->AddLine(ImVec2(h[0].x - l, h[0].y), ImVec2(h[0].x + l, h[0].y), HANDLE_COL[0], lit ? 4.0f : 2.5f);
            dl->AddLine(ImVec2(h[0].x, h[0].y - l), ImVec2(h[0].x, h[0].y + l), HANDLE_COL[0], lit ? 4.0f : 2.5f);
            dl->AddCircle(h[0], hr, HANDLE_COL[0], 24, 2.5f);
        } else {
            dl->AddCircleFilled(h[i], lit ? hr * 1.25f : hr, HANDLE_COL[i] & 0xD0FFFFFF, 24);
            dl->AddCircle(h[i], lit ? hr * 1.25f : hr, IM_COL32(0, 0, 0, 200), 24, 2);
        }
    }
    /* the mouse wheel zooms (PC) */
    if (hovered && io.MouseWheel != 0) g_scale = std::max(0.25f, std::min(16.0f, g_scale * (io.MouseWheel > 0 ? 1.15f : 1 / 1.15f)));
    dl->PopClipRect();
}

/* the same sprite on 3 x 3 tiles in the whole view, the farthest (highest on the screen) first */
void preview(Img& im, const Spr& s, ImVec2 size) {
    ImVec2 p0 = ImGui::GetCursorScreenPos(), p1(p0.x + size.x, p0.y + size.y);
    ImGui::Dummy(size);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p0, p1, true);
    dl->AddRectFilled(p0, p1, IM_COL32(24, 24, 30, 255));
    float S = im.scale;
    ImVec2 a = W(ImVec2(0, 0), 1, 0, 3, 0), b = W(ImVec2(0, 0), 1, 3, 0, 0), c0 = W(ImVec2(0, 0), 1, 0, 0, 0), c3 = W(ImVec2(0, 0), 1, 3, 3, 0);
    float worldW = std::fabs(b.x - a.x) + im.cw * S, worldH = std::fabs(c0.y - c3.y) + im.ch * S;
    float ps = std::min(3.0f, std::min((size.x - 20) / worldW, (size.y - 20) / worldH));
    ImVec2 mid = W(ImVec2(0, 0), ps, 1.5f, 1.5f, 0);
    ImVec2 org(p0.x + size.x / 2 - mid.x, p0.y + size.y / 2 - mid.y + im.ch * S * ps * 0.25f);
    std::vector<std::pair<float, ImVec2>> v;
    for (int x = 0; x < 3; x++) for (int y = 0; y < 3; y++) v.push_back({ W(org, ps, x + 0.5f, y + 0.5f, 0).y, W(org, ps, (float)x, (float)y, 0) });
    std::sort(v.begin(), v.end(), [](const std::pair<float, ImVec2>& l, const std::pair<float, ImVec2>& r) { return l.first < r.first; });
    for (auto& e : v) draw_cell(dl, im, g_cell, ImVec2(e.second.x - s.ax * S * ps, e.second.y - s.ay * S * ps), S * ps);
    dl->PopClipRect();
}

/* a number field: drag (a finger: slowly), - / +, and typing (the system keyboard on the Switch) */
bool field(const char* label, float* v, float step, float speed, int (*askText)(const char*, char*, int), float mn = -1e9f, float mx = 1e9f) {
    bool ch = false;
    float fs = ImGui::GetFontSize(), bw = fs * 1.9f, bh = ImGui::GetFrameHeight() * 1.25f;
    ImGui::PushID(label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    if (ImGui::Button("-", ImVec2(bw, bh))) { *v = std::max(mn, r2(*v - step)); ch = true; }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-(bw + (askText ? bw : 0) + ImGui::GetStyle().ItemSpacing.x * (askText ? 2 : 1)));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, (bh - fs) / 2));
    if (ImGui::DragFloat("##v", v, speed, mn, mx, step >= 1 ? "%.0f" : "%.2f")) { *v = step >= 1 ? std::round(*v) : r2(*v); ch = true; }
    ImGui::PopStyleVar();
    ImGui::SameLine();
    if (ImGui::Button("+", ImVec2(bw, bh))) { *v = std::min(mx, r2(*v + step)); ch = true; }
    if (askText) {
        ImGui::SameLine();
        if (ImGui::Button("123", ImVec2(bw, bh))) {
            char t[64]; snprintf(t, sizeof t, "%s", num(*v).c_str());
            if (askText(label, t, sizeof t)) {
                for (char* c = t; *c; c++) if (*c == ',') *c = '.';
                char* e; double d = strtod(t, &e);
                if (e != t) { *v = std::max(mn, std::min(mx, (float)d)); ch = true; }
            }
        }
    }
    ImGui::PopID();
    if (ch) g_dirty = true;
    return ch;
}

void next_cell(int d) {
    if (g_m.imgs.empty()) return;
    int n = (int)g_m.imgs.size();
    if (d < 0) {
        if (g_cell > 0) g_cell--;
        else { g_img = (g_img + n - 1) % n; g_cell = cells(g_m.imgs[g_img]) - 1; g_fit = true; }
    } else {
        if (g_cell < cells(g_m.imgs[g_img]) - 1) g_cell++;
        else { g_img = (g_img + 1) % n; g_cell = 0; g_fit = true; }
    }
}

/* Komorki: the folder, the pictures and the cells as big tiles with what is outside their boxes */
void cells_ui(int (*askText)(const char*, char*, int)) {
    float fs = ImGui::GetFontSize(), big = ImGui::GetFrameHeight() * 1.4f;
    ImGui::BeginChild("iso_komorki", ImVec2(0, 0));
    touch_scroll();
    if (g_dirs.size() > 1) {
        std::string shown = g_dir.size() > g_appDir.size() && !g_dir.compare(0, g_appDir.size(), g_appDir) ? g_dir.substr(g_appDir.size() + 1) : g_dir;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("folder:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##folder", shown.c_str())) {
            for (const std::string& d : g_dirs) {
                std::string n = d.size() > g_appDir.size() ? d.substr(g_appDir.size() + 1) : "(glowny)";
                if (ImGui::Selectable(n.c_str(), d == g_dir, 0, ImVec2(0, big))) { if (g_dirty) save(); load(d); g_counts.clear(); g_mode = M_CELLS; }
            }
            ImGui::EndCombo();
        }
    }
    if (g_m.imgs.size() > 1)
        for (int i = 0; i < (int)g_m.imgs.size(); i++) {
            const Img& im = g_m.imgs[i];
            std::string l = im.file + (cells(im) > 1 ? "  (" + std::to_string(cells(im)) + ")" : "");
            if (i) ImGui::SameLine();
            if (ImGui::Selectable(l.c_str(), i == g_img, 0, ImVec2(ImGui::CalcTextSize(l.c_str()).x + fs, big))) { g_img = i; g_cell = 0; g_fit = true; }
        }
    if (g_m.imgs.empty()) { ImGui::TextWrapped("Brak obrazkow *.png w tym folderze. Wybierz inny folder albo skopiuj tu grafiki."); ImGui::EndChild(); return; }
    Img& im = g_m.imgs[g_img];
    float bw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 2) / 3;
    if (ImGui::Button("Dopasuj wszystkie", ImVec2(bw, big))) {
        int ok = 0, n = cells(im);
        for (int k = 0; k < n; k++) if (fit(im, k, data(im, k), nullptr)) ok++;
        g_status = "dopasowano " + std::to_string(ok) + " z " + std::to_string(n) + " komorek";
    }
    ImGui::SameLine();
    float S = im.scale;
    ImGui::SetNextItemWidth(bw);
    ImGui::BeginGroup();
    if (field("Skala obrazka", &S, 0.05f, 0.005f, askText, 0.05f, 16)) { im.scale = S; g_fit = true; }
    ImGui::EndGroup();
    ImGui::TextDisabled("zielona kropka = caly obrazek w pudelku, czerwona liczba = tyle pikseli poza nim (te moga migac)");
    float tw = fs * 4.6f, wAvail = ImGui::GetContentRegionAvail().x;
    int perRow = std::max(1, (int)(wAvail / (tw + 6)));
    for (int k = 0; k < cells(im); k++) {
        if (k % perRow) ImGui::SameLine(0, 6);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushID(k);
        if (ImGui::InvisibleButton("k", ImVec2(tw, tw))) { g_cell = k; g_mode = M_BOX; g_fit = true; }
        ImGui::PopID();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + tw, p.y + tw), k == g_cell ? IM_COL32(60, 90, 140, 255) : IM_COL32(45, 48, 56, 255), 4);
        float sc = std::min(tw / im.cw, tw / im.ch);
        draw_cell(dl, im, k, ImVec2(p.x + (tw - im.cw * sc) / 2, p.y + (tw - im.ch * sc) / 2), sc);
        if (const Spr* s = find_spr(im, k)) {
            int n = cached_outside(g_img, k, *s);
            if (n == 0) dl->AddCircleFilled(ImVec2(p.x + tw - 9, p.y + 9), 6, IM_COL32(90, 230, 90, 255));
            else {
                char b[16]; snprintf(b, sizeof b, "%d", n);
                ImVec2 ts = ImGui::CalcTextSize(b);
                dl->AddRectFilled(ImVec2(p.x + tw - ts.x - 8, p.y + 2), ImVec2(p.x + tw - 2, p.y + ts.y + 4), IM_COL32(200, 30, 30, 230), 4);
                dl->AddText(ImVec2(p.x + tw - ts.x - 5, p.y + 3), IM_COL32(255, 255, 255, 255), b);
            }
        }
        char nb[8]; snprintf(nb, sizeof nb, "%d", k);
        dl->AddText(ImVec2(p.x + 4, p.y + tw - fs - 2), IM_COL32(200, 200, 200, 200), nb);
    }
    ImGui::EndChild();
}

/* Liczby: everything as numbers, in two columns */
void numbers_ui(Img& im, int (*askText)(const char*, char*, int)) {
    float big = ImGui::GetFrameHeight() * 1.3f;
    ImGui::BeginChild("iso_liczby", ImVec2(0, 0));
    touch_scroll();
    if (ImGui::BeginTable("liczby", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextColumn();
        Spr& t = data(im, g_cell);
        float hw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
        if (ImGui::Button("Kopiuj", ImVec2(hw, big))) { g_clip = t; g_hasClip = true; g_status = "skopiowano pudelko"; }
        ImGui::SameLine();
        ImGui::BeginDisabled(!g_hasClip);
        if (ImGui::Button("Wklej", ImVec2(hw, big))) { int c = t.cell; t = g_clip; t.cell = c; g_dirty = true; }
        if (cells(im) > 1 && ImGui::Button("Wklej do konca rzedu", ImVec2(-1, big))) {
            int c = cols(im), end = std::min((g_cell / c + 1) * c, cells(im));
            for (int k = g_cell; k < end; k++) { Spr& d = data(im, k); d = g_clip; d.cell = k; }
            g_dirty = true;
            g_status = "wklejono do komorek " + std::to_string(g_cell) + ".." + std::to_string(end - 1);
        }
        ImGui::EndDisabled();
        Spr& u = data(im, g_cell);      /* again: the pastes may have grown the list */
        ImGui::SeparatorText("kotwica (px obrazka)");
        field("Kotwica X", &u.ax, 1, 0.2f, askText);
        field("Kotwica Y", &u.ay, 1, 0.2f, askText);
        ImGui::SeparatorText("obrazek");
        if (field("Skala obrazka", &im.scale, 0.05f, 0.005f, askText, 0.05f, 16)) g_fit = true;
        float cw = (float)im.cw, ch = (float)im.ch;
        if (field("Komorka szer. (px)", &cw, 1, 0.3f, askText, 8, (float)im.w)) { im.cw = (int)cw; g_cell = 0; g_fit = true; g_counts.clear(); }
        if (field("Komorka wys. (px)", &ch, 1, 0.3f, askText, 8, (float)im.h)) { im.ch = (int)ch; g_cell = 0; g_fit = true; g_counts.clear(); }
        ImGui::TextDisabled("komorka rowna obrazkowi = jeden sprajt");
        ImGui::TableNextColumn();
        Spr& w = data(im, g_cell);
        ImGui::SeparatorText("pudelko (kafelki)");
        field("Przesuniecie X (DX)", &w.dx, 0.05f, 0.005f, askText);
        field("Przesuniecie Y (DY)", &w.dy, 0.05f, 0.005f, askText);
        field("Dol (Z)", &w.z, 0.05f, 0.005f, askText);
        field("Rozmiar X (SX)", &w.sx, 0.05f, 0.005f, askText, 0);
        field("Rozmiar Y (SY)", &w.sy, 0.05f, 0.005f, askText, 0);
        field("Wysokosc (SZ)", &w.sz, 0.05f, 0.005f, askText, 0);
        ImGui::SeparatorText("rzut (caly folder)");
        field("Kafel (px)", &g_m.tile, 1, 0.2f, askText, 2, 1000);
        field("Proporcja", &g_m.ratio, 0.01f, 0.002f, askText, 0.05f, 1);
        field("Kat (stopnie)", &g_m.angle, 0.5f, 0.1f, askText, 1, 89);
        field("Jednostka Z (px)", &g_m.unitZ, 1, 0.2f, askText, 1, 1000);
        ImGui::TextWrapped("Niebieski romb ma lezec na narysowanym kafelku.");
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

} // namespace

void iso_editor_init(SDL_Renderer* ren) {
    g_ren = ren;
    if (!g_iso) g_iso = iso_new();
}

void iso_editor_open(const std::string& folder, const std::string& appDir) {
    g_appDir = appDir;
    g_dirs.clear();
    g_counts.clear();
    find_dirs(appDir, 0);
    std::string start = folder;
    if (list_dir(start, false).empty()) start = g_dirs.empty() ? appDir : g_dirs[0];
    load(start);
    /* for checks without a pad (screenshots): MS_STUDIO_ISO_CELL = the cell shown, MS_STUDIO_ISO_FIT = Dopasuj it,
       MS_STUDIO_ISO_MODE = komorki / liczby / podglad */
    if (const char* c = getenv("MS_STUDIO_ISO_CELL")) if (!g_m.imgs.empty()) g_cell = std::max(0, std::min(atoi(c), cells(g_m.imgs[0]) - 1));
    if (getenv("MS_STUDIO_ISO_FIT") && !g_m.imgs.empty()) {
        iso_setup(g_iso, g_m.tile, g_m.ratio, g_m.angle, g_m.unitZ);
        fit(g_m.imgs[g_img], g_cell, data(g_m.imgs[g_img], g_cell), &g_status);
    }
    if (const char* m = getenv("MS_STUDIO_ISO_MODE"))
        g_mode = !strcmp(m, "komorki") ? M_CELLS : !strcmp(m, "liczby") ? M_NUMBERS : !strcmp(m, "podglad") ? M_PREVIEW : M_BOX;
}

void iso_editor_pad(int dx, int dy) {
    (void)dy;
    if (dx) next_cell(dx);
}

bool iso_editor_ui(int (*askText)(const char* header, char* out, int cap)) {
    bool open = true;
    if (!g_iso) return false;
    iso_setup(g_iso, g_m.tile, g_m.ratio, g_m.angle, g_m.unitZ);
    float fs = ImGui::GetFontSize(), big = ImGui::GetFrameHeight() * 1.5f, sp = ImGui::GetStyle().ItemSpacing.x;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float stripW = fs * 8.5f;
    if (!g_m.imgs.empty() && g_cell >= cells(g_m.imgs[g_img])) g_cell = 0;

    /* left: the picture (or the cells / the numbers / the preview in its place) */
    ImGui::BeginChild("iso_obraz", ImVec2(avail.x - stripW - sp, avail.y));
    if (g_m.imgs.empty()) {
        if (g_mode == M_CELLS) cells_ui(askText);
        else ImGui::TextWrapped("Brak obrazkow *.png w tym folderze. Stuknij \"Komorki\" i wybierz inny folder.");
    } else {
        Img& im = g_m.imgs[g_img];
        auto B = [&](const char* l, float w) { bool r = ImGui::Button(l, ImVec2(w, big)); ImGui::SameLine(); return r; };
        if (B("<", fs * 2.6f)) next_cell(-1);
        if (B(">", fs * 2.6f)) next_cell(1);
        ImGui::BeginGroup();
        ImGui::Text("komorka %d / %d", g_cell, cells(im) - 1);
        ImGui::TextDisabled("%s", im.file.c_str());
        ImGui::EndGroup();
        if (g_mode == M_BOX) {
            float zw = fs * 2.6f;
            ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - (zw * 3 + sp * 2));
            if (B("-", zw)) g_scale = std::max(0.25f, g_scale / 1.25f);
            if (B("+", zw)) g_scale = std::min(16.0f, g_scale * 1.25f);
            if (B("[ ]", zw)) g_fit = true;
        }
        ImGui::NewLine();
        ImVec2 area = ImGui::GetContentRegionAvail();
        switch (g_mode) {
            case M_BOX: canvas(im, data(im, g_cell), area); break;
            case M_CELLS: cells_ui(askText); break;
            case M_NUMBERS: numbers_ui(im, askText); break;
            case M_PREVIEW: preview(im, data(im, g_cell), area); break;
        }
    }
    ImGui::EndChild();
    ImGui::SameLine();

    /* right: a narrow strip of big buttons */
    ImGui::BeginChild("iso_pasek", ImVec2(0, avail.y), ImGuiChildFlags_Borders);
    bool any = !g_m.imgs.empty();
    if (any) {
        Img& im = g_m.imgs[g_img];
        Spr& s = data(im, g_cell);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.45f, 0.08f, 1));
        if (ImGui::Button("Dopasuj", ImVec2(-1, big * 1.2f))) { std::string w; fit(im, g_cell, s, &w); g_status = w; g_mode = M_BOX; }
        ImGui::PopStyleColor();
        int n = cached_outside(g_img, g_cell, s);
        ImGui::Spacing();
        if (n == 0) ImGui::TextColored(ImVec4(0.4f, 0.95f, 0.4f, 1), "w pudelku: OK");
        else {
            ImGui::TextColored(ImVec4(1, 0.35f, 0.35f, 1), "poza pudelkiem:");
            ImGui::TextColored(ImVec4(1, 0.35f, 0.35f, 1), "%d px", n);
        }
        ImGui::Spacing();
    }
    auto M = [&](const char* l, int mode) {
        bool on = g_mode == mode;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.56f, 1));
        if (ImGui::Button(l, ImVec2(-1, big))) g_mode = on ? M_BOX : mode;
        if (on) ImGui::PopStyleColor();
    };
    M("Komorki", M_CELLS);
    if (any) { M("Liczby", M_NUMBERS); M("Podglad 3x3", M_PREVIEW); }
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Button, g_dirty ? ImVec4(0.16f, 0.45f, 0.22f, 1) : ImGui::GetStyleColorVec4(ImGuiCol_Button));
    if (ImGui::Button(g_dirty ? "Zapisz *" : "Zapisz", ImVec2(-1, big))) save();
    ImGui::PopStyleColor();
    if (ImGui::Button("Zamknij", ImVec2(-1, big))) open = false;
    if (!g_status.empty()) { ImGui::Spacing(); ImGui::PushTextWrapPos(); ImGui::TextDisabled("%s", g_status.c_str()); ImGui::PopTextWrapPos(); }
    ImGui::EndChild();
    if (!open && g_dirty) save();
    return open;
}
