/* MiniSharpNX Studio - the asset browser, see studio_assets.h. */
#include "studio_assets.h"
#include "touch.h"
#include "padui.h"
#include "ft_formats.h"
#include "json_mini.h"
#include "studio_anim.h"
#include "splitter.h"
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
#include <array>
#include <climits>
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

/* a picture <zar> of Fallout Tactics with its own palette (ft_formats.cpp) */
bool zar_decode(const std::vector<uint8_t>& d, std::vector<uint8_t>& px, int* w, int* h, std::string* why) {
    return ft_zar_decode(d.data(), d.size(), nullptr, nullptr, px, w, h, why);
}

/* ---------- the place shown: a folder, or a folder inside an archive ---------- */
enum Kind { K_UP, K_DIR, K_ARCHIVE, K_IMAGE, K_SPRITE, K_SET, K_ANIM, K_OTHER };   /* K_ANIM = .json (the neutral format) */
bool showable(Kind k) { return k == K_IMAGE || k == K_SPRITE || k == K_SET; }
struct Ent { std::string name; Kind kind; };

/* A set (Kenney's isometric packs): pictures of one thing named by its direction, shown and exported as one asset.
     <base>_N.png, _E, _S, _W                 -> 4 directions, one frame ("Obiekt")
     <base>_<0-7>_<Anim><frame>.png           -> directions x animations x frames (Human_2_Run3.png)
   The point: one for all the frames (the pictures have the same size), at first the middle of a ground diamond as
   wide as the picture at its bottom (Kenney: 256 x 512 -> 128, 447); a tap on the picture moves it. */
struct SetInfo {
    bool seq = false;
    std::vector<std::string> dirs;
    std::vector<std::pair<std::string, int>> anims;     /* name, frames */
    std::string file(const std::string& base, int d, int a, int k) const {
        return seq ? base + "_" + dirs[d] + "_" + anims[a].first + std::to_string(k) + ".png" : base + "_" + dirs[d] + ".png";
    }
};
std::map<std::string, SetInfo> g_sets;      /* by the entry's name (the base) */
/* the set's point at first: Kenney's miniature packs (256 x 512) -> the middle of a ground diamond as wide as the
   picture at its bottom (128, 447); space-kit (512 x 512, square) -> the middle of its ground tile, measured on
   terrain_NE.png: a flat diamond 130 x 64 with its corners at y 315 -> (256, 315), where the astronauts' feet are */
void set_point(int w, int h, int* x, int* y) {
    *x = w / 2;
    *y = w == h ? h * 315 / 512 : h - w / 4 - 1;
}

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

/* the sprite shown (.spr): its animations play in the preview, converted to the neutral steps (what the export writes) */
struct NEvent { std::string name; std::vector<int> p; std::string file; };   /* file = "Plik": a sound (zasoby/dzwieki/<file>[N].wav) */
struct NStep { int frame = 0, ms = 67; std::vector<NEvent> ev; };
struct NAnim { std::string name; int coll = -1; bool loop = false; int jump = 0; std::vector<NStep> steps; };
FtSpr g_spr;
bool g_isSpr;
std::vector<NAnim> g_nanims;

/* ---------- FT sounds: an event "dzwiek" has no file; FT takes <creature><action>[N].wav from sound/game
   (Polish copy: dzwieki/game), e.g. deathclawattack1..3; N = a random variant. The creature part is not always the
   sprite's name (bdc -> babdeathclaw): guessed, and on the PC it can be typed. */
std::string g_sndDir;                       /* "" = not found */
std::vector<std::string> g_sndFiles;        /* lowercase names without .wav */
bool g_sndListed;
char g_sndPrefix[64];                       /* the shown sprite's creature part */
const char* SND_ACTS[] = { "attack", "death", "hit", "walk", "run", "fidget", "getup", "magic", "climb", "pickup", "dodge", "open", "close" };

std::string strip_digits(std::string s) { while (!s.empty() && isdigit((unsigned char)s.back())) s.pop_back(); return s; }
void sound_list() {
    if (g_sndListed) return;
    g_sndListed = true;
    for (const char* c : { "/FT/dzwieki/game", "/FT/sound/game", "/dzwieki/game", "/sound/game" })
        if (is_dir(g_appDir + c)) { g_sndDir = g_appDir + c; break; }
    if (g_sndDir.empty()) return;
    if (DIR* d = opendir(g_sndDir.c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = lower(e->d_name);
            if (n.size() > 4 && n.compare(n.size() - 4, 4, ".wav") == 0) g_sndFiles.push_back(n.substr(0, n.size() - 4));
        }
        closedir(d);
    }
    std::sort(g_sndFiles.begin(), g_sndFiles.end());
}
bool sound_has(const std::string& base) {
    for (const std::string& f : g_sndFiles) if (strip_digits(f) == base) return true;
    return false;
}
/* the creature part for a sprite: its name if there are such files, else the shortest one with the name's letters in
   order (bdc -> babdeathclaw) */
std::string sound_prefix_guess(const std::string& sprite) {
    sound_list();
    std::string b = lower(sprite), best;
    std::vector<std::string> prefixes;
    for (const std::string& f : g_sndFiles) {
        std::string t = strip_digits(f);
        for (const char* a : SND_ACTS) {
            size_t n = strlen(a);
            if (t.size() > n && t.compare(t.size() - n, n, a) == 0) { prefixes.push_back(t.substr(0, t.size() - n)); break; }
        }
    }
    for (const std::string& p : prefixes) if (p == b) return b;
    for (const std::string& p : prefixes)                   /* the sprite's name starts with it: jailcelldoor -> jailcell */
        if (p.size() >= 3 && b.compare(0, p.size(), p) == 0 && p.size() > best.size()) best = p;
    if (!best.empty()) return best;
    for (const std::string& p : prefixes) {
        if (p.empty() || b.empty() || p[0] != b[0]) continue;
        size_t k = 0;
        for (char c : p) if (k < b.size() && c == b[k]) k++;
        if (k == b.size() && (best.empty() || p.size() < best.size())) best = p;
    }
    return best;
}
/* the sound of an animation: <prefix><action> if there are such files, "" = none */
std::string sound_for(const std::string& prefix, const std::string& anim) {
    if (prefix.empty()) return "";
    std::string a = lower(anim), act;
    if (a.find("attack") != std::string::npos) act = "attack";
    else if (a.find("death") != std::string::npos) act = "death";
    else if (a.find("recoil") != std::string::npos) act = "hit";
    else if (a.find("opening") != std::string::npos) act = "open";       /* doors: OpeningIn / ClosingOut */
    else if (a.find("closing") != std::string::npos) act = "close";
    else for (const char* x : SND_ACTS) if (a.find(x) != std::string::npos) { act = x; break; }
    if (act.empty() || !sound_has(prefix + act)) return "";
    return prefix + act;
}
/* the files of a sound (all variants) into <to>/; false = some could not be copied */
bool sound_copy(const std::string& base, const std::string& to, int* copied) {
    make_dirs(to);
    bool ok = true;
    for (const std::string& f : g_sndFiles) {
        if (strip_digits(f) != base) continue;
        FILE* in = fopen((g_sndDir + "/" + f + ".wav").c_str(), "rb");
        if (!in) { ok = false; continue; }
        std::vector<uint8_t> b; uint8_t buf[65536]; size_t n;
        while ((n = fread(buf, 1, sizeof buf, in)) > 0) b.insert(b.end(), buf, buf + n);
        fclose(in);
        if (write_file(to + "/" + f + ".wav", b.data(), b.size())) (*copied)++; else ok = false;
    }
    return ok;
}
int g_anim, g_sdir, g_step, g_coll = -1, g_shownFrame = -1, g_shownDir = -1;
float g_clock;
bool g_paused;
std::vector<bool> g_use;                /* per g_nanims: goes into the export */
std::string g_evText;                   /* the last event, shown for a moment */
float g_evTime;
const int FT_MS = 67;                   /* FT plays its animations at 15 frames a second */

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
    std::string want = "TestSkryptow";
    if (FILE* f = fopen((g_appDir + "/zasoby.cfg").c_str(), "rb")) {      /* the project chosen last time */
        char line[256];
        while (fgets(line, sizeof line, f)) {
            std::string l = line;
            while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
            if (l.compare(0, 8, "projekt=") == 0) want = l.substr(8);
        }
        fclose(f);
    }
    for (size_t i = 0; i < g_projects.size(); i++) if (g_projects[i] == want) g_proj = (int)i;
}
void choose_project(int i) {
    if (g_projects.empty()) return;
    g_proj = (i % (int)g_projects.size() + (int)g_projects.size()) % (int)g_projects.size();
    if (FILE* f = fopen((g_appDir + "/zasoby.cfg").c_str(), "wb")) { fprintf(f, "projekt=%s\n", g_projects[g_proj].c_str()); fclose(f); }
}
std::string g_editAfter;                    /* "Eksportuj i edytuj": the editor opens this file when the export is done */

Kind kind_of(const std::string& name) {
    std::string e = ext_of(name);
    if (e == ".zar" || e == ".png") return K_IMAGE;
    if (e == ".bos" || e == ".zip") return K_ARCHIVE;
    if (e == ".spr") return K_SPRITE;
    if (e == ".json") return K_ANIM;
    return K_OTHER;
}

void free_picture() {
    if (g_tex) SDL_DestroyTexture(g_tex);
    g_tex = nullptr; g_px.clear(); g_w = g_h = 0; g_err.clear(); g_hasPoint = false;
    g_isSpr = false; g_spr = FtSpr(); g_nanims.clear(); g_coll = g_shownFrame = g_shownDir = -1; g_evText.clear();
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
    /* the sets: before the single pictures */
    g_sets.clear();
    std::map<std::string, std::map<std::string, std::map<std::string, int>>> seq;    /* base -> dir -> anim -> frames */
    std::map<std::string, std::vector<std::string>> four;
    auto digits = [](const std::string& t) { if (t.empty()) return false; for (char c : t) if (!isdigit((unsigned char)c)) return false; return true; };
    for (const Ent& e : files) {
        if (e.kind != K_IMAGE || lower(ext_of(e.name)) != ".png") continue;
        std::string n = e.name.substr(0, e.name.size() - 4);
        size_t u = n.rfind('_');
        if (u == std::string::npos || u == 0) continue;
        std::string last = n.substr(u + 1), rest = n.substr(0, u);
        if (last == "N" || last == "E" || last == "S" || last == "W" || last == "NE" || last == "SE" || last == "SW" || last == "NW") {
            four[rest].push_back(last); continue;
        }
        size_t k = last.size();
        while (k > 0 && isdigit((unsigned char)last[k - 1])) k--;
        if (k == 0 || k == last.size()) continue;
        size_t u2 = rest.rfind('_');
        if (u2 == std::string::npos || u2 == 0 || !digits(rest.substr(u2 + 1))) continue;
        int& fr = seq[rest.substr(0, u2)][rest.substr(u2 + 1)][last.substr(0, k)];
        fr = std::max(fr, atoi(last.c_str() + k) + 1);
    }
    std::vector<Ent> sets;
    /* Kenney's letters are directions on the screen (N = walks up the screen, its back to us; SE = its front to the
       right and down). Ours: 0 = left-up (+Y of the map), then clockwise every 45 degrees -> NW N NE E SE S SW W.
       Only the diagonals (most of space-kit: NE SE SW NW = the map's axes): still 8 directions, an odd one shows the
       even one before it (the same rectangle of the sheet, no new pixels) - the game reads 8 like any other asset. */
    for (auto& f : four) {
        auto has = [&](const char* d) { return std::find(f.second.begin(), f.second.end(), d) != f.second.end(); };
        SetInfo si;
        if (has("NW") && has("N") && has("NE") && has("E") && has("SE") && has("S") && has("SW") && has("W"))
            si.dirs = { "NW", "N", "NE", "E", "SE", "S", "SW", "W" };
        else if (has("NW") && has("NE") && has("SE") && has("SW"))
            si.dirs = { "NW", "NW", "NE", "NE", "SE", "SE", "SW", "SW" };
        else for (const char* d : { "N", "E", "S", "W" }) if (has(d)) si.dirs.push_back(d);     /* as before */
        if (si.dirs.size() < 2) continue;
        si.anims.push_back({ "Obiekt", 1 });
        g_sets[f.first] = si; sets.push_back({ f.first, K_SET });
    }
    for (auto& b : seq) {
        SetInfo si; si.seq = true;
        std::map<std::string, int> an;
        for (auto& d : b.second) { si.dirs.push_back(d.first); for (auto& a : d.second) an[a.first] = std::max(an[a.first], a.second); }
        std::sort(si.dirs.begin(), si.dirs.end(), [](const std::string& x, const std::string& y) { return atoi(x.c_str()) < atoi(y.c_str()); });
        for (auto& a : an) si.anims.push_back({ a.first, a.second });
        if (si.dirs.size() * an.size() < 2 && an.begin()->second < 2) continue;
        g_sets[b.first] = si; sets.push_back({ b.first, K_SET });
    }
    std::sort(sets.begin(), sets.end(), by);
    for (const Ent& e : sets) g_ents.push_back(e);
    for (const Ent& e : files) if (e.kind != K_OTHER) g_ents.push_back(e);     /* pictures, sprites and archives first */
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

/* the bytes of a file of this place (on the disk or in the archive) */
bool file_bytes(const std::string& name, std::vector<uint8_t>& bytes, std::string* why) {
    if (!g_arc.path.empty()) {
        const ZipEnt* z = nullptr;
        for (const ZipEnt& e : g_arc.ents) if (e.name == g_inner + name) { z = &e; break; }
        if (!z) { *why = "nie ma " + name; return false; }
        return zip_read(g_arc, *z, bytes, why);
    }
    if (!read_file(g_dir + "/" + name, bytes)) { *why = "nie czyta " + name; return false; }
    return true;
}

/* the bytes of a picture of this place, decoded to RGBA */
bool decode(const std::string& name, std::vector<uint8_t>& px, int* w, int* h, std::string* why) {
    std::vector<uint8_t> bytes;
    if (!g_arc.path.empty()) {
        if (!file_bytes(name, bytes, why)) return false;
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

/* FT's steps (frames with events between them) -> the neutral steps: each event goes with the frame after it,
   "powtorz" / "skok" make it a loop (from step "jump"), the events after the last frame go with the last one */
NAnim convert(const FtSpr& s, const FtAnim& a) {
    NAnim n; n.name = a.name; n.coll = a.coll;
    int frames = a.coll >= 0 ? s.colls[a.coll].frames : 1;
    std::vector<NEvent> pending;
    std::vector<int> at(a.steps.size());
    int jumpFt = -1;
    for (size_t i = 0; i < a.steps.size(); i++) {
        const FtStep& st = a.steps[i];
        at[i] = (int)n.steps.size();
        if (st.id >= 0) { NStep k; k.frame = std::min(st.id, frames - 1); k.ms = FT_MS; k.ev = pending; pending.clear(); n.steps.push_back(k); }
        else if (st.id == FT_EV_REPEAT) { n.loop = true; jumpFt = 0; }
        else if (st.id == FT_EV_JUMP) { n.loop = true; jumpFt = st.p[0]; }
        else { NEvent e; e.name = ft_event_name(st.id); for (int j = 0; j < ft_event_params(st.id); j++) e.p.push_back(st.p[j]); pending.push_back(e); }
    }
    if (n.steps.empty()) n.steps.push_back(NStep());
    for (const NEvent& e : pending) n.steps.back().ev.push_back(e);
    if (jumpFt >= 0 && jumpFt < (int)at.size()) n.jump = std::min(at[jumpFt], (int)n.steps.size() - 1);
    return n;
}

/* the cell of (frame, dir) of the sprite's current collection into the texture, with its pivot as the point */
void sprite_frame(int frame, int dir) {
    if (!g_isSpr || g_coll < 0) return;
    const FtColl& k = g_spr.colls[g_coll];
    frame = std::max(0, std::min(frame, k.frames - 1)); dir = std::max(0, std::min(dir, k.dirs - 1));
    if (frame == g_shownFrame && dir == g_shownDir && g_tex) return;
    if (!g_tex || g_w != k.cellW || g_h != k.cellH) {
        if (g_tex) SDL_DestroyTexture(g_tex);
        g_w = k.cellW; g_h = k.cellH;
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, g_w, g_h);
        if (g_tex) SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_BLEND);
    }
    if (g_tex) {
        int sw = k.cellW * k.frames;
        SDL_Rect all = { 0, 0, g_w, g_h };
        SDL_UpdateTexture(g_tex, &all, &k.strip[((size_t)dir * k.cellH * sw + (size_t)frame * k.cellW) * 4], sw * 4);
    }
    g_spr.pivot(g_coll, frame, dir, &g_px0, &g_py0);
    g_hasPoint = true;
    g_shownFrame = frame; g_shownDir = dir;
}
void sprite_anim(int a) {
    if (g_nanims.empty()) return;
    g_anim = (a + (int)g_nanims.size()) % (int)g_nanims.size();
    const NAnim& n = g_nanims[g_anim];
    if (n.coll != g_coll) {
        if (g_coll >= 0) ft_spr_forget(g_spr, g_coll);
        g_coll = n.coll;
        std::string why;
        if (g_coll >= 0 && !ft_spr_decode(g_spr, g_coll, &why)) { g_err = why; g_coll = -1; if (g_tex) SDL_DestroyTexture(g_tex); g_tex = nullptr; return; }
        g_fit = true;
    }
    g_step = 0; g_clock = 0; g_shownFrame = -1;
    if (g_coll >= 0) g_sdir = std::min(g_sdir, g_spr.colls[g_coll].dirs - 1);
    sprite_frame(n.steps[0].frame, g_sdir);
}
void sprite_dir(int d) {
    if (g_coll < 0) return;
    int nd = g_spr.colls[g_coll].dirs;
    g_sdir = ((g_sdir + d) % nd + nd) % nd;
    g_shownFrame = -1;
    sprite_frame(g_nanims[g_anim].steps[g_step].frame, g_sdir);
}
/* the preview plays: the steps' times, the events shown as they pass */
void sprite_tick() {
    if (!g_isSpr || g_nanims.empty() || g_coll < 0) return;
    float dt = ImGui::GetIO().DeltaTime;
    if (g_evTime > 0) g_evTime -= dt;
    if (g_paused) return;
    const NAnim& n = g_nanims[g_anim];
    g_clock += dt * 1000;
    for (int guard = 0; guard < 64 && g_clock >= n.steps[g_step].ms; guard++) {
        g_clock -= n.steps[g_step].ms;
        if (g_step + 1 < (int)n.steps.size()) g_step++;
        else if (n.loop) g_step = n.jump;
        else { g_clock = 0; break; }
        for (const NEvent& e : n.steps[g_step].ev) { g_evText = e.name; g_evTime = 0.6f; }
    }
    sprite_frame(n.steps[g_step].frame, g_sdir);
}
bool open_sprite(const std::string& name, std::string* why) {
    g_spr = FtSpr();
    if (!file_bytes(name, g_spr.data, why) || !ft_spr_open(g_spr, why)) return false;
    g_isSpr = true;
    g_nanims.clear();
    for (const FtAnim& a : g_spr.anims) if (a.coll >= 0) g_nanims.push_back(convert(g_spr, a));
    g_use.assign(g_nanims.size(), true);
    snprintf(g_sndPrefix, sizeof g_sndPrefix, "%s", sound_prefix_guess(base_of(name)).c_str());
    if (g_nanims.empty()) { *why = "sprajt bez animacji"; return false; }
    int start = 0;                      /* a standing one first, if there is */
    for (size_t i = 0; i < g_nanims.size(); i++) if (lower(g_nanims[i].name).find("stand") != std::string::npos) { start = (int)i; break; }
    g_sdir = 0; g_paused = false;
    sprite_anim(start);
    return true;
}

void show(int i) {
    free_picture();
    g_sel = i;
    if (i >= 0 && i < (int)g_ents.size() && g_ents[i].kind == K_SPRITE) {
        if (!open_sprite(g_ents[i].name, &g_err)) { if (g_tex) SDL_DestroyTexture(g_tex); g_tex = nullptr; g_isSpr = false; }
        return;
    }
    bool set = i >= 0 && i < (int)g_ents.size() && g_ents[i].kind == K_SET;
    if (set) {                                  /* a set: its first picture, the point shared by all */
        const SetInfo& si = g_sets[g_ents[i].name];
        if (!decode(si.file(g_ents[i].name, 0, 0, 0), g_px, &g_w, &g_h, &g_err)) { g_px.clear(); return; }
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, g_w, g_h);
        if (g_tex) { SDL_UpdateTexture(g_tex, nullptr, g_px.data(), g_w * 4); SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_BLEND); }
        g_hasPoint = true; set_point(g_w, g_h, &g_px0, &g_py0);
        g_fit = true;
        return;
    }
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
    } else if (e.kind == K_ANIM) {
        if (studio_compact()) { g_status = "edytor animacji jest na PC (na konsoli gramy)"; return; }
        if (!g_arc.path.empty()) { g_status = "najpierw wyeksportuj - edytor zmienia pliki projektu, nie archiwa"; return; }
        if (!anim_edit_open(g_ren, g_dir + "/" + e.name, &why)) g_status = why;
    } else if (showable(e.kind)) show(i);
}

/* ---------- export: <project>/zasoby/<the source folder>/<name>.png + .json ---------- */
std::string export_dir() {
    std::string src = !g_arc.path.empty() ? (g_inner.empty() ? base_of(g_arc.path) : base_of(g_inner.substr(0, g_inner.size() - 1)))
                                          : g_dir.substr(g_dir.find_last_of('/') + 1);
    return g_appDir + "/" + g_projects[g_proj] + "/zasoby/" + src;
}
/* The neutral format (the games read only this; Help and PLAN.md "STAN 2026-12-14"):
   <name>.json {"Zrodlo": where from,
                "Arkusze": ["<name>.png", "<name>_1.png"...],              the pictures (at most 2048 x 2048 each)
                "Ramki": [{"A": sheet, "X","Y","W","H": the cell in it, "PX","PY": the point in the cell}],
                "Pudlo": {"X","Y","Z"}                                     (sprites: the sorting box in FT units)
                "Animacje": [{"Nazwa", "Kierunki": d, "Ramek": f, "Pierwsza": i,   frame (k, dir) = Ramki[i + dir * f + k]
                              "Petla": true/false, "Skok": step the loop goes back to,
                              "Kroki": [{"Klatka": k, "Czas": ms, "Zdarzenia": [{"Nazwa", "P": [numbers]}]}]}]}
   A picture = one frame, no animations; "PX","PY" only when it has a point. */
struct OFrame { int a = 0, x = 0, y = 0, w = 0, h = 0, px = 0, py = 0; bool hasP = false; };
struct OAnim { const NAnim* n; int dirs, frames, first; };

/* "Paleta 256": lossy, about 5x smaller sheets. Median cut over a histogram of 5 bits per channel (RGBA), weighted by
   pixel counts, then two k-means passes; no dithering (it only adds noise to pixel art). Index 0 = fully transparent. */
bool g_pal256 = false;
struct QBucket { uint32_t n = 0; uint64_t s[4] = {0, 0, 0, 0}; int c = 0; };
static int q_dist(const uint8_t* a, const uint8_t* b) {
    int dr = a[0] - b[0], dg = a[1] - b[1], db = a[2] - b[2], da = a[3] - b[3];
    return dr * dr + dg * dg + db * db + 2 * da * da;
}
static void q_mean(const QBucket& b, uint8_t* o) { for (int k = 0; k < 4; k++) o[k] = (uint8_t)((b.s[k] + b.n / 2) / b.n); }
bool quantize256(const std::vector<uint8_t>& px, int w, int h, std::vector<uint8_t>& idx, std::vector<uint8_t>& pal) {
    size_t np = (size_t)w * h;
    std::vector<int32_t> at(1 << 20, -1);
    std::vector<QBucket> bk;
    auto key = [&](size_t i) { const uint8_t* p = &px[i * 4]; return (p[0] >> 3) << 15 | (p[1] >> 3) << 10 | (p[2] >> 3) << 5 | (p[3] >> 3); };
    for (size_t i = 0; i < np; i++) {
        if (px[i * 4 + 3] == 0) continue;
        int k = key(i);
        if (at[k] < 0) { at[k] = (int32_t)bk.size(); bk.push_back(QBucket()); }
        QBucket& b = bk[at[k]];
        b.n++; for (int c = 0; c < 4; c++) b.s[c] += px[i * 4 + c];
    }
    std::vector<std::array<uint8_t, 4>> mean(bk.size());
    for (size_t i = 0; i < bk.size(); i++) q_mean(bk[i], mean[i].data());
    /* boxes = ranges of `order`; split the one with the widest channel x pixels at the weighted median */
    std::vector<int> order(bk.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = (int)i;
    struct Box { int a, b; };
    std::vector<Box> boxes;
    if (!order.empty()) boxes.push_back({ 0, (int)order.size() });
    auto measure = [&](const Box& x, int* ch) {
        int lo[4] = {255, 255, 255, 255}, hi[4] = {0, 0, 0, 0}; uint64_t n = 0;
        for (int i = x.a; i < x.b; i++) { n += bk[order[i]].n; for (int c = 0; c < 4; c++) { lo[c] = std::min(lo[c], (int)mean[order[i]][c]); hi[c] = std::max(hi[c], (int)mean[order[i]][c]); } }
        int best = 0, r = -1;
        for (int c = 0; c < 4; c++) { int v = (hi[c] - lo[c]) * (c == 3 ? 2 : 1); if (v > r) { r = v; best = c; } }
        *ch = best;
        return x.b - x.a < 2 ? 0.0 : (double)r * (double)n;
    };
    while ((int)boxes.size() < 255) {
        int bi = -1, ch = 0; double best = 0;
        for (size_t i = 0; i < boxes.size(); i++) { int c; double v = measure(boxes[i], &c); if (v > best) { best = v; bi = (int)i; ch = c; } }
        if (bi < 0) break;
        Box x = boxes[bi];
        std::sort(order.begin() + x.a, order.begin() + x.b, [&](int p, int q) { return mean[p][ch] < mean[q][ch]; });
        uint64_t tot = 0, run = 0; for (int i = x.a; i < x.b; i++) tot += bk[order[i]].n;
        int m = x.a + 1;
        for (int i = x.a; i < x.b - 1; i++) { run += bk[order[i]].n; m = i + 1; if (run * 2 >= tot) break; }
        boxes[bi] = { x.a, m }; boxes.push_back({ m, x.b });
    }
    int nc = (int)boxes.size() + 1;
    pal.assign((size_t)nc * 4, 0);                       /* color 0 = transparent */
    for (size_t i = 0; i < boxes.size(); i++) {
        QBucket sum; for (int j = boxes[i].a; j < boxes[i].b; j++) { const QBucket& b = bk[order[j]]; sum.n += b.n; for (int c = 0; c < 4; c++) sum.s[c] += b.s[c]; }
        q_mean(sum, &pal[(i + 1) * 4]);
    }
    for (int pass = 0; pass < 3; pass++) {               /* nearest color for every bucket; twice also new means */
        std::vector<QBucket> acc(nc);
        for (size_t i = 0; i < bk.size(); i++) {
            int best = 1, bd = INT32_MAX;
            for (int c = 1; c < nc; c++) { int d = q_dist(mean[i].data(), &pal[c * 4]); if (d < bd) { bd = d; best = c; } }
            bk[i].c = best;
            QBucket& a = acc[best]; a.n += bk[i].n; for (int c = 0; c < 4; c++) a.s[c] += bk[i].s[c];
        }
        if (pass < 2) for (int c = 1; c < nc; c++) if (acc[c].n) q_mean(acc[c], &pal[c * 4]);
    }
    idx.assign(np, 0);
    for (size_t i = 0; i < np; i++) if (px[i * 4 + 3]) idx[i] = (uint8_t)bk[at[key(i)]].c;
    return true;
}

bool write_png(const std::string& path, const std::vector<uint8_t>& px, int w, int h, std::string* why) {
    unsigned char* png = nullptr; size_t n = 0;
    std::vector<uint8_t> idx, pal;
    if (g_pal256) {
        quantize256(px, w, h, idx, pal);
        if (!lib_png_encode_indexed(idx.data(), w, h, pal.data(), (int)pal.size() / 4, &png, &n)) { *why = "brak pamieci na PNG"; return false; }
    } else if (!lib_png_encode(px.data(), w, h, &png, &n)) { *why = "brak pamieci na PNG"; return false; }
    bool ok = write_file(path, png, n);
    free(png);
    if (!ok) *why = "nie zapisuje " + path;
    return ok;
}
bool write_asset_json(const std::string& path, const std::string& source, const std::vector<std::string>& sheets,
                      const std::vector<OFrame>& fr, const std::vector<OAnim>& an, const FtSpr* box, std::string* why) {
    std::string j = "{\"Zrodlo\":" + json_quote(source) + ",\"Arkusze\":[";
    for (size_t i = 0; i < sheets.size(); i++) j += (i ? "," : "") + json_quote(sheets[i]);
    j += "],\n\"Ramki\":[";
    for (size_t i = 0; i < fr.size(); i++) {
        const OFrame& f = fr[i];
        char b[160];
        snprintf(b, sizeof b, "%s{\"A\":%d,\"X\":%d,\"Y\":%d,\"W\":%d,\"H\":%d", i ? (i % 8 ? "," : ",\n") : "", f.a, f.x, f.y, f.w, f.h);
        j += b;
        if (f.hasP) { snprintf(b, sizeof b, ",\"PX\":%d,\"PY\":%d", f.px, f.py); j += b; }
        j += "}";
    }
    j += "]";
    if (box) j += ",\n\"Pudlo\":{\"X\":" + std::to_string(box->boxX) + ",\"Y\":" + std::to_string(box->boxY) + ",\"Z\":" + std::to_string(box->boxZ) + "}";
    if (!an.empty()) {
        j += ",\n\"Animacje\":[";
        for (size_t i = 0; i < an.size(); i++) {
            const OAnim& a = an[i];
            j += std::string(i ? ",\n" : "\n") + "{\"Nazwa\":" + json_quote(a.n->name) + ",\"Kierunki\":" + std::to_string(a.dirs) +
                 ",\"Ramek\":" + std::to_string(a.frames) + ",\"Pierwsza\":" + std::to_string(a.first) +
                 ",\"Petla\":" + (a.n->loop ? "true" : "false") + ",\"Skok\":" + std::to_string(a.n->jump) + ",\"Kroki\":[";
            for (size_t k = 0; k < a.n->steps.size(); k++) {
                const NStep& st = a.n->steps[k];
                j += std::string(k ? "," : "") + "{\"Klatka\":" + std::to_string(st.frame) + ",\"Czas\":" + std::to_string(st.ms);
                if (!st.ev.empty()) {
                    j += ",\"Zdarzenia\":[";
                    for (size_t e = 0; e < st.ev.size(); e++) {
                        j += std::string(e ? "," : "") + "{\"Nazwa\":" + json_quote(st.ev[e].name);
                        if (!st.ev[e].file.empty()) j += ",\"Plik\":" + json_quote(st.ev[e].file);
                        if (!st.ev[e].p.empty()) {
                            j += ",\"P\":[";
                            for (size_t q = 0; q < st.ev[e].p.size(); q++) j += (q ? "," : "") + std::to_string(st.ev[e].p[q]);
                            j += "]";
                        }
                        j += "}";
                    }
                    j += "]";
                }
                j += "}";
            }
            j += "]}";
        }
        j += "]";
    }
    j += "}\n";
    if (!write_file(path, j.data(), j.size())) { *why = "nie zapisuje " + path; return false; }
    return true;
}

bool export_one(const std::string& name, const std::vector<uint8_t>& px, int w, int h, bool hasPoint, int x, int y, std::string* why) {
    std::string dir = export_dir(), b = base_of(name);
    make_dirs(dir);
    if (!write_png(dir + "/" + b + ".png", px, w, h, why)) return false;
    OFrame f; f.w = w; f.h = h; f.hasP = hasPoint; f.px = x; f.py = y;
    return write_asset_json(dir + "/" + b + ".json", source_of(name), { b + ".png" }, { f }, {}, nullptr, why);
}

/* ---------- the export job: a little every frame (the window does not freeze), with a progress bar ----------
   A sprite: the collections of the animations chosen for export, each into its own sheets in a folder named after
   the sprite (<name>/<collection>.png, more as _1, _2 when past 2048 x 2048): a game loads only what it plays.
   The frames are cut to their seen pixels (the point moves with them). The JSON last. */
struct Job {
    bool on = false;
    std::vector<int> queue;                 /* entries still to do (Caly folder) */
    std::string dir;                        /* where to */
    /* the sprite being done */
    bool spr = false;
    std::string name, base;
    FtSpr s;                                /* its own copy: the preview may change meanwhile */
    std::vector<NAnim> anims;
    std::vector<int> colls;
    std::string snd;                        /* the creature part of its sounds */
    bool isSet = false; SetInfo set; int setPX = 0, setPY = 0;      /* a set instead of an FT sprite */
    int sounds = 0;                         /* sound files copied */
    size_t ci = 0;
    std::vector<std::string> sheets;
    std::vector<OFrame> frames;
    std::map<int, int> firstOf;
    int ok = 0, bad = 0, total = 0, doneItems = 0;
    std::string last, what;
};
Job g_job;

std::string file_safe(const std::string& n) {
    std::string r;
    for (char c : n) r += (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
    return r.empty() ? std::string("x") : r;
}

/* frames into sheets of at most 2048 x 2048: <dir>/<sub>.png, <sub>_1.png...; each frame cut to its seen pixels */
struct SheetPacker {
    static const int MAXW = 2048, MAXH = 2048;
    Job& j; std::string sub;
    std::vector<uint8_t> sheet;
    int sx = 0, sy = 0, rowH = 0, usedW = 0, usedH = 0, part = 0;
    SheetPacker(Job& job, const std::string& s) : j(job), sub(s), sheet((size_t)MAXW * MAXH * 4, 0) {}
    bool flush(std::string* why) {
        if (usedW == 0) return true;
        std::vector<uint8_t> cut((size_t)usedW * usedH * 4);
        for (int y = 0; y < usedH; y++) memcpy(&cut[(size_t)y * usedW * 4], &sheet[(size_t)y * MAXW * 4], (size_t)usedW * 4);
        std::string f = sub + (part ? "_" + std::to_string(part) : "") + ".png";
        if (!write_png(j.dir + "/" + f, cut, usedW, usedH, why)) return false;
        j.sheets.push_back(f);
        part++;
        sx = sy = rowH = usedW = usedH = 0;
        std::fill(sheet.begin(), sheet.end(), 0);
        return true;
    }
    /* a cell cw x ch at c0 (rows `stride` pixels apart), its point (px, py) in the cell */
    bool add(const uint8_t* c0, int stride, int cw0, int ch0, int px, int py, std::string* why) {
        if (cw0 > MAXW || ch0 > MAXH) { *why = "klatka wieksza niz arkusz: " + sub; return false; }
        int x0 = cw0, y0 = ch0, x1 = 0, y1 = 0;
        for (int y = 0; y < ch0; y++)
            for (int x = 0; x < cw0; x++)
                if (c0[((size_t)y * stride + x) * 4 + 3]) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x + 1); y1 = std::max(y1, y + 1); }
        if (x1 <= x0) { x0 = y0 = 0; x1 = y1 = 1; }
        int cw = x1 - x0, ch = y1 - y0;
        if (sx + cw > MAXW) { sx = 0; sy += rowH; rowH = 0; }
        if (sy + ch > MAXH) { if (!flush(why)) return false; }
        for (int y = 0; y < ch; y++)
            memcpy(&sheet[((size_t)(sy + y) * MAXW + sx) * 4], c0 + ((size_t)(y0 + y) * stride + x0) * 4, (size_t)cw * 4);
        OFrame o; o.a = (int)j.sheets.size(); o.x = sx; o.y = sy; o.w = cw; o.h = ch; o.hasP = true;
        o.px = px - x0; o.py = py - y0;
        j.frames.push_back(o);
        sx += cw; rowH = std::max(rowH, ch);
        usedW = std::max(usedW, sx); usedH = std::max(usedH, sy + rowH);
        return true;
    }
};

/* one collection into its sheets */
bool pack_collection(Job& j, int c, std::string* why) {
    if (!ft_spr_decode(j.s, c, why)) return false;
    const FtColl& k = j.s.colls[c];
    j.firstOf[c] = (int)j.frames.size();
    SheetPacker pk(j, j.base + "/" + file_safe(k.name.empty() ? "kolekcja" + std::to_string(c) : k.name));
    int sw = k.cellW * k.frames;
    bool r = true;
    for (int d = 0; d < k.dirs && r; d++)
        for (int f = 0; f < k.frames && r; f++) {
            int px, py;
            j.s.pivot(c, f, d, &px, &py);
            r = pk.add(&k.strip[((size_t)d * k.cellH * sw + (size_t)f * k.cellW) * 4], sw, k.cellW, k.cellH, px, py, why);
        }
    r = r && pk.flush(why);
    ft_spr_forget(j.s, c);
    return r;
}

/* one animation of a set: all its directions x frames into <base>/<anim>.png */
bool pack_set_anim(Job& j, int a, std::string* why) {
    j.firstOf[a] = (int)j.frames.size();
    SheetPacker pk(j, j.base + "/" + file_safe(j.set.anims[a].first));
    int fr = j.set.anims[a].second;
    for (size_t d = 0; d < j.set.dirs.size(); d++)
        for (int k = 0; k < fr; k++) {
            size_t same = std::find(j.set.dirs.begin(), j.set.dirs.end(), j.set.dirs[d]) - j.set.dirs.begin();
            if (same < d) { j.frames.push_back(j.frames[j.firstOf[a] + same * fr + k]); continue; }   /* the same picture */
            std::vector<uint8_t> px; int w = 0, h = 0;
            if (!decode(j.set.file(j.base, (int)d, a, k), px, &w, &h, why)) return false;
            if (!pk.add(px.data(), w, w, h, j.setPX, j.setPY, why)) return false;
        }
    return pk.flush(why);
}
bool job_set(Job& j, const std::string& name, int px, int py) {
    j.name = name; j.base = name;
    j.set = g_sets[name]; j.isSet = true; j.setPX = px; j.setPY = py;
    j.anims.clear(); j.colls.clear(); j.sheets.clear(); j.frames.clear(); j.firstOf.clear(); j.ci = 0;
    for (size_t a = 0; a < j.set.anims.size(); a++) {
        NAnim n; n.name = j.set.anims[a].first; n.coll = (int)a; n.loop = true;
        for (int k = 0; k < j.set.anims[a].second; k++) { NStep st; st.frame = k; st.ms = j.set.anims[a].second > 1 ? 67 : 100; n.steps.push_back(st); }
        j.anims.push_back(n); j.colls.push_back((int)a);
    }
    make_dirs(j.dir + "/" + j.base);
    j.spr = true;
    return true;
}

/* starts a sprite: data = its file's bytes, use = which animations (empty = all) */
bool job_sprite(Job& j, const std::string& name, std::vector<uint8_t>&& data, const std::vector<bool>& use, const std::string& snd, std::string* why) {
    j.spr = false; j.isSet = false;
    j.s = FtSpr();
    j.s.data = std::move(data);
    if (!ft_spr_open(j.s, why)) return false;
    j.name = name; j.base = base_of(name);
    j.anims.clear(); j.colls.clear(); j.sheets.clear(); j.frames.clear(); j.firstOf.clear(); j.ci = 0;
    int k = 0;
    for (const FtAnim& a : j.s.anims) {
        if (a.coll < 0) continue;
        bool on = use.empty() || (k < (int)use.size() && use[k]);
        k++;
        if (!on) continue;
        j.anims.push_back(convert(j.s, a));
        for (NStep& st : j.anims.back().steps)      /* "dzwiek" -> its file by FT's names */
            for (NEvent& e : st.ev) {
                if (e.name == "dzwiek" && e.file.empty()) e.file = sound_for(snd, a.name);
                /* steps: FT has <creature>walk / run.wav for some (dog, wolf, robots); others stay silent */
                if ((e.name == "krok L" || e.name == "krok P") && e.file.empty()) {
                    std::string f = sound_for(snd, a.name);
                    if (f.size() > 4 && (f.compare(f.size() - 4, 4, "walk") == 0 || f.compare(f.size() - 3, 3, "run") == 0)) e.file = f;
                }
            }
        if (std::find(j.colls.begin(), j.colls.end(), a.coll) == j.colls.end()) j.colls.push_back(a.coll);
    }
    if (j.anims.empty()) { *why = name + ": nie wybrano zadnej animacji"; return false; }
    make_dirs(j.dir + "/" + j.base);
    j.spr = true;
    return true;
}
bool job_sprite_end(Job& j, std::string* why) {
    std::vector<OAnim> out;
    for (const NAnim& n : j.anims) {
        if (j.isSet) { out.push_back({ &n, (int)j.set.dirs.size(), j.set.anims[n.coll].second, j.firstOf[n.coll] }); continue; }
        const FtColl& k = j.s.colls[n.coll];
        out.push_back({ &n, k.dirs, k.frames, j.firstOf[n.coll] });
    }
    j.spr = false;
    std::vector<std::string> done;                  /* the sounds: next to the folder, zasoby/dzwieki/ */
    std::string to = j.dir.substr(0, j.dir.find_last_of('/')) + "/dzwieki";
    for (const NAnim& n : j.anims)
        for (const NStep& st : n.steps)
            for (const NEvent& e : st.ev)
                if (!e.file.empty() && std::find(done.begin(), done.end(), e.file) == done.end()) {
                    done.push_back(e.file);
                    sound_copy(e.file, to, &j.sounds);
                }
    bool r = write_asset_json(j.dir + "/" + j.base + ".json", source_of(j.name), j.sheets, j.frames, out, j.isSet ? nullptr : &j.s, why);
    j.s = FtSpr();
    return r;
}

void job_start(const std::vector<int>& entries) {
    if (g_projects.empty() || g_job.on) return;
    g_job = Job();
    g_job.on = true;
    g_job.queue = entries;
    g_job.total = (int)entries.size();
    g_job.dir = export_dir();
    make_dirs(g_job.dir);
}
/* some work, at most ~25 ms a frame */
void job_step() {
    if (!g_job.on) return;
    Job& j = g_job;
    Uint32 t0 = SDL_GetTicks();
    std::string why;
    while (SDL_GetTicks() - t0 < 25) {
        if (j.spr) {
            if (j.ci < j.colls.size()) {
                j.what = j.name + ": " + (j.isSet ? j.set.anims[j.colls[j.ci]].first : j.s.colls[j.colls[j.ci]].name);
                if (!(j.isSet ? pack_set_anim(j, j.colls[j.ci], &why) : pack_collection(j, j.colls[j.ci], &why))) { j.spr = false; j.bad++; j.last = why; j.doneItems++; continue; }
                j.ci++;
            } else {
                if (job_sprite_end(j, &why)) j.ok++; else { j.bad++; j.last = why; }
                j.doneItems++;
            }
            continue;
        }
        if (j.queue.empty()) {
            j.on = false;
            g_status = "zapisano " + std::to_string(j.ok) + " do " + j.dir.substr(g_appDir.size() + 1);
            if (j.sounds) g_status += ", dzwiekow " + std::to_string(j.sounds) + " do zasoby/dzwieki";
            if (j.bad) g_status += ", bledow " + std::to_string(j.bad) + " (" + j.last + ")";
            if (!g_editAfter.empty()) {
                std::string why, e = g_editAfter;
                g_editAfter.clear();
                if (j.ok && exists(e) && !anim_edit_open(g_ren, e, &why)) g_status = why;
            }
            return;
        }
        int i = j.queue.front();
        j.queue.erase(j.queue.begin());
        if (i < 0 || i >= (int)g_ents.size()) { j.doneItems++; continue; }
        const std::string name = g_ents[i].name;
        j.what = name;
        if (g_ents[i].kind == K_SPRITE) {
            std::vector<uint8_t> data;
            std::vector<bool> use;
            if (i == g_sel && g_isSpr) { data = g_spr.data; use = g_use; }      /* the shown one: the animations chosen */
            else if (!file_bytes(name, data, &why)) { j.bad++; j.last = why; j.doneItems++; continue; }
            std::string snd = i == g_sel && g_isSpr ? std::string(g_sndPrefix) : sound_prefix_guess(base_of(name));
            if (!job_sprite(j, name, std::move(data), use, lower(snd), &why)) { j.bad++; j.last = why; j.doneItems++; }
            continue;
        }
        if (g_ents[i].kind == K_SET) {
            int x = 0, y = 0;
            if (i == g_sel && g_hasPoint) { x = g_px0; y = g_py0; }       /* the point set by hand */
            else {
                std::vector<uint8_t> px; int w = 0, h = 0;
                if (!decode(g_sets[name].file(name, 0, 0, 0), px, &w, &h, &why)) { j.bad++; j.last = why; j.doneItems++; continue; }
                set_point(w, h, &x, &y);
            }
            job_set(j, name, x, y);
            continue;
        }
        if (g_ents[i].kind == K_IMAGE) {
            std::vector<uint8_t> px; int w = 0, h = 0, x = 0, y = 0;
            bool hp;
            if (i == g_sel && !g_px.empty()) { px = g_px; w = g_w; h = g_h; hp = g_hasPoint; x = g_px0; y = g_py0; }   /* the point set by hand */
            else if (!decode(name, px, &w, &h, &why)) { j.bad++; j.last = why; j.doneItems++; continue; }
            else hp = cfg_point(name, &x, &y);
            if (export_one(name, px, w, h, hp, x, y, &why)) j.ok++; else { j.bad++; j.last = why; }
        }
        j.doneItems++;
    }
}
/* the progress: 0..1 and what is being done */
float job_progress() {
    if (!g_job.on || g_job.total == 0) return 0;
    float in = g_job.spr && !g_job.colls.empty() ? (float)g_job.ci / (g_job.colls.size() + 1) : 0;
    return std::min(1.0f, (g_job.doneItems + in) / g_job.total);
}
void job_ui(float h) {
    if (!g_job.on) return;
    char t[256]; snprintf(t, sizeof t, "eksport: %s", g_job.what.c_str());
    ImGui::ProgressBar(job_progress(), ImVec2(-1, h), t);
}

void export_shown() {
    if (g_projects.empty() || g_sel < 0 || g_job.on) return;
    if (g_isSpr || g_ents[g_sel].kind == K_IMAGE || g_ents[g_sel].kind == K_SET) job_start({ g_sel });
}
void export_folder() {
    if (g_projects.empty() || g_job.on) return;
    std::vector<int> e;
    std::map<std::string, bool> inSet;              /* the pictures of a set go only with the set */
    for (auto& st : g_sets)
        for (size_t d = 0; d < st.second.dirs.size(); d++)
            for (size_t a = 0; a < st.second.anims.size(); a++)
                for (int k = 0; k < st.second.anims[a].second; k++) inSet[st.second.file(st.first, (int)d, (int)a, k)] = true;
    for (int i = 0; i < (int)g_ents.size(); i++) if (showable(g_ents[i].kind) && !(g_ents[i].kind == K_IMAGE && inSet.count(g_ents[i].name))) e.push_back(i);
    job_start(e);
}

/* ---------- drawing ---------- */
void next_image(int d) {
    if (g_ents.empty()) return;
    int n = (int)g_ents.size(), i = g_sel;
    for (int k = 0; k < n; k++) {
        i = ((i < 0 ? (d > 0 ? -1 : 0) : i) + d + n) % n;
        if (showable(g_ents[i].kind)) { show(i); return; }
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
    /* a tap on the picture = its point (a sprite's point is its pivot, from the file) */
    if (!g_isSpr && ImGui::IsItemActive() && !touch_scrolling()) {
        ImVec2 m = ImGui::GetIO().MousePos;
        int x = (int)std::floor((m.x - a.x) / g_scale), y = (int)std::floor((m.y - a.y) / g_scale);
        if (x >= 0 && y >= 0 && x < g_w && y < g_h) { g_px0 = x; g_py0 = y; g_hasPoint = true; }
    }
    if (g_hasPoint) {
        float cx = a.x + (g_px0 + 0.5f) * g_scale, cy = a.y + (g_py0 + 0.5f) * g_scale, r = std::max(6.0f, g_scale * 1.5f);
        ImU32 c = g_isSpr ? IM_COL32(60, 255, 120, 255) : IM_COL32(255, 60, 60, 255);
        dl->AddLine(ImVec2(cx - r * 2, cy), ImVec2(cx - r * 0.5f, cy), c, 2);
        dl->AddLine(ImVec2(cx + r * 0.5f, cy), ImVec2(cx + r * 2, cy), c, 2);
        dl->AddLine(ImVec2(cx, cy - r * 2), ImVec2(cx, cy - r * 0.5f), c, 2);
        dl->AddLine(ImVec2(cx, cy + r * 0.5f), ImVec2(cx, cy + r * 2), c, 2);
        dl->AddRect(ImVec2(cx - g_scale / 2, cy - g_scale / 2), ImVec2(cx + g_scale / 2, cy + g_scale / 2), c);
    }
    if (g_isSpr && g_evTime > 0 && !g_evText.empty()) {     /* the event of the step just shown */
        ImVec2 t(p0.x + 12, p0.y + size.y - ImGui::GetFontSize() * 1.6f);
        ImVec2 ts = ImGui::CalcTextSize(g_evText.c_str());
        dl->AddRectFilled(ImVec2(t.x - 6, t.y - 4), ImVec2(t.x + ts.x + 6, t.y + ts.y + 4), IM_COL32(150, 90, 0, 230), 4);
        dl->AddText(t, IM_COL32(255, 255, 255, 255), g_evText.c_str());
    }
}

/* one line about the sprite: the animation, the direction, the step */
std::string sprite_line() {
    if (!g_isSpr || g_nanims.empty() || g_coll < 0) return "";
    const NAnim& n = g_nanims[g_anim];
    char b[256];
    int on = 0; for (bool u : g_use) on += u;
    snprintf(b, sizeof b, "%s (%d/%d)  kier. %d/%d  krok %d/%d%s%s  |  %s, w eksporcie %d/%d", n.name.c_str(), g_anim + 1, (int)g_nanims.size(), g_sdir + 1,
             g_spr.colls[g_coll].dirs, g_step + 1, (int)n.steps.size(), n.loop ? "  petla" : "", g_paused ? "  PAUZA" : "",
             g_use[g_anim] ? "TA: tak" : "TA: nie", on, (int)g_use.size());
    return b;
}

/* ---------- the console layout: one panel at a time, the pad first, a hint bar of buttons at the bottom ----------
   Lista: the list (D-pad up / down) with the picture beside it; Obraz: the picture over the whole width, the point
   moved with the D-pad. L / R switch the panels. Touch still works on everything (the hints are buttons too). */
enum { P_LIST, P_PICTURE };
int g_panel = P_LIST;
bool g_pointMode;                       /* Obraz: the D-pad moves the point */
PadUI g_pad;

enum { H_UPDOWN, H_OPEN, H_UP, H_EXPORT, H_FOLDER, H_PANEL, H_PROJECT, H_CLOSE, H_PREVNEXT, H_ZOOM, H_POINT, H_DONE, H_NOPOINT,
       H_ANIM, H_DIR, H_PAUSE, H_USE, H_ALL, H_NONE, H_PAL };

void move_cursor(int d) {
    if (g_ents.empty()) return;
    int i = std::max(0, std::min((int)g_ents.size() - 1, (g_sel < 0 ? 0 : g_sel) + d));
    show(i);
    g_scrollTo = true;
}
void open_cursor() {
    if (g_sel < 0 || g_sel >= (int)g_ents.size()) return;
    if (showable(g_ents[g_sel].kind)) { g_panel = P_PICTURE; return; }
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
        case H_PROJECT: choose_project(g_proj + 1); break;
        case H_CLOSE: *open = false; break;
        case H_ZOOM: g_scale = g_scale >= 12 ? 1 : g_scale + 1; break;
        case H_POINT: if (g_tex) { g_pointMode = !g_pointMode; if (g_pointMode && !g_hasPoint) { g_hasPoint = true; g_px0 = g_w / 2; g_py0 = g_h / 2; } } break;
        case H_DONE: g_pointMode = false; break;
        case H_NOPOINT: g_hasPoint = false; g_pointMode = false; break;
        case H_ANIM: sprite_anim(g_anim + 1); break;
        case H_DIR: sprite_dir(1); break;
        case H_PAUSE: g_paused = !g_paused; break;
        case H_USE: if (g_isSpr) g_use[g_anim] = !g_use[g_anim]; break;
        case H_ALL: g_use.assign(g_use.size(), true); break;
        case H_PAL: g_pal256 = !g_pal256; break;
        case H_NONE: g_use.assign(g_use.size(), false); break;
        default: return false;
    }
    return true;
}

bool console_ui() {
    bool open = true;
    sprite_tick();
    job_step();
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
    } else if (g_isSpr) {
        if (p.repeat(PB_LEFT)) sprite_anim(g_anim - 1);
        if (p.repeat(PB_RIGHT)) sprite_anim(g_anim + 1);
        if (p.repeat(PB_UP)) sprite_dir(-1);
        if (p.repeat(PB_DOWN)) sprite_dir(1);
        if (p.pressed(PB_A)) g_paused = !g_paused;
        if (p.pressed(PB_Y)) g_use[g_anim] = !g_use[g_anim];
        if (p.pressed(PB_B)) g_panel = P_LIST;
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

    float bodyH = avail.y - barH * 2 - sp * 3 - (g_status.empty() && !g_job.on ? 0 : fs + sp);
    if (g_panel == P_LIST) {
        float listW = std::floor(avail.x * 0.48f);
        ImGui::BeginChild("zasoby_k_lista", ImVec2(listW, bodyH), ImGuiChildFlags_Borders);
        touch_scroll();
        touch_block_begin();
        int go = -1;
        for (int i = 0; i < (int)g_ents.size(); i++) {
            const Ent& e = g_ents[i];
            std::string l = e.kind == K_UP ? "\xe2\x86\x90 .. (wyżej)" : e.kind == K_DIR ? "[" + e.name + "]" : e.kind == K_ARCHIVE ? "{" + e.name + "}" :
                            e.kind == K_SET ? e.name + "  <" + std::to_string(g_sets[e.name].dirs.size()) + " kier.>" : e.name;
            ImGui::PushID(i);
            if (e.kind == K_OTHER) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            else if (e.kind == K_SPRITE || e.kind == K_SET) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 1, 0.65f, 1));
        else if (e.kind == K_ANIM) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.75f, 0.4f, 1));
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
        if (g_isSpr) ImGui::TextDisabled("%s", sprite_line().c_str());
        else if (g_tex) {
            ImGui::Text("%d x %d", g_w, g_h);
            ImGui::SameLine();
            if (g_hasPoint) ImGui::TextDisabled("punkt %d, %d", g_px0, g_py0); else ImGui::TextDisabled("bez punktu");
        } else if (g_sel >= 0 && g_sel < (int)g_ents.size() && !showable(g_ents[g_sel].kind))
            ImGui::TextDisabled(g_ents[g_sel].kind == K_OTHER ? "tego jeszcze nie otwiera" : "A otwiera");
        else ImGui::TextDisabled(" ");
        g_fit = true;
        canvas(ImGui::GetContentRegionAvail());
        ImGui::EndChild();
    } else {
        ImGui::BeginChild("zasoby_k_obraz", ImVec2(0, bodyH));
        if (g_isSpr) { ImGui::Text("%s", g_ents[g_sel].name.c_str()); ImGui::SameLine(); ImGui::TextDisabled("  %s", sprite_line().c_str()); }
        else if (g_tex) {
            ImGui::Text("%s  %d x %d", g_ents[g_sel].name.c_str(), g_w, g_h);
            ImGui::SameLine();
            if (g_pointMode) ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "  punkt %d, %d - przesuwa D-pad", g_px0, g_py0);
            else if (g_hasPoint) ImGui::TextDisabled("  punkt %d, %d", g_px0, g_py0);
            else ImGui::TextDisabled("  bez punktu");
        }
        canvas(ImGui::GetContentRegionAvail());
        ImGui::EndChild();
    }
    if (g_job.on) job_ui(fs);
    else if (!g_status.empty()) ImGui::TextDisabled("%s", g_status.c_str());

    /* the hint bar */
    ImGui::Separator();
    std::vector<PadHint> h;
    if (g_panel == P_LIST) {
        h.push_back({ "A", "Otwórz", H_OPEN });
        h.push_back({ "B", "Wyżej", H_UP });
        if (g_tex) h.push_back({ "X", "Eksportuj", H_EXPORT });
        h.push_back({ "Y", "Cały folder", H_FOLDER });
        h.push_back({ "", g_pal256 ? "Paleta 256: tak" : "Paleta 256: nie", H_PAL });
    } else if (g_isSpr) {
        h.push_back({ "\xe2\x86\x90\xe2\x86\x92", "Animacja", H_ANIM });
        h.push_back({ "\xe2\x86\x91\xe2\x86\x93", "Kierunek", H_DIR });
        h.push_back({ "A", g_paused ? "Graj" : "Pauza", H_PAUSE });
        h.push_back({ "Y", g_use[g_anim] ? "Pomiń tę" : "Dodaj tę", H_USE });
        h.push_back({ "", "Wszystkie", H_ALL });
        h.push_back({ "", "Żadna", H_NONE });
        h.push_back({ "X", "Eksportuj", H_EXPORT });
        h.push_back({ "B", "Lista", H_UP });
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
       MS_STUDIO_ZASOBY_SEL = the picture shown, MS_STUDIO_ZASOBY_EXPORT = export it at start (without _SEL: the whole folder) */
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
        if (const char* l = getenv("MS_STUDIO_ZASOBY_ANIM")) {     /* only these animations go into the export: "StandWalk,StandBreathe" */
            std::string all = std::string(",") + l + ",";
            for (size_t k = 0; k < g_nanims.size(); k++) g_use[k] = all.find("," + g_nanims[k].name + ",") != std::string::npos;
        }
        if (getenv("MS_STUDIO_ZASOBY_PAL")) g_pal256 = true;
        if (const char* pr = getenv("MS_STUDIO_ZASOBY_PROJ"))      /* the project for this run only (not remembered) */
            for (size_t i = 0; i < g_projects.size(); i++) if (g_projects[i] == pr) g_proj = (int)i;  /* 256-color palette sheets */
        if (getenv("MS_STUDIO_ZASOBY_EXPORT")) { if (getenv("MS_STUDIO_ZASOBY_SEL")) export_shown(); else export_folder(); }
    }
    if (const char* a = getenv("MS_STUDIO_ANIM")) {          /* the animation editor at the start (screenshots) */
        static bool once; std::string why;
        if (!once && !anim_edit_open(g_ren, g_appDir + "/" + a, &why)) g_status = why;
        once = true;
    }
}

void assets_pad(int dx, int dy) {
    if (studio_compact()) return;       /* the console layout reads the pad itself (padui.h) */
    if (dx) next_image(dx);
    else if (dy) next_image(dy);
}

/* "Edytuj animacje" (the game's file is there) or "Eksportuj i edytuj" */
void edit_button(float big) {
    std::string js = export_dir() + "/" + base_of(g_ents[g_sel].name) + ".json";
    ImGui::Spacing();
    bool there = exists(js);
    ImGui::BeginDisabled(g_job.on);
    if (ImGui::Button(there ? "Edytuj animacje" : "Eksportuj i edytuj", ImVec2(-1, big))) {
        std::string why;
        if (there) { if (!anim_edit_open(g_ren, js, &why)) g_status = why; }
        else { g_editAfter = js; export_shown(); }
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s\n%s", there ? "Edytor animacji, plik gry:" : "Najpierw eksport, potem edytor; plik gry:", js.substr(g_appDir.size() + 1).c_str());
}

bool assets_ui() {
    if (anim_edit_active()) { if (!anim_edit_ui()) list_place(); return true; }
    if (studio_compact()) return console_ui();
    bool open = true;
    sprite_tick();
    job_step();
    float fs = ImGui::GetFontSize(), big = ImGui::GetFrameHeight() * 1.5f, sp = ImGui::GetStyle().ItemSpacing.x;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    static float listW = 0, stripW = 0;                 /* dragged by the bars between the columns */
    if (listW == 0) { listW = fs * 12; stripW = fs * 8.5f; }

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
        std::string l = e.kind == K_UP ? "\xe2\x86\x90 .." : e.kind == K_DIR ? "[" + e.name + "]" : e.kind == K_ARCHIVE ? "{" + e.name + "}" :
                            e.kind == K_SET ? e.name + "  <" + std::to_string(g_sets[e.name].dirs.size()) + " kier.>" : e.name;
        ImGui::PushID(i);
        if (e.kind == K_OTHER) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        else if (e.kind == K_SPRITE || e.kind == K_SET) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 1, 0.65f, 1));
        else if (e.kind == K_ANIM) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.75f, 0.4f, 1));
        else if (e.kind != K_IMAGE) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.8f, 1, 1));
        if (ImGui::Selectable(l.c_str(), i == g_sel, 0, ImVec2(0, fs * 1.5f)) && e.kind != K_OTHER) go = i;
        if (e.kind != K_IMAGE) ImGui::PopStyleColor();
        ImGui::PopID();
    }
    touch_block_end();
    ImGui::EndChild();
    ImGui::EndChild();
    if (go >= 0) enter(go);
    ui_splitter("##dziel_lista", &listW, 1, avail.y, fs * 6, avail.x - stripW - fs * 12);

    /* middle: the picture */
    ImGui::BeginChild("zasoby_obraz", ImVec2(avail.x - listW - stripW - sp * 2, avail.y));
    {
        auto B = [&](const char* l, float w) { bool r = ImGui::Button(l, ImVec2(w, big)); ImGui::SameLine(); return r; };
        if (B("<", fs * 2.6f)) next_image(-1);
        if (B(">", fs * 2.6f)) next_image(1);
        float zw = fs * 2.6f;
        if (B("-", zw)) g_scale = std::max(1.0f, g_scale - 1);
        if (B("+", zw)) g_scale = std::min(16.0f, g_scale + 1);
        if (B("[ ]", zw)) g_fit = true;
        ImGui::BeginGroup();
        if (g_isSpr) {
            ImGui::Text("%s  %d x %d", g_ents[g_sel].name.c_str(), g_w, g_h);
            ImGui::TextDisabled("%s", sprite_line().c_str());
        } else if (g_tex && g_ents[g_sel].kind == K_SET) {
            const SetInfo& si = g_sets[g_ents[g_sel].name];
            std::string an;
            for (auto& a : si.anims) an += (an.empty() ? "" : ", ") + a.first + " " + std::to_string(a.second);
            ImGui::Text("%s  (zestaw: %d kier., %s)", g_ents[g_sel].name.c_str(), (int)si.dirs.size(), an.c_str());
            ImGui::TextDisabled("punkt %d, %d dla wszystkich klatek (stuknij obrazek, by zmienic)", g_px0, g_py0);
        } else if (g_tex) {
            ImGui::Text("%s  %d x %d", g_ents[g_sel].name.c_str(), g_w, g_h);
            if (g_hasPoint) ImGui::TextDisabled("punkt %d, %d (stuknij obrazek, by zmienic)", g_px0, g_py0);
            else ImGui::TextDisabled("bez punktu (stuknij obrazek, by ustawic)");
        } else ImGui::TextDisabled(" ");
        ImGui::EndGroup();
        canvas(ImGui::GetContentRegionAvail());
    }
    ImGui::EndChild();
    ui_splitter("##dziel_pasek", &stripW, -1, avail.y, fs * 6, avail.x - listW - fs * 12);

    /* right: big buttons */
    ImGui::BeginChild("zasoby_pasek", ImVec2(0, avail.y), ImGuiChildFlags_Borders);
    if (g_projects.empty()) ImGui::TextWrapped("Brak projektu gry (folder z Program.cs) - nie ma dokad eksportowac.");
    else {
        /* where to: the game's project and its folder (zasoby/<the source folder>/) */
        ImGui::TextDisabled("Eksportuj do projektu:");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##projekt", g_projects[g_proj].c_str())) {
            for (int i = 0; i < (int)g_projects.size(); i++) if (ImGui::Selectable(g_projects[i].c_str(), i == g_proj)) choose_project(i);
            ImGui::EndCombo();
        }
        ImGui::PushTextWrapPos();
        ImGui::TextDisabled("do folderu %s/", export_dir().substr(g_appDir.size() + 1 + g_projects[g_proj].size() + 1).c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        ImGui::BeginDisabled(!g_tex || g_job.on);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.45f, 0.22f, 1));
        std::string ex = "Eksportuj \xe2\x86\x92 " + g_projects[g_proj];
        if (ImGui::Button(ex.c_str(), ImVec2(-1, big))) export_shown();
        ImGui::PopStyleColor();
        ImGui::EndDisabled();
        bool anyImg = false;
        for (const Ent& e : g_ents) if (showable(e.kind)) { anyImg = true; break; }
        ImGui::BeginDisabled(!anyImg || g_job.on);
        if (ImGui::Button("Caly folder", ImVec2(-1, big))) export_folder();
        ImGui::Checkbox("Paleta 256 kolorow", &g_pal256);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("stratnie, pliki ok. 5x mniejsze");
        ImGui::EndDisabled();
        if (g_isSpr) {
            float hw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
            ImGui::Spacing();
            ImGui::TextDisabled("animacja");
            if (ImGui::Button("<##a", ImVec2(hw, big))) sprite_anim(g_anim - 1);
            ImGui::SameLine();
            if (ImGui::Button(">##a", ImVec2(hw, big))) sprite_anim(g_anim + 1);
            ImGui::TextDisabled("kierunek");
            if (ImGui::Button("<##k", ImVec2(hw, big))) sprite_dir(-1);
            ImGui::SameLine();
            if (ImGui::Button(">##k", ImVec2(hw, big))) sprite_dir(1);
            if (ImGui::Button(g_paused ? "Graj" : "Pauza", ImVec2(-1, big))) g_paused = !g_paused;
            bool u = g_use[g_anim];
            if (ImGui::Checkbox("ta w eksporcie", &u)) g_use[g_anim] = u;
            if (ImGui::Button("Wszystkie", ImVec2(hw, 0))) g_use.assign(g_use.size(), true);
            ImGui::SameLine();
            if (ImGui::Button("Zadna", ImVec2(hw, 0))) g_use.assign(g_use.size(), false);
            ImGui::TextDisabled("dzwieki stwora:");
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##snd", g_sndDir.empty() ? "brak FT/dzwieki/game" : "np. deathclaw", g_sndPrefix, sizeof g_sndPrefix);
            if (ImGui::IsItemHovered()) {
                int n = 0; std::string pre = lower(g_sndPrefix);
                for (const std::string& f : g_sndFiles) if (!pre.empty() && f.compare(0, pre.size(), pre) == 0) n++;
                ImGui::SetTooltip("%s\nplikow %s*.wav: %d\n(zdarzenie \"dzwiek\" dostaje <ten tekst><akcja>, np. attack)",
                                  g_sndDir.empty() ? "nie ma folderu z dzwiekami FT" : g_sndDir.substr(g_appDir.size() + 1).c_str(), pre.c_str(), n);
            }
            edit_button(big);
        } else {
            if (g_sel >= 0 && g_ents[g_sel].kind == K_SET) edit_button(big);
            ImGui::BeginDisabled(!g_hasPoint);
            if (ImGui::Button("Bez punktu", ImVec2(-1, big))) g_hasPoint = false;
            ImGui::EndDisabled();
        }
    }
    ImGui::Spacing();
    if (ImGui::Button("Zamknij", ImVec2(-1, big))) open = false;
    if (g_job.on) { ImGui::Spacing(); job_ui(big); }
    else if (!g_status.empty()) { ImGui::Spacing(); ImGui::PushTextWrapPos(); ImGui::TextDisabled("%s", g_status.c_str()); ImGui::PopTextWrapPos(); }
    ImGui::EndChild();
    return open;
}
