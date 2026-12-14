/* MiniSharpNX Studio - the asset browser, see studio_assets.h. */
#include "studio_assets.h"
#include "touch.h"
#include "padui.h"
#include <SDL.h>
#include "imgui.h"
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cctype>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif
extern "C" {
#include "image.h"
char* stbi_zlib_decode_noheader_malloc(const char* buffer, int len, int* outlen);   /* lib/image.c (stb_image) */
}

namespace {

/* ---------- files ---------- */
bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool exists(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; }
std::string lower(std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }
std::string ext_of(const std::string& n) { size_t d = n.find_last_of('.'); return d == std::string::npos ? "" : lower(n.substr(d)); }
std::string base_of(const std::string& n) {     /* "gui/cursor/use.zar" -> "use" */
    size_t s = n.find_last_of('/'); std::string b = s == std::string::npos ? n : n.substr(s + 1);
    size_t d = b.find_last_of('.'); return d == std::string::npos ? b : b.substr(0, d);
}
bool read_file(const std::string& p, std::vector<uint8_t>& out) {
    out.clear();
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return false;
    uint8_t b[65536]; size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) out.insert(out.end(), b, b + n);
    fclose(f);
    return true;
}
bool write_file(const std::string& p, const void* d, size_t n) {
    FILE* f = fopen(p.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}
void make_dirs(const std::string& p) {          /* mkdir -p */
    for (size_t i = 1; i <= p.size(); i++)
        if (i == p.size() || p[i] == '/') { std::string s = p.substr(0, i); if (!is_dir(s)) MKDIR(s.c_str()); }
}
uint32_t u16(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---------- an archive .bos / .zip (FT's are plain ZIP): the table of contents from its end ---------- */
struct ZipEnt { std::string name; uint32_t off = 0, csize = 0, usize = 0; int method = 0; };
struct Archive { std::string path; std::vector<uint8_t> data; std::vector<ZipEnt> ents; };

bool zip_open(const std::string& path, Archive& a, std::string* why) {
    a = Archive(); a.path = path;
    if (!read_file(path, a.data)) { *why = "nie czyta " + path; return false; }
    const std::vector<uint8_t>& d = a.data;
    if (d.size() < 22) { *why = "to nie archiwum ZIP"; return false; }
    size_t e = d.size() - 22, stop = d.size() > 65557 ? d.size() - 65557 : 0;
    while (e > stop && u32(&d[e]) != 0x06054b50) e--;
    if (u32(&d[e]) != 0x06054b50) { *why = "to nie archiwum ZIP (brak spisu)"; return false; }
    uint32_t count = u16(&d[e + 10]), at = u32(&d[e + 16]);
    for (uint32_t i = 0; i < count; i++) {
        if (at + 46 > d.size() || u32(&d[at]) != 0x02014b50) { *why = "zepsuty spis archiwum"; return false; }
        ZipEnt z;
        z.method = (int)u16(&d[at + 10]);
        z.csize = u32(&d[at + 20]); z.usize = u32(&d[at + 24]);
        uint32_t nl = u16(&d[at + 28]), el = u16(&d[at + 30]), cl = u16(&d[at + 32]);
        z.off = u32(&d[at + 42]);
        if (at + 46 + nl > d.size()) { *why = "zepsuty spis archiwum"; return false; }
        z.name.assign((const char*)&d[at + 46], nl);
        for (char& c : z.name) if (c == '\\') c = '/';
        if (!z.name.empty() && z.name.back() != '/') a.ents.push_back(z);
        at += 46 + nl + el + cl;
    }
    return true;
}
bool zip_read(const Archive& a, const ZipEnt& z, std::vector<uint8_t>& out, std::string* why) {
    const std::vector<uint8_t>& d = a.data;
    if (z.off + 30 > d.size() || u32(&d[z.off]) != 0x04034b50) { *why = "zepsuty plik w archiwum: " + z.name; return false; }
    size_t at = z.off + 30 + u16(&d[z.off + 26]) + u16(&d[z.off + 28]);
    if (at + z.csize > d.size()) { *why = "ucięte archiwum: " + z.name; return false; }
    if (z.method == 0) { out.assign(d.begin() + at, d.begin() + at + z.csize); return true; }
    if (z.method != 8) { *why = "nieznana kompresja " + std::to_string(z.method) + ": " + z.name; return false; }
    int n = 0;
    char* p = stbi_zlib_decode_noheader_malloc((const char*)&d[at], (int)z.csize, &n);
    if (!p) { *why = "nie rozpakowuje: " + z.name; return false; }
    out.assign((uint8_t*)p, (uint8_t*)p + n);
    free(p);
    return true;
}

/* ---------- a picture <zar> of Fallout Tactics (format: FreeFT, src/gfx/packed_texture.cpp; the same in
   sdk/examples/MapaFT/czytnik/FtMapa.cs): "<zar>\0", 2 bytes, width, height, own palette?, the palette (BGRx),
   the default color, then RLE - a command byte = count << 2 | kind (0 empty, 1 color, 2 color + alpha, 3 alpha) */
bool zar_decode(const std::vector<uint8_t>& d, std::vector<uint8_t>& px, int* w, int* h, std::string* why) {
    size_t at = 0;
    auto need = [&](size_t n) { return at + n <= d.size(); };
    if (d.size() < 17 || memcmp(d.data(), "<zar>\0", 6) != 0) { *why = "to nie obrazek <zar>"; return false; }
    at = 8;
    int W = (int)u32(&d[at]), H = (int)u32(&d[at + 4]); at += 8;
    if (W <= 0 || H <= 0 || W > 8192 || H > 8192) { *why = "dziwny rozmiar <zar>"; return false; }
    if (!d[at++]) { *why = "<zar> bez wlasnej palety (taki jest tylko w .spr)"; return false; }
    if (!need(4)) { *why = "uciety <zar>"; return false; }
    int pn = (int)u32(&d[at]); at += 4;
    if (pn < 0 || pn > 256 || !need((size_t)pn * 4 + 4)) { *why = "zla paleta <zar>"; return false; }
    uint8_t pal[256 * 3] = { 0 };
    for (int i = 0; i < pn; i++) { pal[i * 3] = d[at + 2]; pal[i * 3 + 1] = d[at + 1]; pal[i * 3 + 2] = d[at]; at += 4; }
    int def = d[at] & 255; at += 4;
    px.assign((size_t)W * H * 4, 0);
    int pos = 0, all = W * H;
    while (pos < all) {
        if (!need(1)) { *why = "uciety <zar>"; return false; }
        int cmd = d[at++], n = cmd >> 2, kind = cmd & 3;
        if (pos + n > all) { *why = "za duzo pikseli w <zar>"; return false; }
        if (kind != 0)
            for (int i = 0; i < n; i++) {
                int c = def, al = 255;
                if (kind != 3) { if (!need(1)) { *why = "uciety <zar>"; return false; } c = d[at++]; }
                if (kind != 1) { if (!need(1)) { *why = "uciety <zar>"; return false; } al = d[at++]; }
                uint8_t* o = &px[(size_t)(pos + i) * 4];
                o[0] = pal[c * 3]; o[1] = pal[c * 3 + 1]; o[2] = pal[c * 3 + 2]; o[3] = (uint8_t)al;
            }
        pos += n;
    }
    *w = W; *h = H;
    return true;
}

/* ---------- the place shown: a folder, or a folder inside an archive ---------- */
enum Kind { K_UP, K_DIR, K_ARCHIVE, K_IMAGE, K_OTHER };
struct Ent { std::string name; Kind kind; };

SDL_Renderer* g_ren;
std::string g_appDir, g_dir;            /* the folder on the disk / card */
Archive g_arc;                          /* open when g_arc.path is not empty */
std::string g_inner;                    /* the folder inside the archive: "" or "gui/cursor/" */
std::vector<Ent> g_ents;
int g_sel = -1;                         /* the entry shown */
bool g_scrollTo;                        /* the console list scrolls to it (after a pad move) */
std::string g_status;
std::map<std::string, std::pair<int, int>> g_cfgPoints;    /* "gui/cursor/use" -> the point from FT's cursors.cfg */

/* the picture shown */
std::vector<uint8_t> g_px;
int g_w, g_h;
SDL_Texture* g_tex;
bool g_hasPoint;
int g_px0, g_py0;                       /* the point (cursor's tip), in the picture's pixels */
std::string g_err;
float g_scale = 4;
bool g_fit = true;

/* export */
std::vector<std::string> g_projects;
int g_proj;

bool is_project(const std::string& p) { return exists(p + "/Program.cs"); }
void find_projects() {
    g_projects.clear();
    if (DIR* d = opendir(g_appDir.c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (!n.empty() && n[0] != '.' && n != "build" && is_dir(g_appDir + "/" + n) && is_project(g_appDir + "/" + n)) g_projects.push_back(n);
        }
        closedir(d);
    }
    std::sort(g_projects.begin(), g_projects.end());
    g_proj = 0;
    for (size_t i = 0; i < g_projects.size(); i++) if (g_projects[i] == "TestSkryptow") g_proj = (int)i;
}

Kind kind_of(const std::string& name) {
    std::string e = ext_of(name);
    if (e == ".zar" || e == ".png") return K_IMAGE;
    if (e == ".bos" || e == ".zip") return K_ARCHIVE;
    return K_OTHER;
}

void free_picture() {
    if (g_tex) SDL_DestroyTexture(g_tex);
    g_tex = nullptr; g_px.clear(); g_w = g_h = 0; g_err.clear(); g_hasPoint = false;
}

/* FT's gui/cursors.cfg: cursor_use = {Cursor("gui/cursor/use", Point(12,12) )}; -> the points of the cursors */
void read_cursor_cfg(const std::string& t) {
    size_t at = 0;
    while ((at = t.find("Cursor(\"", at)) != std::string::npos) {
        at += 8;
        size_t q = t.find('"', at);
        if (q == std::string::npos) break;
        std::string name = lower(t.substr(at, q - at));
        size_t p = t.find("Point(", q), nl = t.find('\n', q);
        if (p != std::string::npos && (nl == std::string::npos || p < nl)) {
            int x = 0, y = 0;
            if (sscanf(t.c_str() + p + 6, "%d , %d", &x, &y) == 2 || sscanf(t.c_str() + p + 6, "%d,%d", &x, &y) == 2)
                g_cfgPoints[name] = { x, y };
        }
        at = q;
    }
}

void list_place() {
    g_ents.clear();
    g_sel = -1;
    free_picture();
    std::vector<Ent> dirs, files;
    if (!g_arc.path.empty()) {
        g_ents.push_back({ "..", K_UP });
        std::map<std::string, bool> seen;
        for (const ZipEnt& z : g_arc.ents) {
            if (z.name.compare(0, g_inner.size(), g_inner) != 0) continue;
            std::string rest = z.name.substr(g_inner.size());
            size_t s = rest.find('/');
            if (s != std::string::npos) { std::string d = rest.substr(0, s); if (!seen[d]) { seen[d] = true; dirs.push_back({ d, K_DIR }); } }
            else files.push_back({ rest, kind_of(rest) });
        }
    } else {
        if (g_dir != g_appDir) g_ents.push_back({ "..", K_UP });
        if (DIR* d = opendir(g_dir.c_str())) {
            while (struct dirent* e = readdir(d)) {
                std::string n = e->d_name;
                if (n.empty() || n[0] == '.') continue;
                if (is_dir(g_dir + "/" + n)) dirs.push_back({ n, K_DIR });
                else files.push_back({ n, kind_of(n) });
            }
            closedir(d);
        }
    }
    auto by = [](const Ent& a, const Ent& b) { return lower(a.name) < lower(b.name); };
    std::sort(dirs.begin(), dirs.end(), by);
    std::sort(files.begin(), files.end(), by);
    for (const Ent& e : dirs) g_ents.push_back(e);
    for (const Ent& e : files) if (e.kind != K_OTHER) g_ents.push_back(e);     /* pictures and archives first */
    for (const Ent& e : files) if (e.kind == K_OTHER) g_ents.push_back(e);
}

std::string place_label() {
    std::string d = g_dir.size() > g_appDir.size() ? g_dir.substr(g_appDir.size() + 1) : std::string(".");
    if (!g_arc.path.empty()) d += " : " + g_arc.path.substr(g_arc.path.find_last_of('/') + 1) + (g_inner.empty() ? "" : " / " + g_inner);
    return d;
}
std::string source_of(const std::string& name) {      /* for the JSON: where the picture came from */
    std::string d = g_dir.size() > g_appDir.size() ? g_dir.substr(g_appDir.size() + 1) + "/" : std::string();
    if (!g_arc.path.empty()) return d + g_arc.path.substr(g_arc.path.find_last_of('/') + 1) + ":" + g_inner + name;
    return d + name;
}

/* the bytes of a picture of this place, decoded to RGBA */
bool decode(const std::string& name, std::vector<uint8_t>& px, int* w, int* h, std::string* why) {
    std::vector<uint8_t> bytes;
    if (!g_arc.path.empty()) {
        const ZipEnt* z = nullptr;
        for (const ZipEnt& e : g_arc.ents) if (e.name == g_inner + name) { z = &e; break; }
        if (!z || !zip_read(g_arc, *z, bytes, why)) { if (!z) *why = "nie ma " + name; return false; }
    } else if (ext_of(name) == ".png") {
        const char* wy = nullptr;
        unsigned char* p = image_load_file((g_dir + "/" + name).c_str(), w, h, &wy);
        if (!p) { *why = std::string("nie czyta PNG: ") + (wy ? wy : "?"); return false; }
        px.assign(p, p + (size_t)*w * *h * 4);
        image_free_pixels(p);
        return true;
    } else if (!read_file(g_dir + "/" + name, bytes)) { *why = "nie czyta " + name; return false; }
    if (ext_of(name) == ".zar") return zar_decode(bytes, px, w, h, why);
    /* a PNG inside an archive: via a temporary file would be clumsy; stb reads memory too, but not exported by image.h */
    *why = "PNG w archiwum jeszcze nie obslugiwany";
    return false;
}

/* the point a picture starts with: FT's cursors.cfg, else none */
bool cfg_point(const std::string& name, int* x, int* y) {
    std::string key = lower(g_inner + base_of(name));
    auto it = g_cfgPoints.find(key);
    if (it == g_cfgPoints.end()) return false;
    *x = it->second.first; *y = it->second.second;
    return true;
}

void show(int i) {
    free_picture();
    g_sel = i;
    if (i < 0 || i >= (int)g_ents.size() || g_ents[i].kind != K_IMAGE) return;
    if (!decode(g_ents[i].name, g_px, &g_w, &g_h, &g_err)) { g_px.clear(); return; }
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, g_w, g_h);
    if (g_tex) { SDL_UpdateTexture(g_tex, nullptr, g_px.data(), g_w * 4); SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_BLEND); }
    g_hasPoint = cfg_point(g_ents[i].name, &g_px0, &g_py0);
    g_fit = true;
}

void enter(int i) {
    const Ent e = g_ents[i];
    std::string why;
    if (e.kind == K_UP) {
        if (!g_arc.path.empty()) {
            if (g_inner.empty()) { g_arc = Archive(); g_cfgPoints.clear(); }
            else { std::string s = g_inner.substr(0, g_inner.size() - 1); size_t p = s.find_last_of('/'); g_inner = p == std::string::npos ? "" : s.substr(0, p + 1); }
        } else g_dir = g_dir.substr(0, g_dir.find_last_of('/'));
        list_place();
    } else if (e.kind == K_DIR) {
        if (!g_arc.path.empty()) g_inner += e.name + "/"; else g_dir += "/" + e.name;
        list_place();
    } else if (e.kind == K_ARCHIVE && g_arc.path.empty()) {
        g_status = "otwieram " + e.name + "...";
        if (!zip_open(g_dir + "/" + e.name, g_arc, &why)) { g_arc = Archive(); g_status = why; return; }
        g_inner = "";
        g_cfgPoints.clear();
        for (const ZipEnt& z : g_arc.ents)
            if (lower(z.name).size() >= 11 && lower(z.name).compare(lower(z.name).size() - 11, 11, "cursors.cfg") == 0) {
                std::vector<uint8_t> b;
                if (zip_read(g_arc, z, b, &why)) read_cursor_cfg(std::string(b.begin(), b.end()));
            }
        g_status = e.name + ": " + std::to_string(g_arc.ents.size()) + " plikow";
        if (!g_cfgPoints.empty()) g_status += ", punkty " + std::to_string(g_cfgPoints.size()) + " kursorow z cursors.cfg";
        list_place();
    } else if (e.kind == K_IMAGE) show(i);
}

/* ---------- export: <project>/zasoby/<the source folder>/<name>.png + .json ---------- */
std::string export_dir() {
    std::string src = !g_arc.path.empty() ? (g_inner.empty() ? base_of(g_arc.path) : base_of(g_inner.substr(0, g_inner.size() - 1)))
                                          : g_dir.substr(g_dir.find_last_of('/') + 1);
    return g_appDir + "/" + g_projects[g_proj] + "/zasoby/" + src;
}
bool export_one(const std::string& name, const std::vector<uint8_t>& px, int w, int h, bool hasPoint, int x, int y, std::string* why) {
    std::string dir = export_dir(), b = dir + "/" + base_of(name);
    make_dirs(dir);
    unsigned char* png = nullptr; size_t n = 0;
    if (!lib_png_encode(px.data(), w, h, &png, &n)) { *why = "brak pamieci na PNG"; return false; }
    bool ok = write_file(b + ".png", png, n);
    free(png);
    if (!ok) { *why = "nie zapisuje " + b + ".png"; return false; }
    std::string j = "{\"Zrodlo\":\"" + source_of(name) + "\",\"W\":" + std::to_string(w) + ",\"H\":" + std::to_string(h);
    if (hasPoint) j += ",\"Punkt\":{\"X\":" + std::to_string(x) + ",\"Y\":" + std::to_string(y) + "}";
    j += "}";
    if (!write_file(b + ".json", j.data(), j.size())) { *why = "nie zapisuje " + b + ".json"; return false; }
    return true;
}
void export_shown() {
    if (g_projects.empty() || g_sel < 0 || g_px.empty()) return;
    std::string why;
    if (export_one(g_ents[g_sel].name, g_px, g_w, g_h, g_hasPoint, g_px0, g_py0, &why))
        g_status = "zapisano " + export_dir().substr(g_appDir.size() + 1) + "/" + base_of(g_ents[g_sel].name) + ".png + .json";
    else g_status = why;
}
void export_folder() {
    if (g_projects.empty()) return;
    int ok = 0, bad = 0;
    std::string why, last;
    for (int i = 0; i < (int)g_ents.size(); i++) {
        if (g_ents[i].kind != K_IMAGE) continue;
        std::vector<uint8_t> px; int w = 0, h = 0, x = 0, y = 0;
        bool hp;
        if (i == g_sel && !g_px.empty()) { px = g_px; w = g_w; h = g_h; hp = g_hasPoint; x = g_px0; y = g_py0; }   /* the point set by hand */
        else {
            if (!decode(g_ents[i].name, px, &w, &h, &why)) { bad++; last = why; continue; }
            hp = cfg_point(g_ents[i].name, &x, &y);
        }
        if (export_one(g_ents[i].name, px, w, h, hp, x, y, &why)) ok++; else { bad++; last = why; }
    }
    g_status = "zapisano " + std::to_string(ok) + " obrazkow do " + export_dir().substr(g_appDir.size() + 1);
    if (bad) g_status += ", bledow " + std::to_string(bad) + " (" + last + ")";
}

/* ---------- drawing ---------- */
void next_image(int d) {
    if (g_ents.empty()) return;
    int n = (int)g_ents.size(), i = g_sel;
    for (int k = 0; k < n; k++) {
        i = ((i < 0 ? (d > 0 ? -1 : 0) : i) + d + n) % n;
        if (g_ents[i].kind == K_IMAGE) { show(i); return; }
    }
}

void canvas(ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("zasoby_plotno", ImVec2(std::max(size.x, 1.0f), std::max(size.y, 1.0f)));
    float cs = 12;                                      /* the checkerboard: where the picture is see-through */
    for (float y = 0; y < size.y; y += cs)
        for (float x = 0; x < size.x; x += cs) {
            bool odd = ((int)(x / cs) + (int)(y / cs)) & 1;
            dl->AddRectFilled(ImVec2(p0.x + x, p0.y + y), ImVec2(p0.x + std::min(x + cs, size.x), p0.y + std::min(y + cs, size.y)),
                              odd ? IM_COL32(70, 70, 78, 255) : IM_COL32(52, 52, 58, 255));
        }
    if (!g_tex) {
        const char* t = !g_err.empty() ? g_err.c_str() : "Wybierz obrazek z listy (.zar z Fallout Tactics albo .png).\nArchiwa .bos / .zip otwieraja sie jak foldery.";
        dl->AddText(ImVec2(p0.x + 12, p0.y + 12), g_err.empty() ? IM_COL32(200, 200, 200, 255) : IM_COL32(255, 110, 110, 255), t);
        return;
    }
    if (g_fit) {
        g_scale = std::floor(std::min((size.x - 20) / g_w, (size.y - 20) / g_h));
        g_scale = std::max(1.0f, std::min(g_scale, 12.0f));
        g_fit = false;
    }
    float w = g_w * g_scale, h = g_h * g_scale;
    ImVec2 a(std::floor(p0.x + (size.x - w) / 2), std::floor(p0.y + (size.y - h) / 2));
    dl->AddImage((ImTextureID)(intptr_t)g_tex, a, ImVec2(a.x + w, a.y + h));
    dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(a.x + w + 1, a.y + h + 1), IM_COL32(255, 255, 255, 60));
    /* a tap on the picture = its point */
    if (ImGui::IsItemActive() && !touch_scrolling()) {
        ImVec2 m = ImGui::GetIO().MousePos;
        int x = (int)std::floor((m.x - a.x) / g_scale), y = (int)std::floor((m.y - a.y) / g_scale);
        if (x >= 0 && y >= 0 && x < g_w && y < g_h) { g_px0 = x; g_py0 = y; g_hasPoint = true; }
    }
    if (g_hasPoint) {
        float cx = a.x + (g_px0 + 0.5f) * g_scale, cy = a.y + (g_py0 + 0.5f) * g_scale, r = std::max(6.0f, g_scale * 1.5f);
        ImU32 c = IM_COL32(255, 60, 60, 255);
        dl->AddLine(ImVec2(cx - r * 2, cy), ImVec2(cx - r * 0.5f, cy), c, 2);
        dl->AddLine(ImVec2(cx + r * 0.5f, cy), ImVec2(cx + r * 2, cy), c, 2);
        dl->AddLine(ImVec2(cx, cy - r * 2), ImVec2(cx, cy - r * 0.5f), c, 2);
        dl->AddLine(ImVec2(cx, cy + r * 0.5f), ImVec2(cx, cy + r * 2), c, 2);
        dl->AddRect(ImVec2(cx - g_scale / 2, cy - g_scale / 2), ImVec2(cx + g_scale / 2, cy + g_scale / 2), c);
    }
}

/* ---------- the console layout: one panel at a time, the pad first, a hint bar of buttons at the bottom ----------
   Lista: the list (D-pad up / down) with the picture beside it; Obraz: the picture over the whole width, the point
   moved with the D-pad. L / R switch the panels. Touch still works on everything (the hints are buttons too). */
enum { P_LIST, P_PICTURE };
int g_panel = P_LIST;
bool g_pointMode;                       /* Obraz: the D-pad moves the point */
PadUI g_pad;

enum { H_UPDOWN, H_OPEN, H_UP, H_EXPORT, H_FOLDER, H_PANEL, H_PROJECT, H_CLOSE, H_PREVNEXT, H_ZOOM, H_POINT, H_DONE, H_NOPOINT };

void move_cursor(int d) {
    if (g_ents.empty()) return;
    int i = std::max(0, std::min((int)g_ents.size() - 1, (g_sel < 0 ? 0 : g_sel) + d));
    show(i);
    g_scrollTo = true;
}
void open_cursor() {
    if (g_sel < 0 || g_sel >= (int)g_ents.size()) return;
    if (g_ents[g_sel].kind == K_IMAGE) { g_panel = P_PICTURE; return; }
    if (g_ents[g_sel].kind == K_OTHER) { g_status = "tego jeszcze nie otwiera: " + g_ents[g_sel].name; return; }
    enter(g_sel);
    move_cursor(0);
}
void go_up() {
    if (!g_ents.empty() && g_ents[0].kind == K_UP) { enter(0); move_cursor(0); }
}

bool console_do(int id, bool* open) {
    switch (id) {
        case H_OPEN: open_cursor(); break;
        case H_UP: if (g_panel == P_PICTURE) g_panel = P_LIST; else go_up(); break;
        case H_EXPORT: export_shown(); break;
        case H_FOLDER: export_folder(); break;
        case H_PANEL: g_panel = g_panel == P_LIST ? P_PICTURE : P_LIST; g_pointMode = false; break;
        case H_PROJECT: if (!g_projects.empty()) g_proj = (g_proj + 1) % (int)g_projects.size(); break;
        case H_CLOSE: *open = false; break;
        case H_ZOOM: g_scale = g_scale >= 12 ? 1 : g_scale + 1; break;
        case H_POINT: if (g_tex) { g_pointMode = !g_pointMode; if (g_pointMode && !g_hasPoint) { g_hasPoint = true; g_px0 = g_w / 2; g_py0 = g_h / 2; } } break;
        case H_DONE: g_pointMode = false; break;
        case H_NOPOINT: g_hasPoint = false; g_pointMode = false; break;
        default: return false;
    }
    return true;
}

bool console_ui() {
    bool open = true;
    g_pad.update();
    PadUI& p = g_pad;
    /* the pad */
    if (p.pressed(PB_L) || p.pressed(PB_R)) console_do(H_PANEL, &open);
    if (p.pressed(PB_PLUS)) console_do(H_CLOSE, &open);
    if (p.pressed(PB_MINUS)) console_do(H_PROJECT, &open);
    if (p.pressed(PB_X)) console_do(H_EXPORT, &open);
    if (g_panel == P_LIST) {
        if (p.repeat(PB_UP)) move_cursor(-1);
        if (p.repeat(PB_DOWN)) move_cursor(1);
        if (p.repeat(PB_LEFT)) move_cursor(-8);
        if (p.repeat(PB_RIGHT)) move_cursor(8);
        if (p.pressed(PB_A)) open_cursor();
        if (p.pressed(PB_B)) go_up();
        if (p.pressed(PB_Y)) console_do(H_FOLDER, &open);
    } else if (g_pointMode) {
        int dx = (p.repeat(PB_RIGHT) ? 1 : 0) - (p.repeat(PB_LEFT) ? 1 : 0), dy = (p.repeat(PB_DOWN) ? 1 : 0) - (p.repeat(PB_UP) ? 1 : 0);
        g_px0 = std::max(0, std::min(g_w - 1, g_px0 + dx));
        g_py0 = std::max(0, std::min(g_h - 1, g_py0 + dy));
        if (p.pressed(PB_A) || p.pressed(PB_Y) || p.pressed(PB_B)) g_pointMode = false;
    } else {
        if (p.repeat(PB_LEFT)) next_image(-1);
        if (p.repeat(PB_RIGHT)) next_image(1);
        if (p.pressed(PB_UP)) g_scale = std::min(16.0f, g_scale + 1);
        if (p.pressed(PB_DOWN)) g_scale = std::max(1.0f, g_scale - 1);
        if (p.pressed(PB_Y)) console_do(H_POINT, &open);
        if (p.pressed(PB_B) || p.pressed(PB_A)) g_panel = P_LIST;
    }
    if (g_sel < 0 && !g_ents.empty()) move_cursor(0);

    float fs = ImGui::GetFontSize(), barH = ImGui::GetFrameHeight() * 1.3f, sp = ImGui::GetStyle().ItemSpacing.y;
    ImVec2 avail = ImGui::GetContentRegionAvail();

    /* the top line: the panels (tabs), where we are, the project */
    auto tab = [&](const char* l, int panel) {
        bool on = g_panel == panel;
        ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.24f, 0.36f, 0.56f, 1) : ImVec4(0.14f, 0.14f, 0.18f, 1));
        if (ImGui::Button(l, ImVec2(fs * 7, barH))) { g_panel = panel; g_pointMode = false; }
        ImGui::PopStyleColor();
        ImGui::SameLine();
    };
    tab("L  Lista", P_LIST);
    tab("Obraz  R", P_PICTURE);
    std::string proj = g_projects.empty() ? std::string("(brak projektu)") : "do: " + g_projects[g_proj];
    float pw = ImGui::CalcTextSize(proj.c_str()).x + fs * 2.5f;
    ImGui::AlignTextToFramePadding();
    float room = ImGui::GetContentRegionAvail().x - pw - fs;
    std::string where = place_label();
    while (where.size() > 4 && ImGui::CalcTextSize(where.c_str()).x > room) where = "..." + where.substr(4);
    ImGui::TextDisabled("%s", where.c_str());
    ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - pw);
    if (ImGui::Button(("- " + proj).c_str(), ImVec2(pw, barH))) console_do(H_PROJECT, &open);

    float bodyH = avail.y - barH * 2 - sp * 3 - (g_status.empty() ? 0 : fs + sp);
    if (g_panel == P_LIST) {
        float listW = std::floor(avail.x * 0.48f);
        ImGui::BeginChild("zasoby_k_lista", ImVec2(listW, bodyH), ImGuiChildFlags_Borders);
        touch_scroll();
        touch_block_begin();
        int go = -1;
        for (int i = 0; i < (int)g_ents.size(); i++) {
            const Ent& e = g_ents[i];
            std::string l = e.kind == K_UP ? "\xe2\x86\x90 .. (wyżej)" : e.kind == K_DIR ? "[" + e.name + "]" : e.kind == K_ARCHIVE ? "{" + e.name + "}" : e.name;
            ImGui::PushID(i);
            if (e.kind == K_OTHER) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            else if (e.kind != K_IMAGE) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.8f, 1, 1));
            if (i == g_sel) ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.24f, 0.36f, 0.56f, 1));
            if (ImGui::Selectable(l.c_str(), i == g_sel, 0, ImVec2(0, fs * 1.7f))) go = i;
            if (i == g_sel) { ImGui::PopStyleColor(); if (g_scrollTo) { ImGui::SetScrollHereY(0.5f); g_scrollTo = false; } }
            if (e.kind != K_IMAGE) ImGui::PopStyleColor();
            ImGui::PopID();
        }
        touch_block_end();
        ImGui::EndChild();
        if (go >= 0) { if (go == g_sel) open_cursor(); else show(go); }    /* touch: first tap chooses, second opens */
        ImGui::SameLine();
        ImGui::BeginChild("zasoby_k_podglad", ImVec2(0, bodyH));
        if (g_tex) {
            ImGui::Text("%d x %d", g_w, g_h);
            ImGui::SameLine();
            if (g_hasPoint) ImGui::TextDisabled("punkt %d, %d", g_px0, g_py0); else ImGui::TextDisabled("bez punktu");
        } else if (g_sel >= 0 && g_sel < (int)g_ents.size() && g_ents[g_sel].kind != K_IMAGE)
            ImGui::TextDisabled(g_ents[g_sel].kind == K_OTHER ? "tego jeszcze nie otwiera" : "A otwiera");
        else ImGui::TextDisabled(" ");
        g_fit = true;
        canvas(ImGui::GetContentRegionAvail());
        ImGui::EndChild();
    } else {
        ImGui::BeginChild("zasoby_k_obraz", ImVec2(0, bodyH));
        if (g_tex) {
            ImGui::Text("%s  %d x %d", g_ents[g_sel].name.c_str(), g_w, g_h);
            ImGui::SameLine();
            if (g_pointMode) ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "  punkt %d, %d - przesuwa D-pad", g_px0, g_py0);
            else if (g_hasPoint) ImGui::TextDisabled("  punkt %d, %d", g_px0, g_py0);
            else ImGui::TextDisabled("  bez punktu");
        }
        canvas(ImGui::GetContentRegionAvail());
        ImGui::EndChild();
    }
    if (!g_status.empty()) ImGui::TextDisabled("%s", g_status.c_str());

    /* the hint bar */
    ImGui::Separator();
    std::vector<PadHint> h;
    if (g_panel == P_LIST) {
        h.push_back({ "A", "Otwórz", H_OPEN });
        h.push_back({ "B", "Wyżej", H_UP });
        if (g_tex) h.push_back({ "X", "Eksportuj", H_EXPORT });
        h.push_back({ "Y", "Cały folder", H_FOLDER });
    } else if (g_pointMode) {
        h.push_back({ "D-pad", "Przesuń punkt", -1 });
        h.push_back({ "A", "Gotowe", H_DONE });
        h.push_back({ "", "Bez punktu", H_NOPOINT });
    } else {
        h.push_back({ "\xe2\x86\x90\xe2\x86\x92", "Inny", H_PREVNEXT });
        h.push_back({ "\xe2\x86\x91\xe2\x86\x93", "Zoom", H_ZOOM });
        h.push_back({ "Y", "Punkt", H_POINT });
        if (g_tex) h.push_back({ "X", "Eksportuj", H_EXPORT });
        h.push_back({ "B", "Lista", H_UP });
    }
    h.push_back({ "+", "Zamknij", H_CLOSE });
    int hit = pad_hints(h.data(), (int)h.size(), barH);
    if (hit == H_PREVNEXT) next_image(1);
    else if (hit >= 0) console_do(hit, &open);
    return open;
}

} // namespace

void assets_init(SDL_Renderer* ren) { g_ren = ren; }

void assets_open(const std::string& appDir) {
    g_appDir = appDir;
    while (g_appDir.size() > 1 && g_appDir.back() == '/') g_appDir.pop_back();
    find_projects();
    if (g_dir.empty() || g_dir.compare(0, g_appDir.size(), g_appDir) != 0 || !is_dir(g_dir)) {
        g_dir = g_appDir; g_arc = Archive(); g_inner.clear();
        if (is_dir(g_appDir + "/FT")) g_dir = g_appDir + "/FT";
        list_place();
    }
    /* for checks without a pad (screenshots): MS_STUDIO_ZASOBY = "<folder>[|archive|inner folder/]" relative to appDir,
       MS_STUDIO_ZASOBY_SEL = the picture shown, MS_STUDIO_ZASOBY_EXPORT = export the whole folder at start */
    if (const char* s = getenv("MS_STUDIO_ZASOBY")) {
        std::string v = s, dir = v, arc, inner;
        size_t b = v.find('|');
        if (b != std::string::npos) { dir = v.substr(0, b); arc = v.substr(b + 1); size_t c = arc.find('|'); if (c != std::string::npos) { inner = arc.substr(c + 1); arc.resize(c); } }
        g_dir = g_appDir + (dir.empty() ? "" : "/" + dir); g_arc = Archive(); g_inner.clear();
        list_place();
        if (!arc.empty())
            for (int i = 0; i < (int)g_ents.size(); i++) if (g_ents[i].name == arc) { enter(i); break; }
        if (!inner.empty()) { g_inner = inner; list_place(); }
        if (const char* n = getenv("MS_STUDIO_ZASOBY_SEL"))
            for (int i = 0; i < (int)g_ents.size(); i++) if (g_ents[i].name == n) { show(i); g_scrollTo = true; break; }
        if (getenv("MS_STUDIO_ZASOBY_EXPORT")) export_folder();
    }
}

void assets_pad(int dx, int dy) {
    if (studio_compact()) return;       /* the console layout reads the pad itself (padui.h) */
    if (dx) next_image(dx);
    else if (dy) next_image(dy);
}

bool assets_ui() {
    if (studio_compact()) return console_ui();
    bool open = true;
    float fs = ImGui::GetFontSize(), big = ImGui::GetFrameHeight() * 1.5f, sp = ImGui::GetStyle().ItemSpacing.x;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float listW = fs * 12, stripW = fs * 8.5f;

    /* left: the place's list */
    ImGui::BeginChild("zasoby_lista", ImVec2(listW, avail.y), ImGuiChildFlags_Borders);
    ImGui::PushTextWrapPos();
    ImGui::TextDisabled("%s", place_label().c_str());
    ImGui::PopTextWrapPos();
    ImGui::Separator();
    ImGui::BeginChild("zasoby_pliki", ImVec2(0, 0));
    touch_scroll();
    touch_block_begin();
    int go = -1;
    for (int i = 0; i < (int)g_ents.size(); i++) {
        const Ent& e = g_ents[i];
        std::string l = e.kind == K_UP ? "\xe2\x86\x90 .." : e.kind == K_DIR ? "[" + e.name + "]" : e.kind == K_ARCHIVE ? "{" + e.name + "}" : e.name;
        ImGui::PushID(i);
        if (e.kind == K_OTHER) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        else if (e.kind != K_IMAGE) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.8f, 1, 1));
        if (ImGui::Selectable(l.c_str(), i == g_sel, 0, ImVec2(0, fs * 1.5f)) && e.kind != K_OTHER) go = i;
        if (e.kind != K_IMAGE) ImGui::PopStyleColor();
        ImGui::PopID();
    }
    touch_block_end();
    ImGui::EndChild();
    ImGui::EndChild();
    if (go >= 0) enter(go);
    ImGui::SameLine();

    /* middle: the picture */
    ImGui::BeginChild("zasoby_obraz", ImVec2(avail.x - listW - stripW - sp * 2, avail.y));
    {
        auto B = [&](const char* l, float w) { bool r = ImGui::Button(l, ImVec2(w, big)); ImGui::SameLine(); return r; };
        if (B("<", fs * 2.6f)) next_image(-1);
        if (B(">", fs * 2.6f)) next_image(1);
        ImGui::BeginGroup();
        if (g_tex) {
            ImGui::Text("%s  %d x %d", g_ents[g_sel].name.c_str(), g_w, g_h);
            if (g_hasPoint) ImGui::TextDisabled("punkt %d, %d (stuknij obrazek, by zmienic)", g_px0, g_py0);
            else ImGui::TextDisabled("bez punktu (stuknij obrazek, by ustawic)");
        } else ImGui::TextDisabled(" ");
        ImGui::EndGroup();
        float zw = fs * 2.6f;
        ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - (zw * 3 + sp * 2));
        if (B("-", zw)) g_scale = std::max(1.0f, g_scale - 1);
        if (B("+", zw)) g_scale = std::min(16.0f, g_scale + 1);
        if (B("[ ]", zw)) g_fit = true;
        ImGui::NewLine();
        canvas(ImGui::GetContentRegionAvail());
    }
    ImGui::EndChild();
    ImGui::SameLine();

    /* right: big buttons */
    ImGui::BeginChild("zasoby_pasek", ImVec2(0, avail.y), ImGuiChildFlags_Borders);
    if (g_projects.empty()) ImGui::TextWrapped("Brak projektu gry (folder z Program.cs) - nie ma dokad eksportowac.");
    else {
        ImGui::TextDisabled("do projektu:");
        if (ImGui::Button(g_projects[g_proj].c_str(), ImVec2(-1, big))) g_proj = (g_proj + 1) % (int)g_projects.size();
        ImGui::Spacing();
        ImGui::BeginDisabled(!g_tex);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.45f, 0.22f, 1));
        if (ImGui::Button("Eksportuj", ImVec2(-1, big))) export_shown();
        ImGui::PopStyleColor();
        ImGui::EndDisabled();
        bool anyImg = false;
        for (const Ent& e : g_ents) if (e.kind == K_IMAGE) { anyImg = true; break; }
        ImGui::BeginDisabled(!anyImg);
        if (ImGui::Button("Caly folder", ImVec2(-1, big))) export_folder();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!g_hasPoint);
        if (ImGui::Button("Bez punktu", ImVec2(-1, big))) g_hasPoint = false;
        ImGui::EndDisabled();
    }
    ImGui::Spacing();
    if (ImGui::Button("Zamknij", ImVec2(-1, big))) open = false;
    if (!g_status.empty()) { ImGui::Spacing(); ImGui::PushTextWrapPos(); ImGui::TextDisabled("%s", g_status.c_str()); ImGui::PopTextWrapPos(); }
    ImGui::EndChild();
    return open;
}
