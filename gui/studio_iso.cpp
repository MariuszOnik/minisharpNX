/* MiniSharpNX Studio - the editor of isometric sprites' sorting boxes, see studio_iso.h. */
#include "studio_iso.h"
#include "touch.h"
#include <SDL.h>
#include "imgui.h"
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
    std::vector<Spr> spr;
    SDL_Texture* tex = nullptr;
    int w = 0, h = 0;
};
struct Meta { float tile = 66, ratio = 0.5f, angle = 45, unitZ = 36; std::vector<Img> imgs; };

SDL_Renderer* g_ren;
IsoSort* g_iso;                         /* only for the projection (iso_to_screen) */
std::string g_appDir, g_dir, g_status;
std::vector<std::string> g_dirs;        /* folders with pictures, for the list */
Meta g_m;
int g_img, g_cell;
bool g_dirty, g_preview = true, g_hasClip;
Spr g_clip;
float g_scale = 3, g_panX, g_panY;      /* the view: zoom and offset of the cell's middle from the canvas' middle */
bool g_fit = true;
int g_drag = -1;                        /* the handle being dragged */
Spr g_dragStart;
ImVec2 g_dragFrom;

/* ---------- a small JSON reader (objects, arrays, numbers, strings: enough for iso.json) ---------- */
struct JVal {
    int t = 0;                          /* 0 null, 1 number, 2 string, 3 array, 4 object, 5 bool */
    double n = 0; std::string s;
    std::vector<JVal> a;
    std::vector<std::pair<std::string, JVal>> o;
    const JVal* get(const char* k) const { for (auto& p : o) if (p.first == k) return &p.second; return nullptr; }
    double num(const char* k, double def) const { const JVal* v = get(k); return v && v->t == 1 ? v->n : def; }
};
struct JParse {
    const char* p;
    void ws() { while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; }
    bool str(std::string& out) {
        if (*p != '"') return false;
        p++;
        while (*p && *p != '"') {
            if (*p == '\\' && p[1]) { p++; out += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p; p++; }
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

void free_textures() {
    for (Img& i : g_m.imgs) if (i.tex) SDL_DestroyTexture(i.tex);
    g_m.imgs.clear();
}

int cols(const Img& i) { return std::max(1, i.w / std::max(1, i.cw)); }
int cells(const Img& i) { return cols(i) * std::max(1, i.h / std::max(1, i.ch)); }

/* the data of cell k; a new one gets a copy of the nearest earlier one or a tile's slab (as in IsoObrys) */
Spr& data(Img& im, int k) {
    for (Spr& s : im.spr) if (s.cell == k) return s;
    Spr n; const Spr* from = nullptr;
    for (const Spr& s : im.spr) if (s.cell < k && (!from || s.cell > from->cell)) from = &s;
    if (from) n = *from;
    else {
        n.ax = (float)(im.cw / 2); n.ay = std::round(im.ch * 0.73f);
        n.sx = n.sy = 1;
        n.sz = std::round((im.ch - n.ay) / g_m.unitZ * 100) / 100;
        n.z = -n.sz;
    }
    n.cell = k;
    im.spr.push_back(n);
    return im.spr.back();
}

void load(const std::string& dir) {
    free_textures();
    g_dir = dir; g_img = g_cell = 0; g_dirty = false; g_fit = true;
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
             ",\n      \"KomorkaWys\": " + std::to_string(im.ch) + ",\n      \"Sprajty\": [";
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

void draw_cell(ImDrawList* dl, const Img& im, int k, ImVec2 topLeft, float scale) {
    if (!im.tex) return;
    int c = cols(im);
    float u0 = (float)((k % c) * im.cw) / im.w, v0 = (float)((k / c) * im.ch) / im.h;
    float u1 = u0 + (float)im.cw / im.w, v1 = v0 + (float)im.ch / im.h;
    dl->AddImage((ImTextureID)(intptr_t)im.tex, topLeft, ImVec2(topLeft.x + im.cw * scale, topLeft.y + im.ch * scale),
                 ImVec2(u0, v0), ImVec2(u1, v1));
}

/* the handles: 0 anchor, 1 move (middle of the bottom), 2 size x, 3 size y, 4 height (top), 5 bottom (top stays) */
const char* HANDLE_TIP[6] = { "kotwica: przesuwa obrys wzgledem obrazka", "przesun pudelko (DX, DY)",
                              "rozmiar X", "rozmiar Y", "wysokosc (gora)", "dol (gora zostaje)" };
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

float r2(float v) { return std::round(v * 100) / 100; }

/* a mouse move (screen px) as a change along the screen direction dir (screen px for one unit) */
float along(ImVec2 d, ImVec2 dir) {
    float l2 = dir.x * dir.x + dir.y * dir.y;
    return l2 > 1e-6f ? (d.x * dir.x + d.y * dir.y) / l2 : 0;
}

void canvas(Img& im, Spr& s, ImVec2 size) {
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("plotno", size, ImGuiButtonFlags_MouseButtonLeft);
    bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    dl->PushClipRect(p0, p1, true);
    dl->AddRectFilled(p0, p1, IM_COL32(34, 37, 44, 255));
    float viewW = g_preview ? size.x * 0.64f : size.x;     /* the preview takes the strip on the right */
    if (g_fit) { g_scale = std::max(0.25f, std::min((viewW - 40) / im.cw, (size.y - 40) / im.ch)); g_panX = g_panY = 0; g_fit = false; }
    ImVec2 tl(p0.x + viewW / 2 + g_panX - im.cw * g_scale / 2, p0.y + size.y / 2 + g_panY - im.ch * g_scale / 2);
    dl->AddRectFilled(tl, ImVec2(tl.x + im.cw * g_scale, tl.y + im.ch * g_scale), IM_COL32(70, 76, 88, 255));
    draw_cell(dl, im, g_cell, tl, g_scale);
    dl->AddRect(tl, ImVec2(tl.x + im.cw * g_scale, tl.y + im.ch * g_scale), IM_COL32(140, 140, 140, 255));
    ImVec2 o(tl.x + s.ax * g_scale, tl.y + s.ay * g_scale);
    /* the tile (x, y) at height 0 */
    ImVec2 k0 = W(o, g_scale, 0, 0, 0), k1 = W(o, g_scale, 1, 0, 0), k2 = W(o, g_scale, 1, 1, 0), k3 = W(o, g_scale, 0, 1, 0);
    dl->AddQuadFilled(k0, k1, k2, k3, IM_COL32(0, 255, 255, 50));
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
    /* handles */
    ImVec2 h[6];
    handles(s, o, g_scale, h);
    float hr = 13;
    ImGuiIO& io = ImGui::GetIO();
    int over = -1;
    if (hovered || active) {
        float best = 30 * 30;               /* a finger: a generous radius */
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
            case 0: s.ax = std::round(a.ax + d.x / g_scale); s.ay = std::round(a.ay + d.y / g_scale); break;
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
        if (i == 1) continue;           /* moving the box: the DX / DY fields (a handle there would cover the anchor) */
        bool lit = i == over || i == g_drag;
        if (i == 0) {
            dl->AddLine(ImVec2(h[0].x - 16, h[0].y), ImVec2(h[0].x + 16, h[0].y), HANDLE_COL[0], lit ? 4.0f : 2.5f);
            dl->AddLine(ImVec2(h[0].x, h[0].y - 16), ImVec2(h[0].x, h[0].y + 16), HANDLE_COL[0], lit ? 4.0f : 2.5f);
            dl->AddCircle(h[0], hr, HANDLE_COL[0], 20, 2);
        } else {
            dl->AddCircleFilled(h[i], lit ? hr + 3 : hr, HANDLE_COL[i] & 0xD0FFFFFF, 20);
            dl->AddCircle(h[i], lit ? hr + 3 : hr, IM_COL32(0, 0, 0, 200), 20, 2);
        }
    }
    if (over >= 0 && g_drag < 0) ImGui::SetTooltip("%s", HANDLE_TIP[over]);
    /* the preview: the same sprite on 3 x 3 tiles, the farthest (highest on the screen) first */
    if (g_preview) {
        float pw = size.x - viewW;
        float ps = std::min(1.0f, std::min((pw - 16) / (im.cw * 2.6f), (size.y - 40) / (im.ch * 2.4f)));
        ImVec2 pa(p0.x + viewW, p0.y), pb(p1.x, p1.y);
        dl->AddRectFilled(pa, pb, IM_COL32(24, 24, 30, 235), 6);
        ImVec2 c((pa.x + pb.x) / 2, (pa.y + pb.y) / 2 + im.ch * ps * 0.2f);
        ImVec2 mid = W(ImVec2(0, 0), ps, 1.5f, 1.5f, 0);
        ImVec2 org(c.x - mid.x, c.y - mid.y);
        std::vector<std::pair<float, ImVec2>> v;
        for (int x = 0; x < 3; x++) for (int y = 0; y < 3; y++) v.push_back({ W(org, ps, x + 0.5f, y + 0.5f, 0).y, W(org, ps, (float)x, (float)y, 0) });
        std::sort(v.begin(), v.end(), [](const std::pair<float, ImVec2>& a, const std::pair<float, ImVec2>& b) { return a.first < b.first; });
        dl->PushClipRect(pa, pb, true);
        for (auto& e : v) draw_cell(dl, im, g_cell, ImVec2(e.second.x - s.ax * ps, e.second.y - s.ay * ps), ps);
        dl->PopClipRect();
        dl->AddText(ImVec2(pa.x + 8, pa.y + 4), IM_COL32(200, 200, 200, 255), "podglad 3x3");
    }
    /* the mouse wheel zooms (PC) */
    if (hovered && io.MouseWheel != 0) g_scale = std::max(0.25f, std::min(16.0f, g_scale * (io.MouseWheel > 0 ? 1.15f : 1 / 1.15f)));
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

} // namespace

void iso_editor_init(SDL_Renderer* ren) {
    g_ren = ren;
    if (!g_iso) g_iso = iso_new();
}

void iso_editor_open(const std::string& folder, const std::string& appDir) {
    g_appDir = appDir;
    g_dirs.clear();
    find_dirs(appDir, 0);
    std::string start = folder;
    if (list_dir(start, false).empty()) start = g_dirs.empty() ? appDir : g_dirs[0];
    load(start);
}

bool iso_editor_ui(int (*askText)(const char* header, char* out, int cap)) {
    bool open = true;
    if (!g_iso) return false;
    iso_setup(g_iso, g_m.tile, g_m.ratio, g_m.angle, g_m.unitZ);
    float fs = ImGui::GetFontSize(), big = ImGui::GetFrameHeight() * 1.3f;
    ImVec2 avail = ImGui::GetContentRegionAvail();

    /* left: folder, pictures, cells, the projection */
    ImGui::BeginChild("iso_lewa", ImVec2(fs * 13, avail.y), ImGuiChildFlags_Borders);
    touch_scroll();
    if (ImGui::Button("Zamknij", ImVec2(-1, big))) open = false;
    ImGui::TextDisabled("folder:");
    std::string shown = g_dir.size() > g_appDir.size() && !g_dir.compare(0, g_appDir.size(), g_appDir) ? g_dir.substr(g_appDir.size() + 1) : g_dir;
    if (ImGui::BeginCombo("##folder", shown.c_str())) {
        for (const std::string& d : g_dirs) {
            std::string n = d.size() > g_appDir.size() ? d.substr(g_appDir.size() + 1) : "(glowny)";
            if (ImGui::Selectable(n.c_str(), d == g_dir, 0, ImVec2(0, big))) {
                if (g_dirty) save();
                load(d);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SeparatorText("obrazki");
    for (int i = 0; i < (int)g_m.imgs.size(); i++) {
        const Img& im = g_m.imgs[i];
        std::string l = im.file + (cells(im) > 1 ? "  (" + std::to_string(cells(im)) + ")" : "");
        if (ImGui::Selectable(l.c_str(), i == g_img, 0, ImVec2(0, big * 0.8f))) { g_img = i; g_cell = 0; g_fit = true; }
    }
    if (g_m.imgs.empty()) ImGui::TextWrapped("Brak obrazkow *.png w tym folderze. Wybierz inny folder albo skopiuj tu grafiki.");
    if (!g_m.imgs.empty()) {
        Img& im = g_m.imgs[g_img];
        if (cells(im) > 1) {
            /* the cells of a sheet as small pictures: a tap chooses; a dot = has its own data */
            ImGui::SeparatorText("komorki");
            float tw = fs * 2.6f, wAvail = ImGui::GetContentRegionAvail().x;
            int perRow = std::max(1, (int)(wAvail / (tw + 4)));
            for (int k = 0; k < cells(im); k++) {
                if (k % perRow) ImGui::SameLine(0, 4);
                ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::PushID(k);
                if (ImGui::InvisibleButton("k", ImVec2(tw, tw))) { g_cell = k; }
                ImGui::PopID();
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(p, ImVec2(p.x + tw, p.y + tw), k == g_cell ? IM_COL32(60, 90, 140, 255) : IM_COL32(45, 48, 56, 255));
                float sc = std::min(tw / im.cw, tw / im.ch);
                draw_cell(dl, im, k, ImVec2(p.x + (tw - im.cw * sc) / 2, p.y + (tw - im.ch * sc) / 2), sc);
                bool has = false;
                for (const Spr& s : im.spr) if (s.cell == k) has = true;
                if (has) dl->AddCircleFilled(ImVec2(p.x + tw - 5, p.y + 5), 3.5f, IM_COL32(120, 255, 120, 255));
            }
        }
        ImGui::SeparatorText("siatka arkusza");
        float cw = (float)im.cw, ch = (float)im.ch;
        if (field("Komorka szer. (px)", &cw, 1, 0.3f, askText, 8, (float)im.w)) { im.cw = (int)cw; g_cell = 0; g_fit = true; }
        if (field("Komorka wys. (px)", &ch, 1, 0.3f, askText, 8, (float)im.h)) { im.ch = (int)ch; g_cell = 0; g_fit = true; }
        ImGui::TextDisabled("rowna obrazkowi = jeden sprajt");
    }
    ImGui::SeparatorText("rzut (caly folder)");
    field("Kafel (px)", &g_m.tile, 1, 0.2f, askText, 2, 1000);
    field("Proporcja", &g_m.ratio, 0.01f, 0.002f, askText, 0.05f, 1);
    field("Kat (stopnie)", &g_m.angle, 0.5f, 0.1f, askText, 1, 89);
    field("Jednostka Z (px)", &g_m.unitZ, 1, 0.2f, askText, 1, 1000);
    ImGui::TextWrapped("Niebieski romb ma lezec na narysowanym kafelku.");
    ImGui::EndChild();
    ImGui::SameLine();

    if (g_m.imgs.empty()) { ImGui::BeginChild("iso_puste", ImVec2(0, avail.y)); ImGui::EndChild(); return open; }
    Img& im = g_m.imgs[g_img];
    if (g_cell >= cells(im)) g_cell = 0;
    Spr& s = data(im, g_cell);

    /* the middle: the canvas; right: the sprite's numbers */
    float rightW = fs * 13;
    ImGui::BeginChild("iso_srodek", ImVec2(avail.x - fs * 13 - rightW - ImGui::GetStyle().ItemSpacing.x * 2, avail.y));
    float barH = big;
    auto B = [&](const char* l, float w = 0) { bool r = ImGui::Button(l, ImVec2(w, barH)); ImGui::SameLine(); return r; };
    if (B("<", fs * 2.2f)) { if (g_cell > 0) g_cell--; else { g_img = (g_img + (int)g_m.imgs.size() - 1) % (int)g_m.imgs.size(); g_cell = cells(g_m.imgs[g_img]) - 1; g_fit = true; } }
    if (B(">", fs * 2.2f)) { if (g_cell < cells(im) - 1) g_cell++; else { g_img = (g_img + 1) % (int)g_m.imgs.size(); g_cell = 0; g_fit = true; } }
    if (B(" - ")) g_scale = std::max(0.25f, g_scale / 1.25f);
    if (B(" + ")) g_scale = std::min(16.0f, g_scale * 1.25f);
    if (B("[ ]")) g_fit = true;
    if (B(g_preview ? "3x3: tak" : "3x3")) { g_preview = !g_preview; g_fit = true; }
    ImGui::NewLine();
    canvas(g_m.imgs[g_img], data(g_m.imgs[g_img], g_cell), ImGui::GetContentRegionAvail());
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("iso_prawa", ImVec2(0, avail.y), ImGuiChildFlags_Borders);
    touch_scroll();
    Spr& t = data(g_m.imgs[g_img], g_cell);
    ImGui::Text("%s", im.file.c_str());
    if (cells(im) > 1) ImGui::Text("komorka %d / %d  (kol. %d, rzad %d)", g_cell, cells(im) - 1, g_cell % cols(im), g_cell / cols(im));
    ImGui::PushStyleColor(ImGuiCol_Button, g_dirty ? ImVec4(0.16f, 0.45f, 0.22f, 1) : ImGui::GetStyleColorVec4(ImGuiCol_Button));
    if (ImGui::Button(g_dirty ? "Zapisz iso.json *" : "Zapisz iso.json", ImVec2(-1, big))) save();
    ImGui::PopStyleColor();
    float hw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    if (ImGui::Button("Kopiuj", ImVec2(hw, big))) { g_clip = t; g_hasClip = true; g_status = "skopiowano pudelko"; }
    ImGui::SameLine();
    ImGui::BeginDisabled(!g_hasClip);
    if (ImGui::Button("Wklej", ImVec2(hw, big))) { int c = t.cell; t = g_clip; t.cell = c; g_dirty = true; }
    if (cells(im) > 1 && ImGui::Button("Wklej do konca rzedu", ImVec2(-1, big))) {
        int c = cols(im), end = std::min((g_cell / c + 1) * c, cells(im));
        for (int k = g_cell; k < end; k++) { Spr& d = data(g_m.imgs[g_img], k); d = g_clip; d.cell = k; }
        g_dirty = true;
        g_status = "wklejono do komorek " + std::to_string(g_cell) + ".." + std::to_string(end - 1);
    }
    ImGui::EndDisabled();
    Spr& u = data(g_m.imgs[g_img], g_cell);    /* again: the pastes may have grown the list */
    ImGui::SeparatorText("kotwica (px obrazka)");
    field("Kotwica X", &u.ax, 1, 0.2f, askText);
    field("Kotwica Y", &u.ay, 1, 0.2f, askText);
    ImGui::SeparatorText("pudelko (kafelki)");
    field("Przesuniecie X (DX)", &u.dx, 0.05f, 0.005f, askText);
    field("Przesuniecie Y (DY)", &u.dy, 0.05f, 0.005f, askText);
    field("Dol (Z)", &u.z, 0.05f, 0.005f, askText);
    field("Rozmiar X (SX)", &u.sx, 0.05f, 0.005f, askText, 0);
    field("Rozmiar Y (SY)", &u.sy, 0.05f, 0.005f, askText, 0);
    field("Wysokosc (SZ)", &u.sz, 0.05f, 0.005f, askText, 0);
    ImGui::Separator();
    ImGui::TextWrapped("Uchwyty na obrazku: czerwony krzyz = kotwica, pomaranczowy / niebieski = rozmiar X / Y, "
                       "zielony = wysokosc, fioletowy = dol. Ciagniecie w pustym miejscu przesuwa widok, [ ] = dopasuj, "
                       "kolko myszy = zoom.");
    if (!g_status.empty()) ImGui::TextDisabled("%s", g_status.c_str());
    ImGui::EndChild();
    if (!open && g_dirty) save();
    return open;
}
