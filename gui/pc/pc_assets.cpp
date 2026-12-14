/* MiniSharpNX Studio PC (PLAN-STUDIO.md, krok 1): Biblioteka (<home>/Assets, tylko do odczytu) i Zasoby projektu.
 * Opis w pc_assets.h. Typy zasobów rozpoznaje list_items() po rozszerzeniu i polach .json:
 *   Arkusze + Ramki        -> Sprajt animowany (Animacje albo > 1 ramka) / Obraz (jedna ramka, np. kursor FT)
 *   Obrazy + Kafel         -> Kafle (iso.json kafli FT i map)
 *   mapa.json / sceny/*.json -> Scena, *.prefab.json -> Prefab
 *   .png .jpg .bmp -> Obraz, .wav .ogg .mp3 -> Dźwięk (x1.wav, x2.wav... = jeden dźwięk „x” jak w grze),
 *   .cs -> Skrypt, .glb .gltf .obj .fbx .m3d -> Model 3D (źródło dla Studia 3D), .txt .md .cfg -> Tekst, .json -> Dane */
#include "pc_assets.h"
#include "pc_files.h"
#include "json_mini.h"
#include "pc_open.h"
#include <SDL.h>
#include "imgui.h"
#include <map>
#include <set>
#include <unordered_map>
#include <ctime>
#include <cstring>
#include <cstdlib>
extern "C" {
#include "image.h"
}

using namespace pcf;

namespace {

enum Kind { K_DIR, K_IMAGE, K_TILES, K_SPRITE, K_SOUND, K_SCRIPT, K_SCENE, K_PREFAB, K_MODEL, K_TEXT, K_DATA, K_OTHER, K_COUNT };
const char* KIND_NAME[K_COUNT] = { "Folder", "Obraz", "Kafle", "Sprajt animowany", "Dźwięk", "Skrypt", "Scena", "Prefab",
                                   "Model 3D", "Tekst", "Dane (JSON)", "Inny plik" };
const char* KIND_TAG[K_COUNT] = { "", "IMG", "KAF", "ANIM", "WAV", "C#", "SCN", "PRE", "3D", "TXT", "{ }", "?" };
const ImU32 KIND_COL[K_COUNT] = { IM_COL32(200, 170, 90, 255), IM_COL32(90, 160, 220, 255), IM_COL32(120, 190, 120, 255),
                                  IM_COL32(230, 140, 70, 255), IM_COL32(200, 110, 200, 255), IM_COL32(110, 200, 200, 255),
                                  IM_COL32(220, 200, 90, 255), IM_COL32(150, 130, 230, 255), IM_COL32(230, 100, 100, 255),
                                  IM_COL32(170, 170, 170, 255), IM_COL32(150, 170, 150, 255), IM_COL32(120, 120, 120, 255) };

struct Item {
    std::string name, path;             /* nazwa do pokazania; plik główny (albo folder) – ścieżka pełna */
    int kind = K_OTHER;
    std::vector<std::string> files;     /* plik główny + towarzyszące (pełne ścieżki) */
    std::string thumb;                  /* obraz miniatury; tw = 0: cały */
    int tx = 0, ty = 0, tw = 0, th = 0;
};

SDL_Renderer* g_ren;
std::string g_home, g_lib, g_proj;      /* <home>, <home>/Assets, projekt ("" = brak) */

/* ---------- JSON z pamięcią (plik zmieniony = czytany od nowa) ---------- */
struct JCache { long long mt; long sz; bool ok; JVal v; };
std::map<std::string, JCache> g_json;
const JVal* json_of(const std::string& p) {
    long long mt = file_mtime(p); long sz = file_size(p);
    auto it = g_json.find(p);
    if (it != g_json.end() && it->second.mt == mt && it->second.sz == sz) return it->second.ok ? &it->second.v : nullptr;
    JCache& c = g_json[p];
    c.mt = mt; c.sz = sz; c.v = JVal();
    c.ok = sz < 32 * 1024 * 1024 && json_parse(read_file(p), c.v) && c.v.t == 4;
    return c.ok ? &c.v : nullptr;
}
const JVal* jarr(const JVal* o, const char* k) { const JVal* v = o ? o->get(k) : nullptr; return v && v->t == 3 ? v : nullptr; }

bool ends_with(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && lower(s.substr(s.size() - n)) == e; }
void add_tree(const std::string& d, std::vector<std::string>& out) {
    for (auto& f : list_dir(d, false)) out.push_back(d + "/" + f);
    for (auto& s : list_dir(d, true)) add_tree(d + "/" + s, out);
}
std::string strip_digits(const std::string& stem) {
    size_t e = stem.size();
    while (e > 0 && isdigit((unsigned char)stem[e - 1])) e--;
    return e == 0 ? stem : stem.substr(0, e);
}
std::string stem_of(const std::string& f) { size_t i = f.find_last_of('.'); return i == std::string::npos ? f : f.substr(0, i); }

/* ---------- lista zasobów folderu (z pamięcią do „Odśwież”) ---------- */
std::map<std::string, std::vector<Item>> g_dirItems;
const std::vector<Item>& list_items(const std::string& dir) {
    auto it = g_dirItems.find(dir);
    if (it != g_dirItems.end()) return it->second;
    std::vector<Item> items, dirsOut;
    std::vector<std::string> files = list_dir(dir, false), dirs = list_dir(dir, true);
    std::set<std::string> hidden, hiddenDirs;
    std::string dname = name_of(dir);
    for (auto& f : files) {
        if (ext_of(f) != ".json" || ends_with(f, ".3d.json") || ends_with(f, ".prefab.json")) continue;
        const JVal* j = json_of(dir + "/" + f);
        std::string base = f.substr(0, f.size() - 5);
        Item a; a.path = dir + "/" + f; a.name = base; a.files.push_back(a.path);
        const JVal *ark = jarr(j, "Arkusze"), *ram = jarr(j, "Ramki"), *obr = jarr(j, "Obrazy");
        if (ark && ram) {
            const JVal* an = jarr(j, "Animacje");
            a.kind = ram->a.size() > 1 || (an && !an->a.empty()) ? K_SPRITE : K_IMAGE;
            std::set<std::string> dirsUsed;     /* foldery z arkuszami tego sprajtu */
            for (auto& s : ark->a) if (s.t == 2) {
                std::string p = dir + "/" + s.s;
                if (is_file(p)) a.files.push_back(p);
                size_t sl = s.s.find('/');
                if (sl == std::string::npos) hidden.insert(s.s); else dirsUsed.insert(s.s.substr(0, sl));
            }
            if (!ram->a.empty() && ram->a[0].t == 4) {
                const JVal& r = ram->a[0];
                size_t ai = (size_t)r.num("A", 0);
                if (ai < ark->a.size()) a.thumb = dir + "/" + ark->a[ai].s;
                a.tx = (int)r.num("X", 0); a.ty = (int)r.num("Y", 0); a.tw = (int)r.num("W", 0); a.th = (int)r.num("H", 0);
            }
            /* tylko to, co zasób wskazuje (Maniek 2026-12-14): arkusze z "Arkusze" + <nazwa>.3d.json (ustawienia Studia 3D);
             * inne pliki obok (np. stare <nazwa>_N.png) zostają osobnymi zasobami */
            for (auto& g : files) if (g == base + ".3d.json") { hidden.insert(g); a.files.push_back(dir + "/" + g); }
            /* folder z arkuszami chowamy tylko wtedy, gdy nie ma w nim nic poza arkuszami */
            for (auto& hd : dirsUsed) {
                std::vector<std::string> sub; add_tree(dir + "/" + hd, sub);
                bool all = std::all_of(sub.begin(), sub.end(), [&](const std::string& p) {
                    return std::find(a.files.begin(), a.files.end(), p) != a.files.end(); });
                if (all) hiddenDirs.insert(hd);
            }
        } else if (obr && j->get("Kafel")) {
            a.kind = K_TILES;
            if (f == "iso.json") a.name = dname + " (kafle)";
            size_t n = 0;
            for (auto& o : obr->a) {
                std::string p = o.str("Plik");
                if (!p.empty()) { hidden.insert(p); if (is_file(dir + "/" + p)) a.files.push_back(dir + "/" + p); }
                if (const JVal* sp = jarr(&o, "Sprajty")) {
                    if (n == 0 && !sp->a.empty() && a.thumb.empty()) {
                        const JVal& s = sp->a[0];
                        a.thumb = dir + "/" + p; a.tx = (int)s.num("PX", 0); a.ty = (int)s.num("PY", 0);
                        a.tw = (int)s.num("PW", 0); a.th = (int)s.num("PH", 0);
                    }
                    n += sp->a.size();
                }
            }
        } else if (f == "mapa.json" || dname == "sceny") { a.kind = K_SCENE; if (f == "mapa.json") a.name = dname + " (scena)"; }
        else a.kind = K_DATA, a.name = f;
        hidden.insert(f);
        items.push_back(a);
    }
    /* dźwięki: x1.wav, x2.wav... = jeden zasób „x” (gra losuje jeden z nich) */
    std::map<std::string, std::vector<std::string>> sounds;
    for (auto& f : files) {
        std::string e = ext_of(f);
        if ((e == ".wav" || e == ".ogg" || e == ".mp3") && !hidden.count(f)) sounds[lower(strip_digits(stem_of(f)))].push_back(f);
    }
    for (auto& s : sounds) {
        if (s.second.size() < 2) continue;
        Item a; a.kind = K_SOUND; a.name = strip_digits(stem_of(s.second[0])) + " (" + std::to_string(s.second.size()) + ")";
        for (auto& f : s.second) { a.files.push_back(dir + "/" + f); hidden.insert(f); }
        a.path = a.files[0];
        items.push_back(a);
    }
    for (auto& f : files) {
        if (hidden.count(f)) continue;
        std::string e = ext_of(f);
        Item a; a.path = dir + "/" + f; a.name = f; a.files.push_back(a.path);
        if (e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".bmp") { a.kind = K_IMAGE; a.thumb = a.path; }
        else if (e == ".wav" || e == ".ogg" || e == ".mp3") a.kind = K_SOUND;
        else if (e == ".cs") a.kind = K_SCRIPT;
        else if (e == ".glb" || e == ".gltf" || e == ".obj" || e == ".fbx" || e == ".m3d") a.kind = K_MODEL;
        else if (ends_with(f, ".prefab.json")) a.kind = K_PREFAB;
        else if (e == ".json") a.kind = K_DATA;
        else if (e == ".txt" || e == ".md" || e == ".cfg" || e == ".ini" || e == ".csv" || e == ".mtl") a.kind = K_TEXT;
        else a.kind = K_OTHER;
        items.push_back(a);
    }
    std::sort(items.begin(), items.end(), [](const Item& x, const Item& y) { return lower(x.name) < lower(y.name); });
    for (auto& d : dirs) {
        if (d[0] == '.' || hiddenDirs.count(d)) continue;
        Item a; a.kind = K_DIR; a.name = d; a.path = dir + "/" + d;
        dirsOut.push_back(a);
    }
    dirsOut.insert(dirsOut.end(), items.begin(), items.end());
    return g_dirItems[dir] = dirsOut;
}

/* szukanie / filtr w podfolderach */
void walk_find(const std::string& dir, const std::string& q, int kind, std::vector<Item>& out, int depth) {
    if (depth > 12 || out.size() >= 3000) return;
    for (auto& it : list_items(dir)) {
        if (it.kind == K_DIR) {
            std::string n = it.name;
            if (n == "node_modules" || n == "build") continue;
            if (kind < 0 && !q.empty() && lower(n).find(q) != std::string::npos) out.push_back(it);
            walk_find(it.path, q, kind, out, depth + 1);
        } else if ((kind < 0 || it.kind == kind) && (q.empty() || lower(it.name).find(q) != std::string::npos)) out.push_back(it);
        if (out.size() >= 3000) return;
    }
}

/* ---------- miniatury ---------- */
struct Tex { SDL_Texture* t = nullptr; int w = 0, h = 0; bool failed = false; };
std::unordered_map<std::string, Tex> g_tex;
int g_loadBudget;
void tex_clear() { for (auto& t : g_tex) if (t.second.t) SDL_DestroyTexture(t.second.t); g_tex.clear(); }
Tex* texture(const std::string& file, int cx, int cy, int cw, int ch, int maxSide) {
    if (file.empty()) return nullptr;
    char k[64]; snprintf(k, sizeof k, "|%d,%d,%d,%d|%d", cx, cy, cw, ch, maxSide);
    std::string key = file + k;
    auto it = g_tex.find(key);
    if (it != g_tex.end()) return it->second.failed ? nullptr : &it->second;
    if (g_loadBudget <= 0) return nullptr;
    g_loadBudget--;
    if (g_tex.size() > 1500) tex_clear();
    Tex& t = g_tex[key];
    int w, h; const char* why;
    unsigned char* px = image_load_file(file.c_str(), &w, &h, &why);
    if (!px) { t.failed = true; return nullptr; }
    if (cw <= 0 || ch <= 0) { cx = cy = 0; cw = w; ch = h; }
    cx = std::max(0, std::min(cx, w - 1)); cy = std::max(0, std::min(cy, h - 1));
    cw = std::min(cw, w - cx); ch = std::min(ch, h - cy);
    float s = std::min(1.0f, (float)maxSide / std::max(cw, ch));
    int ow = std::max(1, (int)(cw * s)), oh = std::max(1, (int)(ch * s));
    std::vector<unsigned char> out((size_t)ow * oh * 4);
    for (int y = 0; y < oh; y++)                        /* średnia z pól (zmniejszanie) */
        for (int x = 0; x < ow; x++) {
            int x0 = cx + x * cw / ow, x1 = std::max(x0 + 1, cx + (x + 1) * cw / ow);
            int y0 = cy + y * ch / oh, y1 = std::max(y0 + 1, cy + (y + 1) * ch / oh);
            unsigned sum[4] = { 0, 0, 0, 0 }, n = 0;
            for (int yy = y0; yy < y1; yy++)
                for (int xx = x0; xx < x1; xx++) {
                    const unsigned char* p = px + ((size_t)yy * w + xx) * 4;
                    sum[0] += p[0] * p[3]; sum[1] += p[1] * p[3]; sum[2] += p[2] * p[3]; sum[3] += p[3]; n++;
                }
            unsigned char* o = &out[((size_t)y * ow + x) * 4];
            for (int c = 0; c < 3; c++) o[c] = sum[3] ? (unsigned char)(sum[c] / sum[3]) : 0;
            o[3] = (unsigned char)(sum[3] / n);
        }
    image_free_pixels(px);
    t.t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, ow, oh);
    if (!t.t) { t.failed = true; return nullptr; }
    SDL_UpdateTexture(t.t, nullptr, out.data(), ow * 4);
    SDL_SetTextureBlendMode(t.t, SDL_BLENDMODE_BLEND);
    t.w = ow; t.h = oh;
    return &t;
}
Tex* item_tex(const Item& a, int maxSide) { return a.thumb.empty() ? nullptr : texture(a.thumb, a.tx, a.ty, a.tw, a.th, maxSide); }

void checker(ImDrawList* dl, ImVec2 a, ImVec2 b, float cell) {
    dl->AddRectFilled(a, b, IM_COL32(60, 60, 66, 255));
    for (float y = a.y; y < b.y; y += cell)
        for (float x = a.x + (((int)((y - a.y) / cell)) % 2) * cell; x < b.x; x += 2 * cell)
            dl->AddRectFilled(ImVec2(x, y), ImVec2(std::min(x + cell, b.x), std::min(y + cell, b.y)), IM_COL32(78, 78, 86, 255));
}
/* obraz (albo ikona typu) wpasowany w prostokąt */
void draw_item_picture(ImDrawList* dl, const Item& a, ImVec2 p, float sz, int maxSide) {
    Tex* t = item_tex(a, maxSide);
    if (t) {
        float s = std::min(sz / t->w, sz / t->h);
        if (s > 1 && maxSide <= 160) s = std::min(s, 3.0f);
        float w = t->w * s, h = t->h * s;
        ImVec2 q(p.x + (sz - w) / 2, p.y + (sz - h) / 2);
        dl->AddImage((ImTextureID)(intptr_t)t->t, q, ImVec2(q.x + w, q.y + h));
        return;
    }
    ImU32 c = KIND_COL[a.kind];
    if (a.kind == K_DIR) {
        float x0 = p.x + sz * 0.15f, x1 = p.x + sz * 0.85f, y0 = p.y + sz * 0.28f, y1 = p.y + sz * 0.78f;
        dl->AddRectFilled(ImVec2(x0, y0 - sz * 0.08f), ImVec2(x0 + sz * 0.28f, y0 + 2), c, 3);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), c, 4);
        return;
    }
    float m = sz * 0.2f;
    dl->AddRect(ImVec2(p.x + m, p.y + m * 0.7f), ImVec2(p.x + sz - m, p.y + sz - m * 0.7f), c, 4, 0, 2);
    const char* tag = KIND_TAG[a.kind];
    ImVec2 ts = ImGui::CalcTextSize(tag);
    dl->AddText(ImVec2(p.x + (sz - ts.x) / 2, p.y + (sz - ts.y) / 2), c, tag);
}

/* ---------- pochodzenie zasobów projektu: <projekt>/biblioteka.json ---------- */
struct RecFile { std::string p, z, sum; };     /* w projekcie, w Bibliotece (względne), suma przy dodaniu/przywróceniu */
struct Rec { std::string plik, zrodlo, dodano; std::vector<RecFile> files; };
std::vector<Rec> g_recs;
std::string rec_path() { return g_proj + "/biblioteka.json"; }
void recs_load() {
    g_recs.clear();
    if (g_proj.empty()) return;
    JVal j;
    if (!json_parse(read_file(rec_path()), j) || j.t != 4) return;
    if (const JVal* z = jarr(&j, "Zasoby"))
        for (auto& r : z->a) {
            Rec x; x.plik = r.str("Plik"); x.zrodlo = r.str("Zrodlo"); x.dodano = r.str("Dodano");
            if (const JVal* p = jarr(&r, "Pliki")) for (auto& f : p->a) x.files.push_back({ f.str("P"), f.str("Z"), f.str("Suma") });
            g_recs.push_back(x);
        }
}
bool recs_save() {
    std::string s = "{\"Wersja\":1,\"Opis\":\"Zasoby skopiowane z Biblioteki (Studio PC): skad i sumy plikow przy dodaniu\",\"Zasoby\":[\n";
    for (size_t i = 0; i < g_recs.size(); i++) {
        const Rec& r = g_recs[i];
        s += " {\"Plik\":" + json_quote(r.plik) + ",\"Zrodlo\":" + json_quote(r.zrodlo) + ",\"Dodano\":" + json_quote(r.dodano) + ",\"Pliki\":[\n";
        for (size_t k = 0; k < r.files.size(); k++)
            s += "  {\"P\":" + json_quote(r.files[k].p) + ",\"Z\":" + json_quote(r.files[k].z) + ",\"Suma\":\"" + r.files[k].sum + "\"}" +
                 (k + 1 < r.files.size() ? ",\n" : "\n");
        s += " ]}" + std::string(i + 1 < g_recs.size() ? ",\n" : "\n");
    }
    s += "]}\n";
    return write_file(rec_path(), s);
}
Rec* rec_find(const std::string& projRel) {
    for (auto& r : g_recs) {
        if (r.plik == projRel) return &r;
        for (auto& f : r.files) if (f.p == projRel) return &r;
    }
    return nullptr;
}
std::string rel_to(const std::string& root, const std::string& p) {
    return p.size() > root.size() && p.compare(0, root.size(), root) == 0 && p[root.size()] == '/' ? p.substr(root.size() + 1) : p;
}
std::string now_text() {
    time_t t = time(nullptr); char b[32]; strftime(b, sizeof b, "%Y-%m-%d %H:%M", localtime(&t)); return b;
}

/* ---------- przeglądarka (jedna na zakładkę) ---------- */
struct Browser {
    const char* id; bool lib;
    std::string root, cur;              /* cur = pełna ścieżka bieżącego folderu */
    char q[128] = ""; int filter = -1;
    std::vector<Item> found; std::string foundKey;
    float tile = 92;
    std::map<std::string, std::vector<std::string>> subdirs;
    std::string reveal;                 /* folder do rozwinięcia w drzewie po przejściu z kafelków */
};
Browser g_bLib{ "lib", true }, g_bProj{ "proj", false };
/* do zrzutów (bez klikania): MS_STUDIO_PC_LIBDIR=<folder w Assets>, MS_STUDIO_PC_PICK=<nazwa zasobu>,
 * MS_STUDIO_PC_PROJDIR=<folder w projekcie>, MS_STUDIO_PC_ADD=1 = od razu „Dodaj do projektu” (tylko gdy nic nie nadpisuje) */
std::string g_pick; bool g_pickAdd;

/* zaznaczenie (wspólne dla obu zakładek) */
Item g_sel; bool g_selLib, g_has, g_click;
char g_target[260];                     /* Dodaj do projektu: folder w projekcie */
std::string g_msg; bool g_msgErr;
struct Copy { std::string from, to; };
std::vector<Copy> g_plan; std::vector<std::string> g_conflicts;
std::string g_text; const JVal* g_selJson;     /* podgląd tekstu / pól JSON */
long long g_textTime; Uint32 g_textCheck;       /* plik zmieniony w VS Code: podgląd czyta go od nowa */
std::string g_stateFor;                 /* Przywróć: stan sprawdzony dla zasobu */
bool g_askOverwrite;                    /* otwórz pytanie „Nadpisać pliki?” */

void refresh(Browser& b) {
    g_dirItems.clear(); b.subdirs.clear(); b.foundKey.clear(); g_json.clear();
    g_selJson = g_has && ext_of(g_sel.path) == ".json" ? json_of(g_sel.path) : nullptr;
    g_stateFor.clear();
}

std::string default_target(const std::string& libFile) {
    std::string rel = rel_to(g_lib, dir_of(libFile));            /* np. Animacje/FT/critters */
    std::vector<std::string> seg; size_t p = 0;
    while (p <= rel.size()) { size_t e = rel.find('/', p); if (e == std::string::npos) e = rel.size(); seg.push_back(rel.substr(p, e - p)); p = e + 1; }
    if (!seg.empty() && seg[0] == "Dzwieki") return "zasoby/dzwieki";
    std::string t = "zasoby";
    for (size_t i = 2; i < seg.size(); i++) t += "/" + seg[i];
    return t;
}

void select_item(const Item& a, bool lib) {
    g_sel = a; g_selLib = lib; g_has = true; g_click = true; g_msg.clear();
    g_text.clear(); g_selJson = nullptr;
    if (lib) snprintf(g_target, sizeof g_target, "%s", default_target(a.path).c_str());
    std::string e = ext_of(a.path);
    if (a.kind != K_DIR && (e == ".json")) g_selJson = json_of(a.path);
    if (a.kind == K_SCRIPT || a.kind == K_TEXT || (e == ".json" && file_size(a.path) < 512 * 1024)) {
        g_text = read_file(a.path);
        if (g_text.size() > 200000) g_text = g_text.substr(0, 200000) + "\n…(ucięte)";
        g_textTime = file_mtime(a.path);
    }
}

void dir_tree(Browser& b, const std::string& d, const std::string& label) {
    auto it = b.subdirs.find(d);
    if (it == b.subdirs.end()) {
        std::vector<std::string> v;
        for (auto& x : list_items(d)) if (x.kind == K_DIR) v.push_back(x.name);
        it = b.subdirs.emplace(d, v).first;
    }
    ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (it->second.empty()) f |= ImGuiTreeNodeFlags_Leaf;
    if (d == b.root) f |= ImGuiTreeNodeFlags_DefaultOpen;
    if (d == b.cur) f |= ImGuiTreeNodeFlags_Selected;
    if (!b.reveal.empty() && b.reveal.size() > d.size() && b.reveal.compare(0, d.size() + 1, d + "/") == 0) ImGui::SetNextItemOpen(true);
    bool open = ImGui::TreeNodeEx(d.c_str(), f, "%s", label.c_str());
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { b.cur = d; b.q[0] = 0; }
    if (open) {
        std::vector<std::string> kids = it->second;
        for (auto& k : kids) dir_tree(b, d + "/" + k, k);
        ImGui::TreePop();
    }
}

/* ścieżka tak, jak pisze się ją w skrypcie gry: sprajt bez .json (AnimZasob.Wczytaj("zasoby/critters/x")),
 * dźwięk z kilku plików = nazwa bez numeru (Plik zdarzenia / Dzwieki.Zagraj), reszta z rozszerzeniem */
std::string code_path(const Item& a, const std::string& root) {
    std::string r = rel_to(root, a.path);
    if ((a.kind == K_SPRITE || a.kind == K_IMAGE) && ext_of(r) == ".json") return r.substr(0, r.size() - 5);
    if (a.kind == K_SOUND && a.files.size() > 1) return join(dir_of(r), strip_digits(stem_of(name_of(r))));
    return r;
}
void copy_text(const std::string& t, const char* what) {
    ImGui::SetClipboardText(t.c_str());
    g_msg = std::string("skopiowano ") + what + ": " + t; g_msgErr = false;
}
void show_in_explorer(const std::string& p) {
    std::string d = is_dir(p) ? p : dir_of(p);
    for (auto& c : d) if (c == '\\') c = '/';
    SDL_OpenURL(("file:///" + d).c_str());
}
/* skrypt projektu w edytorze kodu (VS Code), do kroku 6 */
void edit_script(const std::string& path) {
    std::string how;
    if (pc_open_code(path, g_proj.empty() ? dir_of(path) : g_proj, &how)) { g_msg = "otwarto w " + how + ": " + name_of(path) + " – zapisz tam, ▶ Graj / Eksportuj biorą plik z dysku"; g_msgErr = false; }
    else { g_msg = "nie otworzył " + path; g_msgErr = true; }
}
/* menu prawego klika na zasobie (kafelek) */
void item_menu(const Item& a, const Browser& b) {
    if (!ImGui::BeginPopupContextItem("##menu")) return;
    ImGui::TextDisabled("%s", a.name.c_str());
    ImGui::Separator();
    if (!b.lib && (a.kind == K_SCRIPT || a.kind == K_TEXT) && ImGui::MenuItem("Edytuj (VS Code)")) edit_script(a.path);
    if (ImGui::MenuItem("Kopiuj nazwę")) copy_text(a.kind == K_DIR ? a.name : stem_of(name_of(a.path)), "nazwę");
    if (!b.lib && a.kind != K_DIR && ImGui::MenuItem("Kopiuj ścieżkę do kodu")) copy_text(code_path(a, b.root), "ścieżkę do kodu");
    if (ImGui::MenuItem(b.lib ? "Kopiuj ścieżkę w Bibliotece" : "Kopiuj ścieżkę pliku")) copy_text(rel_to(b.root, a.path), "ścieżkę");
    if (ImGui::MenuItem("Kopiuj pełną ścieżkę")) copy_text(a.path, "pełną ścieżkę");
    ImGui::Separator();
    if (ImGui::MenuItem("Pokaż w Eksploratorze")) show_in_explorer(a.path);
    ImGui::EndPopup();
}

void browser_ui(Browser& b) {
    if (b.root.empty() || !is_dir(b.root)) {
        if (b.lib) ImGui::TextWrapped("Nie ma Biblioteki %s. Ułóż ją skryptem: powershell -ExecutionPolicy Bypass -File tools\\biblioteka.ps1",
                                      b.root.c_str());
        else ImGui::TextDisabled("brak projektu");
        return;
    }
    if (b.cur.empty() || !is_dir(b.cur)) b.cur = b.root;
    g_loadBudget = 8;
    /* pasek: Odśwież, ścieżka, typ, szukaj, rozmiar */
    if (ImGui::SmallButton("Odśwież")) refresh(b);
    ImGui::SameLine();
    std::string rel = rel_to(b.root, b.cur);
    if (ImGui::SmallButton(b.lib ? "Biblioteka" : "Projekt")) b.cur = b.root;
    if (b.cur != b.root) {
        size_t p = 0;
        while (p <= rel.size()) {
            size_t e = rel.find('/', p); if (e == std::string::npos) e = rel.size();
            ImGui::SameLine(0, 2); ImGui::TextDisabled("/"); ImGui::SameLine(0, 2);
            ImGui::PushID((int)p);
            if (ImGui::SmallButton(rel.substr(p, e - p).c_str())) { b.cur = b.root + "/" + rel.substr(0, e); b.reveal = b.cur; }
            ImGui::PopID();
            p = e + 1;
        }
    }
    if (b.lib) { ImGui::SameLine(); ImGui::TextDisabled("(tylko do odczytu)"); }
    float right = ImGui::GetContentRegionMax().x;
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 10, right - 560));
    ImGui::SetNextItemWidth(170);
    if (ImGui::BeginCombo("##typ", b.filter < 0 ? "Wszystkie typy" : KIND_NAME[b.filter])) {
        if (ImGui::Selectable("Wszystkie typy", b.filter < 0)) b.filter = -1;
        for (int k = 1; k < K_COUNT; k++) if (ImGui::Selectable(KIND_NAME[k], b.filter == k)) b.filter = k;
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(220);
    ImGui::InputTextWithHint("##szukaj", "szukaj (też w podfolderach)", b.q, sizeof b.q);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110);
    ImGui::SliderFloat("##rozm", &b.tile, 56, 160, "%.0f px");

    float treeW = 220;
    ImGui::BeginChild("##drzewo", ImVec2(treeW, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
    dir_tree(b, b.root, b.lib ? "Assets" : name_of(b.root));
    b.reveal.clear();
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##kafelki", ImVec2(0, 0), ImGuiChildFlags_Borders);
    std::string q = lower(b.q);
    const std::vector<Item>* view;
    bool search = !q.empty() || b.filter >= 0;
    if (search) {
        std::string key = b.cur + "|" + q + "|" + std::to_string(b.filter);
        if (key != b.foundKey) { b.found.clear(); walk_find(b.cur, q, b.filter, b.found, 0); b.foundKey = key; }
        view = &b.found;
        ImGui::TextDisabled("znaleziono: %d%s", (int)b.found.size(), b.found.size() >= 3000 ? " (pierwsze 3000)" : "");
    } else view = &list_items(b.cur);
    float tile = b.tile, gap = 8, lineH = ImGui::GetTextLineHeight();
    float cellH = tile + lineH + 8;
    int cols = std::max(1, (int)((ImGui::GetContentRegionAvail().x + gap) / (tile + gap)));
    int rows = ((int)view->size() + cols - 1) / cols;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    std::string navigate;
    ImGuiListClipper clip;
    clip.Begin(rows, cellH + gap);
    while (clip.Step())
        for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
            for (int c = 0; c < cols; c++) {
                int i = r * cols + c;
                if (i >= (int)view->size()) break;
                const Item& a = (*view)[i];
                if (!g_pick.empty() && a.name == g_pick) { select_item(a, b.lib); g_pick.clear(); }
                if (c) ImGui::SameLine(0, gap);
                ImGui::PushID(i);
                ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::InvisibleButton("##k", ImVec2(tile, cellH));
                bool hov = ImGui::IsItemHovered(), sel = g_has && g_selLib == b.lib && g_sel.path == a.path;
                if (ImGui::IsItemClicked() || ImGui::IsItemClicked(ImGuiMouseButton_Right)) select_item(a, b.lib);
                if (hov && ImGui::IsMouseDoubleClicked(0) && a.kind == K_DIR) navigate = a.path;
                else if (hov && ImGui::IsMouseDoubleClicked(0) && !b.lib && (a.kind == K_SCRIPT || a.kind == K_TEXT)) edit_script(a.path);
                item_menu(a, b);
                if (sel || hov) dl->AddRectFilled(p, ImVec2(p.x + tile, p.y + cellH), sel ? IM_COL32(60, 90, 140, 255) : IM_COL32(255, 255, 255, 20), 4);
                if (a.kind != K_DIR && !a.thumb.empty()) checker(dl, ImVec2(p.x + 4, p.y + 4), ImVec2(p.x + tile - 4, p.y + tile - 4), 8);
                draw_item_picture(dl, a, ImVec2(p.x + 4, p.y + 4), tile - 8, 128);
                if (!b.lib && rec_find(rel_to(g_proj, a.path)))      /* z Biblioteki */
                    dl->AddText(ImVec2(p.x + 6, p.y + 4), IM_COL32(120, 190, 255, 255), "B");
                if (a.kind != K_DIR) {                                  /* pasek typu */
                    dl->AddRectFilled(ImVec2(p.x + 4, p.y + tile - 6), ImVec2(p.x + tile - 4, p.y + tile - 3), KIND_COL[a.kind]);
                }
                std::string n = a.name;
                while (n.size() > 1 && ImGui::CalcTextSize(n.c_str()).x > tile - 4) {
                    n.pop_back();
                    while (!n.empty() && ((unsigned char)n.back() & 0xC0) == 0x80) n.pop_back();
                }
                if (n.size() < a.name.size()) n += "…";
                float tw = ImGui::CalcTextSize(n.c_str()).x;
                dl->AddText(ImVec2(p.x + (tile - tw) / 2, p.y + tile + 2), IM_COL32(220, 220, 225, 255), n.c_str());
                if (hov && !ImGui::IsPopupOpen("##menu")) ImGui::SetTooltip("%s\n%s\n%s", a.name.c_str(), KIND_NAME[a.kind], rel_to(b.root, a.path).c_str());
                ImGui::PopID();
            }
        }
    if (view->empty()) ImGui::TextDisabled(search ? "nic nie znaleziono" : "pusty folder");
    ImGui::EndChild();
    if (!navigate.empty()) { b.cur = navigate; b.reveal = navigate; b.q[0] = 0; }
}

/* ---------- Dodaj do projektu ---------- */
std::vector<std::string> g_soundIndex;  /* wszystkie dźwięki Biblioteki (Assets/Dzwieki) */
bool g_soundIndexed;
void index_sounds() {
    if (g_soundIndexed) return;
    g_soundIndexed = true;
    std::vector<std::string> all; add_tree(g_lib + "/Dzwieki", all);
    for (auto& p : all) { std::string e = ext_of(p); if (e == ".wav" || e == ".ogg" || e == ".mp3") g_soundIndex.push_back(p); }
}
/* dźwięki ze zdarzeń animacji ("Plik":"x"); tags = zdarzenia bez dźwięku (np. "krok L" – znacznik dla skryptów) */
std::vector<std::string> sound_names(const JVal* j, std::vector<std::string>* tags) {
    std::vector<std::string> names;
    auto add = [](std::vector<std::string>& v, const std::string& n) {
        for (auto& x : v) if (lower(x) == lower(n)) return;
        v.push_back(n);
    };
    if (const JVal* an = jarr(j, "Animacje"))
        for (auto& a : an->a) if (const JVal* kr = jarr(&a, "Kroki"))
            for (auto& k : kr->a) if (const JVal* zd = jarr(&k, "Zdarzenia"))
                for (auto& z : zd->a) {
                    std::string p = z.str("Plik");
                    if (!p.empty()) add(names, p);
                    else if (tags && !z.str("Nazwa").empty()) add(*tags, z.str("Nazwa"));
                }
    return names;
}
/* x -> x.wav albo x1.wav, x2.wav... (jak Dzwieki.Zagraj w grze); w Bibliotece pliki z pierwszego folderu, w którym są */
bool sound_match(const std::string& file, const std::string& n) {
    std::string st = lower(stem_of(name_of(file))), ln = lower(n);
    return st == ln || (st.size() > ln.size() && st.compare(0, ln.size(), ln) == 0 &&
                        strspn(st.c_str() + ln.size(), "0123456789") == st.size() - ln.size());
}
std::vector<std::string> lib_sound_files(const std::string& n) {
    index_sounds();
    std::vector<std::string> out; std::string firstDir;
    for (auto& p : g_soundIndex) {
        if (!sound_match(p, n)) continue;
        if (firstDir.empty()) firstDir = dir_of(p);
        if (dir_of(p) == firstDir) out.push_back(p);
    }
    return out;
}
bool has_sound(const std::string& dir, const std::string& n) {
    if (is_file(dir + "/" + n + ".wav")) return true;
    for (int i = 1; i <= 9; i++) if (is_file(dir + "/" + n + std::to_string(i) + ".wav")) return true;
    return false;
}
/* folder dźwięków sprajtu w projekcie: zasoby/critters/x.json -> zasoby/dzwieki (tam szuka gra) */
std::string sprite_sound_dir(const std::string& spritePath) { return join(dir_of(dir_of(spritePath)), "dzwieki"); }

void make_plan() {
    g_plan.clear(); g_conflicts.clear();
    std::string tgt = g_target;
    while (!tgt.empty() && (tgt.back() == '/' || tgt.back() == '\\')) tgt.pop_back();
    for (auto& c : tgt) if (c == '\\') c = '/';
    std::string base = dir_of(g_sel.path), to = join(g_proj, tgt);
    for (auto& f : g_sel.files) {
        std::string r = rel_to(base, f);
        if (r == f) r = name_of(f);
        g_plan.push_back({ f, to + "/" + r });
    }
    for (auto& c : g_plan) if (is_file(c.to) && file_hash(c.to) != file_hash(c.from)) g_conflicts.push_back(rel_to(g_proj, c.to));
}
void do_copy() {
    int n = 0, same = 0;
    Rec r; r.plik = rel_to(g_proj, g_plan[0].to); r.zrodlo = rel_to(g_lib, g_plan[0].from); r.dodano = now_text();
    for (auto& c : g_plan) {
        std::string h = file_hash(c.from);
        if (is_file(c.to) && file_hash(c.to) == h) same++;
        else if (copy_file(c.from, c.to)) n++;
        else { g_msg = "nie udało się zapisać " + c.to; g_msgErr = true; return; }
        r.files.push_back({ rel_to(g_proj, c.to), rel_to(g_lib, c.from), h });
    }
    for (size_t i = 0; i < g_recs.size(); i++) if (g_recs[i].plik == r.plik) { g_recs.erase(g_recs.begin() + i); break; }
    g_recs.push_back(r);
    recs_save();
    char m[200]; snprintf(m, sizeof m, "dodano do projektu: %s (skopiowano %d, bez zmian %d)", r.plik.c_str(), n, same);
    g_msg = m; g_msgErr = false;
    g_dirItems.clear(); g_bProj.subdirs.clear(); g_bProj.foundKey.clear();
}

/* ---------- Przywróć z Biblioteki ---------- */
struct FileState { std::string p; bool projChanged, libChanged, libMissing, projMissing; };
std::vector<FileState> g_state; Rec* g_stateRec;
void check_state(Rec* r) {
    g_state.clear(); g_stateRec = r; g_stateFor = r ? r->plik : "";
    if (!r) return;
    for (auto& f : r->files) {
        std::string hp = file_hash(join(g_proj, f.p)), hl = file_hash(join(g_lib, f.z));
        g_state.push_back({ f.p, !hp.empty() && hp != f.sum, !hl.empty() && hl != f.sum, hl.empty(), hp.empty() });
    }
    int pc = 0, lc = 0;
    for (auto& x : g_state) { pc += x.projChanged || x.projMissing; lc += x.libChanged || x.libMissing; }
    printf("[zasoby] %s: plikow %d, zmienione w projekcie %d, inne w Bibliotece %d\n", r->plik.c_str(), (int)g_state.size(), pc, lc);
    fflush(stdout);
}
void do_restore(Rec* r) {
    int n = 0;
    for (auto& f : r->files) {
        std::string from = join(g_lib, f.z), to = join(g_proj, f.p);
        if (!is_file(from)) continue;
        if (!copy_file(from, to)) { g_msg = "nie udało się zapisać " + to; g_msgErr = true; return; }
        f.sum = file_hash(to); n++;
    }
    r->dodano = now_text();
    recs_save();
    char m[160]; snprintf(m, sizeof m, "przywrócono z Biblioteki %d plików", n);
    g_msg = m; g_msgErr = false;
    check_state(r);
    g_dirItems.clear();
}

/* ---------- Inspektor: pola JSON ---------- */
void json_tree(const char* key, const JVal& v, int depth) {
    if (v.t == 3 || v.t == 4) {
        size_t n = v.t == 3 ? v.a.size() : v.o.size();
        ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_SpanAvailWidth | (depth == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0);
        if (ImGui::TreeNodeEx((void*)&v, f, "%s  %s%d%s", key, v.t == 3 ? "[" : "{", (int)n, v.t == 3 ? "]" : "}")) {
            if (v.t == 4) for (auto& p : v.o) json_tree(p.first.c_str(), p.second, depth + 1);
            else {
                size_t lim = std::min<size_t>(n, 300);
                for (size_t i = 0; i < lim; i++) { char k[16]; snprintf(k, sizeof k, "[%d]", (int)i); json_tree(k, v.a[i], depth + 1); }
                if (n > lim) ImGui::TextDisabled("… i %d więcej", (int)(n - lim));
            }
            ImGui::TreePop();
        }
        return;
    }
    ImGui::Bullet(); ImGui::SameLine();
    ImGui::TextUnformatted(key); ImGui::SameLine();
    char num[64]; snprintf(num, sizeof num, "%g", v.n);
    std::string val = v.t == 2 ? v.s : v.t == 1 ? num : v.t == 5 ? (v.n != 0 ? "true" : "false") : "null";
    if (v.t == 2) ImGui::TextColored(ImVec4(0.9f, 0.75f, 0.5f, 1), "\"%s\"", v.s.c_str());
    else if (v.t == 1 || v.t == 5) ImGui::TextColored(ImVec4(0.6f, 0.85f, 1, 1), "%s", val.c_str());
    else ImGui::TextDisabled("null");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("prawy klik = kopiuj");
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) copy_text(val, "wartość");
}

/* dźwięki animacji: które są, których brak (nic nie dzieje się samo – „Dodaj z Biblioteki” klika użytkownik) */
void sounds_ui(const Item& a, const JVal* j) {
    std::vector<std::string> tags, names = sound_names(j, &tags);
    ImGui::SeparatorText("Dźwięki animacji");
    if (names.empty()) ImGui::TextDisabled("animacje nie grają dźwięków");
    std::string dir = sprite_sound_dir(a.path);
    if (!g_selLib) { ImGui::TextDisabled("szukane w: %s/", rel_to(g_proj, dir).c_str()); }
    for (auto& n : names) {
        ImGui::PushID(n.c_str());
        std::vector<std::string> lib = lib_sound_files(n);
        if (g_selLib) {
            ImGui::BulletText("%s", n.c_str()); ImGui::SameLine();
            if (lib.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "brak w Bibliotece");
            else ImGui::TextDisabled("w Bibliotece: %d plików", (int)lib.size());
        } else {
            bool ok = has_sound(dir, n);
            ImGui::BulletText("%s", n.c_str()); ImGui::SameLine();
            if (ok) ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.5f, 1), "jest");
            else {
                ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "BRAK");
                ImGui::SameLine();
                if (lib.empty()) ImGui::TextDisabled("(nie ma też w Bibliotece)");
                else if (ImGui::SmallButton("Dodaj z Biblioteki")) {
                    g_plan.clear(); g_conflicts.clear();
                    for (auto& f : lib) g_plan.push_back({ f, dir + "/" + name_of(f) });
                    for (auto& c : g_plan) if (is_file(c.to) && file_hash(c.to) != file_hash(c.from)) g_conflicts.push_back(rel_to(g_proj, c.to));
                    if (g_conflicts.empty()) do_copy(); else g_askOverwrite = true;   /* okno pytania poza PushID */
                }
                if (!lib.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", rel_to(g_lib, dir_of(lib[0])).c_str());
            }
        }
        ImGui::PopID();
    }
    if (g_selLib && !names.empty()) ImGui::TextDisabled("do projektu osobno: po dodaniu sprajta, w Zasobach projektu");
    if (!tags.empty()) {
        std::string t;
        for (auto& x : tags) t += (t.empty() ? "" : ", ") + x;
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("Znaczniki bez dźwięku (dla skryptów): %s", t.c_str());
        ImGui::PopTextWrapPos();
    }
}

void inspector_body() {
    const Item& a = g_sel;
    std::string root = g_selLib ? g_lib : g_proj;
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(a.name.c_str());
    ImGui::PopTextWrapPos();
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(KIND_COL[a.kind]), "%s", KIND_NAME[a.kind]);
    ImGui::SameLine();
    ImGui::TextDisabled(g_selLib ? "– Biblioteka" : "– projekt");
    ImGui::PushTextWrapPos(0);
    std::string shown = g_selLib ? rel_to(root, a.path) : code_path(a, root);
    ImGui::TextDisabled("%s", shown.c_str());
    if (ImGui::IsItemHovered()) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("klik = kopiuj%s", g_selLib ? "" : " (ścieżka do kodu)"); }
    if (ImGui::IsItemClicked()) copy_text(shown, g_selLib ? "ścieżkę" : "ścieżkę do kodu");
    ImGui::PopTextWrapPos();
    if (a.kind == K_DIR) return;
    g_loadBudget = std::max(g_loadBudget, 1);

    /* podgląd */
    if (!a.thumb.empty()) {
        float w = ImGui::GetContentRegionAvail().x, h = std::min(w, 190.0f);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        checker(dl, p, ImVec2(p.x + w, p.y + h), 10);
        if (Tex* t = item_tex(a, 512)) {
            float s = std::min(w / t->w, h / t->h);
            if (s > 4) s = 4;
            if (s >= 1) s = (float)(int)s;
            float iw = t->w * s, ih = t->h * s;
            ImVec2 q(p.x + (w - iw) / 2, p.y + (h - ih) / 2);
            dl->AddImage((ImTextureID)(intptr_t)t->t, q, ImVec2(q.x + iw, q.y + ih));
        }
        ImGui::Dummy(ImVec2(w, h));
    }

    /* zależnie od typu */
    const JVal* j = g_selJson;
    if (j && (a.kind == K_SPRITE || a.kind == K_IMAGE)) {
        std::string z = j->str("Zrodlo");
        if (!z.empty()) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("Źródło: %s", z.c_str()); ImGui::PopTextWrapPos(); }
        const JVal *ark = jarr(j, "Arkusze"), *ram = jarr(j, "Ramki"), *an = jarr(j, "Animacje");
        ImGui::Text("Arkusze: %d   ramki: %d", ark ? (int)ark->a.size() : 0, ram ? (int)ram->a.size() : 0);
        char ah[48]; snprintf(ah, sizeof ah, "Animacje (%d)###anims", an ? (int)an->a.size() : 0);
        if (an && !an->a.empty() && ImGui::CollapsingHeader(ah) && ImGui::BeginTable("##anim", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Animacja"); ImGui::TableSetupColumn("Kier."); ImGui::TableSetupColumn("Ramek"); ImGui::TableSetupColumn("Pętla");
            ImGui::TableHeadersRow();
            for (auto& x : an->a) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::TextUnformatted(x.str("Nazwa").c_str());
                ImGui::TableNextColumn(); ImGui::Text("%d", (int)x.num("Kierunki", 1));
                ImGui::TableNextColumn(); ImGui::Text("%d", (int)x.num("Ramek", 0));
                const JVal* pt = x.get("Petla");
                ImGui::TableNextColumn(); ImGui::TextUnformatted(pt && pt->t == 5 && pt->n != 0 ? "tak" : "–");
            }
            ImGui::EndTable();
        }
        if (a.kind == K_SPRITE) {
            ImGui::BeginDisabled();
            ImGui::Button("Edytuj animacje");
            ImGui::EndDisabled();
            ImGui::SameLine(); ImGui::TextDisabled("(krok 7)");
        }
        if (a.kind == K_SPRITE) sounds_ui(a, j);
    } else if (j && a.kind == K_TILES) {
        int n = 0;
        if (const JVal* o = jarr(j, "Obrazy")) for (auto& x : o->a) if (const JVal* s = jarr(&x, "Sprajty")) n += (int)s->a.size();
        ImGui::Text("Kafli: %d   obrazów: %d", n, jarr(j, "Obrazy") ? (int)jarr(j, "Obrazy")->a.size() : 0);
        ImGui::Text("Kafel %g, Proporcja %g, Kąt %g, JednostkaZ %g", j->num("Kafel", 0), j->num("Proporcja", 0), j->num("Kat", 0), j->num("JednostkaZ", 0));
    } else if (a.kind == K_SCRIPT && !g_selLib) {
        if (ImGui::Button("Edytuj skrypt")) edit_script(a.path);
        ImGui::SameLine(); ImGui::TextDisabled("(w VS Code; dwuklik też; edytor w Studiu – krok 6)");
    } else if (a.kind == K_MODEL) ImGui::TextDisabled("Model 3D – źródło dla Studia 3D (wypalanie sprajtów).");
    else if (a.kind == K_SOUND) ImGui::TextDisabled(a.files.size() > 1 ? "Gra losuje jeden z plików." : "Dźwięk.");

    /* Biblioteka -> projekt */
    if (g_selLib) {
        ImGui::SeparatorText("Dodaj do projektu");
        if (g_proj.empty()) { ImGui::TextDisabled("otwórz projekt"); }
        else {
            ImGui::TextDisabled("folder w projekcie:");
            ImGui::SetNextItemWidth(-1);
            ImGui::InputText("##cel", g_target, sizeof g_target);
            bool add = g_pickAdd && g_pick.empty();
            if (add) { g_pickAdd = false; make_plan(); if (g_conflicts.empty()) do_copy(); else g_msg = "konflikt - nie dodano", g_msgErr = true; }
            if (ImGui::Button("Dodaj do projektu", ImVec2(-1, 0))) {
                make_plan();
                if (g_conflicts.empty()) do_copy(); else ImGui::OpenPopup("Nadpisać pliki?");
            }
            if (a.kind == K_SPRITE) ImGui::TextDisabled("sam sprajt (animacje + arkusze); dźwięki to osobne zasoby");
        }
    } else {
        Rec* r = rec_find(rel_to(g_proj, a.path));
        ImGui::SeparatorText("Biblioteka");
        if (!r) ImGui::TextDisabled("własny plik projektu (nie z Biblioteki)");
        else {
            if (g_stateFor != r->plik || g_stateRec != r) check_state(r);
            ImGui::PushTextWrapPos(0);
            ImGui::TextDisabled("z Biblioteki: %s", r->zrodlo.c_str());
            ImGui::PopTextWrapPos();
            ImGui::TextDisabled("dodano / przywrócono: %s", r->dodano.c_str());
            int pc = 0, lc = 0, lm = 0;
            for (auto& s : g_state) { pc += s.projChanged || s.projMissing; lc += s.libChanged; lm += s.libMissing; }
            if (!pc && !lc && !lm) ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.5f, 1), "zgodny z Biblioteką (%d plików)", (int)g_state.size());
            if (pc) ImGui::TextColored(ImVec4(1, 0.75f, 0.35f, 1), "zmieniony w projekcie: %d plików", pc);
            if (lc) ImGui::TextColored(ImVec4(0.5f, 0.8f, 1, 1), "w Bibliotece nowsza wersja: %d plików", lc);
            if (lm) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "brak w Bibliotece: %d plików", lm);
            for (auto& s : g_state)
                if (s.projChanged || s.libChanged || s.libMissing || s.projMissing)
                    ImGui::BulletText("%s%s%s%s", name_of(s.p).c_str(), s.projChanged ? "  (zmieniony)" : s.projMissing ? "  (usunięty)" : "",
                                      s.libChanged ? "  (nowszy w Bibl.)" : "", s.libMissing ? "  (brak w Bibl.)" : "");
            if (ImGui::Button("Sprawdź ponownie")) check_state(r);
            ImGui::SameLine();
            if (ImGui::Button("Przywróć z Biblioteki")) ImGui::OpenPopup("Przywrócić z Biblioteki?");
        }
    }
    if (!g_msg.empty()) {
        ImGui::PushTextWrapPos(0);
        ImGui::TextColored(g_msgErr ? ImVec4(1, 0.5f, 0.4f, 1) : ImVec4(0.5f, 0.9f, 0.5f, 1), "%s", g_msg.c_str());
        ImGui::PopTextWrapPos();
    }

    /* pliki */
    long total = 0; for (auto& f : a.files) total += file_size(f);
    char hdr[96]; snprintf(hdr, sizeof hdr, "Pliki: %d (%s)###pliki", (int)a.files.size(), size_text(total).c_str());
    if (ImGui::CollapsingHeader(hdr)) {
        std::string base = dir_of(a.path);
        for (auto& f : a.files) ImGui::BulletText("%s  %s", rel_to(base, f).c_str(), size_text(file_size(f)).c_str());
    }

    /* zawartość: pola JSON / tekst */
    if (j && ImGui::CollapsingHeader("Pola JSON", a.kind == K_DATA ? ImGuiTreeNodeFlags_DefaultOpen : 0)) json_tree(name_of(a.path).c_str(), *j, 0);
    if (!g_text.empty() && SDL_GetTicks() - g_textCheck > 1000) {
        g_textCheck = SDL_GetTicks();
        if (file_mtime(a.path) != g_textTime) {
            g_text = read_file(a.path);
            if (g_text.size() > 200000) g_text = g_text.substr(0, 200000) + "\n…(ucięte)";
            g_textTime = file_mtime(a.path);
        }
    }
    if (!g_text.empty() && ImGui::CollapsingHeader("Treść", (a.kind == K_TEXT || a.kind == K_SCRIPT) ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
        ImGui::InputTextMultiline("##tresc", (char*)g_text.c_str(), g_text.size() + 1,
                                  ImVec2(-1, std::max(160.0f, ImGui::GetContentRegionAvail().y - 120)), ImGuiInputTextFlags_ReadOnly);
    }

    /* pytania */
    if (g_askOverwrite) { g_askOverwrite = false; ImGui::OpenPopup("Nadpisać pliki?"); }
    ImGui::SetNextWindowSize(ImVec2(560, 0));
    if (ImGui::BeginPopupModal("Nadpisać pliki?", nullptr, ImGuiWindowFlags_NoResize)) {
        ImGui::TextWrapped("W projekcie są już inne wersje tych plików (np. zmienione). Dodanie je nadpisze:");
        for (size_t i = 0; i < g_conflicts.size() && i < 12; i++) ImGui::BulletText("%s", g_conflicts[i].c_str());
        if (g_conflicts.size() > 12) ImGui::TextDisabled("… i %d więcej", (int)g_conflicts.size() - 12);
        if (ImGui::Button("Nadpisz", ImVec2(120, 0))) { do_copy(); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Anuluj", ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::SetNextWindowSize(ImVec2(560, 0));
    if (ImGui::BeginPopupModal("Przywrócić z Biblioteki?", nullptr, ImGuiWindowFlags_NoResize)) {
        Rec* r = rec_find(rel_to(g_proj, a.path));
        ImGui::TextWrapped("Pliki zasobu w projekcie zostaną zastąpione wersją z Biblioteki. Zmiany zrobione w projekcie przepadną.");
        if (r) ImGui::TextDisabled("%d plików z %s", (int)r->files.size(), r->zrodlo.c_str());
        if (ImGui::Button("Przywróć", ImVec2(120, 0))) { if (r) do_restore(r); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Anuluj", ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

} // namespace

void pc_assets_init(SDL_Renderer* ren, const std::string& home) {
    g_ren = ren; g_home = home; g_lib = home + "/Assets";
    g_bLib.root = g_lib; g_bLib.cur.clear();
    if (const char* d = getenv("MS_STUDIO_PC_LIBDIR")) g_bLib.cur = g_bLib.reveal = g_lib + "/" + d;
    if (const char* n = getenv("MS_STUDIO_PC_PICK")) g_pick = n;
    g_pickAdd = getenv("MS_STUDIO_PC_ADD") != nullptr;
}
void pc_assets_shutdown() { tex_clear(); }
void pc_assets_open_project(const std::string& projDir) {
    g_proj = projDir;
    g_bProj.root = projDir; g_bProj.cur.clear(); g_bProj.subdirs.clear(); g_bProj.foundKey.clear();
    if (const char* d = getenv("MS_STUDIO_PC_PROJDIR")) g_bProj.cur = g_bProj.reveal = projDir + "/" + d;
    g_dirItems.clear();
    g_has = false; g_msg.clear(); g_stateRec = nullptr; g_stateFor.clear();
    recs_load();
}
void pc_assets_project_tab() { ImGui::PushID("proj"); browser_ui(g_bProj); ImGui::PopID(); }
void pc_assets_library_tab() { ImGui::PushID("lib"); browser_ui(g_bLib); ImGui::PopID(); }
bool pc_assets_take_click() { bool c = g_click; g_click = false; return c; }
void pc_assets_inspector() {
    if (!g_has) { ImGui::TextDisabled("nic nie zaznaczono"); return; }
    inspector_body();
}
