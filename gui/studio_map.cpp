/* MiniSharpNX Studio - the map editor, prototypes E1 (view, move) and E2 (the tile catalogue: palette, insert,
   delete); see studio_map.h. The catalogue (FT/kafle next to the programs, made by sdk/examples/EksportKafli) is
   read a category at a time; a tile put from it is written to mapa.json by its FT name: {"Kafel": "...", X, Y, Z}. */
#include "studio_map.h"
#include "json_mini.h"
#include "touch.h"
#include <SDL.h>
#include "imgui.h"
#include <string>
#include <vector>
#include <map>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <cstring>
#include <cstdint>
#include <cstdarg>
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
#include "iso_sort.h"
#include "navi.h"
}

/* the game "Graj" starts (sdk/examples/GrajMapa and the .spr reader), built into the program like Studio's font */
#define STR_(x) #x
#define STR(x) STR_(x)
#ifdef _WIN32
#define RODATA ".section .rdata,\"dr\"\n"
#else
#define RODATA ".section .rodata\n"
#endif
#define PLAY_FILE(sym, file) \
    __asm__(RODATA ".global " #sym "\n.balign 16\n" #sym ":\n.incbin \"" STR(EX_DIR) "/" file "\"\n" \
            ".global " #sym "_end\n" #sym "_end:\n.byte 0\n.text\n"); \
    extern "C" const char sym[], sym##_end[];
PLAY_FILE(ms_play_prog, "GrajMapa/Program.cs")
PLAY_FILE(ms_play_postac, "GrajMapa/Postac.cs")
PLAY_FILE(ms_play_sprajt, "GrajMapa/SprajtFT.cs")
PLAY_FILE(ms_play_gra, "GrajMapa/Gra.cs")
PLAY_FILE(ms_play_znal, "GrajMapa/Znaleziska.cs")
PLAY_FILE(ms_play_baza, "GrajMapa/Baza.cs")
PLAY_FILE(ms_play_ftsprite, "SprajtyFT/czytnik/FtSprite.cs")

namespace {

struct Frame { int img = -1, px = 0, py = 0, pw = 0, ph = 0; float ax = 0, ay = 0; };
struct Spr {
    std::string name;
    std::vector<Frame> frames;          /* animation: the frames after the first one (the sprite itself), "Klatki" */
    float ax = 0, ay = 0, dx = 0, dy = 0, z = 0, sx = 1, sy = 1, sz = 1;
    int cell = 0, px = 0, py = 0, pw = 0, ph = 0;
    bool invisible = false;             /* FT "Invisible Tile": the editor's blockers */
    bool zone = false;                  /* a zone ("Pudlo" in mapa.json): an empty box, no picture; each has its own Spr (own size) */
    int var = -1, rot = -1;             /* its groups of variants (g_vars): all numbers / the same number turned, -1 none */
    mutable int tagGuess = -1;          /* Studio PC: the tag its category gives (worked out once) */
};
struct Img {
    std::string file, path;             /* path: where it is read from (catalogue sheets are not in the map's folder) */
    bool cat = false;                   /* a sheet of the tile catalogue */
    int cw = 0, ch = 0, w = 0, h = 0;
    float scale = 1;
    std::vector<Spr> spr;
    std::map<int, int> byCell;
    SDL_Texture* tex = nullptr;
};
struct Obj {
    int img = -1, spr = -1, id = -1, json = -1;     /* json: the index in "Obiekty" */
    float x = 0, y = 0, z = 0;
    std::string script;                 /* "Skrypt": the class of the game that runs it; "" = a plain tile */
    std::vector<std::pair<std::string, std::string>> props;    /* "Wlasciwosci": texts for the script (nazwa, opis, cel...) */
    bool del = false;                   /* deleted (kept for undo; left out when saving) */
    bool hide = false;                  /* hidden in the editor (Studio PC's Hierarchy), not saved; still blocks */
    std::string grp;                    /* "Grupa": the group it belongs to (Studio PC, like Unity's empty parent), "" none */
};
enum UndoKind { U_MOVE, U_ADD, U_DEL, U_PROPS, U_TILE, U_GROUP };
/* group: undone together (a rectangle); U_PROPS: the script and properties before a change */
struct Undo {
    int obj; float x, y, z; int kind = U_MOVE; int group = 0;
    int img = -1, spr = -1;             /* U_TILE: the tile before (Wersja) */
    std::string script; std::vector<std::pair<std::string, std::string>> props;
    std::string grp;                    /* U_GROUP: the group before */
};
/* the tile catalogue: categories from kategorie.json; a category's sheets are added to g_imgs when first needed */
struct Cat { std::string name; int tiles = 0, sheets = 0; bool loaded = false; int img0 = -1, nimg = 0; };

enum View { V_SPRITES, V_BOXES, V_BOTH };
enum Step { S_SPRITE, S_GRID, S_ONE };

SDL_Renderer* g_ren;
IsoSort* g_iso;
std::string g_appDir, g_dir, g_status;
std::vector<std::string> g_maps;        /* folders with mapa.json */
float g_tile = 6, g_ratio = 0.5f, g_angle = 45, g_unitZ = 7;
std::vector<Img> g_imgs;
std::vector<Obj> g_objs;
std::vector<int> g_ofId;                /* the sorter's id -> object */
JVal g_root;                            /* mapa.json as read: written back with new X, Y, Z */
JVal g_meta;                            /* the map's iso.json as read: its sheets for the game (arkusz_N.png) made on save */
std::vector<Undo> g_undo;
std::vector<Undo> g_redo;               /* undone steps (Studio PC: Ponow); emptied by a new change */
std::vector<int> g_order;               /* the last frame's drawing order (objects) */
int g_sel = -1, g_view = V_SPRITES, g_step = S_SPRITE;
std::vector<int> g_multi;               /* Studio PC: the others selected with g_sel (Shift + klik, ramka); g_sel = the main one */
int g_layer = 0;                        /* the layer shown on top */
bool g_allLayers = true, g_showInvisible = false, g_dirty, g_hideBelow;   /* hideBelow: layers under the chosen one hidden, not dimmed */
float g_base = 127, g_layerH = 12;      /* layers: from the ground, every layerH units */
float g_zoom = 2.5f, g_panX, g_panY;    /* g_pan: the base pixel in the canvas' middle */
double g_blockedUntil = -100;
int g_blocker = -1;                     /* the object that stopped the last move (shown red, even on a hidden layer) */
bool g_collide = true;
const float STEPS[] = { 0.1f, 0.25f, 0.5f, 1, 2, 3, 6, 12 };
int g_stepIdx = 3;                      /* the preset nearest the fixed step (for - / +) */
float g_stepVal = 1;                    /* the fixed step (when not "Sprajt"); Studio PC can type any */
void step_preset(int d) {                /* - / +: the next preset below / above the current value */
    int n = (int)(sizeof STEPS / sizeof STEPS[0]), k = d > 0 ? 0 : n - 1;
    if (d > 0) { while (k < n - 1 && STEPS[k] <= g_stepVal + 0.001f) k++; }
    else { while (k > 0 && STEPS[k] >= g_stepVal - 0.001f) k--; }
    g_stepIdx = k; g_stepVal = STEPS[k];
}
std::string g_askOpen;                  /* a map to open after the question about unsaved changes */
std::string g_newDir;                   /* g_askOpen is a new map: its folder is made only after the answer */
char g_newName[64];                     /* "Nowa mapa" on the PC (no system keyboard): the name typed in the list */
bool g_newForm;
bool g_newRandom;                       /* the new map gets random terrain (gen_terrain) */
std::string g_newErr;
int (*g_askText)(const char* header, char* out, int cap);   /* the console's keyboard (swkbd), null on the PC */
bool g_dragging, g_touchPan; ImVec2 g_dragFrom; float g_panFromX, g_panFromY;   /* touchPan: the finger only moves the view */
int g_padDx, g_padDy;
bool g_pickMap;                         /* the list of maps shown instead of the view */
std::vector<Cat> g_cats;
std::string g_catDir;                   /* FT/kafle */
int g_cat = -1;                         /* the category in the palette; CAT_TERRAINS / CAT_GROUPS: FreeFT's groups */
const int CAT_TERRAINS = -2, CAT_GROUPS = -3;
bool g_pickCat;                         /* the list of categories shown instead of the view */
std::map<std::string, std::pair<int, int>> g_byName;     /* catalogue tile name (lower case) -> image, sprite */
std::vector<std::pair<int, int>> g_pal;                  /* the palette: image, sprite */
std::string g_palFocus;                 /* Studio PC: the selected object's tile (lower case), lit in the palette */
bool g_palScroll;                       /* scroll the palette to it once */
std::map<int, JVal> g_stash;            /* mapa.json entries of deleted objects (back if the delete is undone) */
const float GRID = 6;                   /* FT: floors 6 x 6 */
/* tile animations: one frame counter for all (like FreeFT's Tile::setFrameCounter); g_animFrame >= 0 = fixed (checks) */
const float TILE_FPS = 10;
int g_animFrame = -1;
/* the tile in hand (from the palette): drawn see-through, moves freely; collision is checked only when it is put */
/* mode (as FreeFT's tile editor): 0 the tile itself (+ variants by name), 1 a terrain from "Tereny" (the rectangle
   puts transitions on its edge, [F]illing holes), 2 a group from "Grupy" (random tiles of the group, [R]andom) */
struct Ghost { bool on = false; int img = -1, spr = -1; float x = 0, y = 0, z = 0; int mode = 0; } g_gh;
/* moving a selected object: with the lock (stops at neighbours) or free (through them; when it is let go and collides,
   it goes back to where it was taken from) */
bool g_freeMove;
/* the rectangle: "Prostokat od tu" fixes a corner at the tile in hand; moving it spans cells of the tile's size from
   there; Postaw fills the free ones (colliding ones are left out), one undo step for all */
struct Rect { bool on = false; float ax = 0, ay = 0; } g_rect;
struct RectCell { float x, y, z; bool hit; int img, spr; };
/* variants: floors of the catalogue that differ only in the number (and for middle tiles the direction) of
   "<stem>_<nr>_<NE|NW|SE|SW>", worked out from the names when a category is read; the rectangle picks one at random
   for each cell (the same pick in the preview and when put; a new draw after each put) */
std::vector<std::vector<std::pair<int, int>>> g_vars;
int g_varMode = 1;
/* transitions (the idea of FreeFT's TilesEditor::fillHoles, with its groups: FT/kafle/grupy.json made by
   tools/ft_grupy.py): a group = the surface on the 8 places of a tile's rim (0 side -X, 1 corner -X-Y, 2 side -Y,
   3 corner +X-Y, 4 side +X, 5 corner +X+Y, 6 side +Y, 7 corner -X+Y: FreeFT's (x, z) is our (-Y, -X) - checked on the
   FT maps, where the rims of neighbours agree in 99.3% of 640 000 cells this way, 91-95% in the other 7). A rectangle of a uniform group's tile: each cell
   reads what its neighbours (on the map, or cells worked out before it) say about its rim and gets a tile whose rim
   fits - the transitions on the edge; the rest gets random tiles of the main group. */
struct TGroup { int side[8]; std::vector<int> clean, dirty; };
struct TEntry { std::string name; int group = -1; bool dirty = false; int img = -2, spr = -1; };   /* img -2: not looked up yet */
std::vector<TGroup> g_tg;
std::vector<TEntry> g_te;
std::map<std::string, int> g_teByName;  /* lower-case name -> entry */
bool g_trans = true;
int g_transCells;                       /* cells of the rectangle that got a transition */
const int RIM[8][2] = { { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 } };                      /* 0 none, 1 turned (the same number, other directions), 2 all numbers */
unsigned g_varSeed = 1;
std::vector<RectCell> g_cells;          /* worked out again only when something changed (17 000 objects x cells) */
const int RECT_MAX = 30;
int g_groupSeq;
/* gravity: after a move sideways the tile in hand / the selected object comes down onto the highest top under it
   (it steps onto things up to CLIMB higher than its bottom: floors, kerbs; the tile in hand onto things up to its own
   height - one box on another - but not onto roofs above it); Postaw drops it first; with nothing
   under it, it stays where it is (also below 0: no ground level stops it) and the plumb line shows it in red */
bool g_gravity = true;
/* "Grunt" written in mapa.json (new maps): the ground catches what falls onto it from above, like a floor; what is
   below it (cellars) is not lifted onto it. Maps without it (FT): no floor at the ground level. */
bool g_groundFloor;
int g_naviSeq;                          /* + 1 on each load: the walking map is made again */
const float CLIMB = 1;
float g_fromX, g_fromY, g_fromZ;        /* where the selected object was taken from */
size_t g_undoMark;                      /* the undo list's length when it was taken */
int collides(const float b[6], int skip = -1);
std::string short_name_of(int i);

bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool exists(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; }
std::string read_all(const std::string& p) {
    std::string t;
    if (FILE* f = fopen(p.c_str(), "rb")) { char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) t.append(b, n); fclose(f); }
    return t;
}
void find_maps(const std::string& dir, int depth) {
    if (exists(dir + "/mapa.json")) g_maps.push_back(dir);
    if (depth >= 4) return;
    std::vector<std::string> sub;
    if (DIR* d = opendir(dir.c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (!n.empty() && n[0] != '.' && n != "build" && is_dir(dir + "/" + n)) sub.push_back(n);
        }
        closedir(d);
    }
    std::sort(sub.begin(), sub.end());
    for (const std::string& n : sub) find_maps(dir + "/" + n, depth + 1);
}

/* game projects: folders next to the programs with Program.cs and mapy/. With one chosen (g_proj) the editor
   lists only its maps and puts new ones in <project>/mapy; g_proj empty = every map found (FT, mapy/, ...) */
std::string g_proj;
bool is_project(const std::string& p) { return exists(p + "/Program.cs") && is_dir(p + "/mapy"); }
std::vector<std::string> list_projects() {
    std::vector<std::string> r;
    if (DIR* d = opendir(g_appDir.c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (!n.empty() && n[0] != '.' && is_project(g_appDir + "/" + n)) r.push_back(g_appDir + "/" + n);
        }
        closedir(d);
    }
    std::sort(r.begin(), r.end());
    return r;
}
/* the project a path is in: the first folder under appDir, if that one is a project */
std::string project_of(const std::string& path) {
    if (path.compare(0, g_appDir.size() + 1, g_appDir + "/") != 0) return "";
    size_t e = path.find('/', g_appDir.size() + 1);
    std::string p = path.substr(0, e);
    return is_project(p) ? p : "";
}
void choose_project(const std::string& p) {
    g_proj = p;
    g_maps.clear();
    find_maps(p.empty() ? g_appDir : p + "/mapy", 0);
}
std::string proj_name() { return g_proj.empty() ? "" : g_proj.substr(g_proj.find_last_of('/') + 1); }

/* a diary of loading on the card (mapa_log.txt next to the programs): what was read, skipped, made into textures */
void mlog(const char* fmt, ...) {
    if (g_appDir.empty()) return;
    if (FILE* f = fopen((g_appDir + "/mapa_log.txt").c_str(), "a")) {
        va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
        fputc('\n', f);
        fclose(f);
    }
}
/* Studio PC (map_pc_*): the editor in Unity-like panels */
bool g_pc;                              /* opened by Studio PC: the scene's right-click menu, "Graj stad" */
bool g_selChanged;                      /* the scene or the Hierarchy changed the selection (the Inspector follows) */
bool g_hereMode;                        /* "Graj stad": the next click in the scene is where the player stands */
bool g_playHere; float g_herePt[3];     /* the place picked; Studio takes it (map_pc_take_play_here) */
bool g_hierScroll;                      /* the Hierarchy scrolls to the selected object */
bool g_zManual;                         /* Studio PC: the height of the tile in hand set by hand (Z +/-): no height magnet */
float g_pcLift;                         /* Studio PC: the ghost's height above the top under the pointer (Shift + wheel, PgUp/PgDn) */
float g_ctxBx, g_ctxBy;                 /* the right click (base px), for its menu */
int g_noTex, g_logFrames;               /* g_logFrames: frames after a load still written to the diary */                            /* sprites the last frame could not draw: their sheet has no texture */

const Spr& spr_of(const Obj& o) { return g_imgs[o.img].spr[o.spr]; }
/* zones: empty boxes with a script (triggers). They live in one image of their own without a picture ("#strefy"),
   one Spr each (its size); they block nothing (other tiles go through them) and are not floors */
int g_zoneImg = -1;
bool is_zone(const Obj& o) { return o.img >= 0 && o.img == g_zoneImg; }
int zone_spr(float sx, float sy, float sz) {
    if (g_zoneImg < 0) { Img im; im.file = "#strefy"; g_imgs.push_back(im); g_zoneImg = (int)g_imgs.size() - 1; }
    Spr sp; sp.name = "Strefa"; sp.zone = true; sp.sx = sx; sp.sy = sy; sp.sz = sz;
    g_imgs[g_zoneImg].spr.push_back(sp);
    return (int)g_imgs[g_zoneImg].spr.size() - 1;
}
/* not in the way of others: a zone, or an invisible tile while those are hidden */
bool not_solid(const Obj& o) { return is_zone(o) || (!g_showInvisible && spr_of(o).invisible); }
void box_of(const Obj& o, float b[6]) {
    const Spr& s = spr_of(o);
    b[0] = o.x + s.dx; b[1] = o.y + s.dy; b[2] = o.z + s.z; b[3] = s.sx; b[4] = s.sy; b[5] = s.sz;
}
int layer_of(const Obj& o) {
    float b[6]; box_of(o, b);
    return (int)std::floor((b[2] - g_base) / g_layerH + 0.25f);
}
/* where layer n starts: a quarter of a layer below base + n * layerH (FT roofs at 138..141 stay whole on layer 1) */
float layer_start(int n) { return g_base + (n - 0.25f) * g_layerH; }
/* where the player starts (mapa.json "Start": the corner of its 3 x 3 cells); without it: the middle of the view */
bool g_hasStart, g_startMode;           /* g_startMode: the next tap sets it */
float g_start[3];
bool cut_away(const Obj& o, float wz);
float work_z();
bool hidden_by_layer(const Obj& o) {
    if (cut_away(o, work_z())) return true;
    if (g_allLayers) return false;
    int l = layer_of(o);
    return l > g_layer || (g_hideBelow && l < g_layer);
}
/* the cut-away (like FT's occluders, but automatic): what begins more than g_cutH above the working height is not
   drawn - ceilings, roofs, upper floors; the working height = the bottom of the tile in hand, else of the selected
   object, else the ground; lifting a tile with Z + shows what is up there */
bool g_cut = true;
float g_cutH = 10;
float work_z() {
    if (g_pc) return g_allLayers ? g_base : g_base + g_layer * g_layerH;   /* Studio PC: the layer, not the mouse (no flicker) */
    if (g_gh.on) return g_gh.z + g_imgs[g_gh.img].spr[g_gh.spr].z;
    if (g_sel >= 0) { float b[6]; box_of(g_objs[g_sel], b); return b[2]; }
    return g_base;
}
bool cut_away(const Obj& o, float wz) {
    if (!g_cut) return false;
    float b[6]; box_of(o, b);
    return b[2] > wz + g_cutH;
}
bool hidden(const Obj& o) {
    if (g_sel >= 0 && &o == &g_objs[g_sel]) return false;     /* the object in hand is always seen */
    if (o.hide) return true;
    if (!g_showInvisible && spr_of(o).invisible) return true;
    static float wz; static int frame = -1;             /* once a frame, not for each of 17 000 objects */
    if (frame != ImGui::GetFrameCount()) { frame = ImGui::GetFrameCount(); wz = work_z(); }
    if (cut_away(o, wz)) return true;
    if (g_allLayers) return false;
    int l = layer_of(o);
    return l > g_layer || (g_hideBelow && l < g_layer);
}

void put_in_sorter(int i, bool moving) {
    Obj& o = g_objs[i];
    float b[6]; box_of(o, b);
    if (o.id >= 0) iso_remove(g_iso, o.id);
    o.id = iso_add(g_iso, b[0], b[1], b[2], b[3], b[4], b[5], moving);
    if (o.id >= (int)g_ofId.size()) g_ofId.resize(o.id + 1, -1);
    if (o.id >= 0) g_ofId[o.id] = i;
}

void free_all() {
    g_gh.on = false;
    for (Img& i : g_imgs) if (i.tex) SDL_DestroyTexture(i.tex);
    g_imgs.clear(); g_objs.clear(); g_ofId.clear(); g_undo.clear(); g_redo.clear(); g_order.clear();
    g_zoneImg = -1;
    for (Cat& c : g_cats) { c.loaded = false; c.img0 = -1; c.nimg = 0; }   /* its sheets were in g_imgs */
    g_byName.clear(); g_pal.clear(); g_stash.clear(); g_vars.clear();
    for (TEntry& e : g_te) { e.img = -2; e.spr = -1; }      /* their sheets were in g_imgs */
    g_sel = -1; g_dirty = false;
    if (g_iso) iso_clear(g_iso);
}

void center_view() {
    if (g_objs.empty()) { g_panX = g_panY = 0; return; }
    double sx = 0, sy = 0;
    for (const Obj& o : g_objs) { float x, y; iso_to_screen(g_iso, o.x, o.y, o.z, &x, &y); sx += x; sy += y; }   /* deleted too: only at load */
    g_panX = (float)(sx / g_objs.size()); g_panY = (float)(sy / g_objs.size());
}

std::string lower(std::string t) { for (char& c : t) c = (char)std::tolower((unsigned char)c); return t; }

/* ---------- Tagi (Studio PC): what kind a tile is - Podloga, Sciana, Obiekt... ----------
   one per tile name (all its copies), in <project>/tagi.json {"Tagi":{"<tile name>":"Sciana",...}}; saved with the
   scene. By default a tile has what its category says (FT: "Vault FLOORS", "Bos WALLS", "...OBJECTS"); the file
   keeps only the changes made by hand ("Brak" = no tag on purpose); nothing to go by = BRAK */
enum { TAG_NONE, TAG_FLOOR, TAG_WALL, TAG_OBJ, TAG_ROOF, TAG_STAIRS, TAG_N };
const char* TAG_NAME[TAG_N] = { "BRAK", "Podłoga", "Ściana", "Obiekt", "Dach", "Schody" };
const char* TAG_KEY[TAG_N] = { "Brak", "Podloga", "Sciana", "Obiekt", "Dach", "Schody" };
std::map<std::string, int> g_tags;      /* lower-case tile name -> tag set by hand */
std::map<std::string, std::string> g_tagCase;   /* lower-case -> the name as written (for the file) */
std::string g_tagsFile;
bool g_tagsDirty;
int g_selFilter = -1;                   /* "Zaznaczaj": -1 everything, a tag (TAG_NONE = without one), TAG_N = zones */
void tags_load(const std::string& file) {
    g_tags.clear(); g_tagCase.clear(); g_tagsFile = file; g_tagsDirty = false;
    JVal j;
    if (!json_parse(read_all(file), j) || j.t != 4) return;
    const JVal* t = j.get("Tagi");
    if (!t || t->t != 4) return;
    for (auto& p : t->o)
        for (int k = 0; k < TAG_N; k++)
            if (p.second.t == 2 && p.second.s == TAG_KEY[k]) { g_tags[lower(p.first)] = k; g_tagCase[lower(p.first)] = p.first; }
    mlog("tagi: %d z %s", (int)g_tags.size(), file.c_str());
}
bool tags_save() {
    if (!g_tagsDirty || g_tagsFile.empty()) return true;
    std::string out = "{\"Tagi\":{";
    bool first = true;
    for (auto& p : g_tags) {
        out += first ? "\n  " : ",\n  "; first = false;
        out += json_quote(g_tagCase[p.first]) + ":" + json_quote(TAG_KEY[p.second]);
    }
    out += "\n}}\n";
    FILE* f = fopen(g_tagsFile.c_str(), "wb");
    if (!f) { mlog("tagi: BLAD zapisu %s", g_tagsFile.c_str()); return false; }
    fwrite(out.data(), 1, out.size(), f);
    fclose(f);
    g_tagsDirty = false;
    return true;
}
/* the tag from the name: the category's folder first ("VAULT/Vault OBJECTS/..WALLdeco" is an object), then the file */
int tag_guess(const std::string& name) {
    std::string n = lower(name);
    size_t sl = n.find_last_of('/');
    std::string part[2] = { sl == std::string::npos ? "" : n.substr(0, sl), sl == std::string::npos ? n : n.substr(sl + 1) };
    for (const std::string& t : part) {
        if (t.find("floor") != std::string::npos || t.find("podlog") != std::string::npos) return TAG_FLOOR;
        if (t.find("roof") != std::string::npos || t.find("dach") != std::string::npos) return TAG_ROOF;
        if (t.find("stair") != std::string::npos || t.find("ladder") != std::string::npos || t.find("schod") != std::string::npos) return TAG_STAIRS;
        if (t.find("object") != std::string::npos || t.find("obiekt") != std::string::npos) return TAG_OBJ;
        if (t.find("wall") != std::string::npos || t.find("scian") != std::string::npos) return TAG_WALL;
    }
    return TAG_NONE;
}
bool tag_by_hand(const std::string& name) { return !g_tags.empty() && g_tags.count(lower(name)); }
int tag_of(const std::string& name) {
    if (!g_tags.empty()) { auto it = g_tags.find(lower(name)); if (it != g_tags.end()) return it->second; }
    return tag_guess(name);
}
int tag_of(const Spr& s) {              /* the category's tag is kept in the Spr (the filter asks every frame) */
    if (!g_tags.empty()) { auto it = g_tags.find(lower(s.name)); if (it != g_tags.end()) return it->second; }
    if (s.tagGuess < 0) s.tagGuess = tag_guess(s.name);
    return s.tagGuess;
}
/* by hand; the same as the category's = back to the category's (out of the file) */
void tag_set(const std::string& name, int t) {
    std::string k = lower(name);
    if (t == tag_guess(name)) { if (!g_tags.erase(k)) return; g_tagCase.erase(k); }
    else { if (tag_by_hand(name) && g_tags[k] == t) return; g_tags[k] = t; g_tagCase[k] = name; }
    g_tagsDirty = true;
}
/* does object i go through the "Zaznaczaj" filter */
bool sel_passes(int i) {
    if (g_selFilter < 0) return true;
    const Obj& o = g_objs[i];
    if (is_zone(o)) return g_selFilter == TAG_N;
    return g_selFilter != TAG_N && tag_of(spr_of(o)) == g_selFilter;
}

/* the images and sprites of an iso.json ("Obrazy"), read from folder dir, added to g_imgs; textures made at once */
void add_sheets(const JVal& meta, const std::string& dir, bool cat) {
    int base = (int)g_imgs.size();
    if (const JVal* a = meta.get("Obrazy"))
        for (const JVal& o : a->a) {
            Img im;
            im.file = o.str("Plik"); im.path = dir + "/" + im.file; im.cat = cat;
            im.cw = (int)o.num("KomorkaSzer", 0); im.ch = (int)o.num("KomorkaWys", 0);
            im.scale = (float)o.num("Skala", 1);
            if (im.scale <= 0) im.scale = 1;
            if (const JVal* ss = o.get("Sprajty"))
                for (const JVal& s : ss->a) {
                    Spr p;
                    p.cell = (int)s.num("Komorka", 0); p.name = s.str("Nazwa");
                    p.ax = (float)s.num("KotwicaX", 0); p.ay = (float)s.num("KotwicaY", 0);
                    p.dx = (float)s.num("DX", 0); p.dy = (float)s.num("DY", 0); p.z = (float)s.num("Z", 0);
                    p.sx = (float)s.num("SX", 1); p.sy = (float)s.num("SY", 1); p.sz = (float)s.num("SZ", 1);
                    p.px = (int)s.num("PX", 0); p.py = (int)s.num("PY", 0); p.pw = (int)s.num("PW", 0); p.ph = (int)s.num("PH", 0);
                    p.invisible = p.name.find("Invisible") != std::string::npos;
                    im.byCell[p.cell] = (int)im.spr.size();
                    im.spr.push_back(p);
                }
            const char* why = nullptr;
            unsigned char* px = image_load_file(im.path.c_str(), &im.w, &im.h, &why);
            if (px && g_ren) {
                im.tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, im.w, im.h);
                if (im.tex) {
                    SDL_UpdateTexture(im.tex, nullptr, px, im.w * 4);
                    SDL_SetTextureBlendMode(im.tex, SDL_BLENDMODE_BLEND);
                }
            }
            mlog("   %s: sprajtow %d, obraz %dx%d %s, tekstura %s %s", im.path.c_str(), (int)im.spr.size(), im.w, im.h,
                 px ? "ok" : (why ? why : "BLAD"), im.tex ? "ok" : "BRAK", im.tex ? "" : SDL_GetError());
            if (px) image_free_pixels(px);
            if (im.cw <= 0) im.cw = std::max(1, im.w);
            if (im.ch <= 0) im.ch = std::max(1, im.h);
            g_imgs.push_back(im);
        }
    /* the animation frames, now that all the sheets of this folder are known (a frame may be on a later sheet) */
    int anim = 0;
    if (const JVal* a = meta.get("Obrazy"))
        for (size_t oi = 0; oi < a->a.size() && base + (int)oi < (int)g_imgs.size(); oi++) {
            const JVal* ss = a->a[oi].get("Sprajty");
            if (!ss) continue;
            Img& im = g_imgs[base + oi];
            for (size_t si = 0; si < ss->a.size() && si < im.spr.size(); si++) {
                const JVal* kl = ss->a[si].get("Klatki");
                if (!kl || kl->t != 3) continue;
                for (const JVal& f : kl->a) {
                    Frame fr;
                    std::string file = f.str("Plik");
                    for (int k = base; k < (int)g_imgs.size(); k++) if (g_imgs[k].file == file) { fr.img = k; break; }
                    if (fr.img < 0) continue;
                    fr.px = (int)f.num("PX", 0); fr.py = (int)f.num("PY", 0); fr.pw = (int)f.num("PW", 0); fr.ph = (int)f.num("PH", 0);
                    fr.ax = (float)f.num("KotwicaX", 0); fr.ay = (float)f.num("KotwicaY", 0);
                    im.spr[si].frames.push_back(fr);
                }
                if (!im.spr[si].frames.empty()) anim++;
            }
        }
    if (anim) mlog("   %s: animowanych %d", dir.c_str(), anim);
}

/* ---------- the tile catalogue ---------- */
void read_categories() {
    g_cats.clear();
    g_catDir = g_appDir + "/FT/kafle";
    JVal j;
    if (!json_parse(read_all(g_catDir + "/kategorie.json"), j) || j.t != 3) { mlog("   katalog kafli: brak %s/kategorie.json", g_catDir.c_str()); return; }
    for (const JVal& c : j.a) {
        Cat k; k.name = c.str("Nazwa"); k.tiles = (int)c.num("Kafli", 0); k.sheets = (int)c.num("Arkuszy", 0);
        if (!k.name.empty()) g_cats.push_back(k);
    }
    mlog("   katalog kafli: %d kategorii", (int)g_cats.size());
    g_tg.clear(); g_te.clear(); g_teByName.clear();
    JVal gj;
    if (json_parse(read_all(g_catDir + "/grupy.json"), gj) && gj.t == 4) {
        if (const JVal* a = gj.get("Grupy"))
            for (const JVal& g : a->a) {
                TGroup t;
                for (int k = 0; k < 8; k++) t.side[k] = k < (int)g.a.size() ? (int)g.a[k].n : -1;
                g_tg.push_back(t);
            }
        if (const JVal* a = gj.get("Kafle"))
            for (const JVal& k : a->a) {
                TEntry e; e.name = k.str("Nazwa"); e.group = (int)k.num("Grupa", -1); e.dirty = k.num("Brudny", 0) != 0;
                if (e.group < 0 || e.group >= (int)g_tg.size()) continue;
                int id = (int)g_te.size();
                (e.dirty ? g_tg[e.group].dirty : g_tg[e.group].clean).push_back(id);
                g_teByName[lower(e.name)] = id;
                g_te.push_back(e);
            }
    }
    mlog("   grupy przejsc: %d grup, %d kafli", (int)g_tg.size(), (int)g_te.size());
}
void load_category(int c) {
    if (c < 0 || c >= (int)g_cats.size() || g_cats[c].loaded) return;
    Cat& k = g_cats[c];
    std::string dir = g_catDir + "/" + k.name;
    JVal meta;
    k.loaded = true;
    if (!json_parse(read_all(dir + "/iso.json"), meta) || meta.t != 4) { mlog("   kategoria %s: BLAD iso.json", k.name.c_str()); return; }
    Uint32 t0 = SDL_GetTicks();
    k.img0 = (int)g_imgs.size();
    add_sheets(meta, dir, true);
    k.nimg = (int)g_imgs.size() - k.img0;
    for (int i = k.img0; i < k.img0 + k.nimg; i++)
        for (size_t s = 0; s < g_imgs[i].spr.size(); s++) g_byName[lower(g_imgs[i].spr[s].name)] = { i, (int)s };
    /* the variants of floors: the key = folder + stem (+ direction, unless a middle tile) + footprint */
    std::map<std::string, std::vector<std::pair<int, int>>> groups, turned;
    for (int i = k.img0; i < k.img0 + k.nimg; i++)
        for (size_t s = 0; s < g_imgs[i].spr.size(); s++) {
            const Spr& p = g_imgs[i].spr[s];
            std::string low = lower(p.name);
            size_t sl = low.find_last_of('/');
            std::string base = sl == std::string::npos ? low : low.substr(sl + 1);
            if (base.find("_floor_") == std::string::npos) continue;
            size_t u2 = base.find_last_of('_');
            if (u2 == std::string::npos || u2 == 0) continue;
            std::string dir = base.substr(u2 + 1);
            if (dir != "ne" && dir != "nw" && dir != "se" && dir != "sw") continue;
            size_t u1 = base.find_last_of('_', u2 - 1);
            if (u1 == std::string::npos) continue;
            std::string num = base.substr(u1 + 1, u2 - u1 - 1);
            if (num.empty() || num.find_first_not_of("0123456789") != std::string::npos) continue;
            std::string stem = base.substr(0, u1);
            bool middle = stem.find("centre") != std::string::npos || stem.find("center") != std::string::npos ||
                          stem.find("flat") != std::string::npos || stem.find("plain") != std::string::npos ||
                          stem.find("patch") != std::string::npos;
            char fp[48]; snprintf(fp, sizeof fp, "|%g|%g", p.sx, p.sy);
            std::string folder = sl == std::string::npos ? "" : low.substr(0, sl);
            groups[folder + "/" + stem + (middle ? "" : "_" + dir) + fp].push_back({ i, (int)s });
            if (middle) turned[folder + "/" + stem + "_" + num + fp].push_back({ i, (int)s });   /* the numbers differ in shade */
        }
    int nv = 0;
    for (auto& gr : groups) {
        if (gr.second.size() < 2) continue;
        for (auto& e : gr.second) g_imgs[e.first].spr[e.second].var = (int)g_vars.size();
        g_vars.push_back(gr.second);
        nv++;
    }
    for (auto& gr : turned) {
        if (gr.second.size() < 2) continue;
        for (auto& e : gr.second) g_imgs[e.first].spr[e.second].rot = (int)g_vars.size();
        g_vars.push_back(gr.second);
    }
    if (nv) mlog("   kategoria %s: grup odmian %d", k.name.c_str(), nv);
    mlog("   kategoria %s: %d arkuszy, %u ms", k.name.c_str(), k.nimg, SDL_GetTicks() - t0);
}
/* the category of an FT tile name, as EksportKafli makes it: the first two folders ("Inne" = none) */
int category_of(const std::string& name) {
    std::vector<std::string> part;
    size_t a = 0, b;
    while ((b = name.find('/', a)) != std::string::npos) { part.push_back(name.substr(a, b - a)); a = b + 1; }
    std::string c = part.empty() ? "Inne" : part.size() == 1 ? part[0] : part[0] + "/" + part[1];
    c = lower(c);
    for (size_t i = 0; i < g_cats.size(); i++) if (lower(g_cats[i].name) == c) return (int)i;
    return -1;
}
bool find_tile(const std::string& name, int* img, int* spr) {
    load_category(category_of(name));
    auto it = g_byName.find(lower(name));
    if (it == g_byName.end()) return false;
    *img = it->second.first; *spr = it->second.second;
    return true;
}
bool tg_tile(int e, int* img, int* spr);
bool tg_uniform(int g) { for (int k = 1; k < 8; k++) if (g_tg[g].side[k] != g_tg[g].side[0]) return false; return true; }
void choose_category(int c) {
    g_cat = c;
    g_pal.clear();
    if (c == CAT_TERRAINS || c == CAT_GROUPS) {     /* one tile of each (uniform) group, like FreeFT's grouped list */
        for (size_t g = 0; g < g_tg.size(); g++) {
            if (c == CAT_TERRAINS && !tg_uniform((int)g)) continue;
            const std::vector<int>& es = g_tg[g].clean.empty() ? g_tg[g].dirty : g_tg[g].clean;
            int img, spr;
            for (int e : es) if (tg_tile(e, &img, &spr)) { g_pal.push_back({ img, spr }); break; }
        }
        return;
    }
    if (c < 0) return;
    load_category(c);
    const Cat& k = g_cats[c];
    for (int i = k.img0; i >= 0 && i < k.img0 + k.nimg; i++)
        for (size_t s = 0; s < g_imgs[i].spr.size(); s++) g_pal.push_back({ i, (int)s });
    std::sort(g_pal.begin(), g_pal.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        return g_imgs[a.first].spr[a.second].cell < g_imgs[b.first].spr[b.second].cell; });
}

void load(const std::string& dir) {
    free_all();
    g_naviSeq++;
    g_dir = dir;
    g_root = JVal();            /* the parser adds to what is there: without this the previous map's objects stayed */
    g_meta = JVal();
    std::string mapText = read_all(dir + "/mapa.json");
    bool okMap = json_parse(mapText, g_root);
    const JVal* ob = g_root.get("Obiekty");
    mlog("== %s: mapa.json %d B, parse %s, typ %d, Obiekty %d", dir.c_str(), (int)mapText.size(), okMap ? "ok" : "BLAD", g_root.t,
         ob ? (int)ob->a.size() : -1);
    if (!okMap || g_root.t != 4) { g_status = "mapa.json: nie umiem przeczytac"; g_root = JVal(); return; }
    std::string cat = g_root.str("Katalog");
    if (cat.empty()) cat = "iso.json";
    JVal meta;
    std::string catText = read_all(dir + "/" + cat);
    bool okCat = json_parse(catText, meta);
    mlog("   %s %d B, parse %s", cat.c_str(), (int)catText.size(), okCat ? "ok" : "BLAD");
    if (!okCat || meta.t != 4) { g_status = cat + ": nie umiem przeczytac"; return; }
    g_meta = meta;
    g_tile = (float)meta.num("Kafel", 32); g_ratio = (float)meta.num("Proporcja", 0.5);
    g_angle = (float)meta.num("Kat", 45); g_unitZ = (float)meta.num("JednostkaZ", 32);
    if (g_tile <= 0) g_tile = 32;
    if (g_ratio <= 0) g_ratio = 0.5f;
    if (g_angle == 0) g_angle = 45;
    iso_setup(g_iso, g_tile, g_ratio, g_angle, g_unitZ);
    add_sheets(meta, dir, false);
    int skipped = 0;
    if (const JVal* a = g_root.get("Obiekty"))
        for (size_t k = 0; k < a->a.size(); k++) {
            const JVal& j = a->a[k];
            Obj o; o.json = (int)k; o.script = j.str("Skrypt"); o.grp = j.str("Grupa");
            if (const JVal* w = j.get("Wlasciwosci")) if (w->t == 4)
                for (auto& q : w->o) if (q.second.t == 2) o.props.push_back({ q.first, q.second.s });
            std::string file = j.str("Obraz"), tile = j.str("Kafel");
            if (const JVal* pb = j.get("Pudlo")) if (pb->t == 4) {     /* a zone: only its box */
                o.spr = zone_spr((float)pb->num("X", 6), (float)pb->num("Y", 6), (float)pb->num("Z", 4));
                o.img = g_zoneImg;
                o.x = (float)j.num("X", 0); o.y = (float)j.num("Y", 0); o.z = (float)j.num("Z", 0);
                g_objs.push_back(o);
                continue;
            }
            if (!tile.empty()) {                /* a tile of the catalogue, by its name */
                if (find_tile(tile, &o.img, &o.spr)) {
                    o.x = (float)j.num("X", 0); o.y = (float)j.num("Y", 0); o.z = (float)j.num("Z", 0);
                    g_objs.push_back(o);
                    continue;
                }
                if (file.empty()) {             /* not in the catalogue and no sheet of the map: lost */
                    if (skipped < 5) mlog("   pominiety %d: Kafel '%s' (nie ma w katalogu)", (int)k, tile.c_str());
                    skipped++; continue;
                }
                o.img = o.spr = -1;             /* the map's own sheet (made on save) instead */
            }
            for (size_t i = 0; i < g_imgs.size(); i++) if (g_imgs[i].file == file) o.img = (int)i;
            if (o.img >= 0) {
                auto it = g_imgs[o.img].byCell.find((int)j.num("Komorka", 0));
                if (it != g_imgs[o.img].byCell.end()) o.spr = it->second;
            }
            if (o.spr < 0) {
                if (skipped < 5) mlog("   pominiety %d: Obraz '%s' (obraz %d), Komorka %g", (int)k, file.c_str(), o.img, j.num("Komorka", -1));
                skipped++; continue;
            }
            o.x = (float)j.num("X", 0); o.y = (float)j.num("Y", 0); o.z = (float)j.num("Z", 0);
            g_objs.push_back(o);
        }
    /* the ground = the lowest bottom with at least 10% of the boxes (not simply the most common one: an FT bunker
       has a ceiling of black tiles above it, more of them than of the floor below) */
    std::map<int, int> zs;
    for (const Obj& o : g_objs) { float b[6]; box_of(o, b); zs[(int)std::floor(b[2])]++; }
    int best = 0;
    for (auto& p : zs) if (p.second > best) { best = p.second; g_base = (float)p.first; }
    for (auto& p : zs) if (p.second * 10 >= (int)g_objs.size()) { g_base = (float)p.first; break; }
    if (g_objs.empty()) g_base = 0;     /* an empty map: nothing to measure (not the previous map's ground) */
    g_hasStart = g_startMode = false;
    if (const JVal* st = g_root.get("Start")) if (st->t == 4) {
        g_hasStart = true;
        g_start[0] = (float)st->num("X", 0); g_start[1] = (float)st->num("Y", 0); g_start[2] = (float)st->num("Z", 0);
    }
    g_groundFloor = false;
    if (const JVal* gr = g_root.get("Grunt")) if (gr->t == 1) { g_base = (float)gr->n; g_groundFloor = true; }   /* set in mapa.json */
    for (size_t i = 0; i < g_objs.size(); i++) put_in_sorter((int)i, false);
    center_view();
    g_layer = 0; g_allLayers = true;    /* all: a fixed layer height hides most of a hilly map (15 of 103 FT maps lost >30%) */
    char b[160];
    snprintf(b, sizeof b, "wczytano %d obiektow%s", (int)g_objs.size(), skipped ? " (czesc bez sprajta pominieta)" : "");
    g_status = b;
    mlog("   wczytano %d, pominieto %d, grunt %g", (int)g_objs.size(), skipped, g_base);
    g_logFrames = 3;
}

/* ---------- writing mapa.json back ---------- */
void write_val(std::string& out, const JVal& v) {
    char b[48];
    switch (v.t) {
        case 1:
            if (v.n == std::floor(v.n) && std::fabs(v.n) < 1e15) snprintf(b, sizeof b, "%.0f", v.n);
            else snprintf(b, sizeof b, "%.9g", v.n);
            out += b; break;
        case 2: out += json_quote(v.s); break;
        case 3:
            out += '[';
            for (size_t i = 0; i < v.a.size(); i++) { if (i) out += ','; write_val(out, v.a[i]); }
            out += ']'; break;
        case 4:
            out += '{';
            for (size_t i = 0; i < v.o.size(); i++) { if (i) out += ','; out += json_quote(v.o[i].first); out += ':'; write_val(out, v.o[i].second); }
            out += '}'; break;
        case 5: out += v.n ? "true" : "false"; break;
        default: out += "null";
    }
}
void set_num(JVal& o, const char* k, float v) {
    for (auto& p : o.o) if (p.first == k) { p.second.t = 1; p.second.n = v; return; }
    JVal n; n.t = 1; n.n = v; o.o.push_back({ k, n });
}
/* ---------- the map's sheets for the game ---------- */
JVal jnum(double v) { JVal j; j.t = 1; j.n = v; return j; }
JVal jstr(const std::string& v) { JVal j; j.t = 2; j.s = v; return j; }
void jset(JVal& o, const char* k, const JVal& v) {
    for (auto& p : o.o) if (p.first == k) { p.second = v; return; }
    o.o.push_back({ k, v });
}
bool is_map_sheet(const std::string& f) { return f.compare(0, 7, "arkusz_") == 0; }
/* the catalogue tiles used on the map packed into arkusz_N.png (2048 wide, shelves) next to mapa.json, with their
   animation frames, and listed in the map's iso.json - so the game (IsoMapa) reads the map without the catalogue.
   Done again only when a tile is used that the sheets do not have. at: (img, spr) -> (sheet file, cell). */
bool build_sheets(std::map<std::pair<int, int>, std::pair<std::string, int>>& at) {
    std::vector<std::pair<int, int>> used;
    {
        std::map<std::string, std::pair<int, int>> byName;
        for (const Obj& o : g_objs) if (!o.del && o.img >= 0 && g_imgs[o.img].cat) byName[lower(g_imgs[o.img].spr[o.spr].name)] = { o.img, o.spr };
        for (auto& p : byName) used.push_back(p.second);
    }
    if (used.empty()) return true;
    if (g_meta.t != 4) { g_meta = JVal(); g_meta.t = 4; }
    JVal* obr = nullptr;
    for (auto& p : g_meta.o) if (p.first == "Obrazy") obr = &p.second;
    if (!obr) { JVal a; a.t = 3; g_meta.o.push_back({ "Obrazy", a }); obr = &g_meta.o.back().second; }
    /* what the sheets of the last save have */
    std::map<std::string, std::pair<std::string, int>> have;
    for (const JVal& im : obr->a)
        if (is_map_sheet(im.str("Plik")))
            if (const JVal* ss = im.get("Sprajty"))
                for (const JVal& sp : ss->a) have[lower(sp.str("Nazwa"))] = { im.str("Plik"), (int)sp.num("Komorka", 0) };
    bool all = true;
    for (auto& u : used) {
        auto h = have.find(lower(g_imgs[u.first].spr[u.second].name));
        if (h == have.end()) { all = false; break; }
        at[u] = h->second;
    }
    if (all) { mlog("   arkusze mapy bez zmian (%d kafli)", (int)used.size()); return true; }
    at.clear();
    Uint32 t0 = SDL_GetTicks();
    /* the pieces: each used tile's first frame and its animation frames */
    struct Piece { int src, px, py, pw, ph, sheet = 0, x = 0, y = 0; };
    std::vector<Piece> pc;
    std::vector<std::vector<int>> pieceOf(used.size());
    for (size_t u = 0; u < used.size(); u++) {
        const Spr& sp = g_imgs[used[u].first].spr[used[u].second];
        pieceOf[u].push_back((int)pc.size()); pc.push_back({ used[u].first, sp.px, sp.py, sp.pw, sp.ph });
        for (const Frame& f : sp.frames) { pieceOf[u].push_back((int)pc.size()); pc.push_back({ f.img, f.px, f.py, f.pw, f.ph }); }
    }
    const int W = 2048;
    std::vector<int> order(pc.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = (int)i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return pc[a].ph > pc[b].ph; });
    int sheet = 0, x = 0, y = 0, shelf = 0;
    std::vector<int> sheetH(1, 0);
    for (int i : order) {
        Piece& p = pc[i];
        if (x + p.pw + 1 > W) { x = 0; y += shelf + 1; shelf = 0; }
        if (y + p.ph + 1 > W) { sheet++; x = y = shelf = 0; sheetH.push_back(0); }
        p.sheet = sheet; p.x = x; p.y = y;
        x += p.pw + 1; shelf = std::max(shelf, p.ph);
        sheetH[sheet] = std::max(sheetH[sheet], y + p.ph);
    }
    /* the pixels: each catalogue sheet read once */
    std::vector<std::vector<unsigned char>> buf(sheetH.size());
    for (size_t k = 0; k < buf.size(); k++) buf[k].assign((size_t)W * std::max(1, sheetH[k]) * 4, 0);
    std::map<int, std::vector<int>> bySrc;
    for (size_t i = 0; i < pc.size(); i++) bySrc[pc[i].src].push_back((int)i);
    for (auto& b : bySrc) {
        int w, h; const char* why = nullptr;
        unsigned char* px = image_load_file(g_imgs[b.first].path.c_str(), &w, &h, &why);
        if (!px) { g_status = "nie umiem przeczytac " + g_imgs[b.first].path; mlog("   ARKUSZE: %s", g_status.c_str()); return false; }
        for (int i : b.second) {
            const Piece& p = pc[i];
            for (int r = 0; r < p.ph && p.py + r < h; r++)
                memcpy(&buf[p.sheet][((size_t)(p.y + r) * W + p.x) * 4], &px[((size_t)(p.py + r) * w + p.px) * 4], (size_t)std::min(p.pw, w - p.px) * 4);
        }
        image_free_pixels(px);
    }
    std::vector<JVal> keep;                 /* the map's own sheets stay, the old arkusz_ ones go */
    for (const JVal& im : obr->a) if (!is_map_sheet(im.str("Plik"))) keep.push_back(im);
    std::vector<JVal> sheets(buf.size());
    for (size_t k = 0; k < buf.size(); k++) {
        char fn[32]; snprintf(fn, sizeof fn, "arkusz_%d.png", (int)k);
        unsigned char* png; size_t len;
        if (!lib_png_encode(buf[k].data(), W, std::max(1, sheetH[k]), &png, &len)) { g_status = "za malo pamieci na arkusz"; return false; }
        FILE* f = fopen((g_dir + "/" + fn).c_str(), "wb");
        bool ok = f && fwrite(png, 1, len, f) == len;
        if (f) fclose(f);
        free(png);
        if (!ok) { g_status = std::string("nie umiem zapisac ") + fn; return false; }
        JVal& j = sheets[k]; j.t = 4;
        jset(j, "Plik", jstr(fn)); jset(j, "KomorkaSzer", jnum(0)); jset(j, "KomorkaWys", jnum(0)); jset(j, "Skala", jnum(1));
        JVal sp; sp.t = 3; jset(j, "Sprajty", sp);
    }
    for (int k = (int)buf.size(); k < 64; k++) {   /* sheets of a bigger set before */
        char fn[32]; snprintf(fn, sizeof fn, "/arkusz_%d.png", k);
        if (remove((g_dir + fn).c_str()) != 0) break;
    }
    std::vector<int> cells(buf.size(), 0);
    for (size_t u = 0; u < used.size(); u++) {
        const Spr& s = g_imgs[used[u].first].spr[used[u].second];
        const Piece& p0 = pc[pieceOf[u][0]];
        char fn[32]; snprintf(fn, sizeof fn, "arkusz_%d.png", p0.sheet);
        JVal j; j.t = 4;
        int cell = cells[p0.sheet]++;
        jset(j, "Komorka", jnum(cell)); jset(j, "Nazwa", jstr(s.name));
        jset(j, "KotwicaX", jnum(s.ax)); jset(j, "KotwicaY", jnum(s.ay));
        jset(j, "DX", jnum(s.dx)); jset(j, "DY", jnum(s.dy)); jset(j, "Z", jnum(s.z));
        jset(j, "SX", jnum(s.sx)); jset(j, "SY", jnum(s.sy)); jset(j, "SZ", jnum(s.sz));
        jset(j, "PX", jnum(p0.x)); jset(j, "PY", jnum(p0.y)); jset(j, "PW", jnum(p0.pw)); jset(j, "PH", jnum(p0.ph));
        if (s.frames.size()) {
            JVal kl; kl.t = 3;
            for (size_t f = 0; f < s.frames.size(); f++) {
                const Piece& pf = pc[pieceOf[u][f + 1]];
                char ff[32]; snprintf(ff, sizeof ff, "arkusz_%d.png", pf.sheet);
                JVal k; k.t = 4;
                jset(k, "Plik", jstr(ff)); jset(k, "PX", jnum(pf.x)); jset(k, "PY", jnum(pf.y)); jset(k, "PW", jnum(pf.pw)); jset(k, "PH", jnum(pf.ph));
                jset(k, "KotwicaX", jnum(s.frames[f].ax)); jset(k, "KotwicaY", jnum(s.frames[f].ay));
                kl.a.push_back(k);
            }
            jset(j, "Klatki", kl);
        }
        for (auto& q : sheets[p0.sheet].o) if (q.first == "Sprajty") q.second.a.push_back(j);
        at[used[u]] = { fn, cell };
    }
    obr->a = keep;
    for (JVal& j : sheets) obr->a.push_back(j);
    jset(g_meta, "Kafel", jnum(g_tile)); jset(g_meta, "Proporcja", jnum(g_ratio)); jset(g_meta, "Kat", jnum(g_angle)); jset(g_meta, "JednostkaZ", jnum(g_unitZ));
    std::string out;
    write_val(out, g_meta);
    std::string cat = g_root.str("Katalog");
    if (cat.empty()) cat = "iso.json";
    FILE* f = fopen((g_dir + "/" + cat).c_str(), "wb");
    if (!f) { g_status = "nie umiem zapisac " + cat; return false; }
    fwrite(out.data(), 1, out.size(), f); fclose(f);
    mlog("   ARKUSZE MAPY: %d kafli, %d kawalkow, %d arkuszy, %u ms", (int)used.size(), (int)pc.size(), (int)buf.size(), SDL_GetTicks() - t0);
    return true;
}

void save() {
    if (g_pc) tags_save();
    std::map<std::pair<int, int>, std::pair<std::string, int>> sheetOf;
    if (!build_sheets(sheetOf)) return;     /* the status says why; mapa.json stays as it was */
    JVal* a = nullptr;
    for (auto& p : g_root.o) if (p.first == "Obiekty") a = &p.second;
    if (!a) { JVal n; n.t = 3; g_root.o.push_back({ "Obiekty", n }); a = &g_root.o.back().second; }
    /* new objects get an entry (a catalogue tile by name, others by image and cell), deleted ones are left out */
    std::vector<char> drop(a->a.size(), 0);
    for (size_t i = 0; i < g_objs.size(); i++) {
        Obj& o = g_objs[i];
        if (o.del) { if (o.json >= 0) drop[o.json] = 1; continue; }
        if (o.json < 0) {
            JVal j;
            auto st = g_stash.find((int)i);
            if (st != g_stash.end()) { j = st->second; g_stash.erase(st); }
            else {
                j.t = 4;
                const Img& im = g_imgs[o.img];
                JVal v; v.t = 2;
                if (is_zone(o)) { }             /* "Pudlo" below */
                else if (im.cat) { v.s = im.spr[o.spr].name; j.o.push_back({ "Kafel", v }); }
                else {
                    v.s = im.file; j.o.push_back({ "Obraz", v });
                    JVal c; c.t = 1; c.n = im.spr[o.spr].cell; j.o.push_back({ "Komorka", c });
                }
            }
            o.json = (int)a->a.size();
            a->a.push_back(j); drop.push_back(0);
        }
        JVal& j = a->a[o.json];
        set_num(j, "X", o.x); set_num(j, "Y", o.y); set_num(j, "Z", o.z);
        if (is_zone(o)) {
            const Spr& zs = spr_of(o);
            JVal pb; pb.t = 4; set_num(pb, "X", zs.sx); set_num(pb, "Y", zs.sy); set_num(pb, "Z", zs.sz);
            jset(j, "Pudlo", pb);
        }
        if (!o.grp.empty()) jset(j, "Grupa", jstr(o.grp));
        else for (size_t q = 0; q < j.o.size(); q++) if (j.o[q].first == "Grupa") { j.o.erase(j.o.begin() + q); break; }
        if (!o.script.empty()) jset(j, "Skrypt", jstr(o.script));
        else for (size_t q = 0; q < j.o.size(); q++) if (j.o[q].first == "Skrypt") { j.o.erase(j.o.begin() + q); break; }
        if (!o.props.empty()) {
            JVal w; w.t = 4;
            for (auto& q : o.props) w.o.push_back({ q.first, jstr(q.second) });
            jset(j, "Wlasciwosci", w);
        } else for (size_t q = 0; q < j.o.size(); q++) if (j.o[q].first == "Wlasciwosci") { j.o.erase(j.o.begin() + q); break; }
        auto sh = sheetOf.find({ o.img, o.spr });  /* a catalogue tile: also where the game finds it */
        if (sh != sheetOf.end()) { jset(j, "Obraz", jstr(sh->second.first)); jset(j, "Komorka", jnum(sh->second.second)); }
    }
    std::vector<int> to(a->a.size(), -1);
    std::vector<JVal> kept;
    for (size_t k = 0; k < a->a.size(); k++) if (!drop[k]) { to[k] = (int)kept.size(); kept.push_back(a->a[k]); }
    for (size_t i = 0; i < g_objs.size(); i++) {
        Obj& o = g_objs[i];
        if (o.json < 0) continue;
        if (o.del) g_stash[(int)i] = a->a[o.json];
        o.json = to[o.json];
    }
    a->a.swap(kept);
    std::string out;
    write_val(out, g_root);
    std::string p = g_dir + "/mapa.json";
    remove((p + ".bak").c_str());
    rename(p.c_str(), (p + ".bak").c_str());
    mlog("   ZAPIS %s: %d B, obiektow %d", p.c_str(), (int)out.size(), (int)g_objs.size());
    if (FILE* f = fopen(p.c_str(), "wb")) { fwrite(out.data(), 1, out.size(), f); fclose(f); g_dirty = false; g_status = "zapisano (stara w mapa.json.bak)"; }
    else g_status = "nie umiem zapisac mapa.json";
}

/* ---------- a new map ---------- */
/* where new maps go: <project>/mapy, without a project <appDir>/mapy */
std::string maps_home() { return (g_proj.empty() ? g_appDir : g_proj) + "/mapy"; }
/* <appDir>/mapy/<name> (or <project>/mapy/<name>): the user's own maps, apart from the FT ones (FT/mapy); tiles from the catalogue by name, so
   iso.json has only the FT geometry (the catalogue's: tile 6, ratio 0.5, 45 degrees, Z unit 7) and no sheets */
std::string new_map_dir(const std::string& name, std::string* err) {
    std::string n = name;
    while (!n.empty() && n.back() == ' ') n.pop_back();
    while (!n.empty() && n[0] == ' ') n.erase(0, 1);
    if (n.empty()) { *err = "podaj nazwe"; return ""; }
    for (char c : n)
        if (!(std::isalnum((unsigned char)c) || c == '_' || c == '-' || c == ' ')) { *err = "w nazwie tylko litery (bez polskich), cyfry, spacja, _ i -"; return ""; }
    std::string dir = maps_home() + "/" + n;
    if (exists(dir)) { *err = "jest juz mapa " + n; return ""; }
    err->clear();
    return dir;
}
bool create_map(const std::string& dir) {
    MKDIR(maps_home().c_str());
    MKDIR(dir.c_str());
    bool ok = false;
    if (FILE* f = fopen((dir + "/iso.json").c_str(), "wb")) {
        fputs("{\"Kafel\":6,\"Proporcja\":0.5,\"Kat\":45,\"JednostkaZ\":7,\"Obrazy\":[]}", f);
        fclose(f);
        if (FILE* g = fopen((dir + "/mapa.json").c_str(), "wb")) {
            fputs("{\"Katalog\":\"iso.json\",\"Grunt\":0,\"Obiekty\":[]}", g);
            ok = fclose(g) == 0;
        }
    }
    mlog("== NOWA MAPA %s: %s", dir.c_str(), ok ? "ok" : "BLAD");
    if (!ok) { g_status = "nie umiem utworzyc " + dir; return false; }
    g_maps.push_back(dir);
    return true;
}
/* opens g_askOpen (the answer to the question, or at once): a new map is made first */
void gen_terrain(int n, unsigned seed);
void open_asked() {
    std::string d = g_askOpen;
    bool isNew = !g_newDir.empty() && d == g_newDir;
    g_askOpen.clear(); g_newDir.clear(); g_pickMap = false;
    if (isNew && !create_map(d)) return;
    load(d);
    if (isNew) g_status = "nowa mapa " + d.substr(d.find_last_of('/') + 1) + " - wybierz kafel w palecie (Kategoria)";
    if (isNew && g_newRandom) gen_terrain(40, SDL_GetTicks() * 2654435761u + 1);
    g_newRandom = false;
}
/* "Nowa mapa": the name checked; with unsaved changes the question first (nothing is made before the answer) */
void start_new(const std::string& name) {
    std::string dir = new_map_dir(name, &g_newErr);
    if (dir.empty()) return;
    g_newForm = false;
    g_askOpen = g_newDir = dir;
    if (!g_dirty) open_asked();
}

/* ---------- scripts of objects ---------- */
/* a script is a class of the game (": MapObject"); the map's own ones are <map>/skrypty/<Name>.cs, one class a file;
   the ready ones are in GrajMapa/Gra.cs. "Graj" writes GrajMapa/Skrypty.cs (name -> class) and uses.txt (that folder) */
const char* const READY_SCRIPTS[] = { "Drzwi" };
bool g_pickScript, g_newScript;         /* the list of scripts is open; the line for a new one's name */
char g_scriptName[48];
std::string g_scriptErr;
std::string g_codeReq;                  /* a file for Studio's code editor (map_editor_code_request) */
/* where the scripts are: a project's map uses <project>/skrypty (one set for all its maps), any other map its own */
std::string map_project(const std::string& mapDir);
std::string scripts_dir() {
    std::string p = map_project(g_dir);
    return (p.empty() ? g_dir : p) + "/skrypty";
}
/* a project's uses.txt: its scripts' folder, so the game and the suggestions in Studio see them */
void write_uses(const std::string& proj) {
    std::string u = "# skrypty projektu (pisze edytor map)\n";
    if (is_dir(proj + "/skrypty")) u += "skrypty/\n";
    if (FILE* f = fopen((proj + "/uses.txt").c_str(), "wb")) { fputs(u.c_str(), f); fclose(f); }
}
std::vector<std::string> map_scripts() {
    std::vector<std::string> r;
    if (DIR* d = opendir(scripts_dir().c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 3 && lower(n.substr(n.size() - 3)) == ".cs" && lower(n) != "nazwy.cs") r.push_back(n.substr(0, n.size() - 3));   /* Nazwy.cs: the editor's constants */
        }
        closedir(d);
    }
    std::sort(r.begin(), r.end());
    return r;
}
std::string script_path(const std::string& n) { return scripts_dir() + "/" + n + ".cs"; }
/* a script of the whole game ("class X : GameScript"): the game makes it at the start, no map object gets it */
bool script_global(const std::string& n) {
    std::string s = read_all(script_path(n));
    for (size_t p = s.find("GameScript"); p != std::string::npos; p = s.find("GameScript", p + 1)) {
        size_t q = p;
        while (q > 0 && (s[q - 1] == ' ' || s[q - 1] == '\t')) q--;
        if (q > 0 && s[q - 1] == ':') return true;
    }
    return false;
}
void set_script(const std::string& n) {
    if (g_sel < 0 || g_objs[g_sel].script == n) return;
    g_objs[g_sel].script = n;
    g_dirty = true;
    g_status = n.empty() ? "bez skryptu" : "skrypt: " + n;
}
/* a new class for the selected object, with the events to fill in */
bool script_new(std::string n) {
    while (!n.empty() && n.back() == ' ') n.pop_back();
    while (!n.empty() && n[0] == ' ') n.erase(0, 1);
    bool good = !n.empty() && std::isalpha((unsigned char)n[0]);
    for (char c : n) if (!(std::isalnum((unsigned char)c) || c == '_')) good = false;
    if (!good) { g_scriptErr = "nazwa: litery (bez polskich), cyfry i _, na poczatku litera"; return false; }
    n[0] = (char)std::toupper((unsigned char)n[0]);
    static const char* taken[] = { "Program", "Start", "Game", "Sound", "Events", "Ev", "MapObject", "GameScript", "Gra", "Postac", "Odcinek", "Skrypty", "Mapa", "Drzwi", "Nazwy", "Zd", "Zm", "AnimFT", "SprajtFT", "OdtwarzaczFT",
                                   "FtSprite", "FtImage", "FtFrame", "FtAnimation", "FtCollection" };
    for (const char* t : taken) if (lower(t) == lower(n)) { g_scriptErr = n + ": ta nazwa jest zajeta przez gre"; return false; }
    std::string p = script_path(n);
    if (exists(p)) { g_scriptErr = "jest juz skrypt " + n; return false; }
    MKDIR(scripts_dir().c_str());
    if (!map_project(g_dir).empty()) write_uses(map_project(g_dir));
    FILE* f = fopen(p.c_str(), "wb");
    if (!f) { g_scriptErr = "nie umiem zapisac " + p; return false; }
    fprintf(f, "// Skrypt %s: obiekt mapy z takim skryptem to obiekt tej klasy.\n"
               "// Game.Say(\"tekst\") - napis na ekranie; Game.Player - postac gracza; IsVisible, Position (X, Y, Z), DistanceTo(...) - ten obiekt.\n"
               "// Niepotrzebne metody mozesz usunac. Sa tez: Start(), Update() (co klatke), OnFar(), OnExit().\n"
               "using IsoMapa;\n\n"
               "class %s : MapObject\n{\n"
               "    // gracz stuknal obiekt, podszedl i uzyl go (albo A)\n"
               "    public override void OnUse()\n    {\n        Game.Say(\"%s: uzyto\");\n    }\n\n"
               "    // gracz podszedl na 6 pol (Range)\n"
               "    public override void OnNear()\n    {\n    }\n\n"
               "    // gracz wszedl w pudelko obiektu (strefa: + Nowa strefa w edytorze, z tym skryptem)\n"
               "    public override void OnEnter()\n    {\n    }\n}\n", n.c_str(), n.c_str(), n.c_str());
    fclose(f);
    g_scriptErr.clear();
    set_script(n);
    g_status = "nowy skrypt " + n + " (Edytuj kod)";
    return true;
}
/* "Drzwi/..." tiles (EksportDrzwi: FT's doors) get the ready script when they are put */
void tile_script(Obj& o) { if (o.script.empty() && spr_of(o).name.compare(0, 6, "Drzwi/") == 0) o.script = "Drzwi"; }

/* ---------- "Graj": the map in the game ---------- */
/* the game project next to the programs (GrajMapa/): IsoMapa reads the saved map, the camera starts where the
   editor looks; Stop comes back to the editor as it was. Program.cs is written again while its first line is the
   marker (so it follows the editor's version), with Postac.cs and FtSprite.cs (sdk/examples/GrajMapa, the player);
   remove the line to keep your own changes: then none of them is written. */
const char* PLAY_MARK = "// GrajMapa - plik z edytora map";
bool g_askPlay;                         /* unsaved changes: the question before "Graj" */
std::string g_playReq;                  /* the game's Program.cs for Studio to run (map_editor_play_request) */
void play_file(const std::string& path, const char* data, const char* end) {
    if (FILE* f = fopen(path.c_str(), "wb")) { fwrite(data, 1, (size_t)(end - data), f); fclose(f); }
}
/* the game project a map belongs to: <project>/mapy/<map> with <project>/Program.cs; "" = a map outside projects */
std::string map_project(const std::string& mapDir) {
    size_t s = mapDir.find_last_of('/');
    if (s == std::string::npos || s < 5 || mapDir.compare(s - 5, 5, "/mapy") != 0) return "";
    std::string p = mapDir.substr(0, s - 5);
    return exists(p + "/Program.cs") ? p : "";
}
void names_refresh_cs();
/* a project's game: only Skrypty.cs (name -> class) and uses.txt are written; the game's own code is never touched */
void play_scripts(const std::string& proj, const std::string& header) {
    std::vector<std::string> ms = map_scripts();
    std::string src = header +
                      "using IsoMapa;\n\nstatic class Skrypty\n{\n    public static MapObject Nowy(string nazwa)\n    {\n"
                      "        switch (nazwa)\n        {\n";
    for (const char* n : READY_SCRIPTS) src += std::string("            case \"") + n + "\": return new " + n + "();\n";
    std::vector<std::string> gl;
    for (const std::string& n : ms)
        if (script_global(n)) gl.push_back(n);
        else src += "            case \"" + n + "\": return new " + n + "();\n";
    src += "        }\n        return null;\n    }\n\n"
           "    // skrypty calej gry (\": GameScript\"): gra tworzy je na starcie\n"
           "    public static List<GameScript> Globalne()\n    {\n        var l = new List<GameScript>();\n";
    for (const std::string& n : gl) src += "        l.Add(new " + n + "());\n";
    src += "        return l;\n    }\n}\n";
    play_file(proj + "/Skrypty.cs", src.data(), src.data() + src.size());
    names_refresh_cs();
    if (proj == map_project(g_dir)) { write_uses(proj); return; }      /* the project's own skrypty/ */
    std::string dir = g_dir;
    if (dir.compare(0, g_appDir.size() + 1, g_appDir + "/") == 0) dir = "../" + dir.substr(g_appDir.size() + 1);
    std::string uses = "# skrypty mapy (pisze edytor map)\n";
    if (!ms.empty()) uses += dir + "/skrypty/\n";
    play_file(proj + "/uses.txt", uses.data(), uses.data() + uses.size());
}
void play_prepare() {
    std::string proj = map_project(g_dir);
    bool own = !proj.empty();
    if (!own) proj = g_appDir + "/GrajMapa";
    MKDIR(proj.c_str());
    std::string prog = proj + "/Program.cs", old = read_all(prog);
    if (own) play_scripts(proj, "// Plik pisze edytor map przy kazdym \"Graj\" (nazwa skryptu z mapy -> jego klasa); nie zmieniaj go recznie\n");
    else if (old.empty() || old.compare(0, strlen(PLAY_MARK), PLAY_MARK) == 0) {
        play_file(prog, ms_play_prog, ms_play_prog_end);
        play_file(proj + "/Postac.cs", ms_play_postac, ms_play_postac_end);
        play_file(proj + "/FtSprite.cs", ms_play_ftsprite, ms_play_ftsprite_end);
        play_file(proj + "/SprajtFT.cs", ms_play_sprajt, ms_play_sprajt_end);
        play_file(proj + "/Gra.cs", ms_play_gra, ms_play_gra_end);
        play_file(proj + "/Znaleziska.cs", ms_play_znal, ms_play_znal_end);
        play_file(proj + "/Baza.cs", ms_play_baza, ms_play_baza_end);
        play_scripts(proj, "// GrajMapa - plik z edytora map (pisany przy kazdym \"Graj\": nazwa skryptu z mapy -> jego klasa)\n");
    }
    /* the map's path from the project's folder (Studio runs the game there) */
    std::string mp = g_dir + "/mapa.json";
    if (mp.compare(0, proj.size() + 1, proj + "/") == 0) mp = mp.substr(proj.size() + 1);
    else if (mp.compare(0, g_appDir.size() + 1, g_appDir + "/") == 0) mp = "../" + mp.substr(g_appDir.size() + 1);
    float x = 0, y = 0;
    iso_from_screen(g_iso, g_panX, g_panY, g_base, &x, &y);
    float sz = g_base;
    if (g_hasStart) { x = g_start[0]; y = g_start[1]; sz = g_start[2]; }
    char t[1024];
    snprintf(t, sizeof t, "{\"Mapa\":%s,\"X\":%g,\"Y\":%g,\"Z\":%g,\"Zoom\":%g,\"Gracz\":%s}", json_quote(mp).c_str(), x, y, sz, g_zoom,
             g_hasStart ? "true" : "false");
    if (FILE* f = fopen((proj + "/start.json").c_str(), "wb")) { fputs(t, f); fclose(f); }
    g_playReq = prog;
    g_askPlay = false;
    mlog("   GRAJ %s (%s)", mp.c_str(), t);
}

/* ---------- boxes ---------- */
bool overlap(const float a[6], const float b[6]) {
    for (int k = 0; k < 3; k++) if (!(a[k] < b[k] + b[k + 3] - 0.001f && b[k] < a[k] + a[k + 3] - 0.001f)) return false;
    return true;
}
/* moves object i by d along axis (0 x, 1 y, 2 z), unit by unit, and stops where it would enter another box
   (boxes it is already in do not count); returns how far it went */
float try_move(int i, int axis, float d) {
    Obj& o = g_objs[i];
    float b0[6]; box_of(o, b0);
    std::vector<int> near;                      /* boxes the whole path may touch, without those it is already in */
    float path[6]; memcpy(path, b0, sizeof path);
    if (d < 0) path[axis] += d;
    path[axis + 3] += std::fabs(d);
    for (size_t k = 0; k < g_objs.size(); k++) {
        if ((int)k == i || g_objs[k].del || not_solid(g_objs[k])) continue;   /* hidden layers still block */
        float c[6]; box_of(g_objs[k], c);
        if (overlap(path, c) && !overlap(b0, c)) near.push_back((int)k);
    }
    if (!g_collide || g_freeMove || is_zone(o)) near.clear();     /* free: checked when it is let go (settle_sel); a zone goes through walls */
    g_blocker = -1;
    float done = 0, sgn = d < 0 ? -1.0f : 1.0f, left = std::fabs(d);
    while (left > 0.0001f) {
        float u = std::min(1.0f, left);
        float t[6]; memcpy(t, b0, sizeof t);
        t[axis] += sgn * (done + u);
        bool hit = false;
        for (int k : near) { float c[6]; box_of(g_objs[k], c); if (overlap(t, c)) { hit = true; g_blocker = k; break; } }
        if (hit) break;
        done += u; left -= u;
    }
    if (done > 0) {
        g_undo.push_back({ i, o.x, o.y, o.z });
        float* p = axis == 0 ? &o.x : axis == 1 ? &o.y : &o.z;
        *p = std::round((*p + sgn * done) * 100) / 100;     /* steps of 0.1 must not leave 517.100006 */
        float b[6]; box_of(o, b);
        iso_move(g_iso, o.id, b[0], b[1], b[2]);
        g_dirty = true;
    }
    return sgn * done;
}

/* free moving: the object let go where it collides goes back (and its steps leave the undo list) */
void settle_sel() {
    Obj& o = g_objs[g_sel];
    if (!g_freeMove || o.del || is_zone(o) || (o.x == g_fromX && o.y == g_fromY && o.z == g_fromZ)) return;
    float b[6]; box_of(o, b);
    int k = collides(b, g_sel);
    if (k < 0) return;
    o.x = g_fromX; o.y = g_fromY; o.z = g_fromZ;
    box_of(o, b);
    iso_move(g_iso, o.id, b[0], b[1], b[2]);
    if (g_undo.size() > g_undoMark) g_undo.resize(g_undoMark);
    g_blocker = k; g_blockedUntil = ImGui::GetTime() + 0.6;
    g_status = "wrocil na miejsce - kolidowal z: " + short_name_of(k);
}
void multi_clear() {
    for (int m : g_multi) if (m >= 0 && m < (int)g_objs.size() && !g_objs[m].del) put_in_sorter(m, false);
    g_multi.clear();
}
bool is_selected(int i) { return i >= 0 && (i == g_sel || std::find(g_multi.begin(), g_multi.end(), i) != g_multi.end()); }
std::vector<int> sel_all() { std::vector<int> v; if (g_sel >= 0) v.push_back(g_sel); v.insert(v.end(), g_multi.begin(), g_multi.end()); return v; }
void select(int i) {
    if (i < 0) multi_clear();
    if (g_sel == i) return;
    if (g_sel >= 0) { settle_sel(); put_in_sorter(g_sel, false); }   /* back among the static ones (sorted once) */
    g_sel = i;
    if (g_sel >= 0) {
        const Obj& o = g_objs[g_sel];
        g_fromX = o.x; g_fromY = o.y; g_fromZ = o.z; g_undoMark = g_undo.size();
        put_in_sorter(g_sel, true);                     /* moving: tested against its neighbours every frame */
    }
}

float step_of(int axis) {
    if (g_step != S_SPRITE) return g_stepVal;
    if (g_pc && axis == 2) return 1;     /* Studio PC: "Sprajt" = the box's size sideways, the height by 1 */
    if (g_sel < 0 && !g_gh.on) return 6;
    const Spr& s = g_gh.on ? g_imgs[g_gh.img].spr[g_gh.spr] : spr_of(g_objs[g_sel]);
    return std::max(1.0f, axis == 0 ? s.sx : axis == 1 ? s.sy : s.sz);
}

/* where box b (bottom b[2]) comes to rest; skip = itself */
float rest_z(const float b[6], int skip, float climb = CLIMB) {
    float best = -1e30f;
    for (size_t k = 0; k < g_objs.size(); k++) {
        const Obj& o = g_objs[k];
        if ((int)k == skip || o.del || not_solid(o)) continue;
        float c[6]; box_of(o, c);
        if (!(b[0] < c[0] + c[3] - 0.001f && c[0] < b[0] + b[3] - 0.001f && b[1] < c[1] + c[4] - 0.001f && c[1] < b[1] + b[4] - 0.001f)) continue;
        float top = c[2] + c[5];
        if (top <= b[2] + climb + 0.001f && top > best) best = top;
    }
    if (g_groundFloor && b[2] >= g_base - 0.001f && g_base > best) best = g_base;   /* from above onto the ground */
    if (g_pc && !g_allLayers) {         /* Studio PC, a layer chosen: its floor is the floor - nothing falls through it */
        float lf = g_base + g_layer * g_layerH;
        if (b[2] >= lf - 0.001f && best < lf) best = lf;
    }
    if (best > -1e29f) return best;
    return b[2];                        /* nothing under it: it stays (no floor at the ground level; the plumb says so) */
}
bool anything_under(const float b[6], int skip) {
    if (g_groundFloor && b[2] >= g_base - 0.001f) return true;
    for (size_t k = 0; k < g_objs.size(); k++) {
        const Obj& o = g_objs[k];
        if ((int)k == skip || o.del || not_solid(o)) continue;
        float c[6]; box_of(o, c);
        if (b[0] < c[0] + c[3] - 0.001f && c[0] < b[0] + b[3] - 0.001f && b[1] < c[1] + c[4] - 0.001f && c[1] < b[1] + b[4] - 0.001f &&
            c[2] + c[5] <= b[2] + 0.001f) return true;
    }
    return false;
}
/* gravity for the selected object after it moved sideways (part of the same step for undo) */
void fall_sel() {
    if (!g_gravity || g_sel < 0) return;
    Obj& o = g_objs[g_sel];
    float b[6]; box_of(o, b);
    float z = rest_z(b, g_sel);
    if (std::fabs(z - b[2]) < 0.001f) return;
    o.z = std::round((o.z + z - b[2]) * 100) / 100;
    box_of(o, b);
    iso_move(g_iso, o.id, b[0], b[1], b[2]);
}

/* blocked sideways with Grawitacja: the whole step onto the obstacle (up to its own height) or down where there is
   room - as the old editor did for the tile in hand; true = it hopped (one undo step) */
bool hop_sel(int axis, float d) {
    if (!g_gravity || !g_collide || g_freeMove || g_sel < 0 || axis == 2) return false;
    Obj& o = g_objs[g_sel];
    if (is_zone(o)) return false;
    float b[6]; box_of(o, b);
    b[axis] += d;
    float z = rest_z(b, g_sel, std::max(CLIMB, b[5]));
    float from = b[2];
    b[2] = z;
    int k = collides(b, g_sel);
    if (k >= 0) { g_blocker = k; return false; }
    g_undo.push_back({ g_sel, o.x, o.y, o.z });
    float* p = axis == 0 ? &o.x : &o.y;
    *p = std::round((*p + d) * 100) / 100;
    o.z = std::round((o.z + z - from) * 100) / 100;
    box_of(o, b);
    iso_move(g_iso, o.id, b[0], b[1], b[2]);
    g_dirty = true; g_blocker = -1;
    char t[64]; snprintf(t, sizeof t, z > from ? "wskoczył na wysokość %g" : "zszedł na wysokość %g", z);
    g_status = t;
    return true;
}
void remove_obj(int i);
/* ---------- many selected (Studio PC): g_sel + g_multi ---------- */
/* Shift + klik: in or out of the selection (the first one becomes the main one: Inspector, palette) */
/* ---------- groups (Studio PC): a name shared by objects ("Grupa" in mapa.json), like an empty parent in Unity;
   Rysuj sciane and the rectangle make one each, Grupuj / Rozgrupuj by hand; the game does not read it ---------- */
/* the next free "base N"; taken = names given out but not on any object yet */
std::string group_new_name(const std::string& base, const std::set<std::string>* taken = nullptr) {
    int top = 0;
    auto see = [&](const std::string& g) {
        if (g.compare(0, base.size() + 1, base + " ") == 0) top = std::max(top, atoi(g.c_str() + base.size() + 1));
    };
    for (const Obj& o : g_objs) if (!o.del) see(o.grp);
    if (taken) for (const std::string& g : *taken) see(g);
    return base + " " + std::to_string(top + 1);
}
/* the name of a new group by what is in it: all of one tag -> "Podloga 3", "Sciana 2"; else "Grupa N" */
std::string group_base(const std::vector<int>& mem) {
    int t = -2;
    for (int m : mem) {
        const Obj& o = g_objs[m];
        int k = is_zone(o) ? TAG_N : tag_of(spr_of(o));
        if (t == -2) t = k; else if (t != k) return "Grupa";
    }
    return t == TAG_FLOOR ? "Podłoga" : t == TAG_WALL ? "Ściana" : t == TAG_ROOF ? "Dach" : t == TAG_STAIRS ? "Schody" : t == TAG_N ? "Strefy" : "Grupa";
}
void group_set(const std::vector<int>& mem, const std::string& name) {
    int ug = ++g_groupSeq;
    for (int m : mem) {
        Obj& o = g_objs[m];
        if (o.grp == name) continue;
        Undo u{ m, o.x, o.y, o.z, U_GROUP }; u.grp = o.grp; u.group = ug;
        g_undo.push_back(u);
        o.grp = name;
        g_dirty = true;
    }
}
std::vector<int> group_members(const std::string& name) {
    std::vector<int> v;
    if (name.empty()) return v;
    for (size_t i = 0; i < g_objs.size(); i++) if (!g_objs[i].del && g_objs[i].grp == name) v.push_back((int)i);
    return v;
}
std::set<std::string> g_groupOpen;      /* the Hierarchy's opened groups */
bool g_groupScroll;                     /* scroll the Hierarchy to the selected group's line */
/* the whole group selected (add = to what is selected already) */
void group_select(const std::string& name, bool add) {
    std::vector<int> mem = group_members(name);
    if (!add) select(-1);
    for (int m : mem) {
        if (is_selected(m) || hidden_by_layer(g_objs[m])) continue;
        if (g_sel < 0) select(m); else { g_multi.push_back(m); put_in_sorter(m, true); }
    }
    char t[160]; snprintf(t, sizeof t, "grupa %s: %d obiektów", name.c_str(), (int)mem.size());
    g_status = t; g_selChanged = true;
}
void group_make() {
    std::vector<int> mem = sel_all();
    if (mem.empty()) return;
    std::string n = group_new_name(group_base(mem));
    group_set(mem, n);
    g_groupOpen.insert(n);
    g_status = "nowa grupa: " + n + " (Cofnij ją zdejmie)";
}
void group_break() {
    std::vector<int> mem = sel_all();
    group_set(mem, "");
    g_status = "wyjęte z grup";
}
void multi_toggle(int i) {
    if (i < 0) return;
    if (g_sel < 0) { select(i); return; }
    if (i == g_sel) {                   /* the main one out: the last of the others takes its place */
        if (g_multi.empty()) { select(-1); return; }
        int n = g_multi.back(); g_multi.pop_back();
        std::vector<int> m = g_multi; g_multi.clear();
        select(n); g_multi = m;
        return;
    }
    auto it = std::find(g_multi.begin(), g_multi.end(), i);
    if (it != g_multi.end()) { g_multi.erase(it); put_in_sorter(i, false); }
    else { g_multi.push_back(i); put_in_sorter(i, true); }
}
/* all the selected by d along axis, unit by unit, until one of them would enter a box that is not selected (boxes a
   member is already in do not count); one undo group; returns how far they went */
float group_move(int axis, float d, int grp) {
    std::vector<int> mem = sel_all();
    std::vector<char> in(g_objs.size(), 0);
    for (int m : mem) in[m] = 1;
    struct Mv { int i; float b0[6]; std::vector<int> near; };
    std::vector<Mv> mv;
    for (int m : mem) {
        Mv v; v.i = m; box_of(g_objs[m], v.b0);
        float path[6]; memcpy(path, v.b0, sizeof path);
        if (d < 0) path[axis] += d;
        path[axis + 3] += std::fabs(d);
        if (g_collide && !g_freeMove)
            for (size_t k = 0; k < g_objs.size(); k++) {
                if (in[k] || g_objs[k].del || not_solid(g_objs[k])) continue;
                float c[6]; box_of(g_objs[k], c);
                if (overlap(path, c) && !overlap(v.b0, c)) v.near.push_back((int)k);
            }
        mv.push_back(v);
    }
    g_blocker = -1;
    float done = 0, sgn = d < 0 ? -1.0f : 1.0f, left = std::fabs(d);
    while (left > 0.0001f) {
        float u = std::min(1.0f, left);
        bool hit = false;
        for (const Mv& v : mv) {
            float t[6]; memcpy(t, v.b0, sizeof t);
            t[axis] += sgn * (done + u);
            for (int k : v.near) { float c[6]; box_of(g_objs[k], c); if (overlap(t, c)) { hit = true; g_blocker = k; break; } }
            if (hit) break;
        }
        if (hit) break;
        done += u; left -= u;
    }
    if (done > 0) {
        for (const Mv& v : mv) {
            Obj& o = g_objs[v.i];
            Undo un{ v.i, o.x, o.y, o.z }; un.group = grp;
            g_undo.push_back(un);
            float* p = axis == 0 ? &o.x : axis == 1 ? &o.y : &o.z;
            *p = std::round((*p + sgn * done) * 100) / 100;
            float b[6]; box_of(o, b);
            iso_move(g_iso, o.id, b[0], b[1], b[2]);
        }
        g_dirty = true;
    }
    return sgn * done;
}
/* Usun for all the selected: one Cofnij brings them back */
void multi_delete() {
    std::vector<int> mem = sel_all();
    select(-1);
    int grp = ++g_groupSeq;
    for (int m : mem) {
        const Obj& o = g_objs[m];
        Undo u{ m, o.x, o.y, o.z, U_DEL }; u.group = grp;
        g_undo.push_back(u);
        remove_obj(m);
    }
    char t[64]; snprintf(t, sizeof t, "usunięto %d (Cofnij przywraca wszystkie)", (int)mem.size());
    g_status = t;
}
/* Ctrl + przeciagnij: copies of all the selected, in the same places; the copies become the selection */
void multi_copy(int grp) {
    std::vector<int> mem = sel_all(), copies;
    std::map<std::string, std::string> rename;   /* a whole group copied -> the copies are a new group; a part -> stays in it */
    for (int m : mem) {
        const std::string& g = g_objs[m].grp;
        if (g.empty() || rename.count(g)) continue;
        bool whole = true;
        for (int q : group_members(g)) if (!is_selected(q)) { whole = false; break; }
        if (!whole) { rename[g] = g; continue; }
        size_t sp = g.find_last_of(' ');
        std::string base = sp != std::string::npos && sp + 1 < g.size() && isdigit((unsigned char)g[sp + 1]) ? g.substr(0, sp) : g;
        std::set<std::string> taken;
        for (auto& p : rename) taken.insert(p.second);
        rename[g] = group_new_name(base, &taken);
    }
    for (int m : mem) {
        Obj o = g_objs[m]; o.id = -1;
        if (!o.grp.empty()) o.grp = rename[o.grp];
        g_objs.push_back(o);
        int n = (int)g_objs.size() - 1;
        put_in_sorter(n, false);
        Undo u{ n, o.x, o.y, o.z, U_ADD }; u.group = grp;
        g_undo.push_back(u);
        copies.push_back(n);
    }
    g_dirty = true;
    select(-1);
    select(copies[0]);
    for (size_t k = 1; k < copies.size(); k++) { g_multi.push_back(copies[k]); put_in_sorter(copies[k], true); }
}
void ghost_move(int axis, int dir);
void move_sel(int axis, int dir) {
    if (g_gh.on) { ghost_move(axis, dir); return; }
    if (g_sel < 0) return;
    float want = step_of(axis) * dir;
    if (!g_multi.empty()) {             /* many: all together, one Cofnij */
        float got = group_move(axis, want, ++g_groupSeq);
        g_status = std::fabs(got) < std::fabs(want) - 0.001f ? (got == 0 ? "zablokowane" : "dosunięte do sąsiada") : "";
        if (got != want) g_blockedUntil = ImGui::GetTime() + 0.35;
        return;
    }
    float got = try_move(g_sel, axis, want);
    if (axis != 2 && got != 0) fall_sel();
    if (axis != 2 && std::fabs(got) < std::fabs(want) - 0.001f && g_pc && hop_sel(axis, want - got)) return;
    if (std::fabs(got) < std::fabs(want) - 0.001f) {
        g_blockedUntil = ImGui::GetTime() + 0.35;
        g_status = got == 0 ? "zablokowane" : "dosuniete do sasiada";
        if (g_blocker >= 0) {
            const Obj& b = g_objs[g_blocker];
            const Spr& s = spr_of(b);
            std::string n = s.name.empty() ? g_imgs[b.img].file : s.name.substr(s.name.find_last_of('/') + 1);
            char t[64]; snprintf(t, sizeof t, " przez: warstwa %d%s - ", layer_of(b), hidden_by_layer(b) ? " (schowana)" : "");
            g_status += t + n;
        }
    } else g_status.clear();
}

/* the D-pad turned by 45 degrees (up = up-right on the screen) and matched to the map axis drawn closest to it */
void pad_to_axis(int dx, int dy, int* axis, int* dir) {
    float wx = (float)(dx - dy), wy = (float)(dx + dy);          /* (dx, dy) turned clockwise by 45 degrees */
    float ox, oy, ax, ay, bx, by;
    iso_to_screen(g_iso, 0, 0, 0, &ox, &oy);
    iso_to_screen(g_iso, 1, 0, 0, &ax, &ay);
    iso_to_screen(g_iso, 0, 1, 0, &bx, &by);
    float dX = (ax - ox) * wx + (ay - oy) * wy, dY = (bx - ox) * wx + (by - oy) * wy;
    float nX = std::hypot(ax - ox, ay - oy), nY = std::hypot(bx - ox, by - oy);
    dX /= nX; dY /= nY;
    if (std::fabs(dX) >= std::fabs(dY)) { *axis = 0; *dir = dX > 0 ? 1 : -1; }
    else { *axis = 1; *dir = dY > 0 ? 1 : -1; }
}

void remove_obj(int i) {
    Obj& o = g_objs[i];
    g_multi.erase(std::remove(g_multi.begin(), g_multi.end(), i), g_multi.end());
    if (g_sel == i) { int keep = g_multi.empty() ? -1 : g_multi.back(); if (keep >= 0) g_multi.pop_back(); std::vector<int> m = g_multi; g_multi.clear(); select(keep); g_multi = m; }
    if (o.id >= 0) { iso_remove(g_iso, o.id); if (o.id < (int)g_ofId.size()) g_ofId[o.id] = -1; o.id = -1; }
    o.del = true;
    if (g_blocker == i) g_blocker = -1;
    g_dirty = true;
}
void delete_sel() {
    if (g_sel < 0) return;
    if (!g_multi.empty()) { multi_delete(); return; }
    int i = g_sel;
    const Obj& o = g_objs[i];
    g_undo.push_back({ i, o.x, o.y, o.z, U_DEL });
    g_fromX = o.x; g_fromY = o.y; g_fromZ = o.z;     /* no going back when deleted */
    remove_obj(i);
    g_status = "usuniete (Cofnij przywraca)";
}

/* ---------- the tile in hand ---------- */
void ghost_box(float b[6]) {
    const Spr& s = g_imgs[g_gh.img].spr[g_gh.spr];
    b[0] = g_gh.x + s.dx; b[1] = g_gh.y + s.dy; b[2] = g_gh.z + s.z; b[3] = s.sx; b[4] = s.sy; b[5] = s.sz;
}
/* the object box b would enter (as when moving: hidden layers block, invisible tiles only when shown), -1 = free */
int collides(const float b[6], int skip) {
    if (!g_collide) return -1;
    for (size_t k = 0; k < g_objs.size(); k++) {
        const Obj& o = g_objs[k];
        if ((int)k == skip || o.del || not_solid(o)) continue;
        float c[6]; box_of(o, c);
        if (overlap(b, c)) return (int)k;
    }
    return -1;
}
std::string short_name(const Obj& o) {
    const Spr& s = spr_of(o);
    return s.name.empty() ? g_imgs[o.img].file : s.name.substr(s.name.find_last_of('/') + 1);
}
std::string short_name_of(int i) { return short_name(g_objs[i]); }
/* the ghost's box with its middle at iso x, y (on the grid of the step), standing on the floor there */
void ghost_at(float x, float y, float fromZ) {
    const Spr& s = g_imgs[g_gh.img].spr[g_gh.spr];
    float q = g_step == S_SPRITE ? GRID : g_stepVal;
    float b[6];
    b[0] = std::round((x - s.sx * 0.5f) / q) * q; b[1] = std::round((y - s.sy * 0.5f) / q) * q;
    b[3] = s.sx; b[4] = s.sy; b[5] = s.sz;
    b[2] = fromZ;
    if (g_gravity) b[2] = rest_z(b, -1, std::max(CLIMB, s.sz));
    g_gh.x = b[0] - s.dx; g_gh.y = b[1] - s.dy; g_gh.z = b[2] - s.z;
}
/* a tap in the palette: the tile in hand, in the middle of the view (or where the previous one in hand was) */
void ghost_start(int img, int spr) {
    float x, y;
    float z = g_base;
    if (g_gh.on) { float b[6]; ghost_box(b); x = b[0] + b[3] * 0.5f; y = b[1] + b[4] * 0.5f; z = b[2]; }
    else iso_from_screen(g_iso, g_panX, g_panY, g_base, &x, &y);
    select(-1);
    g_pcLift = 0; g_zManual = false;
    g_gh.on = true; g_gh.img = img; g_gh.spr = spr;
    g_gh.mode = g_cat == CAT_TERRAINS ? 1 : g_cat == CAT_GROUPS ? 2 : 0;
    ghost_at(x, y, z);
    const std::string& n = g_imgs[img].spr[spr].name;
    g_status = "w rece: " + n.substr(n.find_last_of('/') + 1) + " - przesun (krzyzak / stuknij mape) i Postaw";
}
void ghost_move(int axis, int dir) {
    float d = step_of(axis) * dir;
    if (axis == 2) g_zManual = true;
    float* p = axis == 0 ? &g_gh.x : axis == 1 ? &g_gh.y : &g_gh.z;
    *p = std::round((*p + d) * 100) / 100;
    g_blocker = -1;
    if (axis != 2 && g_gravity) {
        float b[6]; ghost_box(b);
        g_gh.z = std::round((g_gh.z + rest_z(b, -1, std::max(CLIMB, b[5])) - b[2]) * 100) / 100;
    }
}
/* puts the tile in hand on the map, unless it would enter another box; the ghost stays (to put more of it) */
void rect_put();
void ghost_put() {
    if (!g_gh.on) return;
    if (g_rect.on) { rect_put(); return; }
    float b[6]; ghost_box(b);
    if (g_gravity) {                    /* it lands where the plumb line shows: never left in the air */
        float z = rest_z(b, -1, 0);
        g_gh.z = std::round((g_gh.z + z - b[2]) * 100) / 100;
        ghost_box(b);
    }
    int k = collides(b);
    if (k >= 0) {
        g_blocker = k; g_blockedUntil = ImGui::GetTime() + 0.6;
        char t[64]; snprintf(t, sizeof t, " (warstwa %d%s)", layer_of(g_objs[k]), hidden_by_layer(g_objs[k]) ? ", schowana" : "");
        g_status = "nie postawie - koliduje z: " + short_name(g_objs[k]) + t;
        return;
    }
    Obj o; o.img = g_gh.img; o.spr = g_gh.spr; o.x = g_gh.x; o.y = g_gh.y; o.z = g_gh.z;
    tile_script(o);
    g_objs.push_back(o);
    int i = (int)g_objs.size() - 1;
    put_in_sorter(i, false);
    g_undo.push_back({ i, o.x, o.y, o.z, U_ADD });
    g_dirty = true; g_blocker = -1;
    g_status = "postawiono: " + short_name(o) + " (przesun i Postaw = nastepny)";
    mlog("   postaw %s: %.2f %.2f %.2f", spr_of(o).name.c_str(), o.x, o.y, o.z);
    if (g_gravity && !g_pc) {           /* the next one in hand sits on it: Postaw, Postaw = a stack (pad; with a mouse: no) */
        ghost_box(b);
        g_gh.z = std::round((g_gh.z + rest_z(b, -1, std::max(CLIMB, b[5])) - b[2]) * 100) / 100;
    }
}

/* ---------- the project's events and variables: zdarzenia.json, zmienne.json -> skrypty/Nazwy.cs ----------
   Lists of names kept by the editor (one place, like Ryan Hipple's event assets); Nazwy.cs has them as constants
   (Zd.Alarm = "alarm", Zm.Klucz = "klucz"), so the code editor suggests them and a typo does not compile */
struct NameDef { std::string name, desc; };
std::vector<NameDef> g_nameList[2];     /* 0 events, 1 variables */
std::string g_namesHome;                /* the folder they were read from (project, or the map outside a project) */
const char* NAME_FILE[2] = { "zdarzenia.json", "zmienne.json" };
const char* NAME_KEY[2] = { "Zdarzenia", "Zmienne" };
std::string names_home() { std::string p = map_project(g_dir); return p.empty() ? g_dir : p; }
void names_load() {
    std::string h = names_home();
    if (h == g_namesHome) return;
    g_namesHome = h;
    for (int k = 0; k < 2; k++) {
        g_nameList[k].clear();
        JVal j;
        if (!json_parse(read_all(h + "/" + NAME_FILE[k]), j)) continue;
        if (const JVal* a = j.get(NAME_KEY[k])) for (const JVal& e : a->a) if (e.t == 4 && !e.str("Nazwa").empty()) g_nameList[k].push_back({ e.str("Nazwa"), e.str("Opis") });
    }
}
bool name_known(int k, const std::string& n) { names_load(); for (const NameDef& d : g_nameList[k]) if (d.name == n) return true; return false; }
/* "zadanie_wykonane" -> ZadanieWykonane */
std::string cs_ident(const std::string& n) {
    std::string o; bool up = true;
    for (char c : n) { if (c == '_') { up = true; continue; } o += up ? (char)std::toupper((unsigned char)c) : c; up = false; }
    if (o.empty() || std::isdigit((unsigned char)o[0])) o = "_" + o;
    return o;
}
void names_write_cs() {
    names_load();
    std::string src = "// Plik pisze edytor map z zdarzenia.json i zmienne.json (panel \"Zdarzenia i zmienne\"); nie zmieniaj go recznie.\n"
                      "//   Events.Emit(Zd.Alarm, this);   On(Zd.Alarm, d => ...);   Game.Set(Zm.Klucz, \"tak\");   Game.Get(Zm.Klucz)\n";
    const char* cls[2] = { "Zd", "Zm" };
    const char* what[2] = { "nazwy zdarzen (Events.Emit / On)", "nazwy zmiennych gry (Game.Set / Game.Get)" };
    for (int k = 0; k < 2; k++) {
        src += std::string("\n// ") + what[k] + "\nstatic class " + cls[k] + "\n{\n";
        for (const NameDef& d : g_nameList[k]) {
            std::string c = d.desc; for (char& ch : c) if (ch == '\n' || ch == '\r') ch = ' ';
            src += "    public const string " + cs_ident(d.name) + " = " + json_quote(d.name) + ";" + (c.empty() ? "" : "    // " + c) + "\n";
        }
        src += "}\n";
    }
    MKDIR(scripts_dir().c_str());
    if (!map_project(g_dir).empty()) write_uses(map_project(g_dir));
    if (FILE* f = fopen((scripts_dir() + "/Nazwy.cs").c_str(), "wb")) { fputs(src.c_str(), f); fclose(f); }
}
/* at "Graj": Nazwy.cs again (also when the lists were changed outside the editor) */
void names_refresh_cs() {
    g_namesHome.clear();
    names_load();
    if (!g_nameList[0].empty() || !g_nameList[1].empty() || exists(scripts_dir() + "/Nazwy.cs")) names_write_cs();
}
void names_save(int k) {
    std::string out = std::string("{\"") + NAME_KEY[k] + "\": [\n";
    for (size_t i = 0; i < g_nameList[k].size(); i++)
        out += "  {\"Nazwa\": " + json_quote(g_nameList[k][i].name) + ", \"Opis\": " + json_quote(g_nameList[k][i].desc) + "}" + (i + 1 < g_nameList[k].size() ? ",\n" : "\n");
    out += "]}\n";
    if (FILE* f = fopen((g_namesHome + "/" + NAME_FILE[k]).c_str(), "wb")) { fputs(out.c_str(), f); fclose(f); }
    names_write_cs();
}
/* a new name: small letters, digits and _, a letter first; "" = fine, else why not */
std::string name_add(int k, std::string n, const std::string& desc) {
    names_load();
    while (!n.empty() && n.back() == ' ') n.pop_back();
    while (!n.empty() && n[0] == ' ') n.erase(0, 1);
    n = lower(n);
    for (char& c : n) if (c == ' ' || c == '-') c = '_';
    bool good = !n.empty() && std::isalpha((unsigned char)n[0]);
    for (char c : n) if (!(std::isalnum((unsigned char)c) || c == '_')) good = false;
    if (!good) return "nazwa: male litery (bez polskich), cyfry i _, na poczatku litera";
    if (name_known(k, n)) return "jest juz " + n;
    g_nameList[k].push_back({ n, desc });
    names_save(k);
    return "";
}
bool g_namesOpen; int g_nameNew = -1;   /* the list shown; typing a new one into list 0/1 (PC) */
char g_nameBuf[64], g_descBuf[160];
std::string g_nameErr;
void names_ui(float big, float w2) {
    names_load();
    if (map_project(g_dir).empty() && !exists(g_dir + "/mapa.json")) return;
    if (g_namesOpen) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.56f, 1));
    bool tog = ImGui::Button((std::string("Zdarzenia i zmienne") + (g_namesOpen ? "  \xe2\x96\xb2" : "  \xe2\x96\xbc")).c_str(), ImVec2(-1, big));
    if (g_namesOpen) ImGui::PopStyleColor();
    if (tog) { g_namesOpen = !g_namesOpen; g_nameNew = -1; g_nameErr.clear(); }
    if (!g_namesOpen) return;
    float xw = ImGui::GetFrameHeight() * 1.6f;
    const char* head[2] = { "Zdarzenia (Zd.)", "Zmienne gry (Zm.)" };
    const char* add[2] = { "+ zdarzenie", "+ zmienna" };
    for (int k = 0; k < 2; k++) {
        ImGui::PushID(k);
        ImGui::SeparatorText(head[k]);
        for (size_t i = 0; i < g_nameList[k].size(); i++) {
            ImGui::PushID((int)i);
            const NameDef& d = g_nameList[k][i];
            if (ImGui::Button("x", ImVec2(xw, 0))) { g_nameList[k].erase(g_nameList[k].begin() + i); names_save(k); ImGui::PopID(); break; }
            ImGui::SameLine();
            ImGui::BeginGroup();
            ImGui::TextUnformatted((d.name + "   " + (k == 0 ? "Zd." : "Zm.") + cs_ident(d.name)).c_str());
            if (!d.desc.empty()) { ImGui::PushTextWrapPos(); ImGui::TextDisabled("%s", d.desc.c_str()); ImGui::PopTextWrapPos(); }
            ImGui::EndGroup();
            ImGui::PopID();
        }
        if (g_nameNew == k) {
            ImGui::TextUnformatted("Nazwa:");
            ImGui::SetNextItemWidth(-1);
            ImGui::InputText("##n", g_nameBuf, sizeof g_nameBuf);
            ImGui::TextUnformatted("Opis (dla Ciebie):");
            ImGui::SetNextItemWidth(-1);
            bool enter = ImGui::InputText("##o", g_descBuf, sizeof g_descBuf, ImGuiInputTextFlags_EnterReturnsTrue);
            if (enter || ImGui::Button("Dodaj", ImVec2(w2, big))) { g_nameErr = name_add(k, g_nameBuf, g_descBuf); if (g_nameErr.empty()) g_nameNew = -1; }
            ImGui::SameLine();
            if (ImGui::Button("Anuluj", ImVec2(w2, big))) { g_nameNew = -1; g_nameErr.clear(); }
        } else if (ImGui::Button(add[k], ImVec2(-1, big))) {
            g_nameErr.clear();
            if (g_askText) {
                char n[64] = "", d[160] = "";
                if (g_askText(k == 0 ? "Nazwa zdarzenia" : "Nazwa zmiennej", n, sizeof n) && n[0]) {
                    g_askText("Opis (moze byc pusty)", d, sizeof d);
                    g_nameErr = name_add(k, n, d);
                }
            } else { g_nameNew = k; g_nameBuf[0] = g_descBuf[0] = 0; }
        }
        ImGui::PopID();
    }
    if (!g_nameErr.empty()) ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", g_nameErr.c_str());
    ImGui::TextDisabled("w kodzie: Zd.Nazwa, Zm.Nazwa (plik skrypty/Nazwy.cs)");
}

/* ---------- the object's properties ("Wlasciwosci": what the script reads with Prop("klucz")) ---------- */
std::string prop_of(const Obj& o, const std::string& k) { for (auto& q : o.props) if (q.first == k) return q.second; return ""; }
void prop_set(Obj& o, const std::string& k, const std::string& v) {
    for (size_t q = 0; q < o.props.size(); q++)
        if (o.props[q].first == k) { if (v.empty()) o.props.erase(o.props.begin() + q); else o.props[q].second = v; g_dirty = true; return; }
    if (!v.empty()) { o.props.push_back({ k, v }); g_dirty = true; }
}
/* how many objects (not deleted) have this "nazwa" */
int name_count(const std::string& n) { int c = 0; for (const Obj& o : g_objs) if (!o.del && prop_of(o, "nazwa") == n) c++; return c; }
/* a free name for the selected object: from its script ("Drzwi" -> drzwi_1, drzwi_2...) */
std::string free_name(const Obj& o) {
    std::string b = lower(o.script.empty() ? (is_zone(o) ? std::string("strefa") : std::string("obiekt")) : o.script);
    for (int i = 1;; i++) { std::string n = b + "_" + std::to_string(i); if (!name_count(n)) return n; }
}
const char* CURSOR_ICONS[] = { "use", "look", "talk", "door", "locked", "go" };
const char* PROP_KEYS[] = { "nazwa", "opis", "kursor", "cel" };
const char* PROP_HELP[] = { "po niej inne skrypty znajduja obiekt: Map.Find(\"...\")", "napis pod kursorem w grze (Description)",
                            "ikona pod kursorem (CursorIcon)", "nazwa innego obiektu, np. drzwi dla dzwigni" };
int g_propEdit = -1, g_propObj = -1;    /* the property being typed (PC), of which object */
bool g_propNewKey;                      /* typing the name of a new property */
char g_propBuf[256];

void props_ui(float big, float w2) {
    Obj& o = g_objs[g_sel];
    if (g_propObj != g_sel) { g_propEdit = -1; g_propNewKey = false; g_propObj = g_sel; }
    ImGui::SeparatorText("Wlasciwosci (Prop)");
    float avail = ImGui::GetContentRegionAvail().x, xw = ImGui::GetFrameHeight() * 1.6f;
    for (size_t q = 0; q < o.props.size(); q++) {
        ImGui::PushID((int)q);
        std::string k = o.props[q].first, v = o.props[q].second;
        if (g_propEdit == (int)q) {     /* typing (PC): Enter or OK */
            ImGui::TextUnformatted((k + ":").c_str());
            ImGui::SetNextItemWidth(-1);
            bool enter = ImGui::InputText("##w", g_propBuf, sizeof g_propBuf, ImGuiInputTextFlags_EnterReturnsTrue);
            if (enter || ImGui::Button("OK", ImVec2(w2, big))) { prop_set(o, k, g_propBuf); g_propEdit = -1; }
            ImGui::SameLine();
            if (ImGui::Button("Anuluj", ImVec2(w2, big))) g_propEdit = -1;
        } else {
            std::string t = k + ": " + (v.empty() ? "(puste)" : v);
            if (ImGui::Button(t.c_str(), ImVec2(avail - xw - ImGui::GetStyle().ItemSpacing.x, big))) {
                if (g_askText) { char b[256]; snprintf(b, sizeof b, "%s", v.c_str()); if (g_askText(k.c_str(), b, sizeof b)) prop_set(o, k, b); }
                else { g_propEdit = (int)q; snprintf(g_propBuf, sizeof g_propBuf, "%s", v.c_str()); }
            }
            ImGui::SameLine();
            if (ImGui::Button("x", ImVec2(xw, big))) { o.props.erase(o.props.begin() + q); g_dirty = true; g_propEdit = -1; ImGui::PopID(); break; }
        }
        /* checks and hints */
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.45f, 0.45f, 1));
        if (k == "nazwa" && name_count(v) > 1) ImGui::TextWrapped("ta nazwa jest juz u innego obiektu: Find ostrzeze");
        if (k == "cel" && !v.empty() && !name_count(v)) ImGui::TextWrapped("nie ma obiektu o nazwie \"%s\"", v.c_str());
        ImGui::PopStyleColor();
        int list = k.find("zdarzenie") != std::string::npos ? 0 : k.find("zmienna") != std::string::npos ? 1 : -1;
        if (list >= 0) {                /* a key with "zdarzenie" / "zmienna": the names from the project's lists */
            bool known = name_known(list, v);
            if (!v.empty() && !known) {
                ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "\"%s\" nie ma na liscie %s", v.c_str(), list == 0 ? "zdarzen" : "zmiennych");
                if (ImGui::Button("+ dodaj do listy", ImVec2(-1, big))) name_add(list, v, "");
            }
            if (g_propEdit == (int)q || v.empty() || !known) {
                ImGui::Indent(12);
                if (g_nameList[list].empty()) ImGui::TextWrapped("(lista pusta: odznacz obiekt, \"Zdarzenia i zmienne\")");
                for (const NameDef& d : g_nameList[list])
                    if (ImGui::Button(("-> " + d.name).c_str(), ImVec2(-1, big))) { prop_set(o, k, d.name); g_propEdit = -1; }
                ImGui::Unindent(12);
            }
        }
        if (k == "kursor" || (k == "cel" && (g_propEdit == (int)q || v.empty() || !name_count(v)))) {
            ImGui::Indent(12);
            if (k == "kursor") {
                for (int i = 0; i < 6; i++) {
                    if (i % 3) ImGui::SameLine();
                    bool on = v == CURSOR_ICONS[i];
                    if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
                    if (ImGui::Button(CURSOR_ICONS[i], ImVec2((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 2) / 3 - 1, big))) { prop_set(o, k, CURSOR_ICONS[i]); g_propEdit = -1; }
                    if (on) ImGui::PopStyleColor();
                }
            } else {                    /* cel: the names on this map */
                std::vector<std::string> ns;
                for (size_t i = 0; i < g_objs.size(); i++) {
                    if ((int)i == g_sel || g_objs[i].del) continue;
                    std::string n = prop_of(g_objs[i], "nazwa");
                    if (!n.empty() && std::find(ns.begin(), ns.end(), n) == ns.end()) ns.push_back(n);
                }
                if (ns.empty()) ImGui::TextWrapped("(zaden obiekt nie ma jeszcze nazwy: zaznacz cel i dodaj mu \"nazwa\")");
                for (const std::string& n : ns) if (ImGui::Button(("-> " + n).c_str(), ImVec2(-1, big))) { prop_set(o, k, n); g_propEdit = -1; }
            }
            ImGui::Unindent(12);
        }
        ImGui::PopID();
    }
    /* adding: the common keys (with a hint what they do), or any other */
    for (int i = 0; i < 4; i++) {
        bool has = false; for (auto& q : o.props) if (q.first == PROP_KEYS[i]) has = true;
        if (has) continue;
        if (ImGui::Button((std::string("+ ") + PROP_KEYS[i]).c_str(), ImVec2(-1, big))) {
            std::string k = PROP_KEYS[i];
            std::string v = k == "nazwa" ? free_name(o) : k == "kursor" ? "use" : "";
            o.props.push_back({ k, v }); g_dirty = true;
            if (k == "opis") {          /* a description is typed at once */
                if (g_askText) { char b[256] = ""; if (g_askText("opis", b, sizeof b)) prop_set(o, k, b); else { o.props.pop_back(); } }
                else { g_propEdit = (int)o.props.size() - 1; g_propBuf[0] = 0; }
            }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", PROP_HELP[i]);
    }
    if (g_propNewKey) {
        ImGui::TextUnformatted("Nazwa nowej wlasciwosci:");
        ImGui::SetNextItemWidth(-1);
        bool enter = ImGui::InputText("##klucz", g_propBuf, sizeof g_propBuf, ImGuiInputTextFlags_EnterReturnsTrue);
        if ((enter || ImGui::Button("Dodaj##wl", ImVec2(w2, big))) && g_propBuf[0]) {
            std::string k = g_propBuf; bool has = false;
            for (auto& q : o.props) if (q.first == k) has = true;
            if (!has) { o.props.push_back({ k, "" }); g_propEdit = (int)o.props.size() - 1; g_propBuf[0] = 0; g_dirty = true; }
            g_propNewKey = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("Anuluj##wl", ImVec2(w2, big))) g_propNewKey = false;
    } else if (ImGui::Button("+ inna wlasciwosc", ImVec2(-1, big))) {
        if (g_askText) {
            char k[64] = "";
            if (g_askText("Nazwa wlasciwosci", k, sizeof k) && k[0]) {
                char v[256] = "";
                if (g_askText(k, v, sizeof v)) prop_set(o, k, v);
            }
        } else { g_propNewKey = true; g_propEdit = -1; g_propBuf[0] = 0; }
    }
}

/* ---------- zones ---------- */
/* a new zone 6 x 6 x 4 on the floor in the middle of the view, selected (resize it with the panel's buttons) */
void zone_new() {
    float x, y;
    iso_from_screen(g_iso, g_panX, g_panY, g_base, &x, &y);
    Obj o; o.spr = zone_spr(6, 6, 4); o.img = g_zoneImg;
    o.x = std::round((x - 3) / GRID) * GRID; o.y = std::round((y - 3) / GRID) * GRID; o.z = g_base;
    float b[6]; box_of(o, b);
    o.z = rest_z(b, -1, 1000);
    g_objs.push_back(o);
    int i = (int)g_objs.size() - 1;
    put_in_sorter(i, false);
    g_undo.push_back({ i, o.x, o.y, o.z, U_ADD });
    g_dirty = true;
    select(i);
    g_status = "nowa strefa: wybierz jej skrypt (np. OnEnter), rozmiar przyciskami";
}
/* the selected zone's size along axis (0 x, 1 y, 2 z) by d, at least 1 */
void zone_size(int axis, float d) {
    if (g_sel < 0 || !is_zone(g_objs[g_sel])) return;
    Spr& sp = g_imgs[g_zoneImg].spr[g_objs[g_sel].spr];
    float* v = axis == 0 ? &sp.sx : axis == 1 ? &sp.sy : &sp.sz;
    *v = std::max(1.0f, *v + d);
    put_in_sorter(g_sel, true);
    g_dirty = true;
}

/* ---------- the rectangle ---------- */
int tg_entry_of(int img, int spr) {
    auto it = g_teByName.find(lower(g_imgs[img].spr[spr].name));
    return it == g_teByName.end() ? -1 : it->second;
}
/* the group of the tile in hand when it is uniform (one surface all round), else -1 */
int tg_main() {
    if (!g_gh.on || g_gh.mode != 1 || g_tg.empty()) return -1;
    int e = tg_entry_of(g_gh.img, g_gh.spr);
    if (e < 0 || !tg_uniform(g_te[e].group)) return -1;
    return g_te[e].group;
}
/* the group of the tile in hand taken from "Grupy", else -1 */
int tg_rand() {
    if (!g_gh.on || g_gh.mode != 2 || g_tg.empty()) return -1;
    int e = tg_entry_of(g_gh.img, g_gh.spr);
    return e < 0 ? -1 : g_te[e].group;
}
bool tg_tile(int e, int* img, int* spr) {
    TEntry& t = g_te[e];
    if (t.img == -2 && !find_tile(t.name, &t.img, &t.spr)) t.img = -1;
    if (t.img < 0) return false;
    *img = t.img; *spr = t.spr;
    return true;
}
unsigned cell_hash(float x, float y) {
    unsigned h = (unsigned)std::lround(x) * 73856093u ^ (unsigned)std::lround(y) * 19349663u ^ g_varSeed * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}
/* a random map of terrain only (FreeFT's groups): the surfaces are drawn on the corners of the cells - earth as the
   ground, patches of snow, grass and goop on it - and every cell gets a tile of the group whose rim its 4 corners
   give (a side between two equal corners = that surface, between two different ones = 9 "mixed"; all 53 FreeFT
   groups follow this). Complete sets of transitions exist only between earth and each of the others, and none for
   two corners across (a saddle), so such cells are turned into earth until every cell has a tile. */
void gen_terrain(int n, unsigned seed) {
    if (g_tg.empty()) { g_status = "brak grup przejsc (FT/kafle/grupy.json, tools/ft_grupy.py)"; return; }
    auto rnd = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) & 0xFFFFFF; };
    const int BASE = 3, OTHER[3] = { 1, 4, 8 };
    int m = n + 1;
    std::vector<int> v(m * m, BASE);
    int blobs = std::max(3, n * n / 70);
    for (int b = 0; b < blobs; b++) {           /* patches with a ragged edge */
        int sf = OTHER[rnd() % 3];
        float cx = (float)(rnd() % m), cy = (float)(rnd() % m), r = 2.5f + (rnd() % 1000) / 1000.0f * 4.5f;
        for (int y = 0; y < m; y++)
            for (int x = 0; x < m; x++) {
                float d = std::hypot(x - cx, y - cy) + ((rnd() % 1000) / 1000.0f - 0.5f) * 1.6f;
                if (d < r) v[y * m + x] = sf;
            }
    }
    auto rim_of = [&](int x, int y, int r[8]) {     /* rim places 1, 3, 5, 7 = corners -X-Y, +X-Y, +X+Y, -X+Y (RIM) */
        r[1] = v[y * m + x]; r[3] = v[y * m + x + 1]; r[5] = v[(y + 1) * m + x + 1]; r[7] = v[(y + 1) * m + x];
        const int E[4][3] = { { 0, 7, 1 }, { 2, 1, 3 }, { 4, 3, 5 }, { 6, 5, 7 } };
        for (auto& e : E) r[e[0]] = r[e[1]] == r[e[2]] ? r[e[1]] : 9;
    };
    std::map<std::vector<int>, int> byRim;          /* rim -> group (uniform: the one with the most tiles) */
    for (size_t g = 0; g < g_tg.size(); g++) {
        std::vector<int> k(g_tg[g].side, g_tg[g].side + 8);
        auto it = byRim.find(k);
        if (it == byRim.end() || g_tg[g].clean.size() + g_tg[g].dirty.size() > g_tg[it->second].clean.size() + g_tg[it->second].dirty.size())
            byRim[k] = (int)g;
    }
    int fixes = 0;
    for (int pass = 0; pass < 30; pass++) {         /* cells without a group: their other corners become earth */
        int bad = 0;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                int r[8]; rim_of(x, y, r);
                if (byRim.count(std::vector<int>(r, r + 8))) continue;
                int cs[4] = { y * m + x, y * m + x + 1, (y + 1) * m + x + 1, (y + 1) * m + x };
                for (int c : cs) if (v[c] != BASE) { v[c] = BASE; bad++; }
            }
        fixes += bad;
        if (!bad) break;
    }
    int grp = ++g_groupSeq, put = 0, miss = 0, trans = 0;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            int r[8]; rim_of(x, y, r);
            auto it = byRim.find(std::vector<int>(r, r + 8));
            if (it == byRim.end()) { miss++; continue; }
            const TGroup& g = g_tg[it->second];
            const std::vector<int>& es = g.clean.empty() ? g.dirty : g.clean;
            bool uniform = true; for (int k = 1; k < 8; k++) if (r[k] != r[0]) uniform = false;
            int img = -1, spr = -1;
            unsigned h = rnd();
            for (size_t t = 0; t < es.size(); t++) if (tg_tile(es[(h + t) % es.size()], &img, &spr)) break;
            if (img < 0) { miss++; continue; }
            const Spr& sp = g_imgs[img].spr[spr];
            Obj o; o.img = img; o.spr = spr;
            o.x = x * GRID - sp.dx; o.y = y * GRID - sp.dy; o.z = g_base - sp.z;
            g_objs.push_back(o);
            int i = (int)g_objs.size() - 1;
            put_in_sorter(i, false);
            Undo u{ i, o.x, o.y, o.z, U_ADD }; u.group = grp;
            g_undo.push_back(u);
            put++; trans += !uniform;
        }
    g_dirty = put > 0;
    center_view();
    char t[200];
    snprintf(t, sizeof t, "losowa mapa %dx%d: kafli %d, przejsc %d%s (Zapisz, zeby zostala)", n, n, put, trans, miss ? ", BRAK kafla dla czesci pol" : "");
    g_status = t;
    mlog("   losowa mapa %dx%d: kafli %d, przejsc %d, poprawek %d, bez kafla %d", n, n, put, trans, fixes, miss);
}
void rect_cells() {
    static float key[8] = { 1e30f };
    if (!g_gh.on) g_rect.on = false;
    if (!g_rect.on) { g_cells.clear(); key[0] = 1e30f; return; }
    float k[8] = { g_gh.x, g_gh.y, g_gh.z, g_rect.ax, g_rect.ay, (float)g_gh.img * 100000 + g_gh.spr,
                   (float)(g_objs.size() * 1000 + g_undo.size()), (float)(g_gravity * 2 + g_collide + g_varMode * 4 + g_trans * 16 + g_gh.mode * 32 + (g_varSeed % 1000) * 128) };
    if (memcmp(k, key, sizeof k) == 0) return;
    memcpy(key, k, sizeof k);
    g_cells.clear();
    const Spr& s = g_imgs[g_gh.img].spr[g_gh.spr];
    float w = std::max(0.01f, s.sx), d = std::max(0.01f, s.sy);
    int nx = (int)std::lround((g_gh.x - g_rect.ax) / w), ny = (int)std::lround((g_gh.y - g_rect.ay) / d);
    int sx = nx < 0 ? -1 : 1, sy = ny < 0 ? -1 : 1;
    nx = std::min(std::abs(nx), RECT_MAX - 1); ny = std::min(std::abs(ny), RECT_MAX - 1);
    /* transitions: what stands around, by cell (the box's corner in tenths) -> group */
    int mg = g_trans ? tg_main() : -1;
    std::map<std::pair<long, long>, int> at;
    g_transCells = 0;
    if (mg >= 0) {
        float bz = g_gh.z + s.z;
        for (const Obj& o : g_objs) {
            if (o.del) continue;
            int e = tg_entry_of(o.img, o.spr);
            if (e < 0) continue;
            float b[6]; box_of(o, b);
            if (std::fabs(b[2] - bz) > 1.5f) continue;     /* another level */
            at[{ std::lround(b[0] * 10), std::lround(b[1] * 10) }] = g_te[e].group;
        }
    }
    for (int i = 0; i <= nx; i++)
        for (int j = 0; j <= ny; j++) {
            RectCell c;
            c.x = std::round((g_rect.ax + i * sx * w) * 100) / 100; c.y = std::round((g_rect.ay + j * sy * d) * 100) / 100; c.z = g_gh.z;
            c.img = g_gh.img; c.spr = g_gh.spr;
            int vg = g_gh.mode != 0 ? -1 : g_varMode == 2 ? s.var : g_varMode == 1 ? s.rot : -1;
            int rg = tg_rand();
            if (rg >= 0) {                      /* random tiles of the group (FreeFT: clean ones, dirty 0%) */
                const std::vector<int>& es = g_tg[rg].clean.empty() ? g_tg[rg].dirty : g_tg[rg].clean;
                unsigned h = cell_hash(c.x, c.y);
                for (size_t tries = 0; tries < es.size(); tries++)
                    if (tg_tile(es[(h + tries) % es.size()], &c.img, &c.spr)) break;
            } else if (mg >= 0) {                      /* the rim from the neighbours, as in FreeFT's fillHoles */
                long kx = std::lround((c.x + s.dx) * 10), ky = std::lround((c.y + s.dy) * 10);
                long sw = std::lround(w * 10), sd = std::lround(d * 10);
                int side[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
                bool bad = false;
                for (int r = 0; r < 8; r++) {
                    auto f = at.find({ kx + RIM[r][0] * sw, ky + RIM[r][1] * sd });
                    if (f == at.end()) continue;
                    const int* ns = g_tg[f->second].side;
                    for (int q = 0; q < ((r & 1) ? 1 : 3); q++) {     /* a side gives 3 places (with its corners), a corner 1 */
                        int dst = (r & 1) ? r : (r + 7 + q) % 8, src = (r & 1) ? (r + 4) % 8 : (r + 5 - q) % 8;
                        if (side[dst] != -1 && side[dst] != ns[src]) bad = true;
                        side[dst] = ns[src];
                    }
                }
                int main = g_tg[mg].side[0];
                for (int r = 0; r < 8; r++) {   /* places nothing says anything about, between main ones, are main */
                    int pv = side[(r + 7) % 8], nt = side[(r + 1) % 8];
                    if (side[r] == -1 && (pv == -1 || pv == main) && (nt == -1 || nt == main)) side[r] = main;
                }
                bool allMain = true;
                for (int r = 0; r < 8; r++) if (side[r] != main) allMain = false;
                std::vector<int> fit;
                if (!allMain && !bad)
                    for (size_t e = 0; e < g_te.size(); e++) {
                        const int* gs = g_tg[g_te[e].group].side;
                        bool ok = true;
                        for (int r = 0; r < 8 && ok; r++) if (side[r] != -1 && side[r] != gs[r]) ok = false;
                        if (ok) fit.push_back((int)e);
                    }
                if (!fit.empty()) g_transCells++;
                else fit = g_tg[mg].clean.empty() ? g_tg[mg].dirty : g_tg[mg].clean;
                unsigned h = cell_hash(c.x, c.y);
                for (size_t tries = 0; tries < fit.size(); tries++) {
                    int e = fit[(h + tries) % fit.size()];
                    if (tg_tile(e, &c.img, &c.spr)) { at[{ kx, ky }] = g_te[e].group; break; }
                }
            } else if (vg >= 0) {               /* a variant: the same for this cell until the next put */
                const auto& v = g_vars[vg];
                unsigned h = (unsigned)std::lround(c.x) * 73856093u ^ (unsigned)std::lround(c.y) * 19349663u ^ g_varSeed * 83492791u;
                h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
                c.img = v[h % v.size()].first; c.spr = v[h % v.size()].second;
            }
            const Spr& cs = g_imgs[c.img].spr[c.spr];
            c.x += s.dx - cs.dx; c.y += s.dy - cs.dy; c.z += s.z - cs.z;   /* the same box as the tile in hand */
            float b[6] = { c.x + cs.dx, c.y + cs.dy, c.z + cs.z, cs.sx, cs.sy, cs.sz };
            if (g_gravity) { float z = rest_z(b, -1, 0); c.z = std::round((c.z + z - b[2]) * 100) / 100; b[2] = c.z + cs.z; }
            c.hit = collides(b) >= 0;
            g_cells.push_back(c);
        }
    std::sort(g_cells.begin(), g_cells.end(), [](const RectCell& a, const RectCell& b) { return a.x + a.y < b.x + b.y; });
}
void rect_toggle() {
    if (!g_gh.on) return;
    g_rect.on = !g_rect.on;
    g_rect.ax = g_gh.x; g_rect.ay = g_gh.y;
    g_status = g_rect.on ? "rog prostokata tutaj - przesun kafel w rece do drugiego rogu i Postaw" : "";
}
void rect_put() {
    rect_cells();
    int put = 0, hit = 0, grp = ++g_groupSeq;
    std::string gname;                  /* Studio PC: the rectangle is one group ("Podloga 3"), if more than one tile */
    if (g_pc) {
        int n = 0; for (const RectCell& c : g_cells) n += !c.hit;
        if (n > 1) {
            int t = tag_of(g_imgs[g_gh.img].spr[g_gh.spr]);
            gname = group_new_name(t == TAG_FLOOR ? "Podłoga" : t == TAG_WALL ? "Ściana" : t == TAG_ROOF ? "Dach" : "Grupa");
            g_groupOpen.insert(gname);
        }
    }
    for (const RectCell& c : g_cells) {
        if (c.hit) { hit++; continue; }
        Obj o; o.img = c.img; o.spr = c.spr; o.x = c.x; o.y = c.y; o.z = c.z; o.grp = gname;
        tile_script(o);
        g_objs.push_back(o);
        int i = (int)g_objs.size() - 1;
        put_in_sorter(i, false);
        Undo u{ i, o.x, o.y, o.z, U_ADD }; u.group = grp;
        g_undo.push_back(u);
        put++;
    }
    if (put) g_dirty = true;
    g_rect.on = false; g_cells.clear(); g_blocker = -1;
    g_varSeed++;                        /* the next rectangle gets a new draw */
    char t[160];
    if (hit) snprintf(t, sizeof t, "prostokat: postawiono %d, pominieto %d (koliduja) - Cofnij zdejmie caly", put, hit);
    else snprintf(t, sizeof t, "prostokat: postawiono %d - Cofnij zdejmie caly", put);
    g_status = t;
    mlog("   prostokat %s: %d postawionych, %d pominietych", g_imgs[g_gh.img].spr[g_gh.spr].name.c_str(), put, hit);
}

void undo_one();
void undo() {
    if (g_undo.empty()) return;
    int g = g_undo.back().group;
    do undo_one(); while (g && !g_undo.empty() && g_undo.back().group == g);
}
void undo_one() {
    if (g_undo.empty()) return;
    Undo u = g_undo.back(); g_undo.pop_back();
    Obj& o = g_objs[u.obj];
    Undo r = u;                         /* the step for Ponow (redo) */
    if (u.kind == U_ADD) { remove_obj(u.obj); g_redo.push_back(r); return; }
    if (u.kind == U_DEL) { o.del = false; put_in_sorter(u.obj, false); g_dirty = true; g_redo.push_back(r); return; }
    if (u.kind == U_PROPS) {
        r.script = o.script; r.props = o.props;
        o.script = u.script; o.props = u.props;
        g_dirty = true; g_redo.push_back(r); return;
    }
    if (u.kind == U_GROUP) { r.grp = o.grp; o.grp = u.grp; g_dirty = true; g_redo.push_back(r); return; }
    if (u.kind == U_TILE) {
        r.img = o.img; r.spr = o.spr;
        o.img = u.img; o.spr = u.spr;
        g_dirty = true; g_redo.push_back(r); return;
    }
    r.x = o.x; r.y = o.y; r.z = o.z;
    o.x = u.x; o.y = u.y; o.z = u.z;
    float b[6]; box_of(o, b);
    iso_move(g_iso, o.id, b[0], b[1], b[2]);
    g_dirty = true;
    g_redo.push_back(r);
}
/* Ponow: the undone step again (and back on the undo list) */
void redo_one() {
    if (g_redo.empty()) return;
    Undo r = g_redo.back(); g_redo.pop_back();
    Obj& o = g_objs[r.obj];
    Undo u = r;
    if (r.kind == U_ADD) { o.del = false; put_in_sorter(r.obj, false); }
    else if (r.kind == U_DEL) remove_obj(r.obj);
    else if (r.kind == U_PROPS) { u.script = o.script; u.props = o.props; o.script = r.script; o.props = r.props; }
    else if (r.kind == U_TILE) { u.img = o.img; u.spr = o.spr; o.img = r.img; o.spr = r.spr; }
    else if (r.kind == U_GROUP) { u.grp = o.grp; o.grp = r.grp; }
    else {
        u.x = o.x; u.y = o.y; u.z = o.z;
        o.x = r.x; o.y = r.y; o.z = r.z;
        float b[6]; box_of(o, b);
        iso_move(g_iso, o.id, b[0], b[1], b[2]);
    }
    g_dirty = true;
    g_undo.push_back(u);
}
void redo() {
    if (g_redo.empty()) return;
    int g = g_redo.back().group;
    do redo_one(); while (g && !g_redo.empty() && g_redo.back().group == g);
}

/* ---------- where a character can stand (modules/iso/navi.c, FreeFT's NaviHeightmap) ---------- */
/* the tiles' kinds and the ladders come from navi.c (navi_kind, navi_ladders: the game reads them the same way) */
NaviMap* g_navi;
NaviGraph* g_ngraph;
std::vector<NaviLink> g_ladders;        /* FT ladders: stacks of segments, bottom in front, top behind (the wall side) */
int g_naviRegions;
int g_naviAgent;                        /* 0 = not shown; else the character's size (FreeFT: 2, 3, 4, 7) */
std::string g_naviKey;                  /* what the map was made of: made again when it changes */
/* trying the way: with "Chodzenie" on, taps put the start and the goal in turn (on the top surface under the finger) */
float g_wayA[3], g_wayB[3];
int g_wayN;                             /* points set: 0, 1, 2 */
std::vector<float> g_way;               /* the way found (x, y, z ...) */
double g_wayMs;
void way_find();
void navi_update() {
    char k[128];
    snprintf(k, sizeof k, "%s|%d|%d|%d", g_dir.c_str(), (int)g_objs.size(), (int)g_undo.size(), g_naviSeq);
    char k2[160];
    snprintf(k2, sizeof k2, "%s|%d", k, g_naviAgent);
    if (g_navi && g_naviKey == k2) return;
    navi_graph_free(g_ngraph); g_ngraph = nullptr;
    navi_free(g_navi); g_navi = nullptr; g_naviKey = k2;
    std::vector<NaviBox> bs;
    for (const Obj& o : g_objs) {
        if (o.del || o.img < 0 || is_zone(o)) continue;
        const Spr& sp = spr_of(o);
        int ladder, kind = navi_kind(sp.name.c_str(), &ladder);
        if (kind < 0) continue;
        float b[6]; box_of(o, b);
        bs.push_back({ b[0], b[1], b[2], b[3], b[4], b[5], kind, ladder });
    }
    g_ladders.resize(navi_ladders(bs.data(), (int)bs.size(), nullptr, 0));
    navi_ladders(bs.data(), (int)bs.size(), g_ladders.data(), (int)g_ladders.size());
    Uint32 t0 = SDL_GetTicks();
    g_navi = navi_build(bs.data(), (int)bs.size());
    if (!g_navi) return;
    Uint32 t1 = SDL_GetTicks();
    g_ngraph = navi_graph(g_navi, g_naviAgent, g_ladders.data(), (int)g_ladders.size());
    g_naviRegions = 0;
    int ok = 0;
    if (g_ngraph) {
        for (int i = 0; i < navi_quads(g_ngraph); i++) g_naviRegions = std::max(g_naviRegions, navi_quad(g_ngraph, i)->region + 1);
        for (int i = 0; i < (int)g_ladders.size(); i++) ok += navi_link_ok(g_ngraph, i);
    }
    way_find();
    int x0, y0, w, h; navi_area(g_navi, &x0, &y0, &w, &h);
    mlog("   CHODZENIE: %d pudel, pola %d x %d, poziomow %d, %u ms; postac %d: prostokatow %d, polaczen %d, obszarow %d, drabin %d/%d, %u ms",
         (int)bs.size(), w, h, navi_levels(g_navi), t1 - t0, g_naviAgent, g_ngraph ? navi_quads(g_ngraph) : -1,
         g_ngraph ? navi_edges(g_ngraph) : -1, g_naviRegions, ok, (int)g_ladders.size(), SDL_GetTicks() - t1);
}

void way_find() {
    g_way.clear();
    if (g_wayN < 2 || !g_ngraph) return;
    Uint64 t0 = SDL_GetPerformanceCounter();
    int n = navi_find(g_ngraph, g_wayA[0], g_wayA[1], g_wayA[2], g_wayB[0], g_wayB[1], g_wayB[2]);
    g_wayMs = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency();
    for (int i = 0; i < n; i++) { const float* p = navi_point(g_ngraph, i); g_way.insert(g_way.end(), p, p + 3); }
    mlog("   DROGA: %g,%g,%g -> %g,%g,%g: punktow %d, %.2f ms", g_wayA[0], g_wayA[1], g_wayA[2], g_wayB[0], g_wayB[1], g_wayB[2], n, g_wayMs);
}
/* the walkable top under a screen point (base px): from high to low, the first height where (x, y) has a rectangle */
bool way_pick(float bx, float by, float out[3], int top = 1 << 30) {
    if (!g_ngraph) return false;
    for (int z = std::min((int)g_base + 60, top); z >= (int)g_base - 30; z--) {
        float x, y; iso_from_screen(g_iso, bx, by, (float)z, &x, &y);
        int q = navi_quad_at(g_ngraph, (int)std::floor(x), (int)std::floor(y), z);
        if (q >= 0 && navi_quad(g_ngraph, q)->z == z) { out[0] = x; out[1] = y; out[2] = (float)z; return true; }
    }
    return false;
}
/* "Start gracza": the character's middle under the finger, else a little beside it (it does not fit at a wall); with
   "Przekroj" on only what it shows - so also a floor under a roof */
bool floor_point(float bx, float by, float p[3]) {
    int agent = g_naviAgent;
    g_naviAgent = 3;
    navi_update();
    g_naviAgent = agent;
    float ox, oy, mx, my;
    iso_to_screen(g_iso, 0, 0, 0, &ox, &oy); iso_to_screen(g_iso, 1.5f, 1.5f, 0, &mx, &my);
    bx -= mx - ox; by -= my - oy;
    int top = g_cut ? (int)std::floor(work_z() + g_cutH) : 1 << 30;
    bool ok = false;
    for (int r = 0; r <= 2 && !ok; r++)
        for (int k = 0; k < (r ? 8 : 1) && !ok; k++)
            ok = way_pick(bx + r * 12 * std::cos(k * 0.785398f), by + r * 6 * std::sin(k * 0.785398f), p, top);
    if (!ok) return false;
    for (int k = 0; k < 2; k++) p[k] = std::floor(p[k]);
    return true;
}
void start_tap(float bx, float by) {
    float p[3];
    if (!floor_point(bx, by, p)) { g_status = "tu postac nie stanie"; return; }
    memcpy(g_start, p, sizeof p);
    g_hasStart = true; g_startMode = false; g_dirty = true;
    JVal j; j.t = 4;
    set_num(j, "X", p[0]); set_num(j, "Y", p[1]); set_num(j, "Z", p[2]);
    jset(g_root, "Start", j);
    g_status = "start gracza ustawiony";
}
void start_remove() {
    for (size_t i = 0; i < g_root.o.size(); i++) if (g_root.o[i].first == "Start") { g_root.o.erase(g_root.o.begin() + i); break; }
    g_hasStart = g_startMode = false; g_dirty = true;
    g_status = "bez startu: gracz stanie na srodku widoku";
}
void way_tap(float bx, float by) {
    float p[3];
    if (!way_pick(bx, by, p)) { g_status = "tu postac nie stanie"; return; }
    if (g_wayN != 1) { memcpy(g_wayA, p, sizeof p); g_wayN = 1; g_way.clear(); g_status = "start; stuknij cel"; return; }
    memcpy(g_wayB, p, sizeof p); g_wayN = 2;
    way_find();
    char t[96];
    if (g_way.empty()) snprintf(t, sizeof t, "nie dojdzie (inny obszar)");
    else snprintf(t, sizeof t, "droga: %d punktow, %.2f ms", (int)g_way.size() / 3, g_wayMs);
    g_status = t;
}

/* ---------- drawing ---------- */
struct Cam { ImVec2 org; float zoom; };
ImVec2 P(const Cam& c, float x, float y, float z) {
    float sx, sy; iso_to_screen(g_iso, x, y, z, &sx, &sy);
    return ImVec2(c.org.x + sx * c.zoom, c.org.y + sy * c.zoom);
}
void corners(const Cam& c, const float b[6], ImVec2 p[8]) {
    for (int i = 0; i < 8; i++)
        p[i] = P(c, b[0] + ((i & 1) ? b[3] : 0), b[1] + ((i & 2) ? b[4] : 0), b[2] + ((i & 4) ? b[5] : 0));
}
ImU32 mul(ImU32 col, float f) {
    int r = (int)((col & 255) * f), g = (int)((col >> 8 & 255) * f), bl = (int)((col >> 16 & 255) * f);
    return IM_COL32(std::min(r, 255), std::min(g, 255), std::min(bl, 255), (int)(col >> 24));
}
void draw_box(ImDrawList* dl, const Cam& c, const float b[6], ImU32 col, bool fill, float th) {
    ImVec2 p[8]; corners(c, b, p);
    if (fill) {
        if (b[5] > 0) {
            dl->AddQuadFilled(p[0], p[2], p[6], p[4], mul(col, 0.62f));      /* x = x0 */
            dl->AddQuadFilled(p[0], p[1], p[5], p[4], mul(col, 0.80f));      /* y = y0 */
        }
        dl->AddQuadFilled(p[4], p[5], p[7], p[6], col);
    }
    if (th > 0) {
        ImU32 e = fill ? mul(col, 0.45f) : col;
        dl->AddQuad(p[4], p[5], p[7], p[6], e, th);
        dl->AddLine(p[0], p[4], e, th); dl->AddLine(p[1], p[5], e, th); dl->AddLine(p[2], p[6], e, th);
        dl->AddLine(p[0], p[1], e, th); dl->AddLine(p[0], p[2], e, th);
    }
}
void draw_sprite(ImDrawList* dl, const Cam& c, const Obj& o, ImU32 tint) {
    const Spr& s = g_imgs[o.img].spr[o.spr];
    if (!s.frames.empty()) {                /* animated: the shared counter picks the frame */
        int n = (int)s.frames.size() + 1;
        int f = g_animFrame >= 0 ? g_animFrame % n : (int)(ImGui::GetTime() * TILE_FPS) % n;
        if (f > 0) {
            const Frame& fr = s.frames[f - 1];
            const Img& fi = g_imgs[fr.img];
            if (!fi.tex) { g_noTex++; return; }
            float k = fi.scale * c.zoom;
            ImVec2 p = P(c, o.x, o.y, o.z);
            ImVec2 tl(p.x - fr.ax * k, p.y - fr.ay * k);
            dl->AddImage((ImTextureID)(intptr_t)fi.tex, tl, ImVec2(tl.x + fr.pw * k, tl.y + fr.ph * k),
                         ImVec2((float)fr.px / fi.w, (float)fr.py / fi.h), ImVec2((float)(fr.px + fr.pw) / fi.w, (float)(fr.py + fr.ph) / fi.h), tint);
            return;
        }
    }
    const Img& im = g_imgs[o.img];
    if (!im.tex) { g_noTex++; return; }
    int sx, sy, sw, sh;
    if (s.pw > 0) { sx = s.px; sy = s.py; sw = s.pw; sh = s.ph; }
    else { int cols = std::max(1, im.w / im.cw); sx = (s.cell % cols) * im.cw; sy = (s.cell / cols) * im.ch; sw = im.cw; sh = im.ch; }
    float k = im.scale * c.zoom;
    ImVec2 p = P(c, o.x, o.y, o.z);
    ImVec2 tl(p.x - s.ax * k, p.y - s.ay * k);
    dl->AddImage((ImTextureID)(intptr_t)im.tex, tl, ImVec2(tl.x + sw * k, tl.y + sh * k),
                 ImVec2((float)sx / im.w, (float)sy / im.h), ImVec2((float)(sx + sw) / im.w, (float)(sy + sh) / im.h), tint);
}

float cross(ImVec2 o, ImVec2 a, ImVec2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }
bool in_box_outline(const Cam& c, const float b[6], ImVec2 m) {
    ImVec2 p[8]; corners(c, b, p);
    std::vector<ImVec2> v(p, p + 8), h;
    std::sort(v.begin(), v.end(), [](ImVec2 a, ImVec2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    for (int pass = 0; pass < 2; pass++) {
        size_t start = h.size();
        for (const ImVec2& q : v) {
            while (h.size() >= start + 2 && cross(h[h.size() - 2], h.back(), q) <= 0) h.pop_back();
            h.push_back(q);
        }
        h.pop_back();
        std::reverse(v.begin(), v.end());
    }
    if (h.size() < 3) return false;
    for (size_t i = 0; i < h.size(); i++) if (cross(h[i], h[(i + 1) % h.size()], m) < 0) return false;
    return true;
}

int pick(const Cam& c, ImVec2 m) {
    for (size_t k = g_order.size(); k-- > 0;) {
        if (g_pc && !sel_passes(g_order[k])) continue;      /* "Zaznaczaj": only that kind (the rest is not caught) */
        float b[6]; box_of(g_objs[g_order[k]], b);
        if (in_box_outline(c, b, m)) return g_order[k];
    }
    return -1;
}

/* ---------- Studio PC: the mouse (PLAN-STUDIO krok 4) ----------
   tile in hand: follows the pointer (on the top under it with Grawitacja), click = Postaw, drag = rectangle,
   right click = put it away; nothing in hand: click = select, drag an object = move it (Shift = height,
   Ctrl = a copy), drag the floor / right or middle button = move the view. The arrows stay (steps on the iso axes). */
/* the top of the frontmost visible box under the pointer (bx, by: base px), else the plane z0; skip = being moved */
float surface_at(float bx, float by, float z0, int skip, float* x, float* y, float ceil = 1e30f) {
    for (size_t k = g_order.size(); k-- > 0;) {
        int i = g_order[k];
        const Obj& o = g_objs[i];
        if (i == skip || o.del || not_solid(o)) continue;
        float b[6]; box_of(o, b);
        float top = b[2] + b[5], px, py;
        if (top > ceil) continue;          /* a wall's top is not a shelf: only tops within the working layer */
        iso_from_screen(g_iso, bx, by, top, &px, &py);
        if (px >= b[0] && px <= b[0] + b[3] && py >= b[1] && py <= b[1] + b[4]) { *x = px; *y = py; return top; }
    }
    iso_from_screen(g_iso, bx, by, z0, x, y);
    return z0;
}
/* the floor of the working layer (the ground with all layers shown) */
float layer_floor() { return g_allLayers ? g_base : g_base + g_layer * g_layerH; }
/* Krok "Sprajt": the edge magnet - a side of the tile in hand sticks to a side of a nearby box (end to end, or in
   its line) when within SNAP units, else it follows the pointer in steps of 1 (FT walls are 1, 3, 6... long: a grid
   of one size cannot fill their gaps); a fixed step = a grid of that step from 0; "Przyciagaj" off = no snapping */
const float SNAP = 3;
bool g_snap = true;                     /* Studio PC "Przyciagaj" */
float magnet(int a, float raw, const float me[6]) {
    float size = me[a + 3], best = SNAP, got = std::round(raw);
    int o2 = 1 - a;                      /* the other axis: only boxes beside the tile, not far along it */
    for (int i : g_order) {
        const Obj& o = g_objs[i];
        if (o.del || not_solid(o)) continue;
        float c[6]; box_of(o, c);
        if (c[o2] > me[o2] + me[o2 + 3] + SNAP || c[o2] + c[o2 + 3] < me[o2] - SNAP) continue;
        if (c[a] > raw + size + 12 || c[a] + c[a + 3] < raw - 12) continue;
        if (c[2] > me[2] + me[5] || c[2] + c[5] < me[2] - 1) continue;   /* another height: not a neighbour */
        float cand[4] = { c[a], c[a] + c[a + 3] - size, c[a] + c[a + 3], c[a] - size };
        for (float v : cand) if (std::fabs(v - raw) < best) { best = std::fabs(v - raw); got = v; }
    }
    return got;
}
void ghost_place(float x, float y, float z) {
    const Spr& s = g_imgs[g_gh.img].spr[g_gh.spr];
    float b[6] = { x - s.sx * 0.5f, y - s.sy * 0.5f, z, s.sx, s.sy, s.sz };
    if (!g_snap) { b[0] = std::round(b[0] * 100) / 100; b[1] = std::round(b[1] * 100) / 100; }
    else if (g_step == S_SPRITE) {
        float rx = b[0], ry = b[1];
        b[0] = magnet(0, rx, b);
        b[1] = magnet(1, ry, b);
        if (!g_gravity && !g_zManual) { /* the bottom to a neighbour's bottom (walls on a floor 1 high stand at 1) */
            float best = 2.01f, got = b[2];
            for (int i : g_order) {
                const Obj& o = g_objs[i];
                if (o.del || not_solid(o)) continue;
                float c[6]; box_of(o, c);
                if (c[0] > b[0] + b[3] + SNAP || c[0] + c[3] < b[0] - SNAP || c[1] > b[1] + b[4] + SNAP || c[1] + c[4] < b[1] - SNAP) continue;
                float d = std::fabs(c[2] - b[2]);
                if (d < best) { best = d; got = c[2]; }
            }
            b[2] = got;
        }
    } else { b[0] = std::round(b[0] / g_stepVal) * g_stepVal; b[1] = std::round(b[1] / g_stepVal) * g_stepVal; }
    if (g_gravity) b[2] = rest_z(b, -1, CLIMB);   /* a little step up, not onto a wall it overlaps (that is a collision) */
    g_gh.x = std::round((b[0] - s.dx) * 100) / 100; g_gh.y = std::round((b[1] - s.dy) * 100) / 100;
    g_gh.z = std::round((b[2] - s.z) * 100) / 100;
}
void ghost_follow(const Cam& c, ImVec2 m) {
    float bx = (m.x - c.org.x) / c.zoom, by = (m.y - c.org.y) / c.zoom, x, y;
    if (g_gravity) {
        float z = surface_at(bx, by, layer_floor(), -1, &x, &y, layer_floor() + g_layerH * 0.75f);
        ghost_place(x, y, z);
        if (g_pcLift != 0) { g_gh.z = std::round((g_gh.z + g_pcLift) * 100) / 100; }
    } else {
        float b[6]; ghost_box(b);
        iso_from_screen(g_iso, bx, by, b[2], &x, &y);
        ghost_place(x, y, b[2]);
    }
    g_blocker = -1;
}
bool g_rectArm;                         /* "Prostokat od tu" pressed: the next click in the scene is the corner */
/* "Rysuj strefę": 1 = drag the base on the floor (on the grid of Krok), 2 = the height follows the mouse, click = done */
int g_boxStep;
float g_boxA[3], g_boxB[2], g_boxH, g_boxY0;
void box_tool(bool on) {
    g_boxStep = on && g_root.t == 4 ? 1 : 0;
    if (g_boxStep) { g_gh.on = false; g_rect.on = false; g_hereMode = g_startMode = false; select(-1); }
    g_status = g_boxStep ? "Rysuj strefę: przeciągnij podstawę po podłodze (Esc / prawy = anuluj)" : "";
}
void box_rect(float b[6]) {
    b[0] = std::min(g_boxA[0], g_boxB[0]); b[1] = std::min(g_boxA[1], g_boxB[1]); b[2] = g_boxA[2];
    b[3] = std::max(1.0f, std::fabs(g_boxB[0] - g_boxA[0])); b[4] = std::max(1.0f, std::fabs(g_boxB[1] - g_boxA[1])); b[5] = g_boxH;
}
void box_point(const Cam& c, ImVec2 m, float z0, float* x, float* y, float* z) {
    float bx = (m.x - c.org.x) / c.zoom, by = (m.y - c.org.y) / c.zoom;
    *z = z0 > -1e29f ? z0 : surface_at(bx, by, layer_floor(), -1, x, y);
    if (z0 > -1e29f) iso_from_screen(g_iso, bx, by, z0, x, y);
    float q = g_step == S_SPRITE ? GRID : g_stepVal;
    *x = std::round(*x / q) * q; *y = std::round(*y / q) * q;
}
void box_done() {
    float b[6]; box_rect(b);
    Obj o; o.spr = zone_spr(b[3], b[4], b[5]); o.img = g_zoneImg;
    o.x = b[0]; o.y = b[1]; o.z = b[2];
    g_objs.push_back(o);
    int i = (int)g_objs.size() - 1;
    put_in_sorter(i, false);
    g_undo.push_back({ i, o.x, o.y, o.z, U_ADD });
    g_dirty = true; g_boxStep = 0;
    select(i); g_selChanged = g_hierScroll = true;
    char t[96]; snprintf(t, sizeof t, "nowa strefa %gx%gx%g - wybierz jej skrypt w Inspektorze", b[3], b[4], b[5]);
    g_status = t;
}
/* returns true when the box tool took the mouse this frame */
bool box_mouse(const Cam& c, bool inside) {
    if (!g_boxStep) return false;
    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || (inside && ImGui::IsMouseClicked(1))) { box_tool(false); return true; }
    if (g_boxStep == 1) {
        static bool drag;
        if (inside && ImGui::IsMouseClicked(0)) {
            box_point(c, io.MousePos, -1e30f, &g_boxA[0], &g_boxA[1], &g_boxA[2]);
            g_boxB[0] = g_boxA[0]; g_boxB[1] = g_boxA[1]; g_boxH = 0; drag = true;
        }
        if (drag && io.MouseDown[0]) { float zz; box_point(c, io.MousePos, g_boxA[2], &g_boxB[0], &g_boxB[1], &zz); }
        if (drag && !io.MouseDown[0]) {
            drag = false;
            if (std::fabs(g_boxB[0] - g_boxA[0]) < 0.5f || std::fabs(g_boxB[1] - g_boxA[1]) < 0.5f) {
                g_status = "podstawa za mała - przeciągnij po podłodze od rogu do rogu";
                return true;
            }
            g_boxStep = 2; g_boxY0 = io.MousePos.y; g_boxH = 4;
            g_status = "teraz wysokość: rusz myszą w górę / w dół, klik = gotowe";
        }
        return true;
    }
    float x0, y0, x1, y1;
    iso_to_screen(g_iso, 0, 0, 0, &x0, &y0); iso_to_screen(g_iso, 0, 0, 1, &x1, &y1);
    float perZ = std::max(0.01f, std::fabs(y1 - y0)) * c.zoom, q = g_step == S_SPRITE ? 1 : g_stepVal;
    g_boxH = std::max(1.0f, std::round((4 + (g_boxY0 - io.MousePos.y) / perZ) / q) * q);
    if (inside && ImGui::IsMouseClicked(0)) box_done();
    return true;
}
void box_draw(ImDrawList* dl, const Cam& c) {
    if (g_boxStep == 0 || (g_boxStep == 1 && g_boxB[0] == g_boxA[0] && g_boxB[1] == g_boxA[1])) return;
    float b[6]; box_rect(b);
    draw_box(dl, c, b, IM_COL32(170, 80, 255, 70), true, 0);
    draw_box(dl, c, b, IM_COL32(210, 150, 255, 255), false, 2.5f);
    char t[48]; snprintf(t, sizeof t, "%g x %g x %g", b[3], b[4], b[5]);
    ImVec2 p = P(c, b[0] + b[3], b[1] + b[4], b[2] + b[5]);
    dl->AddText(ImVec2(p.x + 8, p.y - 8), IM_COL32(230, 200, 255, 255), t);
}
/* the side of an FT tile from its name: _ne, _nw, _se, _sw ("" = none) */
std::string side_of(const std::string& name) {
    std::string l = lower(name);
    size_t u = l.find_last_of('_');
    std::string d = u == std::string::npos ? "" : l.substr(u + 1);
    return d == "ne" || d == "nw" || d == "se" || d == "sw" ? d : "";
}
/* "Rysuj sciane": with a wall piece in hand, a drag along one iso axis fills the line with pieces of the same family
   (the name without _<number>_<side>): the side from the direction (along X _SE, along Y _SW; F = the back: _NW / _NE),
   the longest pieces first, then the shorter ones (FT: 6, 4, 2, 1); the number of the piece in hand where it exists */
bool g_wallOn, g_wallBack;
int g_hierAnchor = -1;                  /* the Hierarchy's last plain / Ctrl click: where Shift+click starts from */
bool g_marqOn, g_marqScreen; ImVec2 g_marqA, g_marqB;  /* Shift + drag: the selection frame on the layer's floor (Alt: on the screen) */
/* the floor frame: the corners under the pointer on the working layer's floor -> x0, y0, x1, y1 */
void marq_world(const Cam& c, float r[4]) {
    float z = layer_floor(), ax, ay, bx, by;
    iso_from_screen(g_iso, (g_marqA.x - c.org.x) / c.zoom, (g_marqA.y - c.org.y) / c.zoom, z, &ax, &ay);
    iso_from_screen(g_iso, (g_marqB.x - c.org.x) / c.zoom, (g_marqB.y - c.org.y) / c.zoom, z, &bx, &by);
    r[0] = std::min(ax, bx); r[1] = std::min(ay, by); r[2] = std::max(ax, bx); r[3] = std::max(ay, by);
}
float g_wallA[3];                       /* the start: the corner of the box in hand when the button went down */
struct WallPiece { int img, spr; float bx, by, bz; bool hit; };
std::vector<WallPiece> g_wall;
float g_wallLeft;                        /* what no piece could fill */
void name_parts(const std::string& name, std::string* stem, std::string* num, std::string* side) {
    std::string l = lower(name);
    size_t sl = l.find_last_of('/');
    std::string base = sl == std::string::npos ? l : l.substr(sl + 1);
    *side = side_of(base); *num = ""; *stem = base;
    if (side->empty()) return;
    size_t u2 = base.find_last_of('_');
    size_t u1 = base.find_last_of('_', u2 - 1);
    if (u1 != std::string::npos && base.find_first_not_of("0123456789", u1 + 1) == u2) { *num = base.substr(u1 + 1, u2 - u1 - 1); *stem = base.substr(0, u1); }
    else *stem = base.substr(0, u2);
}
void wall_update(float ex, float ey) {
    g_wall.clear(); g_wallLeft = 0;
    if (!g_gh.on) return;
    const Spr& h = g_imgs[g_gh.img].spr[g_gh.spr];
    std::string stem, num, side;
    name_parts(h.name, &stem, &num, &side);
    float dx = ex - g_wallA[0], dy = ey - g_wallA[1];
    int a = std::fabs(dx) >= std::fabs(dy) ? 0 : 1;
    float d = a == 0 ? dx : dy, len = std::max(1.0f, std::round(std::fabs(d)));
    bool front = side == "sw" || side == "se";
    if (g_wallBack) front = !front;
    std::string want = a == 1 ? (front ? "sw" : "ne") : (front ? "se" : "nw");
    float thick = std::min(h.sx, h.sy);
    /* the pieces by length: the same family, side, thickness and height; the number in hand first */
    std::map<float, std::pair<int, int>> byLen;
    std::map<float, bool> sameNum;
    int c = category_of(h.name);
    if (c < 0) return;
    load_category(c);
    const Cat& k = g_cats[c];
    for (int i = k.img0; i >= 0 && i < k.img0 + k.nimg; i++)
        for (size_t j = 0; j < g_imgs[i].spr.size(); j++) {
            const Spr& t = g_imgs[i].spr[j];
            std::string ts, tn, tside;
            name_parts(t.name, &ts, &tn, &tside);
            if (ts != stem || tside != want || std::fabs(t.sz - h.sz) > 0.01f) continue;
            float across = a == 0 ? t.sy : t.sx, along = a == 0 ? t.sx : t.sy;
            if (std::fabs(across - thick) > 0.01f || along < 0.5f || along < across - 0.01f) continue;
            float key = std::round(along * 100) / 100;
            bool sn = tn == num;
            if (!byLen.count(key) || (sn && !sameNum[key])) { byLen[key] = { i, (int)j }; sameNum[key] = sn; }
        }
    if (byLen.empty()) { g_status = "nie ma kawałków ściany \"" + stem + "_" + want + "\" w tej kategorii"; return; }
    float start = d >= 0 ? g_wallA[a] : g_wallA[a] - len, at = 0;
    while (at < len - 0.01f) {
        auto it = byLen.upper_bound(len - at + 0.01f);
        if (it == byLen.begin()) break;
        --it;
        const Spr& t = g_imgs[it->second.first].spr[it->second.second];
        WallPiece w{ it->second.first, it->second.second, 0, 0, g_wallA[2], false };
        if (a == 0) { w.bx = start + at; w.by = g_wallA[1]; } else { w.bx = g_wallA[0]; w.by = start + at; }
        float b[6] = { w.bx, w.by, w.bz, t.sx, t.sy, t.sz };
        w.hit = collides(b) >= 0;
        g_wall.push_back(w);
        at += it->first;
    }
    g_wallLeft = len - at;
    int hits = 0; for (auto& w : g_wall) hits += w.hit;
    char t[160];
    snprintf(t, sizeof t, "ściana %g wzdłuż %s (%s): %d kawałków%s%s", len, a == 0 ? "X" : "Y", want.c_str(), (int)g_wall.size(),
             hits ? ", czerwone kolidują (pominę)" : "", g_wallLeft > 0.01f ? ", reszty nie ma czym domknąć" : "");
    g_status = t;
}
void wall_put() {
    int put = 0, grp = ++g_groupSeq;
    int n = 0; for (const WallPiece& w : g_wall) n += !w.hit;
    std::string gname = n > 1 ? group_new_name("Ściana") : "";    /* the wall is one group */
    for (const WallPiece& w : g_wall) {
        if (w.hit) continue;
        const Spr& t = g_imgs[w.img].spr[w.spr];
        Obj o; o.img = w.img; o.spr = w.spr; o.grp = gname;
        o.x = std::round((w.bx - t.dx) * 100) / 100; o.y = std::round((w.by - t.dy) * 100) / 100; o.z = std::round((w.bz - t.z) * 100) / 100;
        tile_script(o);
        g_objs.push_back(o);
        int i = (int)g_objs.size() - 1;
        put_in_sorter(i, false);
        Undo u{ i, o.x, o.y, o.z, U_ADD }; u.group = grp;
        g_undo.push_back(u);
        put++;
    }
    if (put) g_dirty = true;
    char t[96]; snprintf(t, sizeof t, "ściana: postawiono %d kawałków (Cofnij zdejmie całą)", put);
    g_status = t;
    mlog("   sciana: %d kawalkow, %d pominietych", put, (int)g_wall.size() - put);
    g_wall.clear();
}
void wall_draw(ImDrawList* dl, const Cam& c) {
    for (const WallPiece& w : g_wall) {
        const Spr& t = g_imgs[w.img].spr[w.spr];
        Obj o; o.img = w.img; o.spr = w.spr; o.x = w.bx - t.dx; o.y = w.by - t.dy; o.z = w.bz - t.z;
        draw_sprite(dl, c, o, w.hit ? IM_COL32(255, 120, 120, 150) : IM_COL32(255, 255, 255, 170));
        float b[6] = { w.bx, w.by, w.bz, t.sx, t.sy, t.sz };
        draw_box(dl, c, b, w.hit ? IM_COL32(255, 60, 60, 255) : IM_COL32(80, 255, 120, 220), false, 1.5f);
    }
}
void pc_mouse(const Cam& c, ImVec2 a, ImVec2 z, bool hov) {
    ImGuiIO& io = ImGui::GetIO();
    enum { M_NONE, M_DOWN, M_RECT, M_MOVE, M_LIFT, M_PAN, M_WALL, M_MARQ };
    static int mode = M_NONE, grp;
    static ImVec2 down;
    static float ox, oy, oz, sx0, sy0, plane;
    static size_t u0;
    static bool rDown, rMoved;
    bool inside = hov && ImGui::IsMouseHoveringRect(a, z);
    if (box_mouse(c, inside)) {
        if (inside && ImGui::IsMouseDragging(2, 0)) { g_panX -= io.MouseDelta.x / g_zoom; g_panY -= io.MouseDelta.y / g_zoom; }
        return;
    }
    /* the tile in hand under the pointer, only when the mouse moves (the arrows move it too) */
    if (g_gh.on && inside && (mode == M_NONE || mode == M_RECT) && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0))
        ghost_follow(c, io.MousePos);
    if (inside && ImGui::IsMouseClicked(0)) { mode = M_DOWN; down = io.MousePos; }
    if (mode == M_DOWN && io.MouseDown[0] && (std::fabs(io.MousePos.x - down.x) + std::fabs(io.MousePos.y - down.y)) > 5) {
        int k = -1;
        if (!g_gh.on) {                         /* the selected one first, even behind something (it was chosen) */
            float sb[6];
            if (g_sel >= 0) box_of(g_objs[g_sel], sb);
            k = g_sel >= 0 && in_box_outline(c, sb, down) ? g_sel : pick(c, down);
        }
        if (g_gh.on && g_wallOn && !g_startMode && !g_hereMode) {
            float b[6]; ghost_box(b);             /* the ghost is where the button went down (it does not follow in M_DOWN) */
            g_wallA[0] = b[0]; g_wallA[1] = b[1]; g_wallA[2] = b[2];
            g_rect.on = g_rectArm = false;
            mode = M_WALL;
        } else if (g_gh.on && !g_startMode && !g_hereMode) {
            if (g_rectArm || !g_rect.on) { ghost_follow(c, down); if (!g_rect.on) rect_toggle(); }   /* the corner where the button went down */
            g_rectArm = false;
            mode = M_RECT;
        } else if (io.KeyShift && !g_startMode && !g_hereMode && g_naviAgent == 0) {
            mode = M_MARQ;                      /* Shift + drag: a frame, everything seen in it joins the selection */
            g_marqOn = true; g_marqScreen = io.KeyAlt; g_marqA = down; g_marqB = io.MousePos;
        } else if (k >= 0 && !g_startMode && !g_hereMode && g_naviAgent == 0) {
            if (!is_selected(k)) { select(-1); select(k); }   /* a selected one: the whole selection goes */
            g_selChanged = g_hierScroll = true;
            grp = ++g_groupSeq; u0 = g_undo.size();
            if (io.KeyCtrl && !g_multi.empty()) { multi_copy(grp); g_selChanged = true; u0 = g_undo.size(); }
            else if (io.KeyCtrl) {              /* a copy: the new one is moved, the original stays */
                Obj o = g_objs[k]; o.id = -1;
                g_objs.push_back(o);
                int n = (int)g_objs.size() - 1;
                put_in_sorter(n, false);
                Undo u{ n, o.x, o.y, o.z, U_ADD }; u.group = grp;
                g_undo.push_back(u);
                g_dirty = true;
                select(n); g_selChanged = g_hierScroll = true;
                u0 = g_undo.size();
            }
            Obj& o = g_objs[g_sel];
            ox = o.x; oy = o.y; oz = o.z;
            g_fromX = o.x; g_fromY = o.y; g_fromZ = o.z; g_undoMark = g_undo.size();
            float b[6]; box_of(o, b);
            plane = b[2];
            iso_from_screen(g_iso, (down.x - c.org.x) / c.zoom, (down.y - c.org.y) / c.zoom, plane, &sx0, &sy0);
            mode = io.KeyAlt ? M_LIFT : M_MOVE;
        } else mode = M_PAN;
    }
    if (mode == M_WALL && io.MouseDown[0]) {
        float ex, ey;
        iso_from_screen(g_iso, (io.MousePos.x - c.org.x) / c.zoom, (io.MousePos.y - c.org.y) / c.zoom, g_wallA[2], &ex, &ey);
        wall_update(ex, ey);
    }
    if ((mode == M_MOVE || mode == M_LIFT) && io.MouseDown[0] && g_sel >= 0) {
        Obj& o = g_objs[g_sel];
        auto snap = [](float v, float q) { if (!g_snap) q = 0.01f; return std::round(v / q) * q; };   /* from where it was taken: keeps its line */
        if (mode == M_MOVE) {
            float x, y;
            iso_from_screen(g_iso, (io.MousePos.x - c.org.x) / c.zoom, (io.MousePos.y - c.org.y) / c.zoom, plane, &x, &y);
            float tx = ox + snap(x - sx0, step_of(0)), ty = oy + snap(y - sy0, step_of(1));
            bool moved = false;
            for (int ax = 0; ax < 2; ax++) {
                float want = (ax == 0 ? tx : ty) - (ax == 0 ? g_objs[g_sel].x : g_objs[g_sel].y);
                if (std::fabs(want) <= 0.001f) continue;
                if (!g_multi.empty()) { group_move(ax, want, grp); continue; }   /* many: together, no hops */
                float got = try_move(g_sel, ax, want);
                moved |= got != 0;
                if (std::fabs(got) < std::fabs(want) - 0.001f) moved |= hop_sel(ax, want - got);   /* onto it / down */
            }
            if (moved && g_multi.empty()) fall_sel();
        } else {
            float x0, y0, x1, y1;
            iso_to_screen(g_iso, 0, 0, 0, &x0, &y0); iso_to_screen(g_iso, 0, 0, 1, &x1, &y1);
            float perZ = std::max(0.01f, std::fabs(y1 - y0)) * c.zoom;
            float tz = oz + snap(-(io.MousePos.y - down.y) / perZ, step_of(2));
            if (std::fabs(tz - o.z) > 0.001f) { if (g_multi.empty()) try_move(g_sel, 2, tz - o.z); else group_move(2, tz - o.z, grp); }
        }
        for (size_t k = u0; k < g_undo.size(); k++) g_undo[k].group = grp;   /* the whole drag = one Cofnij */
        g_status = mode == M_LIFT ? "wysokość: Z " : "przesuwanie: ";
        char t[64]; snprintf(t, sizeof t, "X %g  Y %g  Z %g", g_objs[g_sel].x, g_objs[g_sel].y, g_objs[g_sel].z);
        g_status += t;
    }
    if (mode == M_PAN && io.MouseDown[0]) { g_panX -= io.MouseDelta.x / g_zoom; g_panY -= io.MouseDelta.y / g_zoom; }
    if (mode == M_MARQ) g_marqB = io.MousePos;
    if (mode != M_NONE && !io.MouseDown[0]) {
        float bx = (down.x - c.org.x) / c.zoom, by = (down.y - c.org.y) / c.zoom;
        if (mode == M_DOWN) {                   /* a click */
            if (g_startMode) start_tap(bx, by);
            else if (g_hereMode) {
                float p[3];
                if (floor_point(bx, by, p)) { memcpy(g_herePt, p, sizeof p); g_playHere = true; g_hereMode = false; g_status.clear(); }
                else g_status = "tu postać nie stanie - kliknij podłogę";
            } else if (g_gh.on && g_rectArm) {  /* the corner of the rectangle, chosen with the mouse */
                ghost_follow(c, down);
                if (!g_rect.on) rect_toggle();
                g_rectArm = false;
                g_status = "róg prostokąta tutaj - prowadź mysz do drugiego rogu i kliknij (Esc = anuluj)";
            } else if (g_gh.on) { ghost_follow(c, down); ghost_put(); }
            else if (g_naviAgent > 0) way_tap(bx, by);
            else if (io.KeyShift) { multi_toggle(pick(c, down)); g_selChanged = g_hierScroll = true; }
            else {
                int k = pick(c, down);
                if (k >= 0 && !g_objs[k].grp.empty() && io.MouseClickedLastCount[0] >= 2) group_select(g_objs[k].grp, false);
                else { select(-1); select(k); g_status.clear(); }
                g_selChanged = g_hierScroll = true;
            }
        } else if (mode == M_MARQ) {
            g_marqOn = false;                   /* only what is seen: on the floor - the box's middle (X, Y) inside and on
                                                   the working layer; on the screen - the drawn middle inside */
            ImVec2 lo(std::min(g_marqA.x, g_marqB.x), std::min(g_marqA.y, g_marqB.y)), hi(std::max(g_marqA.x, g_marqB.x), std::max(g_marqA.y, g_marqB.y));
            float r[4]; marq_world(c, r);
            int added = 0;
            for (int i : g_order) {
                const Obj& o = g_objs[i];
                if (o.del || is_selected(i) || !sel_passes(i)) continue;
                float b[6]; box_of(o, b);
                if (g_marqScreen) {
                    ImVec2 m = P(c, b[0] + b[3] * 0.5f, b[1] + b[4] * 0.5f, b[2] + b[5] * 0.5f);
                    if (m.x < lo.x || m.x > hi.x || m.y < lo.y || m.y > hi.y) continue;
                } else {
                    float mx = b[0] + b[3] * 0.5f, my = b[1] + b[4] * 0.5f;
                    if (mx < r[0] || mx > r[2] || my < r[1] || my > r[3]) continue;
                    if (!g_allLayers && layer_of(o) != g_layer) continue;
                }
                if (g_sel < 0) select(i); else { g_multi.push_back(i); put_in_sorter(i, true); }
                added++;
            }
            char t[64]; snprintf(t, sizeof t, "ramka: +%d, zaznaczonych %d", added, (int)sel_all().size());
            g_status = t; g_selChanged = g_hierScroll = true;
        } else if (mode == M_RECT) { if (g_gh.on && g_rect.on) ghost_put(); }
        else if (mode == M_WALL) wall_put();
        else if (mode == M_MOVE || mode == M_LIFT) {
            if (g_sel >= 0) {
                settle_sel();
                const Obj& o = g_objs[g_sel];
                mlog("   przeciagnij %s%s: %.2f %.2f %.2f -> %.2f %.2f %.2f%s%s", short_name(o).c_str(), mode == M_LIFT ? " (Z)" : "",
                     ox, oy, oz, o.x, o.y, o.z, g_blocker >= 0 ? ", zatrzymal: " : "",
                     g_blocker >= 0 ? short_name(g_objs[g_blocker]).c_str() : "");
            }
            if (g_undo.size() > u0) g_status = "przesunięte (Cofnij = całe przeciągnięcie)";
        }
        mode = M_NONE;
    }
    /* the right button: a click = put the tile away / the menu; a drag = move the view (also the middle button) */
    if (inside && ImGui::IsMouseClicked(1)) { rDown = true; rMoved = false; }
    if (rDown && io.MouseDown[1]) {
        if (std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y) > 0 &&
            std::fabs(io.MousePos.x - io.MouseClickedPos[1].x) + std::fabs(io.MousePos.y - io.MouseClickedPos[1].y) > 5) rMoved = true;
        if (rMoved) { g_panX -= io.MouseDelta.x / g_zoom; g_panY -= io.MouseDelta.y / g_zoom; }
    }
    if (rDown && !io.MouseDown[1]) {
        rDown = false;
        if (!rMoved) {
            if (g_gh.on) { g_gh.on = false; g_rect.on = g_rectArm = false; g_status.clear(); }
            else if (g_hereMode || g_startMode) { g_hereMode = g_startMode = false; g_status.clear(); }
            else {
                ImVec2 m = io.MouseClickedPos[1];
                g_ctxBx = (m.x - c.org.x) / c.zoom; g_ctxBy = (m.y - c.org.y) / c.zoom;
                int k = pick(c, m);
                if (k >= 0) { select(k); g_selChanged = g_hierScroll = true; }
                ImGui::OpenPopup("scena_menu");
            }
        }
    }
    if (inside && ImGui::IsMouseDragging(2, 0)) { g_panX -= io.MouseDelta.x / g_zoom; g_panY -= io.MouseDelta.y / g_zoom; }
}

/* what stopped the last move or put: red; one the editor does not show (a hidden layer, Przekroj) says so */
void blocker_draw(ImDrawList* dl, const Cam& c) {
    const Obj& o = g_objs[g_blocker];
    float k[6]; box_of(o, k);
    bool unseen = hidden(o);
    draw_box(dl, c, k, IM_COL32(255, 40, 40, unseen ? 45 : 90), true, 0);
    draw_box(dl, c, k, IM_COL32(255, 40, 40, 255), false, unseen ? 1.5f : 2.5f);
    if (unseen) {
        char t[160];
        snprintf(t, sizeof t, "schowany (warstwa %d): %s", layer_of(o), short_name(o).c_str());
        ImVec2 p = P(c, k[0] + k[3], k[1], k[2]);
        ImVec2 ts = ImGui::CalcTextSize(t);
        dl->AddRectFilled(ImVec2(p.x + 6, p.y - 2), ImVec2(p.x + ts.x + 14, p.y + ts.y + 2), IM_COL32(60, 0, 0, 220), 3);
        dl->AddText(ImVec2(p.x + 10, p.y), IM_COL32(255, 150, 150, 255), t);
    }
}
void canvas(ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = ImGui::GetCursorScreenPos(), z(a.x + size.x, a.y + size.y);
    ImGui::InvisibleButton("mapa_plotno", size);
    bool hov = ImGui::IsItemHovered();
    Cam c;
    c.zoom = g_zoom;
    c.org = ImVec2(a.x + size.x * 0.5f - g_panX * g_zoom, a.y + size.y * 0.5f - g_panY * g_zoom);
    /* touch / mouse: a drag pans, a tap selects; the wheel zooms around the pointer */
    ImGuiIO& io = ImGui::GetIO();
    /* read straight from the input, not from the button's active state (on the Switch's touch screen that lost the
       drag); the place of the touch is where the finger came down (io.MouseClickedPos), not where it is lifted */
    /* the movement is summed from io.MouseDelta frame by frame, like touch_scroll (which works on the console) */
    static bool own;
    static float moved;
    if (g_pc) pc_mouse(c, a, z, hov);
    else {
    if (ImGui::IsMouseClicked(0) && ImGui::IsMouseHoveringRect(a, z) &&
        ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) { own = true; g_dragging = false; moved = 0; g_dragFrom = io.MousePos; }
    if (own && io.MouseDown[0]) {
        moved += std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y);
        if (g_touchPan || moved > 24) g_dragging = true;      /* a finger wobbles: a short move stays a tap */
        if (g_dragging) { g_panX -= io.MouseDelta.x / g_zoom; g_panY -= io.MouseDelta.y / g_zoom; }
    }
    if (own && !io.MouseDown[0]) {
        own = false;
        if (!g_dragging && !g_touchPan) {
            if (g_startMode) start_tap((g_dragFrom.x - c.org.x) / c.zoom, (g_dragFrom.y - c.org.y) / c.zoom);
            else if (g_hereMode) {              /* Studio PC "Graj stad": the floor under the click */
                float p[3];
                if (floor_point((g_dragFrom.x - c.org.x) / c.zoom, (g_dragFrom.y - c.org.y) / c.zoom, p)) {
                    memcpy(g_herePt, p, sizeof p); g_playHere = true; g_hereMode = false; g_status.clear();
                } else g_status = "tu postac nie stanie - kliknij podloge";
            }
            else if (g_gh.on) {                 /* the tile in hand goes where the finger was */
                float x, y;
                iso_from_screen(g_iso, (g_dragFrom.x - c.org.x) / c.zoom, (g_dragFrom.y - c.org.y) / c.zoom, g_base, &x, &y);
                float b[6]; ghost_box(b);
                ghost_at(x, y, b[2]);
                g_blocker = -1;
            } else if (g_naviAgent > 0) way_tap((g_dragFrom.x - c.org.x) / c.zoom, (g_dragFrom.y - c.org.y) / c.zoom);
            else { select(pick(c, g_dragFrom)); g_status.clear(); g_selChanged = g_hierScroll = true; }
        }
    }
    }                                       /* (Studio PC: the right button's menu opens in pc_mouse) */
    if (ImGui::BeginPopup("scena_menu")) {
        if (ImGui::MenuItem("▶ Graj stąd (gracz tutaj)")) {
            float p[3];
            if (floor_point(g_ctxBx, g_ctxBy, p)) { memcpy(g_herePt, p, sizeof p); g_playHere = true; }
            else g_status = "tu postac nie stanie - kliknij podloge";
        }
        if (ImGui::MenuItem("Start gracza tutaj (zapisany w scenie)")) start_tap(g_ctxBx, g_ctxBy);
        if (g_sel >= 0) {
            ImGui::Separator();
            if (ImGui::MenuItem("Ukryj obiekt")) { int i = g_sel; select(-1); g_objs[i].hide = true; g_selChanged = true; }
            if (ImGui::MenuItem("Usuń obiekt", "Delete")) { delete_sel(); g_selChanged = true; }
        }
        ImGui::EndPopup();
    }
    /* the sticks: left = move the view (speed by how far it is pushed), right up / down = zoom */
    {
        static SDL_GameController* pad;
        if (!pad) for (int i = 0; i < SDL_NumJoysticks() && !pad; i++) if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
        if (pad) {
            auto ax = [&](SDL_GameControllerAxis k) {
                float v = SDL_GameControllerGetAxis(pad, k) / 32767.0f;
                return std::fabs(v) < 0.2f ? 0.0f : (v - (v > 0 ? 0.2f : -0.2f)) / 0.8f;
            };
            float dt = io.DeltaTime > 0 ? io.DeltaTime : 1.0f / 60;
            float lx = ax(SDL_CONTROLLER_AXIS_LEFTX), ly = ax(SDL_CONTROLLER_AXIS_LEFTY), ry = ax(SDL_CONTROLLER_AXIS_RIGHTY);
            g_panX += lx * std::fabs(lx) * 900 * dt / g_zoom;
            g_panY += ly * std::fabs(ly) * 900 * dt / g_zoom;
            if (ry != 0) g_zoom = std::max(0.2f, std::min(12.0f, g_zoom * std::exp(-ry * 1.5f * dt)));
            c.zoom = g_zoom; c.org = ImVec2(a.x + size.x * 0.5f - g_panX * g_zoom, a.y + size.y * 0.5f - g_panY * g_zoom);
        }
    }
    if (g_pc && hov && io.KeyShift && (g_gh.on || g_sel >= 0) && (io.MouseWheel != 0 || io.MouseWheelH != 0)) {
        int dir = (io.MouseWheel != 0 ? io.MouseWheel : io.MouseWheelH) > 0 ? 1 : -1;   /* Shift + wheel = height */
        if (g_gh.on && g_gravity) g_pcLift = std::max(0.0f, g_pcLift + dir * step_of(2));
        move_sel(2, dir);
    } else if (hov && io.MouseWheel != 0) {
        float nz = std::max(0.2f, std::min(12.0f, g_zoom * (io.MouseWheel > 0 ? 1.15f : 1 / 1.15f)));
        float mx = (io.MousePos.x - c.org.x) / g_zoom, my = (io.MousePos.y - c.org.y) / g_zoom;
        g_panX = mx - (io.MousePos.x - a.x - size.x * 0.5f) / nz;
        g_panY = my - (io.MousePos.y - a.y - size.y * 0.5f) / nz;
        g_zoom = nz;
        c.zoom = g_zoom; c.org = ImVec2(a.x + size.x * 0.5f - g_panX * g_zoom, a.y + size.y * 0.5f - g_panY * g_zoom);
    }

    dl->PushClipRect(a, z, true);
    dl->AddRectFilled(a, z, g_view == V_BOXES ? IM_COL32(170, 170, 170, 255) : IM_COL32(20, 20, 24, 255));
    const float margin = 160;               /* base px: pictures stick out of their boxes */
    float minX = (a.x - c.org.x) / c.zoom - margin, minY = (a.y - c.org.y) / c.zoom - margin;
    float maxX = (z.x - c.org.x) / c.zoom + margin, maxY = (z.y - c.org.y) / c.zoom + margin;
    if (g_pc && g_view != V_BOXES) {        /* Studio PC: a faint grid of the working floor (every GRID), under everything */
        float zf = work_z(), ix[4], iy[4];
        float sx[4] = { minX, maxX, minX, maxX }, sy[4] = { minY, minY, maxY, maxY };
        for (int k = 0; k < 4; k++) iso_from_screen(g_iso, sx[k], sy[k], zf, &ix[k], &iy[k]);
        float x0 = std::floor(*std::min_element(ix, ix + 4) / GRID) * GRID, x1 = *std::max_element(ix, ix + 4);
        float y0 = std::floor(*std::min_element(iy, iy + 4) / GRID) * GRID, y1 = *std::max_element(iy, iy + 4);
        if ((x1 - x0) / GRID < 400 && (y1 - y0) / GRID < 400) {
            ImU32 col = IM_COL32(255, 255, 255, 22);
            for (float x = x0; x <= x1; x += GRID) dl->AddLine(P(c, x, y0, zf), P(c, x, y1, zf), col);
            for (float y = y0; y <= y1; y += GRID) dl->AddLine(P(c, x0, y, zf), P(c, x1, y, zf), col);
        }
    }
    Uint64 t0 = SDL_GetPerformanceCounter();
    int n = iso_sort(g_iso, minX, minY, maxX, maxY);
    double ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency();
    static const char* logp = getenv("MS_STUDIO_MAP_LOG");
    if (logp) if (FILE* f = fopen(logp, "a")) {
        fprintf(f, "sort %.1f ms, n %d, pary %d, zaleznosci %d, statyczne pary %d\n", ms, n, iso_stat(g_iso, ISO_STAT_PAIRS),
                iso_stat(g_iso, ISO_STAT_DEPS), iso_stat(g_iso, ISO_STAT_STATIC_PAIRS));
        fclose(f);
    }
    g_order.clear();
    for (int k = 0; k < n; k++) {
        int id = iso_at(g_iso, k);
        if (id < 0 || id >= (int)g_ofId.size() || g_ofId[id] < 0) continue;
        int i = g_ofId[id];
        if (!hidden(g_objs[i])) g_order.push_back(i);
    }
    g_noTex = 0;
    for (int i : g_order) {
        const Obj& o = g_objs[i];
        bool dim = !g_allLayers && layer_of(o) < g_layer;
        float b[6]; box_of(o, b);
        if (is_zone(o)) { draw_box(dl, c, b, IM_COL32(170, 80, 255, dim ? 25 : 60), true, 0); draw_box(dl, c, b, IM_COL32(200, 130, 255, 230), false, 2); continue; }
        if (g_view != V_BOXES) draw_sprite(dl, c, o, dim ? IM_COL32(95, 95, 105, 255) : IM_COL32_WHITE);
        if (g_view == V_BOXES) draw_box(dl, c, b, dim ? IM_COL32(120, 120, 120, 255) : spr_of(o).invisible ? IM_COL32(220, 90, 220, 255) : IM_COL32(215, 215, 215, 255), true, 1);
    }
    if (g_view == V_BOTH)       /* the outlines after all the pictures; flat floors without them (a grid over everything) */
        for (int i : g_order) {
            float b[6]; box_of(g_objs[i], b);
            if (b[5] <= 1) continue;
            bool dim = !g_allLayers && layer_of(g_objs[i]) < g_layer;
            draw_box(dl, c, b, IM_COL32(120, 220, 255, dim ? 40 : 110), false, 1);
        }
    for (int i : g_order) {                 /* objects with a script: a red frame and its name */
        const Obj& o = g_objs[i];
        if (o.script.empty()) continue;
        float b[6]; box_of(o, b);
        if (!is_zone(o)) draw_box(dl, c, b, IM_COL32(255, 70, 60, 255), false, 2);
        ImVec2 t = P(c, b[0], b[1], b[2]);
        float fs = ImGui::GetFontSize() * 0.7f, tw = ImGui::CalcTextSize(o.script.c_str()).x * 0.7f;
        dl->AddRectFilled(ImVec2(t.x - tw / 2 - 4, t.y + 2), ImVec2(t.x + tw / 2 + 4, t.y + fs + 5), IM_COL32(120, 20, 20, 220), 3);
        dl->AddText(ImGui::GetFont(), fs, ImVec2(t.x - tw / 2, t.y + 3), IM_COL32(255, 255, 255, 255), o.script.c_str());
    }
    if (g_naviAgent > 0) {                  /* where a character of that size can stand: green, floors where not: red */
        navi_update();
        if (g_navi) {
            float lo[2] = { 1e30f, 1e30f }, hi[2] = { -1e30f, -1e30f };
            for (int k = 0; k < 8; k++) {   /* the screen's corners on the map, at the ground and 40 above it */
                float x, y;
                iso_from_screen(g_iso, (((k & 1) ? z.x : a.x) - c.org.x) / c.zoom, (((k & 2) ? z.y : a.y) - c.org.y) / c.zoom,
                                g_base + ((k & 4) ? 40 : -10), &x, &y);
                lo[0] = std::min(lo[0], x); lo[1] = std::min(lo[1], y); hi[0] = std::max(hi[0], x); hi[1] = std::max(hi[1], y);
            }
            int x0, y0, w, h; navi_area(g_navi, &x0, &y0, &w, &h);
            int ax = std::max(x0, (int)lo[0] - 1), ay = std::max(y0, (int)lo[1] - 1);
            int bx = std::min(x0 + w, (int)hi[0] + 2), by = std::min(y0 + h, (int)hi[1] + 2);
            long cells = (long)std::max(0, bx - ax) * std::max(0, by - ay) * navi_levels(g_navi);
            if (cells > 400000) dl->AddText(ImVec2(a.x + 8, a.y + 8), IM_COL32(255, 230, 120, 255), "Chodzenie: przybliz widok");
            else {
                /* floors where it does not fit: red cells; where it stands: the rectangles, one colour a region */
                for (int l = 0; l < navi_levels(g_navi); l++)
                    for (int y = ay; y < by; y++)
                        for (int x = ax; x < bx; x++) {
                            int t = navi_height(g_navi, x, y, l);
                            if (t == NAVI_NONE || navi_stand(g_navi, x, y, l, g_naviAgent)) continue;
                            ImVec2 q0 = P(c, x + 0.08f, y + 0.08f, (float)t), q1 = P(c, x + 0.92f, y + 0.08f, (float)t);
                            ImVec2 q2 = P(c, x + 0.92f, y + 0.92f, (float)t), q3 = P(c, x + 0.08f, y + 0.92f, (float)t);
                            dl->AddQuadFilled(q0, q1, q2, q3, IM_COL32(255, 60, 60, 70));
                        }
                if (g_ngraph)
                    for (int i = 0; i < navi_quads(g_ngraph); i++) {
                        const NaviQuad* q = navi_quad(g_ngraph, i);
                        if (q->x + q->w < ax || q->x > bx || q->y + q->h < ay || q->y > by) continue;
                        float hue = std::fmod(q->region * 0.61803f + 0.33f, 1.0f), r, gg, bb;
                        ImGui::ColorConvertHSVtoRGB(hue, 0.75f, 1.0f, r, gg, bb);
                        ImU32 col = IM_COL32((int)(r * 255), (int)(gg * 255), (int)(bb * 255), 95);
                        float zt = (float)q->z;
                        ImVec2 q0 = P(c, (float)q->x, (float)q->y, zt), q1 = P(c, (float)(q->x + q->w), (float)q->y, zt);
                        ImVec2 q2 = P(c, (float)(q->x + q->w), (float)(q->y + q->h), zt), q3 = P(c, (float)q->x, (float)(q->y + q->h), zt);
                        dl->AddQuadFilled(q0, q1, q2, q3, col);
                        dl->AddQuad(q0, q1, q2, q3, (col & 0x00FFFFFF) | 0xC0000000, 1);
                    }
            }
            if (g_wayN >= 1) dl->AddCircleFilled(P(c, g_wayA[0], g_wayA[1], g_wayA[2]), 7, IM_COL32(40, 160, 255, 255));
            if (g_wayN >= 2) dl->AddCircleFilled(P(c, g_wayB[0], g_wayB[1], g_wayB[2]), 7, IM_COL32(255, 80, 40, 255));
            for (size_t i = 3; i < g_way.size(); i += 3)
                dl->AddLine(P(c, g_way[i - 3], g_way[i - 2], g_way[i - 1]), P(c, g_way[i], g_way[i + 1], g_way[i + 2]), IM_COL32(255, 255, 255, 255), 3);
            for (size_t i = 0; i < g_way.size(); i += 3) dl->AddCircleFilled(P(c, g_way[i], g_way[i + 1], g_way[i + 2]), 3.5f, IM_COL32(255, 255, 255, 255));
            for (int i = 0; i < (int)g_ladders.size(); i++) {
                const NaviLink& L = g_ladders[i];
                bool ok = g_ngraph && navi_link_ok(g_ngraph, i);
                ImU32 col = ok ? IM_COL32(255, 230, 40, 255) : IM_COL32(255, 60, 255, 255);
                ImVec2 p0 = P(c, L.x0, L.y0, L.z0), p1 = P(c, L.x1, L.y1, L.z1);
                dl->AddLine(p0, p1, col, 3);
                dl->AddCircleFilled(p0, 5, col); dl->AddCircleFilled(p1, 5, col);
            }
        }
    }
    if (logp) if (FILE* f = fopen(logp, "a")) {
        fprintf(f, "%u ms: rysowanie %.1f ms, wierzcholki %d, polecenia %d\n", SDL_GetTicks(),
                (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency() - ms, dl->VtxBuffer.Size, dl->CmdBuffer.Size);
        fclose(f);
    }
    if (g_hasStart) {                       /* the player's start: its cells and a little flag, over everything */
        const float* s = g_start;
        ImVec2 q0 = P(c, s[0], s[1], s[2]), q1 = P(c, s[0] + 3, s[1], s[2]), q2 = P(c, s[0] + 3, s[1] + 3, s[2]), q3 = P(c, s[0], s[1] + 3, s[2]);
        dl->AddQuadFilled(q0, q1, q2, q3, IM_COL32(255, 255, 255, 110));
        dl->AddQuad(q0, q1, q2, q3, IM_COL32(255, 255, 255, 255), 2.5f);
        ImVec2 f0 = P(c, s[0] + 1.5f, s[1] + 1.5f, s[2]), f1 = P(c, s[0] + 1.5f, s[1] + 1.5f, s[2] + 9);
        dl->AddLine(f0, f1, IM_COL32(255, 255, 255, 255), 3);
        float fs = ImGui::GetFontSize() * 0.8f;
        ImVec2 ts = ImGui::CalcTextSize("START");
        ts.x *= 0.8f;
        dl->AddRectFilled(f1, ImVec2(f1.x + ts.x + 12, f1.y + fs + 6), IM_COL32(255, 255, 255, 235), 3);
        dl->AddText(ImGui::GetFont(), fs, ImVec2(f1.x + 6, f1.y + 3), IM_COL32(20, 20, 20, 255), "START");
    }
    if (g_sel >= 0) {
        float b[6]; box_of(g_objs[g_sel], b);
        bool blocked = ImGui::GetTime() < g_blockedUntil || (g_freeMove && collides(b, g_sel) >= 0);
        draw_box(dl, c, b, blocked ? IM_COL32(255, 60, 60, 255) : IM_COL32(255, 170, 30, 255), false, 2.5f);
        if (g_blocker >= 0 && g_blocker < (int)g_objs.size()) {        /* what stopped it, until the next move */
            blocker_draw(dl, c);
        }
    }
    /* the plumb line: from the middle of the bottom straight down to the first top under it (or the ground), with
       the footprint there and the distance - in an iso view the height cannot be judged by eye */
    auto plumb = [&](const float b[6], int skip, ImU32 col) {
        if (!anything_under(b, skip)) {
            ImVec2 bot = P(c, b[0] + b[3] * 0.5f, b[1] + b[4] * 0.5f, b[2]);
            dl->AddLine(bot, ImVec2(bot.x, bot.y + 40), IM_COL32(255, 70, 70, 255), 2);
            dl->AddText(ImVec2(bot.x + 6, bot.y + 12), IM_COL32(255, 90, 90, 255), "\xe2\x86\x93 pod spodem nic");
            return;
        }
        float zs = rest_z(b, skip, 0);
        float cx = b[0] + b[3] * 0.5f, cy = b[1] + b[4] * 0.5f;
        ImVec2 f[4] = { P(c, b[0], b[1], zs), P(c, b[0] + b[3], b[1], zs), P(c, b[0] + b[3], b[1] + b[4], zs), P(c, b[0], b[1] + b[4], zs) };
        dl->AddQuadFilled(f[0], f[1], f[2], f[3], (col & 0x00FFFFFF) | 0x50000000);
        dl->AddQuad(f[0], f[1], f[2], f[3], col, 1.5f);
        float gap = b[2] - zs;
        if (gap > 0.005f) {
            ImVec2 top = P(c, cx, cy, b[2]), bot = P(c, cx, cy, zs);
            dl->AddLine(top, bot, col, 2);
            dl->AddCircleFilled(bot, 3.5f, col);
            char t[32]; snprintf(t, sizeof t, "\xe2\x86\x93 %g", std::round(gap * 100) / 100);
            dl->AddText(ImVec2(bot.x + 6, (top.y + bot.y) * 0.5f - ImGui::GetFontSize() * 0.5f), col, t);
        }
    };
    if (g_sel >= 0 && !g_gh.on) { float b[6]; box_of(g_objs[g_sel], b); plumb(b, g_sel, IM_COL32(255, 200, 60, 255)); }
    if (g_gh.on) { float b[6]; ghost_box(b); plumb(b, -1, IM_COL32(120, 230, 255, 255)); }
    if (g_pc) {
        box_draw(dl, c); wall_draw(dl, c);
        for (int m : g_multi) { float b[6]; box_of(g_objs[m], b); draw_box(dl, c, b, IM_COL32(255, 170, 30, 220), false, 1.8f); }
        if (g_marqOn && g_marqScreen) {
            dl->AddRectFilled(g_marqA, g_marqB, IM_COL32(255, 170, 30, 30));
            dl->AddRect(g_marqA, g_marqB, IM_COL32(255, 170, 30, 220), 0, 0, 1.5f);
        } else if (g_marqOn) {          /* a rectangle lying on the layer's floor */
            float r[4]; marq_world(c, r);
            float z = layer_floor();
            ImVec2 q[4] = { P(c, r[0], r[1], z), P(c, r[2], r[1], z), P(c, r[2], r[3], z), P(c, r[0], r[3], z) };
            dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 170, 30, 40));
            dl->AddPolyline(q, 4, IM_COL32(255, 170, 30, 230), ImDrawFlags_Closed, 2);
            char t[48]; snprintf(t, sizeof t, "%g x %g", std::round(r[2] - r[0]), std::round(r[3] - r[1]));
            dl->AddText(ImVec2(g_marqB.x + 12, g_marqB.y + 4), IM_COL32(255, 200, 80, 255), t);
        }
    }
    rect_cells();
    if (g_gh.on && g_rect.on) {             /* the rectangle: each cell like the tile in hand */
        for (const RectCell& rc : g_cells) {
            Obj o; o.img = rc.img; o.spr = rc.spr; o.x = rc.x; o.y = rc.y; o.z = rc.z;
            draw_sprite(dl, c, o, rc.hit ? IM_COL32(255, 120, 120, 150) : IM_COL32(255, 255, 255, 150));
        }
        for (const RectCell& rc : g_cells) {
            const Spr& s = g_imgs[rc.img].spr[rc.spr];
            float b[6] = { rc.x + s.dx, rc.y + s.dy, rc.z + s.z, s.sx, s.sy, s.sz };
            draw_box(dl, c, b, rc.hit ? IM_COL32(255, 60, 60, 255) : IM_COL32(80, 255, 120, 200), false, 1.5f);
        }
    } else if (g_gh.on) {                   /* the tile in hand: see-through, green = free, red = would collide */
        Obj o; o.img = g_gh.img; o.spr = g_gh.spr; o.x = g_gh.x; o.y = g_gh.y; o.z = g_gh.z;
        draw_sprite(dl, c, o, IM_COL32(255, 255, 255, 170));
        float b[6]; ghost_box(b);
        bool hit = collides(b) >= 0;
        draw_box(dl, c, b, hit ? IM_COL32(255, 60, 60, 255) : IM_COL32(80, 255, 120, 255), false, 2.5f);
        if (g_blocker >= 0 && g_blocker < (int)g_objs.size() && ImGui::GetTime() < g_blockedUntil + 1.5) {
            blocker_draw(dl, c);
        }
    }
    /* the compass: which D-pad arrow moves along which map axis */
    {
        ImVec2 m(z.x - 95, z.y - 95);
        dl->AddCircleFilled(m, 88, IM_COL32(0, 0, 0, 160));
        const char* lab[4] = { "\xe2\x86\x91", "\xe2\x86\x92", "\xe2\x86\x93", "\xe2\x86\x90" };
        int pd[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
        float ox, oy; iso_to_screen(g_iso, 0, 0, 0, &ox, &oy);
        for (int k = 0; k < 4; k++) {
            int axis, dir; pad_to_axis(pd[k][0], pd[k][1], &axis, &dir);
            float ex, ey; iso_to_screen(g_iso, axis == 0 ? (float)dir : 0, axis == 1 ? (float)dir : 0, 0, &ex, &ey);
            float vx = ex - ox, vy = ey - oy, l = std::hypot(vx, vy);
            vx /= l; vy /= l;
            ImVec2 tip(m.x + vx * 34, m.y + vy * 34);
            ImU32 col = axis == 0 ? IM_COL32(255, 110, 110, 255) : IM_COL32(110, 255, 140, 255);
            dl->AddLine(m, tip, col, 2.5f);
            char t[32]; snprintf(t, sizeof t, "%s %s%c", lab[k], dir > 0 ? "+" : "-", axis == 0 ? 'X' : 'Y');
            ImVec2 ts = ImGui::CalcTextSize(t);
            dl->AddText(ImVec2(m.x + vx * 60 - ts.x * 0.5f, m.y + vy * 60 - ts.y * 0.5f), col, t);
        }
    }
    if (g_logFrames > 0) {
        g_logFrames--;
        mlog("   klatka: posortowane %d, widac %d, bez tekstury %d, w sortowniku %d, pan %.0f %.0f zoom %.2f", n, (int)g_order.size(), g_noTex,
             iso_count(g_iso), g_panX, g_panY, g_zoom);
    }
    char info[200];
    snprintf(info, sizeof info, "obiektow %d   widac %d   sort %.1f ms   %.0f kl/s%s", (int)g_objs.size(), (int)g_order.size(), ms,
             io.Framerate, g_noTex ? "   BEZ TEKSTURY!" : "");
    dl->AddText(ImVec2(a.x + 8, z.y - ImGui::GetFontSize() - 6), IM_COL32(255, 255, 255, 230), info);
    dl->PopClipRect();
}

/* the list of maps in the view's place: a tap opens one (with unsaved changes it asks first) */
void map_list() {
    if (!g_askOpen.empty()) {               /* unsaved changes: never saved without asking */
        float h = ImGui::GetFrameHeight() * 1.6f, w = ImGui::GetContentRegionAvail().x;
        bool isNew = !g_newDir.empty();
        if (isNew) ImGui::TextWrapped("Nowa mapa: %s", g_newDir.substr(g_newDir.find_last_of('/') + 1).c_str());
        ImGui::TextWrapped("Mapa %s ma niezapisane zmiany (%d krokow do cofniecia). Co z nimi zrobic?",
                           g_dir.substr(g_dir.find_last_of('/') + 1).c_str(), (int)g_undo.size());
        ImGui::Spacing();
        if (ImGui::Button(isNew ? "Zapisz i utworz nowa" : "Zapisz i otworz nowa", ImVec2(w, h))) { save(); open_asked(); }
        if (ImGui::Button(isNew ? "Odrzuc zmiany i utworz nowa" : "Odrzuc zmiany i otworz nowa", ImVec2(w, h))) open_asked();
        if (ImGui::Button("Anuluj (zostan na tej mapie)", ImVec2(w, h))) { g_askOpen.clear(); g_newDir.clear(); g_pickMap = false; }
        return;
    }
    /* "Nowa mapa": the console's keyboard, on the PC a line here */
    {
        float h = ImGui::GetFrameHeight() * 1.5f;
        bool rndClick = false;
        if (!g_newForm && !g_tg.empty() && ImGui::Button("+ Losowa mapa (tereny)", ImVec2(-1, h))) rndClick = true;
        if (!g_newForm && (ImGui::Button("+ Nowa mapa", ImVec2(-1, h)) || rndClick)) {
            g_newRandom = rndClick;
            g_newErr.clear();
            if (g_askText) { char t[64] = ""; if (g_askText("Nazwa nowej mapy", t, sizeof t)) start_new(t); }
            else { g_newForm = true; g_newName[0] = 0; }
        }
        if (g_newForm) {
            ImGui::TextUnformatted("Nazwa nowej mapy:");
            static int focusFrame = -1;     /* the cursor in the line once, when it appears */
            if (focusFrame != ImGui::GetFrameCount() - 1) ImGui::SetKeyboardFocusHere();
            focusFrame = ImGui::GetFrameCount();
            ImGui::SetNextItemWidth(-1);
            bool enter = ImGui::InputText("##nowa", g_newName, sizeof g_newName, ImGuiInputTextFlags_EnterReturnsTrue);
            float w2 = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
            if (ImGui::Button("Utworz", ImVec2(w2, h)) || enter) start_new(g_newName);
            ImGui::SameLine();
            if (ImGui::Button("Anuluj##nowa", ImVec2(w2, h))) { g_newForm = false; g_newErr.clear(); }
        }
        if (!g_newErr.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.45f, 0.45f, 1));
            ImGui::TextWrapped("%s", g_newErr.c_str());
            ImGui::PopStyleColor();
        }
        if (!g_askOpen.empty()) return;     /* the question, from the next frame */
    }
    ImGui::BeginChild("mapy_lista", ImVec2(0, 0), ImGuiChildFlags_Borders);
    touch_scroll();
    touch_block_begin();                    /* a scroll does not press the button under the finger */
    float h = ImGui::GetFrameHeight() * 1.5f;
    /* the project: its maps only; "Wszystkie mapy" = every map found, as before projects */
    ImGui::TextDisabled("Projekt gry:");
    std::vector<std::string> projs = list_projects();
    for (const std::string& p : projs) {
        std::string l = p.substr(p.find_last_of('/') + 1) + "##proj";
        if (ImGui::Selectable(l.c_str(), p == g_proj, 0, ImVec2(0, h)) && p != g_proj) choose_project(p);
    }
    if (ImGui::Selectable("(wszystkie mapy, bez projektu)##proj", g_proj.empty(), 0, ImVec2(0, h)) && !g_proj.empty()) choose_project("");
    ImGui::Separator();
    ImGui::TextDisabled(g_proj.empty() ? "Mapy:" : "Mapy projektu %s:", proj_name().c_str());
    std::string base = g_proj.empty() ? g_appDir : g_proj + "/mapy";
    for (const std::string& m : g_maps) {
        std::string rel = m.compare(0, base.size(), base) == 0 ? m.substr(std::min(m.size(), base.size() + 1)) : m;
        if (ImGui::Selectable(rel.c_str(), m == g_dir, 0, ImVec2(0, h)) && m != g_dir) {
            g_newDir.clear();
            if (g_dirty) g_askOpen = m;          /* first the question below */
            else { load(m); g_pickMap = false; }
        }
    }
    if (g_maps.empty()) ImGui::TextWrapped("Nie ma zadnej mapy (folderu z mapa.json).");
    touch_block_end();
    ImGui::EndChild();
}

/* the categories of the catalogue in the view's place: a tap shows that one in the palette */
void category_list() {
    ImGui::BeginChild("kategorie_lista", ImVec2(0, 0), ImGuiChildFlags_Borders);
    touch_scroll();
    touch_block_begin();                    /* a scroll does not press the button under the finger */
    float h = ImGui::GetFrameHeight() * 1.5f;
    if (!g_tg.empty()) {                    /* FreeFT's groups: terrains with transitions, groups at random */
        int nt = 0; for (size_t g = 0; g < g_tg.size(); g++) nt += tg_uniform((int)g);
        char t[160];
        snprintf(t, sizeof t, "Tereny (przejscia)   (%d: prostokat sam dobiera brzegi)", nt);
        if (ImGui::Selectable(t, g_cat == CAT_TERRAINS, 0, ImVec2(0, h))) { choose_category(CAT_TERRAINS); g_pickCat = false; }
        snprintf(t, sizeof t, "Grupy (losowo)   (%d: prostokat losuje z grupy)", (int)g_tg.size());
        if (ImGui::Selectable(t, g_cat == CAT_GROUPS, 0, ImVec2(0, h))) { choose_category(CAT_GROUPS); g_pickCat = false; }
        ImGui::Separator();
    }
    for (size_t i = 0; i < g_cats.size(); i++) {
        char t[200];
        snprintf(t, sizeof t, "%s   (%d kafli, %d ark.)", g_cats[i].name.c_str(), g_cats[i].tiles, g_cats[i].sheets);
        if (ImGui::Selectable(t, (int)i == g_cat, 0, ImVec2(0, h))) { choose_category((int)i); g_pickCat = false; }
    }
    touch_block_end();
    ImGui::EndChild();
}

float thumb_size() { return ImGui::GetFontSize() * 2.6f; }
float strip_height() { return thumb_size() + ImGui::GetStyle().ScrollbarSize + ImGui::GetStyle().WindowPadding.y * 2 + 4; }
float palette_height() { return ImGui::GetFrameHeight() * 1.4f + strip_height() + ImGui::GetStyle().ItemSpacing.y; }

/* the palette under the view: the category (a list in the view's place) and its tiles in a strip moved by a finger;
   a tap puts the tile in the middle of the view; only the cells in sight are drawn (a category has up to 3500) */
void palette() {
    float big = ImGui::GetFrameHeight() * 1.4f, thumb = thumb_size(), cell = thumb + 6;
    if (g_cats.empty()) { ImGui::TextDisabled("Brak katalogu kafli: %s/kategorie.json (EksportKafli)", g_catDir.c_str()); return; }
    std::string lab = "Kategoria: " + (g_cat >= 0 ? g_cats[g_cat].name : g_cat == CAT_TERRAINS ? std::string("Tereny (przejscia)") :
                                       g_cat == CAT_GROUPS ? std::string("Grupy (losowo)") : std::string("(wybierz)")) + (g_pickCat ? "  \xe2\x96\xb2" : "  \xe2\x96\xbc");
    if (ImGui::Button(lab.c_str(), ImVec2(-1, big))) g_pickCat = !g_pickCat;
    ImGui::BeginChild("paleta", ImVec2(0, strip_height()), ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    touch_scroll(true);
    touch_block_begin();                    /* a scroll does not press the button under the finger */
    if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0)     /* PC: the wheel moves the strip sideways */
        ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseWheel * thumb * 3);
    if (g_cat == -1) ImGui::TextDisabled("Wybierz kategorie, potem stuknij kafel: wezmiesz go do reki (podglad), przesuniesz i Postaw.");
    else {
        if (g_pal.empty()) choose_category(g_cat);      /* after a map change (free_all emptied it) */
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float y0 = ImGui::GetCursorPosY(), sx = ImGui::GetScrollX(), vw = ImGui::GetWindowWidth();
        int n = (int)g_pal.size();
        int focus = -1;
        if (!g_palFocus.empty())
            for (int i = 0; i < n && focus < 0; i++) if (lower(g_imgs[g_pal[i].first].spr[g_pal[i].second].name) == g_palFocus) focus = i;
        if (g_palScroll && focus >= 0) { sx = std::max(0.0f, focus * cell - (vw - cell) * 0.5f); ImGui::SetScrollX(sx); }
        g_palScroll = false;
        int first = std::max(0, (int)(sx / cell) - 1), last = std::min(n, (int)((sx + vw) / cell) + 2);
        for (int i = first; i < last; i++) {
            const Img& im = g_imgs[g_pal[i].first];
            const Spr& sp = im.spr[g_pal[i].second];
            ImGui::SetCursorPos(ImVec2(i * cell, y0));
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("t", ImVec2(thumb, thumb))) ghost_start(g_pal[i].first, g_pal[i].second);
            bool hov = ImGui::IsItemHovered() || (g_gh.on && g_gh.img == g_pal[i].first && g_gh.spr == g_pal[i].second);
            ImGui::PopID();
            ImVec2 a = ImGui::GetItemRectMin();
            dl->AddRectFilled(a, ImVec2(a.x + thumb, a.y + thumb), hov ? IM_COL32(70, 80, 100, 255) : IM_COL32(40, 42, 50, 255), 4);
            if (i == focus) dl->AddRect(a, ImVec2(a.x + thumb, a.y + thumb), IM_COL32(255, 170, 30, 255), 4, 0, 3);   /* = the selected object */
            if (im.tex && sp.pw > 0) {
                float k = std::min(1.5f, std::min((thumb - 4) / sp.pw, (thumb - 4) / sp.ph));
                float w = sp.pw * k, h = sp.ph * k;
                ImVec2 p(a.x + (thumb - w) * 0.5f, a.y + (thumb - h) * 0.5f);
                dl->AddImage((ImTextureID)(intptr_t)im.tex, p, ImVec2(p.x + w, p.y + h),
                             ImVec2((float)sp.px / im.w, (float)sp.py / im.h), ImVec2((float)(sp.px + sp.pw) / im.w, (float)(sp.py + sp.ph) / im.h));
            }
            if (g_cat == CAT_GROUPS) {          /* how many tiles to draw from, and what kind of piece (from the name) */
                int e = tg_entry_of(g_pal[i].first, g_pal[i].second);
                if (e >= 0) {
                    const TGroup& g = g_tg[g_te[e].group];
                    int cnt = (int)(g.clean.empty() ? g.dirty : g.clean).size();
                    std::string ln = lower(sp.name);
                    const char* kind = tg_uniform(g_te[e].group) ? "teren" : ln.find("convex") != std::string::npos ? "wyp" :
                                       ln.find("concave") != std::string::npos ? "wkl" : "bok";   /* corner out / in, side */
                    char t1[16]; snprintf(t1, sizeof t1, "x%d", cnt);
                    dl->PushClipRect(a, ImVec2(a.x + thumb, a.y + thumb), true);
                    dl->AddRectFilled(a, ImVec2(a.x + ImGui::CalcTextSize(t1).x + 6, a.y + ImGui::GetFontSize() + 2), IM_COL32(0, 0, 0, 170), 4);
                    dl->AddText(ImVec2(a.x + 3, a.y + 1), cnt > 1 ? IM_COL32(140, 255, 160, 255) : IM_COL32(255, 140, 140, 255), t1);
                    ImVec2 ks = ImGui::CalcTextSize(kind);
                    dl->AddRectFilled(ImVec2(a.x, a.y + thumb - ImGui::GetFontSize() - 2), ImVec2(a.x + thumb, a.y + thumb), IM_COL32(0, 0, 0, 170), 4);
                    dl->AddText(ImVec2(a.x + std::max(2.0f, (thumb - ks.x) * 0.5f), a.y + thumb - ImGui::GetFontSize() - 1), IM_COL32(255, 255, 255, 255), kind);
                    dl->PopClipRect();
                }
            }
            if (g_cat == CAT_TERRAINS) {        /* the terrain's name: FreeFT's surfaces 1 snow, 3 earth, 4 grass, 8 goop */
                int e = tg_entry_of(g_pal[i].first, g_pal[i].second);
                int sf = e >= 0 ? g_tg[g_te[e].group].side[0] : -1;
                const char* nm = sf == 1 ? "snieg" : sf == 3 ? (lower(sp.name).find("goop") != std::string::npos ? "plama" : "ziemia") :
                                 sf == 4 ? "trawa" : sf == 8 ? "maz" : "?";
                dl->AddRectFilled(ImVec2(a.x, a.y + thumb - ImGui::GetFontSize() - 2), ImVec2(a.x + thumb, a.y + thumb), IM_COL32(0, 0, 0, 170), 4);
                dl->PushClipRect(a, ImVec2(a.x + thumb, a.y + thumb), true);   /* not over the next one */
                ImVec2 ts = ImGui::CalcTextSize(nm);
                dl->AddText(ImVec2(a.x + std::max(2.0f, (thumb - ts.x) * 0.5f), a.y + thumb - ImGui::GetFontSize() - 1), IM_COL32(255, 255, 255, 255), nm);
                dl->PopClipRect();
            }
        }
        ImGui::SetCursorPos(ImVec2(n * cell, y0));
        ImGui::Dummy(ImVec2(1, thumb));
    }
    touch_block_end();
    ImGui::EndChild();
}

/* the tile in hand: what it is, Postaw, the rectangle, variants (old Studio's strip and Studio PC's inspector) */
void hand_panel(float big, float w2) {
    auto Sel = [&](const char* l, bool on, float w) {
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.56f, 1));
        bool r = ImGui::Button(l, ImVec2(w, big));
        if (on) ImGui::PopStyleColor();
        return r;
    };
    const Spr& s = g_imgs[g_gh.img].spr[g_gh.spr];
    float b[6]; ghost_box(b);
    bool hit = collides(b) >= 0;
    ImGui::PushTextWrapPos();
    ImGui::TextColored(hit ? ImVec4(1, 0.4f, 0.4f, 1) : ImVec4(0.4f, 1, 0.5f, 1), "W rece: %s", s.name.substr(s.name.find_last_of('/') + 1).c_str());
    ImGui::PopTextWrapPos();
    ImGui::Text("X %g  Y %g  Z %g", g_gh.x, g_gh.y, g_gh.z);
    ImGui::PushStyleColor(ImGuiCol_Button, hit ? ImVec4(0.45f, 0.2f, 0.2f, 1) : ImVec4(0.16f, 0.45f, 0.22f, 1));
    if (ImGui::Button(g_rect.on ? "Postaw prostokat" : "Postaw", ImVec2(-1, big))) ghost_put();
    ImGui::PopStyleColor();
    if (Sel(g_rect.on ? "Prostokat: anuluj" : "Prostokat od tu", g_rect.on, -1)) rect_toggle();
    /* how the rectangle fills (seen at once, not only after "Prostokat od tu") */
    if (tg_main() >= 0) {
        char tt[64];
        if (g_trans && g_rect.on) snprintf(tt, sizeof tt, "Przejscia: tak (%d)", g_transCells);
        else snprintf(tt, sizeof tt, g_trans ? "Przejscia: tak" : "Przejscia: nie");
        if (Sel(tt, g_trans, -1)) g_trans = !g_trans;
    } else if (tg_rand() >= 0) {
        int rg = tg_rand();
        ImGui::TextDisabled("losowo z grupy (%d kafli)", (int)(g_tg[rg].clean.empty() ? g_tg[rg].dirty : g_tg[rg].clean).size());
    } else if (g_gh.mode == 0) {
        const Spr& s3 = g_imgs[g_gh.img].spr[g_gh.spr];
        if (s3.var >= 0 || s3.rot >= 0) {   /* none -> turned -> all numbers -> none */
            int vg = g_varMode == 2 ? s3.var : g_varMode == 1 ? s3.rot : -1;
            char vt[64];
            if (vg >= 0) snprintf(vt, sizeof vt, "Odmiany: %s (%d)", g_varMode == 1 ? "obroty" : "wszystkie", (int)g_vars[vg].size());
            else snprintf(vt, sizeof vt, "Odmiany: %s", g_varMode == 0 ? "nie" : "brak");
            if (Sel(vt, vg >= 0, -1)) g_varMode = (g_varMode + 1) % 3;
        }
    }
    if (g_rect.on) {
        rect_cells();
        int hits = 0; for (const RectCell& rc : g_cells) hits += rc.hit;
        const Spr& s2 = g_imgs[g_gh.img].spr[g_gh.spr];
        int nx = (int)std::lround(std::fabs(g_gh.x - g_rect.ax) / std::max(0.01f, s2.sx)) + 1;
        int ny = (int)std::lround(std::fabs(g_gh.y - g_rect.ay) / std::max(0.01f, s2.sy)) + 1;
        ImGui::Text("%d x %d = %d", std::min(nx, RECT_MAX), std::min(ny, RECT_MAX), (int)g_cells.size());
        if (hits) ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "koliduje %d (pominie)", hits);
        if (nx > RECT_MAX || ny > RECT_MAX) ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "najwyzej %d x %d", RECT_MAX, RECT_MAX);
    }
    if (ImGui::Button("Z -", ImVec2(w2, big))) ghost_move(2, -1);
    ImGui::SameLine();
    if (ImGui::Button("Z +", ImVec2(w2, big))) ghost_move(2, 1);
    if (Sel(g_gravity ? "Grawitacja: tak" : "Grawitacja: nie", !g_gravity, -1)) g_gravity = !g_gravity;
    if (ImGui::Button("Anuluj (odloz)", ImVec2(-1, big))) { g_gh.on = false; g_status.clear(); }
}
/* the selected object: place, box, script, properties, moving (old Studio's strip and Studio PC's inspector) */
/* the tag of the selected tile (all its copies; with more selected: all their tiles); by default the category's */
void tag_ui(const std::string& name, float big) {
    int t = tag_of(name), g = tag_guess(name);
    bool hand = tag_by_hand(name);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Tag");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    std::string cur = std::string(TAG_NAME[t]) + (hand ? "  (ręcznie)" : "  (z kategorii)");
    if (t == TAG_NONE) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.45f, 0.45f, 1));
    bool open = ImGui::BeginCombo("##tag", cur.c_str());
    if (t == TAG_NONE) ImGui::PopStyleColor();
    int want = -1;
    if (open) {
        for (int k = 0; k < TAG_N; k++) {
            std::string l = std::string(TAG_NAME[k]) + (k == g ? "  (z kategorii)" : "");
            if (ImGui::Selectable(l.c_str(), k == t)) want = k;
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("rodzaj kafla dla wszystkich jego kopii w projekcie; domyślnie z kategorii,\nzmiana ręczna idzie do tagi.json (zapis ze sceną)");
    if (hand && t != g) {
        char l[64]; snprintf(l, sizeof l, "Z kategorii: %s", TAG_NAME[g]);
        if (ImGui::Button(l, ImVec2(-1, big))) want = g;
    }
    if (want >= 0) {
        int n = 0;
        std::map<std::string, int> seen;
        for (int m : sel_all()) {
            const Obj& o = g_objs[m];
            if (is_zone(o) || seen.count(lower(spr_of(o).name))) continue;
            seen[lower(spr_of(o).name)] = 1;
            tag_set(spr_of(o).name, want); n++;
        }
        if (g_tagsDirty) g_dirty = true;
        char st[96]; snprintf(st, sizeof st, "tag %s: %d rodzaj(e) kafli", TAG_NAME[want], n);
        g_status = st;
    }
}
/* the selected one's group: its name (to change: all members), select it all, take this one out */
char g_grpEdit[96]; std::string g_grpEditOf;
void group_ui(const Obj& o, float big, float w2) {
    if (o.grp.empty()) {
        if (ImGui::Button("Nowa grupa z zaznaczonych", ImVec2(-1, big))) group_make();
        return;
    }
    if (g_grpEditOf != o.grp) { g_grpEditOf = o.grp; snprintf(g_grpEdit, sizeof g_grpEdit, "%s", o.grp.c_str()); }
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 1, 1), "Grupa");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##grupa", g_grpEdit, sizeof g_grpEdit, ImGuiInputTextFlags_EnterReturnsTrue) || ImGui::IsItemDeactivatedAfterEdit()) {
        std::string n = g_grpEdit;
        while (!n.empty() && n.back() == ' ') n.pop_back();
        if (!n.empty() && n != o.grp) {
            if (!group_members(n).empty()) g_status = "grupa " + n + " już jest: wybierz inną nazwę";
            else { std::string old = o.grp; group_set(group_members(old), n); g_groupOpen.insert(n); g_status = "grupa " + old + " -> " + n; }
        }
        g_grpEditOf.clear();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("nazwa grupy (Enter = zmień dla całej)");
    std::string gname = o.grp;          /* copies: the buttons below change o */
    if (ImGui::Button("Zaznacz grupę", ImVec2(w2, big))) group_select(gname, false);
    ImGui::SameLine();
    if (ImGui::Button("Wyjmij z grupy", ImVec2(w2, big))) group_break();
}
void sel_panel(float big, float w2) {
    auto Sel = [&](const char* l, bool on, float w) {
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.56f, 1));
        bool r = ImGui::Button(l, ImVec2(w, big));
        if (on) ImGui::PopStyleColor();
        return r;
    };
    const Obj& o = g_objs[g_sel];
    const Spr& s = spr_of(o);
    std::string sn = s.name.empty() ? g_imgs[o.img].file : s.name.substr(s.name.find_last_of('/') + 1);
    ImGui::PushTextWrapPos();
    ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "%s", sn.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Text("X %g  Y %g  Z %g", o.x, o.y, o.z);
    ImGui::Text("pudlo %gx%gx%g  warstwa %d", s.sx, s.sy, s.sz, layer_of(o));
    if (g_pc && !is_zone(o)) tag_ui(s.name, big);
    if (g_pc) group_ui(o, big, w2);
    if (is_zone(o)) {                   /* the size: width (X), depth (Y), height (Z) */
        const char* nm[3] = { "Szer. X", "Dl. Y", "Wys. Z" };
        for (int ax = 0; ax < 3; ax++) {   /* step: the "Krok" setting (Sprajt: 6 sideways, 1 up) */
            float st = g_step != S_SPRITE ? g_stepVal : ax == 2 ? 1 : GRID;
            ImGui::PushID(ax);
            ImGui::Text("%s %g  (krok %g)", nm[ax], ax == 0 ? s.sx : ax == 1 ? s.sy : s.sz, st);
            if (ImGui::Button("-", ImVec2(w2, big))) zone_size(ax, -st);
            ImGui::SameLine();
            if (ImGui::Button("+", ImVec2(w2, big))) zone_size(ax, st);
            ImGui::PopID();
        }
    }
    /* the object's script */
    if (Sel(((o.script.empty() ? std::string("Skrypt: brak") : "Skrypt: " + o.script) + (g_pickScript ? "  \xe2\x96\xb2" : "  \xe2\x96\xbc")).c_str(), g_pickScript, -1)) {
        g_pickScript = !g_pickScript; g_newScript = false; g_scriptErr.clear();
    }
    if (g_pickScript) {
        ImGui::Indent(16);
        std::string pick = o.script;
        if (Sel("(brak)", o.script.empty(), -1)) pick = "";
        for (const char* n : READY_SCRIPTS) if (Sel((std::string(n) + " (gotowy)").c_str(), o.script == n, -1)) pick = n;
        for (const std::string& n : map_scripts()) if (!script_global(n) && Sel((n + "##skr").c_str(), o.script == n, -1)) pick = n;
        if (pick != o.script) { set_script(pick); g_pickScript = false; }
        else if (!g_newScript && ImGui::Button("+ Nowy skrypt", ImVec2(-1, big))) {
            g_scriptErr.clear();
            if (g_askText) { char t[48] = ""; if (g_askText("Nazwa nowego skryptu", t, sizeof t) && script_new(t)) g_pickScript = false; }
            else { g_newScript = true; g_scriptName[0] = 0; }
        }
        if (g_newScript) {
            ImGui::TextUnformatted("Nazwa nowego skryptu:");
            ImGui::SetNextItemWidth(-1);
            bool enter = ImGui::InputText("##skrypt", g_scriptName, sizeof g_scriptName, ImGuiInputTextFlags_EnterReturnsTrue);
            if ((ImGui::Button("Utworz##skr", ImVec2(-1, big)) || enter) && script_new(g_scriptName)) g_pickScript = g_newScript = false;
            if (ImGui::Button("Anuluj##skr", ImVec2(-1, big))) { g_newScript = false; g_scriptErr.clear(); }
        }
        if (!g_scriptErr.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.45f, 0.45f, 1));
            ImGui::TextWrapped("%s", g_scriptErr.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Unindent(16);
    }
    if (!o.script.empty() && exists(script_path(o.script)) && ImGui::Button("Edytuj kod", ImVec2(-1, big))) g_codeReq = script_path(o.script);
    props_ui(big, w2);
    ImGui::Separator();
    if (!g_allLayers && layer_of(o) > g_layer)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.4f, 0.4f, 1));
        ImGui::TextWrapped("na schowanej warstwie: po odznaczeniu zniknie (+ przy Warstwa pokaze)");
        ImGui::PopStyleColor();
    }
    if (ImGui::Button("Z -", ImVec2(w2, big))) move_sel(2, -1);
    ImGui::SameLine();
    if (ImGui::Button("Z +", ImVec2(w2, big))) move_sel(2, 1);
    if (g_freeMove) {
        float b[6]; box_of(o, b);
        if (collides(b, g_sel) >= 0) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.4f, 0.4f, 1));
            ImGui::TextWrapped("koliduje: po odznaczeniu wroci na miejsce");
            ImGui::PopStyleColor();
        }
    }
    if (Sel(g_freeMove ? "Przesuw: swobodny" : "Przesuw: z blokada", g_freeMove, -1)) g_freeMove = !g_freeMove;
    if (Sel(g_gravity ? "Grawitacja: tak" : "Grawitacja: nie", !g_gravity, -1)) g_gravity = !g_gravity;
    if (ImGui::Button("Odznacz", ImVec2(w2, big))) select(-1);
    ImGui::SameLine();
    if (ImGui::Button("Usun", ImVec2(w2, big))) delete_sel();
}

} // namespace

void map_editor_init(SDL_Renderer* ren) {
    g_ren = ren;
    if (!g_iso) g_iso = iso_new();
}

void map_editor_open(const std::string& folder, const std::string& appDir) {
    g_appDir = appDir;
    read_categories();
    /* the project of the open file; outside projects (main.cs, ...) the first project, if there is one */
    std::string pr = project_of(folder);
    if (pr.empty() && !exists(folder + "/mapa.json")) { std::vector<std::string> ps = list_projects(); if (!ps.empty()) pr = ps[0]; }
    choose_project(pr);
    std::string start = folder;
    if (!exists(start + "/mapa.json")) start = g_maps.empty() ? std::string() : g_maps[0];
    if (start.empty()) { free_all(); g_dir.clear(); g_status = "nie ma zadnej mapy (folderu z mapa.json)"; return; }
    load(start);
    /* for checks without a pad (screenshots): MS_STUDIO_MAP_VIEW 0/1/2, MS_STUDIO_MAP_LAYER = only up to this layer,
       MS_STUDIO_MAP_ZOOM, MS_STUDIO_MAP_SEL = select the object nearest the middle, MS_STUDIO_MAP_MOVE = D-pad
       steps for it, e.g. "rrdl" */
    if (const char* v = getenv("MS_STUDIO_MAP_VIEW")) g_view = atoi(v);
    if (getenv("MS_STUDIO_MAP_FREE")) g_freeMove = true;
    if (const char* v = getenv("MS_STUDIO_MAP_VAR")) g_varMode = atoi(v);
    if (const char* v = getenv("MS_STUDIO_MAP_NAVI")) g_naviAgent = atoi(v);   /* "Chodzenie" with this character size */
    if (const char* v = getenv("MS_STUDIO_MAP_WAY")) {         /* "x,y,z,x,y,z": the way from - to (screenshots) */
        float f[6] = { 0 }; int k = 0;
        for (const char* p = v; *p && k < 6; k++) { f[k] = (float)atof(p); while (*p && *p != ',') p++; if (*p) p++; }
        memcpy(g_wayA, f, sizeof g_wayA); memcpy(g_wayB, f + 3, sizeof g_wayB); g_wayN = 2;
        navi_update(); way_find();
    }
    if (getenv("MS_STUDIO_MAP_NOTRANS")) g_trans = false;        /* the rectangle without transitions */   /* variants: 0 none, 1 turned, 2 all */
    if (const char* v = getenv("MS_STUDIO_MAP_ANIM")) g_animFrame = atoi(v);   /* a fixed animation frame (screenshots) */       /* free moving of selected objects */
    if (const char* v = getenv("MS_STUDIO_MAP_AT")) {           /* "x,y": the view on that map point (at the ground) */
        float x = (float)atof(v), y = 0;
        if (const char* k = strchr(v, ',')) y = (float)atof(k + 1);
        iso_to_screen(g_iso, x, y, g_base, &g_panX, &g_panY);
    }
    if (const char* v = getenv("MS_STUDIO_MAP_LAYER")) { g_allLayers = false; g_layer = atoi(v); }
    if (const char* v = getenv("MS_STUDIO_MAP_ZOOM")) g_zoom = (float)atof(v);
    if (getenv("MS_STUDIO_MAP_SCRIPTS")) g_pickScript = true;   /* the list of scripts open */
    if (getenv("MS_STUDIO_MAP_NAMES")) g_namesOpen = true;      /* the events and variables open */
    if (getenv("MS_STUDIO_MAP_SEL")) {
        int best = -1; float bd = 1e30f;
        for (size_t i = 0; i < g_objs.size(); i++) {
            const Obj& o = g_objs[i];
            if (o.del || hidden(o) || spr_of(o).sz < 4) continue;    /* something standing, not a floor */
            float sx, sy; iso_to_screen(g_iso, o.x, o.y, o.z, &sx, &sy);
            float d = (sx - g_panX) * (sx - g_panX) + (sy - g_panY) * (sy - g_panY);
            if (d < bd) { bd = d; best = (int)i; }
        }
        select(best);
        if (const char* mv = getenv("MS_STUDIO_MAP_MOVE"))
            for (const char* p = mv; *p; p++)
                map_editor_pad(*p == 'r' ? 1 : *p == 'l' ? -1 : 0, *p == 'd' ? 1 : *p == 'u' ? -1 : 0);
    }
    /* MS_STUDIO_MAP_CAT = the palette's category (a name from kategorie.json), MS_STUDIO_MAP_PUT = "3,3,5": put those
       tiles of the palette in hand; "p" puts it, "r" = rectangle from here, "<>^v" = D-pad, "+-" = Z, "x" deletes the selected one, "o" lets it go, "u" undoes */
    if (const char* v = getenv("MS_STUDIO_MAP_NEWSCRIPT")) if (script_new(v)) g_codeReq = script_path(v);   /* with MAP_SEL: a new script and its code */
    if (const char* v = getenv("MS_STUDIO_MAP_CAT")) {
        if (lower(v) == "tereny") choose_category(CAT_TERRAINS);
        else if (lower(v) == "grupy") choose_category(CAT_GROUPS);
        else for (size_t i = 0; i < g_cats.size(); i++) if (lower(g_cats[i].name) == lower(v)) choose_category((int)i);
    }
    if (const char* v = getenv("MS_STUDIO_MAP_PUT"))
        for (const char* p = v; *p;) {         /* x = delete the selected one, u = undo */
            int k = atoi(p);
            if (*p == 'x') delete_sel();
            else if (*p == 'u') undo();
            else if (*p == 'p') ghost_put();
            else if (*p == 'r') rect_toggle();
            else if (*p == 'o') select(-1);
            else if (*p == '+' || *p == '-') move_sel(2, *p == '+' ? 1 : -1);
            else if (*p == '>' || *p == '<' || *p == '^' || *p == 'v')
                map_editor_pad(*p == '>' ? 1 : *p == '<' ? -1 : 0, *p == 'v' ? 1 : *p == '^' ? -1 : 0);
            else if (k >= 0 && k < (int)g_pal.size()) ghost_start(g_pal[k].first, g_pal[k].second);
            while (*p && *p != ',') p++;
            if (*p) p++;
        }
    /* MS_STUDIO_MAP_NEW = "Nowa mapa" with this name (with unsaved changes: the question, in the list) */
    if (const char* v = getenv("MS_STUDIO_MAP_NEWRAND")) { g_newRandom = true; start_new(v); }   /* a random terrain map */
    if (getenv("MS_STUDIO_MAP_LIST")) g_pickMap = true;     /* the list of projects and maps (screenshots) */
    if (const char* v = getenv("MS_STUDIO_MAP_NEW")) { start_new(v); if (!g_askOpen.empty() || !g_newErr.empty()) g_pickMap = true; }
    /* MS_STUDIO_MAP_THEN = save this map and open that one (the path of a user on the console) */
    if (const char* t = getenv("MS_STUDIO_MAP_THEN")) {
        if (getenv("MS_STUDIO_MAP_SAVE")) save();
        load(t);
    }
    if (const char* v = getenv("MS_STUDIO_MAP_START")) {       /* "x,y" in base px from the middle of the view: the player's start */
        float x = (float)atof(v), y = 0;
        if (const char* k = strchr(v, ',')) y = (float)atof(k + 1);
        start_tap(g_panX + x, g_panY + y);
    }
    if (getenv("MS_STUDIO_MAP_PLAY")) { if (g_dirty) save(); play_prepare(); }   /* "Graj" at the start (screenshots) */
}

bool map_editor_code_request(std::string* path) {
    if (g_codeReq.empty()) return false;
    *path = g_codeReq;
    g_codeReq.clear();
    return true;
}
void map_editor_play() { if (g_dirty) g_askPlay = true; else play_prepare(); }
bool map_editor_play_request(std::string* program) {
    if (g_playReq.empty()) return false;
    *program = g_playReq;
    g_playReq.clear();
    return true;
}

void map_editor_pad(int dx, int dy) {
    if (g_sel < 0 && !g_gh.on) { g_panX += dx * 40 / g_zoom; g_panY += dy * 40 / g_zoom; return; }   /* nothing selected: the camera */
    int axis, dir;
    pad_to_axis(dx, dy, &axis, &dir);
    move_sel(axis, dir);
}

bool map_editor_ui(int (*askText)(const char*, char*, int)) {
    g_askText = askText;
    bool open = true;
    if (!g_iso) return false;
    float fs = ImGui::GetFontSize(), big = ImGui::GetFrameHeight() * 1.4f, sp = ImGui::GetStyle().ItemSpacing.x;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float stripW = fs * 12;

    /* the PC keyboard: arrows = the D-pad, PageUp / PageDown = height */
    if (!ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) map_editor_pad(-1, 0);
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) map_editor_pad(1, 0);
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) map_editor_pad(0, -1);
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) map_editor_pad(0, 1);
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp)) move_sel(2, 1);
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown)) move_sel(2, -1);
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { if (g_gh.on) g_gh.on = false; else select(-1); }
        if (ImGui::IsKeyPressed(ImGuiKey_Enter)) ghost_put();
        if (ImGui::IsKeyPressed(ImGuiKey_R)) rect_toggle();
        if (ImGui::IsKeyPressed(ImGuiKey_Delete)) delete_sel();
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) undo();
    }

    ImGui::BeginChild("mapa_widok", ImVec2(avail.x - stripW - sp, avail.y));
    if (g_askPlay) {                        /* the game reads the map from its file: never saved without asking */
        float h = ImGui::GetFrameHeight() * 1.6f, w = ImGui::GetContentRegionAvail().x;
        ImGui::TextWrapped("Mapa ma niezapisane zmiany (%d krokow do cofniecia). Gra czyta mape z pliku - zapisac ja przed gra?", (int)g_undo.size());
        ImGui::Spacing();
        if (ImGui::Button("Zapisz i graj", ImVec2(w, h))) { save(); if (!g_dirty) play_prepare(); else g_askPlay = false; }
        if (ImGui::Button("Anuluj (zostan w edytorze)", ImVec2(w, h))) g_askPlay = false;
    }
    else if (g_pickMap) map_list();
    else if (g_pickCat) category_list();
    else if (g_root.t != 4) ImGui::TextWrapped("%s", g_status.c_str());
    else {
        ImVec2 v = ImGui::GetContentRegionAvail();
        canvas(ImVec2(v.x, std::max(100.0f, v.y - palette_height() - ImGui::GetStyle().ItemSpacing.y)));
        palette();
    }
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("mapa_pasek", ImVec2(0, avail.y), ImGuiChildFlags_Borders);
    touch_scroll();                         /* the strip is taller than the console's screen: a finger moves it */
    touch_block_begin();                    /* a scroll does not press the button under the finger */
    auto Sel = [&](const char* l, bool on, float w) {
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.56f, 1));
        bool r = ImGui::Button(l, ImVec2(w, big));
        if (on) ImGui::PopStyleColor();
        return r;
    };
    float w3 = (ImGui::GetContentRegionAvail().x - sp * 2) / 3, w2 = (ImGui::GetContentRegionAvail().x - sp) / 2;
    std::string name = g_dir.empty() ? "(brak)" : g_dir.substr(g_dir.find_last_of('/') + 1);
    std::string lab = !g_proj.empty() && project_of(g_dir) == g_proj ? proj_name() + "/" + name : "Mapa: " + name;
    if (Sel((lab + (g_pickMap ? "  \xe2\x96\xb2" : "  \xe2\x96\xbc")).c_str(), g_pickMap, -1)) g_pickMap = !g_pickMap;
    if (g_root.t == 4) {                    /* the map in the game; Stop comes back here */
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.45f, 0.22f, 1));
        if (ImGui::Button("\xe2\x96\xb6 Graj", ImVec2(-1, big))) { g_pickMap = g_pickCat = false; if (g_dirty) g_askPlay = true; else play_prepare(); }
        ImGui::PopStyleColor();
    }
    if (g_root.t == 4) {
        if (Sel(g_startMode ? "Stuknij miejsce startu" : g_hasStart ? "Start gracza: zmien" : "Start gracza: ustaw", g_startMode, -1)) {
            g_startMode = !g_startMode;
            if (g_startMode) { select(-1); g_touchPan = false; g_status = "stuknij podloge (pietro: Przekroj na nie)"; }
        }
        if (g_startMode && g_hasStart && Sel("Usun start", false, -1)) start_remove();
    }
    /* first what is in hand or selected (on the console the bottom of the strip is out of sight) */
    if (g_gh.on) {
        hand_panel(big, w2);
        ImGui::Separator();
    } else if (g_sel >= 0) {
        sel_panel(big, w2);
        ImGui::Separator();
    } else {
        ImGui::TextWrapped("Stuknij obiekt, zeby go zaznaczyc, albo kafel w palecie. Przeciagnij = przesun widok.");
        if (ImGui::Button("+ Nowa strefa", ImVec2(-1, big))) zone_new();
        names_ui(big, w2);
        ImGui::Separator();
    }
    if (!g_status.empty()) {
        bool bad = ImGui::GetTime() < g_blockedUntil + 1.5;
        ImGui::PushTextWrapPos();
        if (bad) ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", g_status.c_str());
        else ImGui::TextDisabled("%s", g_status.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Separator();
    }
    if (Sel(g_touchPan ? "Dotyk: przesun" : "Dotyk: zaznacz", g_touchPan, -1)) g_touchPan = !g_touchPan;
    ImGui::TextDisabled("Widok");
    if (Sel("Sprajty", g_view == V_SPRITES, w3)) g_view = V_SPRITES;
    ImGui::SameLine(); if (Sel("Pudla", g_view == V_BOXES, w3)) g_view = V_BOXES;
    ImGui::SameLine(); if (Sel("Oba", g_view == V_BOTH, w3)) g_view = V_BOTH;
    {
        char nt[48];
        if (g_naviAgent) snprintf(nt, sizeof nt, "Chodzenie: postac %d", g_naviAgent); else snprintf(nt, sizeof nt, "Chodzenie: nie");
        if (Sel(nt, g_naviAgent > 0, -1)) g_naviAgent = g_naviAgent == 0 ? 3 : g_naviAgent == 3 ? 4 : g_naviAgent == 4 ? 7 : g_naviAgent == 7 ? 2 : 0;
        if (g_naviAgent > 0 && g_ngraph) {
            int ok = 0; for (int i = 0; i < (int)g_ladders.size(); i++) ok += navi_link_ok(g_ngraph, i);
            ImGui::TextDisabled("obszarow %d, drabin %d/%d", g_naviRegions, ok, (int)g_ladders.size());
        }
    }
    if (Sel(g_showInvisible ? "Niewidz.: tak" : "Niewidz.: nie", g_showInvisible, -1)) { g_showInvisible = !g_showInvisible; select(-1); }

    if (Sel(g_cut ? "Przekroj: tak" : "Przekroj: nie", g_cut, -1)) g_cut = !g_cut;
    if (g_cut) {
        ImGui::TextDisabled("chowa od %g nad Z %g", g_cutH, work_z());
        if (ImGui::Button("-##p", ImVec2(w2, big * 0.8f))) g_cutH = std::max(1.0f, g_cutH - 2);
        ImGui::SameLine();
        if (ImGui::Button("+##p", ImVec2(w2, big * 0.8f))) g_cutH += 2;
    }

    ImGui::TextDisabled("Krok");
    if (Sel("Sprajt", g_step == S_SPRITE, w3)) g_step = S_SPRITE;
    ImGui::SameLine();
    if (ImGui::Button("-##k", ImVec2(w3 * 0.6f, big))) { g_step = S_ONE; step_preset(-1); }
    ImGui::SameLine();
    char sv[16]; snprintf(sv, sizeof sv, "%g", g_stepVal);
    if (Sel(sv, g_step != S_SPRITE, w3 * 0.8f - sp)) g_step = S_ONE;
    ImGui::SameLine();
    if (ImGui::Button("+##k", ImVec2(-1, big))) { g_step = S_ONE; step_preset(1); }
    if (Sel(g_collide ? "Kolizja: tak" : "Kolizja: nie", !g_collide, -1)) g_collide = !g_collide;

    ImGui::Separator();
    if (ImGui::Button("-##z", ImVec2(w2, big))) g_zoom = std::max(0.2f, g_zoom / 1.25f);
    ImGui::SameLine();
    if (ImGui::Button("+##z", ImVec2(w2, big))) g_zoom = std::min(12.0f, g_zoom * 1.25f);
    if (ImGui::Button(g_undo.empty() ? "Cofnij" : ("Cofnij (" + std::to_string(g_undo.size()) + ")").c_str(), ImVec2(-1, big))) undo();
    ImGui::PushStyleColor(ImGuiCol_Button, g_dirty ? ImVec4(0.16f, 0.45f, 0.22f, 1) : ImGui::GetStyleColorVec4(ImGuiCol_Button));
    if (ImGui::Button(g_dirty ? "Zapisz *" : "Zapisz", ImVec2(-1, big))) save();
    ImGui::PopStyleColor();
    if (ImGui::Button("Zamknij", ImVec2(-1, big))) open = false;
    touch_block_end();
    ImGui::EndChild();
    if (!open) select(-1);
    return open;
}

/* ---------- Studio PC (PLAN-STUDIO krok 3): the same editor cut into panels like Unity's ----------
   Scene = canvas + palette (map_pc_scene), a context toolbar over it (map_pc_tools), Hierarchy = the objects of the
   scene (map_pc_hierarchy), Inspector = the tile in hand / the selected object (map_pc_inspector) or, with nothing
   selected, the scene itself (map_pc_scene_inspector). Undo / redo for moves, adding, deleting, script and properties. */
namespace {
size_t g_undoSeen;                      /* the undo list's length last frame: longer = a new change, the redo list goes */
int g_selSeen = -2;
char g_hierFind[64];
bool g_hierNamed;

void palette_show(const Obj& o);
/* "Wersja": the tiles of the same category with the same box (size and offsets) and the same side (_SW, _SE...):
   swapping one for another changes only the picture, so a wall does not move and collisions stay the same */
std::vector<std::pair<int, int>> versions_of(const Spr& s) {
    std::vector<std::pair<int, int>> v;
    int c = category_of(s.name);
    if (c < 0) return v;
    load_category(c);
    const Cat& k = g_cats[c];
    std::string side = side_of(s.name);
    auto same = [](float a, float b) { return std::fabs(a - b) < 0.01f; };
    for (int i = k.img0; i >= 0 && i < k.img0 + k.nimg; i++)
        for (size_t j = 0; j < g_imgs[i].spr.size(); j++) {
            const Spr& t = g_imgs[i].spr[j];
            if (same(t.sx, s.sx) && same(t.sy, s.sy) && same(t.sz, s.sz) && same(t.dx, s.dx) && same(t.dy, s.dy) &&
                same(t.z, s.z) && side_of(t.name) == side && !t.zone) v.push_back({ i, (int)j });
        }
    std::sort(v.begin(), v.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        return lower(g_imgs[a.first].spr[a.second].name) < lower(g_imgs[b.first].spr[b.second].name); });
    return v;
}
/* the selected tile (or the one in hand) by d versions on; the status says which of how many */
/* d = 0: a random other version (Losuj); many selected: each one its own step, one Cofnij for all */
void version_step(int d) {
    bool hand = g_gh.on;
    if (!hand && !g_multi.empty()) {
        int grp = ++g_groupSeq, n = 0;
        for (int m : sel_all()) {
            Obj& o = g_objs[m];
            if (is_zone(o)) continue;
            auto v = versions_of(spr_of(o));
            if (v.size() < 2) continue;
            std::string name = lower(spr_of(o).name);
            int at = 0;
            for (size_t i = 0; i < v.size(); i++) if (lower(g_imgs[v[i].first].spr[v[i].second].name) == name) at = (int)i;
            at = d ? (at + d + (int)v.size()) % (int)v.size() : (at + 1 + rand() % ((int)v.size() - 1)) % (int)v.size();
            Undo u{ m, o.x, o.y, o.z, U_TILE }; u.img = o.img; u.spr = o.spr; u.group = grp;
            g_undo.push_back(u);
            o.img = v[at].first; o.spr = v[at].second;
            n++;
        }
        if (n) g_dirty = true;
        char t[80]; snprintf(t, sizeof t, "wersja zmieniona w %d z %d zaznaczonych", n, (int)sel_all().size());
        g_status = t;
        return;
    }
    if (d == 0) {                       /* one: a random other one = a random step */
        if (hand || g_sel < 0 || is_zone(g_objs[g_sel])) { if (!hand) return; }
        const Spr& c0 = hand ? g_imgs[g_gh.img].spr[g_gh.spr] : spr_of(g_objs[g_sel]);
        size_t k = versions_of(c0).size();
        if (k < 2) { g_status = "ten kafel nie ma innych wersji o tym samym pudle"; return; }
        d = 1 + rand() % ((int)k - 1);
    }
    if (!hand && (g_sel < 0 || is_zone(g_objs[g_sel]))) return;
    const Spr& cur = hand ? g_imgs[g_gh.img].spr[g_gh.spr] : spr_of(g_objs[g_sel]);
    std::string name = lower(cur.name);
    auto v = versions_of(cur);
    if (v.size() < 2) { g_status = "ten kafel nie ma innych wersji o tym samym pudle"; return; }
    int at = 0;
    for (size_t i = 0; i < v.size(); i++) if (lower(g_imgs[v[i].first].spr[v[i].second].name) == name) at = (int)i;
    at = (at + d + (int)v.size()) % (int)v.size();
    if (hand) { g_gh.img = v[at].first; g_gh.spr = v[at].second; }
    else {
        Obj& o = g_objs[g_sel];
        Undo u{ g_sel, o.x, o.y, o.z, U_TILE }; u.img = o.img; u.spr = o.spr;
        g_undo.push_back(u);
        o.img = v[at].first; o.spr = v[at].second;
        g_dirty = true;
        palette_show(o);
    }
    const std::string& n = g_imgs[v[at].first].spr[v[at].second].name;
    char t[48]; snprintf(t, sizeof t, "wersja %d z %d: ", at + 1, (int)v.size());
    g_status = t + n.substr(n.find_last_of('/') + 1);
}
/* the palette opens the object's category and lights its tile (as Unity's "ping" in the Project window) */
void palette_show(const Obj& o) {
    if (is_zone(o)) { g_palFocus.clear(); return; }
    const std::string& n = spr_of(o).name;
    int c = category_of(n);
    if (c < 0) { g_palFocus.clear(); return; }
    if (g_cat != c || g_pal.empty()) choose_category(c);
    g_palFocus = lower(n); g_palScroll = true;
}
/* "Wez taki sam": the selected object's tile in hand, from the catalogue */
void take_same() {
    if (g_sel < 0) return;
    int img, spr;
    std::string n = spr_of(g_objs[g_sel]).name;
    if (!find_tile(n, &img, &spr)) { g_status = "nie ma tego kafla w katalogu: " + n; return; }
    ghost_start(img, spr);
}
void center_on(int i) {
    float b[6]; box_of(g_objs[i], b);
    iso_to_screen(g_iso, b[0] + b[3] * 0.5f, b[1] + b[4] * 0.5f, b[2] + b[5] * 0.5f, &g_panX, &g_panY);
}
void pc_redo() { redo(); g_undoSeen = g_undo.size(); }
void pc_tick() {
    if (g_undo.size() > g_undoSeen) g_redo.clear();
    g_undoSeen = g_undo.size();
    int cur = g_gh.on ? -3 : g_sel;
    if (cur != g_selSeen) {
        g_selSeen = cur; g_selChanged = g_hierScroll = true;
        if (g_sel >= 0 && !g_gh.on) palette_show(g_objs[g_sel]);
        else if (!g_gh.on) g_palFocus.clear();
    }
}
void pc_keys() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;
    if (io.KeyCtrl) {
        if (ImGui::IsKeyPressed(ImGuiKey_Z)) { if (io.KeyShift) pc_redo(); else undo(); }
        if (ImGui::IsKeyPressed(ImGuiKey_Y)) pc_redo();
        if (ImGui::IsKeyPressed(ImGuiKey_S)) save();
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) map_editor_pad(-1, 0);
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) map_editor_pad(1, 0);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) map_editor_pad(0, -1);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) map_editor_pad(0, 1);
    for (int d = -1; d <= 1; d += 2)
        if (ImGui::IsKeyPressed(d > 0 ? ImGuiKey_PageUp : ImGuiKey_PageDown)) {
            if (g_gh.on && g_gravity) g_pcLift = std::max(0.0f, g_pcLift + d * step_of(2));   /* kept when the mouse moves */
            move_sel(2, d);
        }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        if (g_hereMode) { g_hereMode = false; g_status.clear(); }
        else if (g_startMode) g_startMode = false;
        else if (g_rect.on || g_rectArm) { g_rect.on = g_rectArm = false; g_status.clear(); }
        else if (g_gh.on) { g_gh.on = false; g_status.clear(); }
        else select(-1);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) ghost_put();
    if ((ImGui::IsKeyPressed(ImGuiKey_R, false) || ImGui::IsKeyPressed(ImGuiKey_B, false)) && g_gh.on) {
        g_rectArm = false;                      /* the corner at the ghost = under the pointer */
        rect_toggle();
        if (g_rect.on) g_status = "róg prostokąta tutaj - prowadź mysz do drugiego rogu i kliknij (B / Esc = anuluj)";
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) delete_sel();
    if (ImGui::IsKeyPressed(ImGuiKey_Q, false) && g_sel >= 0 && !g_gh.on) take_same();
    if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) version_step(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) version_step(1);
    if (ImGui::IsKeyPressed(ImGuiKey_F, false) && g_sel >= 0) center_on(g_sel);
    if (ImGui::IsKeyPressed(ImGuiKey_F, false) && g_gh.on && g_wallOn) {
        g_wallBack = !g_wallBack;
        g_status = g_wallBack ? "ściana: tył (NW / NE)" : "ściana: przód (SE / SW)";
    }
}
/* steps as Cofnij / Ponow count them: a group (a rectangle, a drag) is one */
int steps_of(const std::vector<Undo>& v) {
    int n = 0;
    for (size_t i = 0; i < v.size(); i++) if (!v[i].group || i == 0 || v[i - 1].group != v[i].group) n++;
    return n;
}
/* a switch: on = green with white text, off = dark grey with dim text (the default blue was nearly the same) */
bool tog(const char* l, bool on) {
    if (on) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.52f, 0.26f, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.64f, 0.33f, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.12f, 0.42f, 0.20f, 1));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.17f, 0.18f, 0.21f, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.26f, 0.28f, 0.33f, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.32f, 0.34f, 0.40f, 1));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.62f, 0.64f, 0.68f, 1));
    }
    bool r = ImGui::Button(l);
    ImGui::PopStyleColor(4);
    return r;
}
std::string obj_label(const Obj& o) {
    std::string n = prop_of(o, "nazwa");
    std::string k = is_zone(o) ? std::string("Strefa") : short_name(o);
    return n.empty() ? k : n + "  (" + k + ")";
}
} // namespace

void map_pc_open(const std::string& mapDir, const std::string& appDir) {
    if (!g_pc) g_layerH = 13;           /* Studio PC: a storey = a wall (12) on a floor plate (1); the field "co" changes it */
    g_pc = true;
    if (g_appDir != appDir || g_cats.empty()) { g_appDir = appDir; read_categories(); }
    choose_project(project_of(mapDir));
    g_pickMap = g_pickCat = g_askPlay = false;
    g_hereMode = g_playHere = false;
    g_hierFind[0] = 0;
    if (mapDir.empty() || !exists(mapDir + "/mapa.json")) {
        free_all(); g_dir.clear(); g_root = JVal();
        g_status = mapDir.empty() ? "projekt nie ma scen (mapy/<nazwa>/mapa.json)" : "brak " + mapDir + "/mapa.json";
        return;
    }
    load(mapDir);
    tags_load((g_proj.empty() ? mapDir : g_proj) + "/tagi.json");
    g_undoSeen = 0; g_selSeen = -2;
    if (getenv("MS_STUDIO_MAP_SEL")) {          /* zrzuty: the object nearest the middle, something standing */
        int best = -1; float bd = 1e30f;
        for (size_t i = 0; i < g_objs.size(); i++) {
            const Obj& o = g_objs[i];
            if (o.del || hidden(o) || spr_of(o).sz < 4) continue;
            float sx, sy; iso_to_screen(g_iso, o.x, o.y, o.z, &sx, &sy);
            float d = (sx - g_panX) * (sx - g_panX) + (sy - g_panY) * (sy - g_panY);
            if (d < bd) { bd = d; best = (int)i; }
        }
        select(best);
    }
}
void map_pc_close() { free_all(); g_dir.clear(); g_root = JVal(); g_hereMode = g_playHere = false; }
bool map_pc_loaded() { return g_root.t == 4; }
std::string map_pc_dir() { return g_root.t == 4 ? g_dir : std::string(); }
bool map_pc_dirty() { return g_root.t == 4 && g_dirty; }
bool map_pc_save() { if (g_root.t != 4) return false; save(); return !g_dirty; }
const std::string& map_pc_status() { return g_status; }
bool map_pc_take_select() { bool r = g_selChanged; g_selChanged = false; return r; }
bool map_pc_selected() { return g_root.t == 4 && (g_gh.on || g_sel >= 0); }

void map_pc_here_mode(bool on) {
    g_hereMode = on && g_root.t == 4;
    if (g_hereMode) { g_gh.on = false; g_startMode = false; g_status = "Graj stąd: kliknij podłogę, na której ma stanąć gracz (Esc = anuluj)"; }
}
bool map_pc_here_mode_on() { return g_hereMode; }
bool map_pc_take_play_here(float p[3]) {
    if (!g_playHere) return false;
    memcpy(p, g_herePt, sizeof g_herePt);
    g_playHere = false;
    return true;
}
/* the game's files for this scene (Skrypty.cs, uses.txt, start.json - as the old editor's Graj); here = the player's
   place for "Graj stad" (the scene's own start is not changed) */
bool map_pc_play_prepare(const float* here) {
    if (g_root.t != 4) return false;
    bool had = g_hasStart; float st[3]; memcpy(st, g_start, sizeof st);
    if (here) { g_hasStart = true; memcpy(g_start, here, sizeof g_start); }
    play_prepare();
    g_hasStart = had; memcpy(g_start, st, sizeof st);
    g_playReq.clear();
    return true;
}

void map_pc_scene(bool keys) {
    pc_tick();
    if (keys) pc_keys();
    if (g_root.t != 4) { ImGui::TextDisabled("%s", g_status.c_str()); return; }
    if (g_pickCat) {
        if (ImGui::Button("◂ wróć do sceny")) g_pickCat = false;
        category_list();
        return;
    }
    ImVec2 v = ImGui::GetContentRegionAvail(), a = ImGui::GetCursorScreenPos();
    canvas(ImVec2(v.x, std::max(100.0f, v.y - palette_height() - ImGui::GetStyle().ItemSpacing.y)));
    if (g_hereMode || g_startMode) {
        const char* t = g_hereMode ? "Graj stąd: kliknij podłogę, na której ma stanąć gracz   (Esc = anuluj)"
                                   : "Start gracza: kliknij podłogę   (Esc = anuluj)";
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 ts = ImGui::CalcTextSize(t);
        dl->AddRectFilled(ImVec2(a.x + 8, a.y + 8), ImVec2(a.x + ts.x + 24, a.y + ts.y + 20), IM_COL32(30, 110, 50, 235), 4);
        dl->AddText(ImVec2(a.x + 16, a.y + 14), IM_COL32(255, 255, 255, 255), t);
    }
    palette();
}

void map_pc_tools() {
    if (g_root.t != 4) return;
    ImGui::AlignTextToFramePadding();
    /* what can be done now: the tile in hand / the selected object / nothing (inserting) */
    if (g_gh.on) {
        ImGui::TextColored(ImVec4(0.4f, 1, 0.5f, 1), "W ręce:");
        ImGui::SameLine();
        if (ImGui::Button(g_rect.on ? "Postaw prostokąt" : "Postaw")) ghost_put();
        ImGui::SameLine();
        if (tog(g_rect.on ? "Prostokąt: anuluj" : g_rectArm ? "Prostokąt: kliknij róg..." : "Prostokąt od tu", g_rect.on || g_rectArm)) {
            if (g_rect.on || g_rectArm) { g_rect.on = g_rectArm = false; g_status.clear(); }
            else { g_rectArm = true; g_status = "kliknij w scenie róg prostokąta (albo B pod kursorem)"; }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("B albo R = róg tam, gdzie kursor; albo przeciągnij z kaflem w ręce");
        ImGui::SameLine();
        if (ImGui::Button("Z −")) ghost_move(2, -1);
        ImGui::SameLine();
        if (ImGui::Button("Z +")) ghost_move(2, 1);
        ImGui::SameLine();
        if (ImGui::Button("Odłóż")) { g_gh.on = false; g_status.clear(); }
        ImGui::SameLine();
        if (tog(g_wallOn ? "Rysuj ścianę: tak" : "Rysuj ścianę", g_wallOn)) { g_wallOn = !g_wallOn; g_rect.on = g_rectArm = false; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("przeciągnij linię: kawałki tej samej ściany wzdłuż X albo Y; F = druga strona (%s)",
                                                      g_wallBack ? "tył: NW / NE" : "przód: SE / SW");
        ImGui::SameLine();
        if (ImGui::Button("◀##wersjar")) version_step(-1);
        ImGui::SameLine(0, 2); ImGui::TextUnformatted("Wersja");
        ImGui::SameLine(0, 2);
        if (ImGui::Button("▶##wersjar")) version_step(1);
    } else if (!g_multi.empty()) {
        ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "Zaznaczonych: %d", (int)sel_all().size());
        ImGui::SameLine();
        if (ImGui::Button("Z −")) move_sel(2, -1);
        ImGui::SameLine();
        if (ImGui::Button("Z +")) move_sel(2, 1);
        ImGui::SameLine();
        if (ImGui::Button("Usuń")) delete_sel();
        ImGui::SameLine();
        if (ImGui::Button("◀##wersjam")) version_step(-1);
        ImGui::SameLine(0, 2); ImGui::TextUnformatted("Wersja");
        ImGui::SameLine(0, 2);
        if (ImGui::Button("▶##wersjam")) version_step(1);
        ImGui::SameLine();
        if (ImGui::Button("Losuj wersje")) version_step(0);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("każdy zaznaczony dostaje losową inną wersję (Cofnij = wszystkie naraz)");
        ImGui::SameLine();
        if (ImGui::Button("Grupuj")) group_make();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("zaznaczone = jedna grupa (w Hierarchii gałąź; klik na nią zaznacza całą)");
        bool anyGrp = false; for (int m : sel_all()) anyGrp = anyGrp || !g_objs[m].grp.empty();
        if (anyGrp) { ImGui::SameLine(); if (ImGui::Button("Rozgrupuj")) group_break(); }
        ImGui::SameLine();
        if (ImGui::Button("Odznacz")) select(-1);
        ImGui::SameLine();
        ImGui::TextDisabled("Shift+klik = dodaj/odejmij, Shift+ciągnij = ramka na podłodze (+Alt = na ekranie), strzałki = całość");
    } else if (g_sel >= 0) {
        const Obj& o = g_objs[g_sel];
        ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "Zaznaczony:");
        ImGui::SameLine();
        if (ImGui::Button("Z −")) move_sel(2, -1);
        ImGui::SameLine();
        if (ImGui::Button("Z +")) move_sel(2, 1);
        ImGui::SameLine();
        if (ImGui::Button("Usuń")) delete_sel();
        if (!is_zone(o) && category_of(spr_of(o).name) >= 0) {
            ImGui::SameLine();
            if (ImGui::Button("Weź taki sam")) take_same();
            ImGui::SameLine();
            if (ImGui::Button("◀##wersja")) version_step(-1);
            ImGui::SameLine(0, 2); ImGui::TextUnformatted("Wersja");
            ImGui::SameLine(0, 2);
            if (ImGui::Button("▶##wersja")) version_step(1);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("inna wersja kafla o tym samym pudle i stronie ([ i ])");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("ten sam kafel do ręki (Q); w palecie podświetlony na pomarańczowo");
        }
        if (!o.script.empty() && exists(script_path(o.script))) {
            ImGui::SameLine();
            if (ImGui::Button("Edytuj skrypt")) g_codeReq = script_path(o.script);
        }
        ImGui::SameLine();
        if (ImGui::Button("Odznacz")) select(-1);
    } else {
        ImGui::TextDisabled("Wstawianie: kafel z palety pod sceną");
        ImGui::SameLine();
        if (tog(g_boxStep ? "Rysuj strefę: anuluj" : "Rysuj strefę", g_boxStep != 0)) box_tool(!g_boxStep);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("przeciągnij podstawę po podłodze, potem myszą wysokość, klik = gotowe");
    }
    ImGui::SameLine(0, 24);
    ImGui::BeginDisabled(g_undo.empty());
    if (ImGui::Button(("Cofnij (" + std::to_string(steps_of(g_undo)) + ")###cofnij").c_str())) undo();
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Ctrl+Z");
    ImGui::SameLine();
    ImGui::BeginDisabled(g_redo.empty());
    if (ImGui::Button(("Ponów (" + std::to_string(steps_of(g_redo)) + ")###ponow").c_str())) pc_redo();
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Ctrl+Y albo Ctrl+Shift+Z");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, g_dirty ? ImVec4(0.16f, 0.45f, 0.22f, 1) : ImGui::GetStyleColorVec4(ImGuiCol_Button));
    if (ImGui::Button(g_dirty ? "Zapisz scenę *###zapisz" : "Zapisz scenę###zapisz")) save();
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Ctrl+S; poprzednia wersja zostaje w mapa.json.bak");

    /* the view and the rules of moving */
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Widok");
    ImGui::SameLine(); if (tog("Sprajty", g_view == V_SPRITES)) g_view = V_SPRITES;
    ImGui::SameLine(0, 2); if (tog("Pudła", g_view == V_BOXES)) g_view = V_BOXES;
    ImGui::SameLine(0, 2); if (tog("Oba", g_view == V_BOTH)) g_view = V_BOTH;
    ImGui::SameLine(0, 16);
    ImGui::TextDisabled("Krok");
    ImGui::SameLine(); if (tog("Sprajt", g_step == S_SPRITE)) g_step = S_SPRITE;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("krok = wymiar pudła (strzałki); mysz: krawędź kafla przykleja się do krawędzi sąsiadów (do 3 jedn.)");
    ImGui::SameLine(0, 2); if (ImGui::Button("−##krok")) { g_step = S_ONE; step_preset(-1); }
    ImGui::SameLine(0, 2);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 3.5f);
    if (g_step != S_SPRITE) ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.16f, 0.52f, 0.26f, 1));
    if (ImGui::DragFloat("##krokw", &g_stepVal, 0.05f, 0.1f, 100, "%g")) { g_step = S_ONE; g_stepVal = std::max(0.1f, std::round(g_stepVal * 100) / 100); }
    if (g_step != S_SPRITE) ImGui::PopStyleColor();
    if (ImGui::IsItemActivated()) g_step = S_ONE;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("krok stały: przeciągnij albo dwuklik i wpisz; mysz: siatka co tyle od zera");
    ImGui::SameLine(0, 2); if (ImGui::Button("+##krok")) { g_step = S_ONE; step_preset(1); }
    ImGui::SameLine(0, 2); if (tog("Przyciągaj", g_snap)) g_snap = !g_snap;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("kafel z myszy: do siatki sąsiada (Sprajt) / co krok; wyłączone = tam, gdzie kursor");
    ImGui::SameLine(0, 16); if (tog("Kolizja", g_collide)) g_collide = !g_collide;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("pudełka nie wchodzą w siebie przy przesuwaniu");
    ImGui::SameLine(0, 2); if (tog("Grawitacja", g_gravity)) g_gravity = !g_gravity;
    ImGui::SameLine(0, 2); if (tog("Przesuw swobodny", g_freeMove)) g_freeMove = !g_freeMove;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("przez sąsiadów; puszczony w kolizji wraca na miejsce");
    ImGui::SameLine(0, 16); if (tog("Przekrój", g_cut)) g_cut = !g_cut;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("chowa to, co zaczyna się wyżej niż %g nad podłogą wybranej warstwy (Wszystkie: nad gruntem) - dachy, piętra", g_cutH);
    ImGui::SameLine(0, 2); if (tog("Niewidzialne", g_showInvisible)) { g_showInvisible = !g_showInvisible; select(-1); }
    char nt[48];
    if (g_naviAgent) snprintf(nt, sizeof nt, "Chodzenie: postać %d###chodz", g_naviAgent); else snprintf(nt, sizeof nt, "Chodzenie###chodz");
    ImGui::SameLine(0, 2);
    if (tog(nt, g_naviAgent > 0)) g_naviAgent = g_naviAgent == 0 ? 3 : g_naviAgent == 3 ? 4 : g_naviAgent == 4 ? 7 : g_naviAgent == 7 ? 2 : 0;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("gdzie postać danej wielkości stanie (klikaj: 3, 4, 7, 2, wył.)");

    /* the height layers: every g_layerH units from the ground; the chosen one and those below are shown */
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Warstwa");
    ImGui::SameLine(); if (tog("Wszystkie", g_allLayers)) { g_allLayers = !g_allLayers; if (!g_allLayers) select(-1); }
    auto setLayer = [](int l) {
        g_allLayers = false; g_layer = std::max(0, l);
        if (g_sel >= 0 && hidden_by_layer(g_objs[g_sel])) select(-1);
        if (g_gh.on) {                      /* the tile in hand goes to the layer's floor (then the mouse moves it on it) */
            g_pcLift = 0; g_zManual = false;
            float b[6]; ghost_box(b);
            g_gh.z = std::round((g_gh.z + layer_floor() - b[2]) * 100) / 100;
        }
    };
    ImGui::SameLine(0, 2); if (ImGui::Button("−##warstwa")) setLayer(g_layer - 1);
    char lv[24]; snprintf(lv, sizeof lv, "%d##warstwan", g_layer);
    ImGui::SameLine(0, 2); if (tog(lv, !g_allLayers)) setLayer(g_layer);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Z od %g do %g", layer_start(g_layer), layer_start(g_layer + 1));
    ImGui::SameLine(0, 2); if (ImGui::Button("+##warstwa")) setLayer(g_layer + 1);
    ImGui::SameLine(0, 8); if (tog(g_hideBelow ? "niższe: schowane" : "niższe: przyciemnione", g_hideBelow)) g_hideBelow = !g_hideBelow;
    ImGui::SameLine(0, 8); ImGui::TextDisabled("co");
    ImGui::SameLine(); ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4);
    if (ImGui::DragFloat("##warstwah", &g_layerH, 0.25f, 2, 100, "%g")) g_layerH = std::max(2.0f, std::round(g_layerH * 4) / 4);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("wysokość warstwy w jednostkach (przeciągnij albo dwuklik i wpisz); grunt Z %g", g_base);
    ImGui::SameLine(0, 16); ImGui::TextDisabled("Zaznaczaj");
    ImGui::SameLine(); ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
    {
        const char* cur = g_selFilter < 0 ? "wszystko" : g_selFilter == TAG_N ? "strefy" : g_selFilter == TAG_NONE ? "bez tagu" : TAG_NAME[g_selFilter];
        bool on = g_selFilter >= 0;
        if (on) ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.16f, 0.45f, 0.22f, 1));
        if (ImGui::BeginCombo("##zaznaczaj", cur)) {
            if (ImGui::Selectable("wszystko", g_selFilter < 0)) g_selFilter = -1;
            for (int t = 1; t < TAG_N; t++) if (ImGui::Selectable(TAG_NAME[t], g_selFilter == t)) g_selFilter = t;
            if (ImGui::Selectable("strefy", g_selFilter == TAG_N)) g_selFilter = TAG_N;
            if (ImGui::Selectable("bez tagu (BRAK)", g_selFilter == TAG_NONE)) g_selFilter = TAG_NONE;
            ImGui::EndCombo();
        }
        if (on) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("klik, Shift+klik, ramka i Hierarchia łapią tylko ten rodzaj (tag kafla w Inspektorze)");
    }
    if (g_gh.on || g_sel >= 0) {
        ImGui::SameLine(0, 8);
        float b[6]; if (g_gh.on) ghost_box(b); else box_of(g_objs[g_sel], b);
        ImGui::TextDisabled("%s na warstwie %d", g_gh.on ? "w ręce" : "zaznaczony", (int)std::floor((b[2] - g_base) / g_layerH + 0.25f));
    }
    if (g_status.empty()) {
        ImGui::SameLine(0, 16);
        ImGui::TextDisabled("Mysz: klik = postaw / zaznacz, przeciągnij = prostokąt / przesuń (Shift = wysokość, Ctrl = kopia), prawy = odłóż / menu");
    } else {
        ImGui::SameLine(0, 16);
        bool bad = ImGui::GetTime() < g_blockedUntil + 1.5;
        if (bad) ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", g_status.c_str());
        else ImGui::TextDisabled("%s", g_status.c_str());
    }
}

void map_pc_hierarchy() {
    if (g_root.t != 4) { ImGui::TextDisabled("(brak otwartej sceny)"); return; }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##szukaj", "szukaj: nazwa, skrypt, kafel", g_hierFind, sizeof g_hierFind);
    ImGui::Checkbox("tylko nazwane / ze skryptem", &g_hierNamed);
    std::string f = lower(g_hierFind);
    std::vector<int> rows;
    int hid = 0, all = 0, byLayer = 0;
    for (size_t i = 0; i < g_objs.size(); i++) {
        const Obj& o = g_objs[i];
        if (o.del) continue;
        all++;
        if (!o.hide && hidden_by_layer(o) && (int)i != g_sel) { byLayer++; continue; }   /* not seen in the scene: not to be picked here */
        if (o.hide) hid++;
        if (g_hierNamed && o.script.empty() && prop_of(o, "nazwa").empty() && !is_zone(o)) continue;
        if (!sel_passes((int)i) && (int)i != g_sel) continue;          /* "Zaznaczaj" in the scene's toolbar */
        if (!f.empty() && lower(obj_label(o) + " " + o.script + " " + o.grp).find(f) == std::string::npos) continue;
        rows.push_back((int)i);
    }
    int shown = (int)rows.size();
    /* groups: a line of their own (row = -1 - its number in gnames), then the members when opened; the rest after them */
    std::vector<std::string> gnames;
    std::map<std::string, std::vector<int>> gmem;
    std::vector<int> loose;
    for (int i : rows) {
        const std::string& g = g_objs[i].grp;
        if (g.empty()) { loose.push_back(i); continue; }
        if (!gmem.count(g)) gnames.push_back(g);
        gmem[g].push_back(i);
    }
    std::sort(gnames.begin(), gnames.end());
    if (g_hierScroll && g_sel >= 0 && !g_objs[g_sel].grp.empty()) g_groupOpen.insert(g_objs[g_sel].grp);
    rows.clear();
    for (size_t gi = 0; gi < gnames.size(); gi++) {
        rows.push_back(-1 - (int)gi);
        if (g_groupOpen.count(gnames[gi])) rows.insert(rows.end(), gmem[gnames[gi]].begin(), gmem[gnames[gi]].end());
    }
    rows.insert(rows.end(), loose.begin(), loose.end());
    ImGui::TextDisabled("%d z %d obiektów", shown, all);
    if (!gnames.empty()) { ImGui::SameLine(); ImGui::TextDisabled("grup %d", (int)gnames.size()); }
    if (byLayer) { ImGui::SameLine(); ImGui::TextDisabled("(warstwy schowały %d)", byLayer); }
    if (hid) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1, 0.75f, 0.3f, 1), "ukryte: %d", hid);
        ImGui::SameLine();
        if (ImGui::SmallButton("pokaż")) for (Obj& o : g_objs) o.hide = false;
    }
    ImGui::BeginChild("##obiekty", ImVec2(0, 0));
    int selRow = -1;
    for (size_t r = 0; r < rows.size(); r++) if (rows[r] == g_sel) selRow = (int)r;
    ImGuiListClipper clip;
    clip.Begin((int)rows.size());
    if (g_hierScroll && selRow >= 0) clip.IncludeItemByIndex(selRow);
    while (clip.Step())
        for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
            int i = rows[r];
            if (i < 0) {                        /* a group's line */
                const std::string& gn = gnames[-1 - i];
                const std::vector<int>& mem = gmem[gn];
                bool open = g_groupOpen.count(gn) > 0, allHid = true, allSel = true;
                for (int m : mem) { allHid = allHid && g_objs[m].hide; allSel = allSel && is_selected(m); }
                ImGui::PushID(gn.c_str());
                if (ImGui::SmallButton(allHid ? "○" : "●")) { for (int m : mem) { g_objs[m].hide = !allHid; if (!allHid && is_selected(m)) select(-1); } }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("ukryj / pokaż całą grupę w edytorze");
                ImGui::SameLine();
                if (ImGui::SmallButton(open ? "▼" : "▶")) { if (open) g_groupOpen.erase(gn); else g_groupOpen.insert(gn); }
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.85f, 1, 1));
                char l[200]; snprintf(l, sizeof l, "%s  (%d)", gn.c_str(), (int)mem.size());
                if (ImGui::Selectable(l, allSel && !mem.empty(), ImGuiSelectableFlags_AllowDoubleClick)) {
                    g_gh.on = false; g_hereMode = false;
                    const ImGuiIO& io = ImGui::GetIO();
                    group_select(gn, io.KeyCtrl || io.KeyShift);
                    if (ImGui::IsMouseDoubleClicked(0)) { if (open) g_groupOpen.erase(gn); else g_groupOpen.insert(gn); if (g_sel >= 0) center_on(g_sel); }
                }
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("grupa: klik = zaznacz całą (Ctrl = dołóż), dwuklik = rozwiń i pokaż w scenie");
                ImGui::PopID();
                continue;
            }
            Obj& o = g_objs[i];
            ImGui::PushID(i);
            if (!o.grp.empty()) ImGui::Indent(ImGui::GetFontSize() * 1.2f);
            if (ImGui::SmallButton(o.hide ? "○" : "●")) { o.hide = !o.hide; if (o.hide && g_sel == i) select(-1); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(o.hide ? "ukryty w edytorze: kliknij, żeby pokazać" : "ukryj w edytorze (gra i zapis bez zmian)");
            ImGui::SameLine();
            if (o.hide) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            std::string l = obj_label(o);
            if (ImGui::Selectable(l.c_str(), is_selected(i), ImGuiSelectableFlags_AllowDoubleClick)) {
                g_gh.on = false; g_hereMode = false;
                const ImGuiIO& io = ImGui::GetIO();
                int at = -1;                    /* like a file list: Shift = from the last clicked to this one, Ctrl = add/take away */
                for (size_t q = 0; q < rows.size(); q++) if (rows[q] == g_hierAnchor) at = (int)q;
                if (g_pc && io.KeyShift && at >= 0) {
                    if (!io.KeyCtrl) select(-1);
                    int a = std::min(at, r), b = std::max(at, r);
                    if (g_sel < 0) select(rows[at]);
                    for (int q = a; q <= b; q++) if (rows[q] >= 0 && !is_selected(rows[q])) { g_multi.push_back(rows[q]); put_in_sorter(rows[q], true); }
                    char t[48]; snprintf(t, sizeof t, "zaznaczonych %d", (int)sel_all().size()); g_status = t;
                } else if (g_pc && (io.KeyCtrl || io.KeyShift)) { multi_toggle(i); g_hierAnchor = i; }
                else { select(-1); select(i); g_hierAnchor = i; }
                g_selChanged = true;
                if (ImGui::IsMouseDoubleClicked(0)) center_on(i);
            }
            if (o.hide) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("X %g  Y %g  Z %g\nklik = zaznacz, dwuklik = pokaż w scenie (w scenie: F)", o.x, o.y, o.z);
            if (!o.script.empty()) {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1, 0.45f, 0.4f, 1), "%s", o.script.c_str());
            }
            if (g_hierScroll && i == g_sel) ImGui::SetScrollHereY(0.5f);
            if (!o.grp.empty()) ImGui::Unindent(ImGui::GetFontSize() * 1.2f);
            ImGui::PopID();
        }
    clip.End();
    g_hierScroll = false;
    ImGui::EndChild();
}

bool map_pc_inspector() {
    if (g_root.t != 4) return false;
    float big = ImGui::GetFrameHeight() * 1.15f, w2 = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    if (g_gh.on) { ImGui::TextDisabled("Kafel w ręce (z palety)"); hand_panel(big, w2); return true; }
    if (g_sel < 0) return false;
    int i = g_sel;
    std::string script = g_objs[i].script;
    auto props = g_objs[i].props;
    ImGui::TextDisabled("Obiekt sceny");
    sel_panel(big, w2);
    const Obj& o = g_objs[i];             /* a change of the script or a property: one undo step */
    if (!o.del && (o.script != script || o.props != props)) {
        Undo u; u.obj = i; u.x = o.x; u.y = o.y; u.z = o.z; u.kind = U_PROPS; u.script = script; u.props = props;
        g_undo.push_back(u);
    }
    return true;
}

void map_pc_scene_inspector() {
    if (g_root.t != 4) { ImGui::TextWrapped("%s", g_status.c_str()); return; }
    float big = ImGui::GetFrameHeight() * 1.15f, w2 = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    int n = 0; for (const Obj& o : g_objs) n += !o.del;
    ImGui::Text("Scena: %s%s", g_dir.substr(g_dir.find_last_of('/') + 1).c_str(), g_dirty ? "  *" : "");
    ImGui::TextDisabled("%s/mapa.json", g_dir.c_str());
    ImGui::Text("Obiektów: %d   grunt Z %g", n, g_base);
    ImGui::Text("Widok: Iso (kafel %g, proporcja %g, kąt %g)", g_tile, g_ratio, g_angle);
    ImGui::SeparatorText("Start gracza");
    if (g_hasStart) ImGui::Text("X %g  Y %g  Z %g", g_start[0], g_start[1], g_start[2]);
    else ImGui::TextDisabled("brak: gracz stanie na środku widoku");
    if (tog(g_startMode ? "kliknij podłogę w scenie..." : g_hasStart ? "Zmień start" : "Ustaw start", g_startMode)) {
        g_startMode = !g_startMode;
        if (g_startMode) { select(-1); g_gh.on = false; g_hereMode = false; }
    }
    if (g_hasStart) { ImGui::SameLine(); if (ImGui::Button("Usuń start")) start_remove(); }
    ImGui::SeparatorText("Dodaj");
    if (ImGui::Button("+ Nowa strefa", ImVec2(-1, 0))) zone_new();
    ImGui::Spacing();
    names_ui(big, w2);
    ImGui::Spacing();
    ImGui::PushTextWrapPos();
    ImGui::TextDisabled("Scena: klik = zaznacz, przeciągnij = przesuń widok, kółko = powiększenie, prawy klik = menu "
                        "(Graj stąd, start gracza). Strzałki = przesuń zaznaczony po osiach iso, PgUp/PgDn = wysokość, "
                        "Delete = usuń, F = pokaż, Esc = odznacz.");
    ImGui::PopTextWrapPos();
}
