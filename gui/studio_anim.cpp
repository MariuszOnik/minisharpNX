/* MiniSharpNX Studio - the animation editor (studio_anim.h). PC first (decision 2026-12-14: tools on the PC, games on the
 * console); with a touch screen it works the same, there is no pad layout.
 *   left:   the file's animations (name, loop, the step the loop goes back to)
 *   middle: the preview (play / pause, step by step, direction, zoom) with the point on the ground
 *   bottom: the time line: one box per step, its width = its time; events as orange marks over the step
 *   right:  the chosen step: frame, time, events (add / change / remove), moving and copying steps
 * Only "Animacje" changes; the rest of the file (sheets, frames, box) is written back as it was read. */
#include "studio_anim.h"
#include "json_mini.h"
#include "splitter.h"
extern "C" {
#include "image.h"
}
#include <SDL.h>
#include "imgui.h"
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define AMKDIR(p) _mkdir(p)
#else
#define AMKDIR(p) mkdir(p, 0777)
#endif

namespace {

struct AEv { std::string name; std::vector<int> p; std::string file; };   /* file = "Plik": a sound, zasoby/dzwieki/<file>[N].wav */
struct AStep { int frame = 0, ms = 67; std::vector<AEv> ev; };
struct AAnim { std::string name; int dirs = 1, frames = 1, first = 0, jump = 0; bool loop = false; std::vector<AStep> steps; };
struct AFrame { int a = 0, x = 0, y = 0, w = 0, h = 0, px = 0, py = 0; };
struct Sheet { std::string file; SDL_Texture* tex = nullptr; bool tried = false; int w = 0, h = 0; };

SDL_Renderer* g_ren;
bool g_on;
std::string g_path, g_folder, g_status;
JVal g_root;                                /* the file as read; "Animacje" is replaced on save */
std::vector<Sheet> g_sheets;
std::vector<AFrame> g_frames;
std::vector<AAnim> g_anims;
std::vector<std::vector<AAnim>> g_undo, g_redo;
std::vector<AAnim> g_pre;                   /* the animations before the current click / typing (what "Cofnij" brings back) */
bool g_dirty;
int g_anim, g_dir, g_step, g_zoom = 2;
bool g_play = true;
float g_clock;                              /* ms in the current step */
std::string g_flash; float g_flashT;        /* the last event, shown on the preview */
char g_newEv[64] = "krok L";
bool g_sndPreview = true;                   /* play the sounds of the steps in the preview */
bool sound_play(const std::string& name);
int g_selA = -1, g_selB = -1;               /* Shift + click on the time line: steps g_selA..g_selB (either order) */
char g_newName[64];
bool g_newBack;                             /* the new animation plays the steps backwards */
std::vector<bool> g_copyTo; bool g_copyReplace = true;
float g_dragMs0;                            /* the step's time when its edge was grabbed */

const char* KNOWN[] = { "krok L", "krok P", "trafienie", "strzal", "dzwiek", "podniesienie", "atak", "koniec" };

/* ---------- reading ---------- */
int ival(const JVal* o, const char* k, int def) { return o ? (int)o->num(k, def) : def; }

bool parse_anims(const JVal* arr) {
    g_anims.clear();
    if (!arr) return true;
    if (arr->t != 3) return false;
    for (const JVal& a : arr->a) {
        AAnim n;
        n.name = a.str("Nazwa");
        n.dirs = std::max(1, ival(&a, "Kierunki", 1));
        n.frames = std::max(1, ival(&a, "Ramek", 1));
        n.first = ival(&a, "Pierwsza", 0);
        n.jump = ival(&a, "Skok", 0);
        const JVal* l = a.get("Petla"); n.loop = l && l->t == 5 && l->n != 0;
        if (const JVal* ks = a.get("Kroki"))
            for (const JVal& k : ks->a) {
                AStep s; s.frame = ival(&k, "Klatka", 0); s.ms = ival(&k, "Czas", 67);
                if (const JVal* es = k.get("Zdarzenia"))
                    for (const JVal& e : es->a) {
                        AEv v; v.name = e.str("Nazwa"); v.file = e.str("Plik");
                        if (const JVal* p = e.get("P")) for (const JVal& q : p->a) v.p.push_back((int)q.n);
                        s.ev.push_back(v);
                    }
                n.steps.push_back(s);
            }
        g_anims.push_back(n);
    }
    return true;
}

void free_sheets() {
    for (Sheet& s : g_sheets) if (s.tex) SDL_DestroyTexture(s.tex);
    g_sheets.clear();
}

SDL_Texture* sheet_tex(int a) {
    if (a < 0 || a >= (int)g_sheets.size()) return nullptr;
    Sheet& s = g_sheets[a];
    if (!s.tried) {
        s.tried = true;
        const char* why = nullptr;
        unsigned char* px = image_load_file((g_folder + s.file).c_str(), &s.w, &s.h, &why);
        if (!px) { g_status = "nie wczytuje " + s.file + (why ? std::string(": ") + why : ""); return nullptr; }
        s.tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, s.w, s.h);
        if (s.tex) { SDL_UpdateTexture(s.tex, nullptr, px, s.w * 4); SDL_SetTextureBlendMode(s.tex, SDL_BLENDMODE_BLEND); }
        image_free_pixels(px);
    }
    return s.tex;
}

/* ---------- writing: the other keys as they were, "Animacje" from the editor ---------- */
void put_num(std::string& o, double n) {
    char b[32];
    if (n == std::floor(n) && std::fabs(n) < 1e15) snprintf(b, sizeof b, "%lld", (long long)n); else snprintf(b, sizeof b, "%g", n);
    o += b;
}
void put_val(std::string& o, const JVal& v, bool linePerItem) {
    switch (v.t) {
        case 1: put_num(o, v.n); break;
        case 2: o += json_quote(v.s); break;
        case 5: o += v.n != 0 ? "true" : "false"; break;
        case 3:
            o += "[";
            for (size_t i = 0; i < v.a.size(); i++) { if (i) o += ","; if (linePerItem) o += "\n"; put_val(o, v.a[i], false); }
            o += "]";
            break;
        case 4:
            o += "{";
            for (size_t i = 0; i < v.o.size(); i++) { if (i) o += ","; o += json_quote(v.o[i].first) + ":"; put_val(o, v.o[i].second, false); }
            o += "}";
            break;
        default: o += "null";
    }
}
void put_anims(std::string& o) {
    o += "[";
    for (size_t i = 0; i < g_anims.size(); i++) {
        const AAnim& a = g_anims[i];
        o += std::string(i ? ",\n" : "\n") + "{\"Nazwa\":" + json_quote(a.name) + ",\"Kierunki\":" + std::to_string(a.dirs) +
             ",\"Ramek\":" + std::to_string(a.frames) + ",\"Pierwsza\":" + std::to_string(a.first) +
             ",\"Petla\":" + (a.loop ? "true" : "false") + ",\"Skok\":" + std::to_string(a.jump) + ",\"Kroki\":[";
        for (size_t k = 0; k < a.steps.size(); k++) {
            const AStep& s = a.steps[k];
            o += std::string(k ? "," : "") + "{\"Klatka\":" + std::to_string(s.frame) + ",\"Czas\":" + std::to_string(s.ms);
            if (!s.ev.empty()) {
                o += ",\"Zdarzenia\":[";
                for (size_t e = 0; e < s.ev.size(); e++) {
                    o += std::string(e ? "," : "") + "{\"Nazwa\":" + json_quote(s.ev[e].name);
                    if (!s.ev[e].file.empty()) o += ",\"Plik\":" + json_quote(s.ev[e].file);
                    if (!s.ev[e].p.empty()) {
                        o += ",\"P\":[";
                        for (size_t q = 0; q < s.ev[e].p.size(); q++) o += (q ? "," : "") + std::to_string(s.ev[e].p[q]);
                        o += "]";
                    }
                    o += "}";
                }
                o += "]";
            }
            o += "}";
        }
        o += "]}";
    }
    o += "]";
}
bool save() {
    std::string o = "{";
    bool had = false;
    for (size_t i = 0; i < g_root.o.size(); i++) {
        if (i) o += ",\n";
        o += json_quote(g_root.o[i].first) + ":";
        if (g_root.o[i].first == "Animacje") { put_anims(o); had = true; }
        else put_val(o, g_root.o[i].second, g_root.o[i].first == "Ramki");
    }
    if (!had && !g_anims.empty()) { o += ",\n\"Animacje\":"; put_anims(o); }
    o += "}\n";
    FILE* f = fopen((g_path + ".tmp").c_str(), "wb");
    if (!f) { g_status = "nie zapisuje " + g_path; return false; }
    bool ok = fwrite(o.data(), 1, o.size(), f) == o.size();
    ok = fclose(f) == 0 && ok;
    remove(g_path.c_str());
    if (!ok || rename((g_path + ".tmp").c_str(), g_path.c_str()) != 0) { g_status = "nie zapisuje " + g_path; return false; }
    g_dirty = false;
    g_status = "zapisane: " + g_path.substr(g_path.find_last_of('/') + 1);
    return true;
}

/* ---------- editing ---------- */
void mark() { g_undo.push_back(g_pre); if (g_undo.size() > 200) g_undo.erase(g_undo.begin()); g_redo.clear(); g_dirty = true; }
void undo() { if (g_undo.empty()) return; g_redo.push_back(g_anims); g_anims = g_undo.back(); g_undo.pop_back(); g_dirty = true; }
void redo() { if (g_redo.empty()) return; g_undo.push_back(g_anims); g_anims = g_redo.back(); g_redo.pop_back(); g_dirty = true; }

AAnim* cur() { return g_anim >= 0 && g_anim < (int)g_anims.size() ? &g_anims[g_anim] : nullptr; }
void clamp_sel() {
    g_anim = std::max(0, std::min(g_anim, (int)g_anims.size() - 1));
    AAnim* a = cur();
    if (!a) { g_step = 0; return; }
    g_dir = std::max(0, std::min(g_dir, a->dirs - 1));
    g_step = std::max(0, std::min(g_step, (int)a->steps.size() - 1));
}
void choose_anim(int i) { g_anim = i; g_step = 0; g_clock = 0; g_selA = g_selB = -1; clamp_sel(); }
void sel_range(int* lo, int* hi) {
    if (g_selA < 0) { *lo = *hi = g_step; return; }
    *lo = std::min(g_selA, g_selB); *hi = std::max(g_selA, g_selB);
}

/* a new animation from the steps lo..hi of `a` (the same frames of the sprite; events go along) */
void new_from_steps(int lo, int hi, bool back, const std::string& name) {
    AAnim n = g_anims[g_anim];
    n.name = name; n.steps.assign(n.steps.begin() + lo, n.steps.begin() + hi + 1);
    if (back) std::reverse(n.steps.begin(), n.steps.end());
    n.jump = 0;
    mark();
    g_anims.insert(g_anims.begin() + g_anim + 1, n);
    choose_anim(g_anim + 1);
    g_status = "nowa animacja \"" + name + "\": " + std::to_string(n.steps.size()) + " krokow";
}

/* the events of `src` into `dst` at the same place in time (the step whose start is nearest; equal lengths = the same steps) */
int copy_events(const AAnim& src, AAnim& dst, bool replace) {
    if (dst.steps.empty()) return 0;
    if (replace) for (AStep& s : dst.steps) s.ev.clear();
    double ts = 0, td = 0;
    for (const AStep& s : src.steps) ts += s.ms;
    for (const AStep& s : dst.steps) td += s.ms;
    int n = 0; double at = 0;
    for (const AStep& s : src.steps) {
        double t = ts > 0 ? at / ts : 0;
        at += s.ms;
        if (s.ev.empty()) continue;
        int best = 0; double bd = 1e9, d0 = 0;
        for (int j = 0; j < (int)dst.steps.size(); j++) {
            double d = std::fabs((td > 0 ? d0 / td : 0) - t);
            if (d < bd - 1e-9) { bd = d; best = j; }
            d0 += dst.steps[j].ms;
        }
        for (const AEv& e : s.ev) {
            bool dup = false;
            for (const AEv& x : dst.steps[best].ev) if (x.name == e.name && x.p == e.p && x.file == e.file) dup = true;
            if (!dup) { dst.steps[best].ev.push_back(e); n++; }
        }
    }
    return n;
}

const AFrame* frame_of(const AAnim& a, int d, int k) {
    size_t i = (size_t)a.first + (size_t)d * a.frames + k;
    return k >= 0 && k < a.frames && i < g_frames.size() ? &g_frames[i] : nullptr;
}

void tick() {
    AAnim* a = cur();
    float dt = ImGui::GetIO().DeltaTime * 1000.0f;
    if (g_flashT > 0) g_flashT -= dt;
    if (!a || a->steps.empty() || !g_play) return;
    g_clock += dt;
    for (int guard = 0; guard < 64 && g_clock >= std::max(1, a->steps[g_step].ms); guard++) {
        g_clock -= std::max(1, a->steps[g_step].ms);
        if (g_step + 1 < (int)a->steps.size()) g_step++;
        else if (a->loop) g_step = std::max(0, std::min(a->jump, (int)a->steps.size() - 1));
        else { g_clock = 0; g_play = false; break; }
        if (g_sndPreview && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) for (const AEv& e : a->steps[g_step].ev) if (!e.file.empty()) { sound_play(e.file); break; }
        if (!a->steps[g_step].ev.empty()) { g_flash = a->steps[g_step].ev[0].name; for (size_t e = 1; e < a->steps[g_step].ev.size(); e++) g_flash += ", " + a->steps[g_step].ev[e].name; g_flashT = 700; }
    }
}

/* the frame's picture into the box [p0, p0+size] at the zoom, its point at `at` */
void draw_frame(ImDrawList* dl, const AFrame& f, ImVec2 at, float z) {
    SDL_Texture* t = sheet_tex(f.a);
    if (!t) return;
    const Sheet& s = g_sheets[f.a];
    ImVec2 a(at.x - f.px * z, at.y - f.py * z);
    dl->AddImage((ImTextureID)(intptr_t)t, a, ImVec2(a.x + f.w * z, a.y + f.h * z),
                 ImVec2((float)f.x / s.w, (float)f.y / s.h), ImVec2((float)(f.x + f.w) / s.w, (float)(f.y + f.h) / s.h));
}

void checker(ImDrawList* dl, ImVec2 p0, ImVec2 size) {
    dl->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(52, 52, 58, 255));
    float c = 16;
    for (float y = 0; y < size.y; y += c)
        for (float x = ((int)(y / c) % 2) * c; x < size.x; x += c * 2)
            dl->AddRectFilled(ImVec2(p0.x + x, p0.y + y), ImVec2(p0.x + std::min(x + c, size.x), p0.y + std::min(y + c, size.y)), IM_COL32(62, 62, 70, 255));
}

/* ---------- sounds: zasoby/dzwieki/<name>[N].wav (N = variants, one at random) ---------- */
std::string g_sndDir;                       /* <project>/zasoby/dzwieki */
std::vector<std::string> g_sndFiles;        /* all .wav there, without .wav */
std::vector<std::string> g_sndNames;        /* the names without the variant number */
SDL_AudioDeviceID g_audio;
float g_audioLen;                           /* seconds of what plays now */
std::string g_audioName;                    /* the sound name (zasoby/dzwieki) that plays now, "" = a file from the picker */

std::string no_digits(std::string s) { while (!s.empty() && s.back() >= '0' && s.back() <= '9') s.pop_back(); return s; }
void sounds_scan() {
    g_sndFiles.clear(); g_sndNames.clear();
    size_t z = g_path.rfind("/zasoby/");
    g_sndDir = (z != std::string::npos ? g_path.substr(0, z + 7) : g_folder.substr(0, g_folder.size() - 1)) + "/dzwieki";
    if (DIR* d = opendir(g_sndDir.c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 4 && (n.compare(n.size() - 4, 4, ".wav") == 0 || n.compare(n.size() - 4, 4, ".WAV") == 0)) g_sndFiles.push_back(n.substr(0, n.size() - 4));
        }
        closedir(d);
    }
    std::sort(g_sndFiles.begin(), g_sndFiles.end());
    for (const std::string& f : g_sndFiles) { std::string b = no_digits(f); if (g_sndNames.empty() || g_sndNames.back() != b) g_sndNames.push_back(b); }
    g_sndNames.erase(std::unique(g_sndNames.begin(), g_sndNames.end()), g_sndNames.end());
}
void sound_stop() { if (g_audio) { SDL_CloseAudioDevice(g_audio); g_audio = 0; } }
bool play_file(const std::string& file);
/* one variant of the sound at random; false = no such file */
bool sound_play(const std::string& name) {
    std::vector<std::string> v;
    for (const std::string& f : g_sndFiles) if (no_digits(f) == name) v.push_back(f);
    if (v.empty()) { g_status = "nie ma dzwieku " + name + " w zasoby/dzwieki"; return false; }
    /* a long recording (FT walk = 16 s, the whole walk) is not restarted at every step: like in the game */
    if (g_audio && g_audioLen > 3 && g_audioName == name && SDL_GetQueuedAudioSize(g_audio) > 0) return true;
    bool ok = play_file(g_sndDir + "/" + v[rand() % v.size()] + ".wav");
    g_audioName = name;
    return ok;
}
/* a .wav anywhere on the disk */
bool play_file(const std::string& file) {
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { g_status = "brak dzwieku: " + std::string(SDL_GetError()); return false; }
    SDL_AudioSpec spec; Uint8* buf = nullptr; Uint32 len = 0;
    if (!SDL_LoadWAV(file.c_str(), &spec, &buf, &len)) { g_status = "nie czyta " + file; return false; }
    sound_stop();
    int bps = SDL_AUDIO_BITSIZE(spec.format) / 8 * std::max(1, (int)spec.channels);
    g_audioLen = spec.freq > 0 && bps > 0 ? (float)len / bps / spec.freq : 0;
    g_audioName.clear();
    g_audio = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
    if (g_audio) { SDL_QueueAudio(g_audio, buf, len); SDL_PauseAudioDevice(g_audio, 0); }
    SDL_FreeWAV(buf);
    return g_audio != 0;
}

/* ---------- "Wybierz dzwiek": any .wav from the disk (FT/dzwieki at the start) into zasoby/dzwieki of the project ---------- */
struct SndGroup { std::string base; std::vector<std::string> files; };    /* base = lowercase, without the variant number */
std::string g_brRoot, g_brDir, g_brShown;   /* the top the browser may go up to, the folder shown, the folder scanned */
std::vector<std::string> g_brDirs;
std::vector<SndGroup> g_brGroups;
char g_brFilter[64];
int g_brSel = -1;
float g_brLen;                              /* seconds of the chosen sound (the variant heard) */
bool g_brOpen;                              /* open the window in this frame (outside the PushID of the event row) */
int g_brAnim = -1, g_brStep = -1, g_brEv = -1;      /* the event that gets the sound */

bool a_is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
std::string lower(std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }
std::string parent(const std::string& p) { size_t k = p.find_last_of('/'); return k == std::string::npos || k == 0 ? p : p.substr(0, k); }

/* the top: the first folder above the file that has FT/dzwieki (the studio's folder), else the project */
void br_start() {
    std::string proj = parent(parent(g_sndDir));
    if (g_brRoot.empty()) {
        g_brRoot = proj;
        for (std::string d = parent(g_folder.substr(0, g_folder.size() - 1)); ; d = parent(d)) {
            if (a_is_dir(d + "/FT/dzwieki")) { g_brRoot = d; break; }
            if (parent(d) == d) break;
        }
    }
    if (g_brDir.empty() || g_brDir.compare(0, g_brRoot.size(), g_brRoot) != 0 || !a_is_dir(g_brDir)) {
        g_brDir = a_is_dir(g_brRoot + "/FT/dzwieki/game") ? g_brRoot + "/FT/dzwieki/game"
                : a_is_dir(g_brRoot + "/FT/dzwieki") ? g_brRoot + "/FT/dzwieki" : g_brRoot;
    }
    g_brShown.clear();
}
void br_scan() {
    if (g_brShown == g_brDir) return;
    g_brShown = g_brDir; g_brDirs.clear(); g_brGroups.clear(); g_brSel = -1;
    std::vector<std::string> wavs;
    if (DIR* d = opendir(g_brDir.c_str())) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            if (n.size() > 4 && lower(n.substr(n.size() - 4)) == ".wav") wavs.push_back(n);
            else if (a_is_dir(g_brDir + "/" + n)) g_brDirs.push_back(n);
        }
        closedir(d);
    }
    std::sort(g_brDirs.begin(), g_brDirs.end());
    std::sort(wavs.begin(), wavs.end(), [](const std::string& x, const std::string& y) { return lower(x) < lower(y); });
    for (const std::string& w : wavs) {
        std::string b = no_digits(lower(w.substr(0, w.size() - 4)));
        if (b.empty()) b = lower(w.substr(0, w.size() - 4));
        if (g_brGroups.empty() || g_brGroups.back().base != b) g_brGroups.push_back({ b, {} });
        g_brGroups.back().files.push_back(w);
    }
}
bool copy_bin(const std::string& from, const std::string& to) {
    FILE* in = fopen(from.c_str(), "rb");
    if (!in) return false;
    FILE* out = fopen(to.c_str(), "wb");
    if (!out) { fclose(in); return false; }
    char b[65536]; size_t n; bool ok = true;
    while ((n = fread(b, 1, sizeof b, in)) > 0) if (fwrite(b, 1, n, out) != n) ok = false;
    fclose(in);
    return fclose(out) == 0 && ok;
}
/* the variants into zasoby/dzwieki (lowercase names: the game asks for <base>.wav, <base>1.wav ...) */
bool br_take(const SndGroup& g) {
    if (lower(g_brDir) == lower(g_sndDir)) return true;
    for (size_t i = 1; i <= g_sndDir.size(); i++)
        if (i == g_sndDir.size() || g_sndDir[i] == '/') { std::string s = g_sndDir.substr(0, i); if (!a_is_dir(s)) AMKDIR(s.c_str()); }
    int n = 0;
    for (const std::string& f : g.files) n += copy_bin(g_brDir + "/" + f, g_sndDir + "/" + lower(f));
    if (n != (int)g.files.size()) { g_status = "nie skopiowal " + std::to_string((int)g.files.size() - n) + " plikow do " + g_sndDir; return false; }
    sounds_scan();
    g_status = "skopiowane " + std::to_string(n) + " wav (" + g.base + ") do zasoby/dzwieki";
    return true;
}
AEv* br_target() {
    if (g_brAnim < 0 || g_brAnim >= (int)g_anims.size()) return nullptr;
    AAnim& a = g_anims[g_brAnim];
    if (g_brStep < 0 || g_brStep >= (int)a.steps.size() || g_brEv < 0 || g_brEv >= (int)a.steps[g_brStep].ev.size()) return nullptr;
    return &a.steps[g_brStep].ev[g_brEv];
}
void ui_sound_picker(float fs) {
    if (g_brOpen) { g_brOpen = false; br_start(); ImGui::OpenPopup("Wybierz dzwiek###wybierz_dzwiek"); }
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(std::max(fs * 24, ds.x * 0.5f), ds.y * 0.75f), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImVec2(ds.x / 2, ds.y / 2), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal("Wybierz dzwiek###wybierz_dzwiek", nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
    br_scan();
    AEv* ev = br_target();
    float sp = ImGui::GetStyle().ItemSpacing.x;
    /* where: up, the project's sounds, FT */
    ImGui::BeginDisabled(g_brDir.size() <= g_brRoot.size());
    if (ImGui::Button("\xe2\x86\x91 W gore")) { g_brDir = parent(g_brDir); }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!a_is_dir(g_sndDir));
    if (ImGui::Button("Dzwieki projektu")) g_brDir = g_sndDir;
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", g_sndDir.c_str());
    if (a_is_dir(g_brRoot + "/FT/dzwieki")) { ImGui::SameLine(); if (ImGui::Button("FT")) g_brDir = g_brRoot + "/FT/dzwieki/game"; }
    ImGui::SameLine();
    std::string rel = g_brDir.size() > g_brRoot.size() ? g_brDir.substr(g_brRoot.size() + 1) : std::string(".");
    ImGui::TextDisabled("%s", rel.c_str());
    ImGui::SetNextItemWidth(-1);
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    ImGui::InputTextWithHint("##filtr", "filtr, np. door, attack, deathclaw", g_brFilter, sizeof g_brFilter);
    std::string flt = lower(g_brFilter);
    /* the list: folders, then the sounds with their number of variants */
    bool take = false;
    ImGui::BeginChild("dzwieki", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 2.2f), ImGuiChildFlags_Borders);
    std::string go;
    for (const std::string& d : g_brDirs)
        if (flt.empty() || lower(d).find(flt) != std::string::npos)
            if (ImGui::Selectable(("[" + d + "]").c_str())) go = g_brDir + "/" + d;
    int shown = 0;
    for (int i = 0; i < (int)g_brGroups.size(); i++) {
        const SndGroup& g = g_brGroups[i];
        if (!flt.empty() && g.base.find(flt) == std::string::npos) continue;
        shown++;
        std::string l = g.files.size() > 1 ? g.base + "   x" + std::to_string(g.files.size()) : g.base;
        if (ImGui::Selectable((l + "##g" + std::to_string(i)).c_str(), i == g_brSel, ImGuiSelectableFlags_AllowDoubleClick)) {
            g_brSel = i;
            play_file(g_brDir + "/" + g.files[rand() % g.files.size()]);
            g_brLen = g_audioLen;
            if (ImGui::IsMouseDoubleClicked(0)) take = true;
        }
        if (ImGui::IsItemHovered() && g.files.size() > 1) ImGui::SetTooltip("%d wariantow: gra losowy", (int)g.files.size());
    }
    if (g_brDirs.empty() && g_brGroups.empty()) ImGui::TextDisabled("pusty folder");
    else if (!g_brGroups.empty() && !shown) ImGui::TextDisabled("nic nie pasuje do filtra");
    ImGui::EndChild();
    if (!go.empty()) g_brDir = go;
    const SndGroup* sel = g_brSel >= 0 && g_brSel < (int)g_brGroups.size() ? &g_brGroups[g_brSel] : nullptr;
    ImGui::Text("Wybrany: %s%s%s", sel ? sel->base.c_str() : "-", sel ? ("  " + std::to_string((int)(g_brLen * 10) / 10) + "," + std::to_string((int)(g_brLen * 10) % 10) + " s").c_str() : "",
                ev ? ("   (zdarzenie \"" + ev->name + "\")").c_str() : "   (zdarzenie juz nie istnieje)");
    if (sel && g_brLen > 3) {
        ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "(!)");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Dlugie nagranie (np. caly chod FT), nie pojedynczy krok:\ngra raz na cala animacje i cichnie, gdy animacja sie zmieni.\nPodepnij je pod pierwszy krok, nie pod kazdy.");
    }
    float bw = (ImGui::GetContentRegionAvail().x - sp * 2) / 3;
    ImGui::BeginDisabled(!sel || !ev);
    if (ImGui::Button("Wybierz", ImVec2(bw, 0))) take = true;
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("kopiuje warianty do zasoby/dzwieki projektu (podwojny klik = to samo)");
    ImGui::SameLine();
    ImGui::BeginDisabled(!ev || ev->file.empty());
    if (ImGui::Button("Bez dzwieku", ImVec2(bw, 0)) && ev) { sound_stop(); mark(); ev->file.clear(); g_dirty = true; ImGui::CloseCurrentPopup(); }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Anuluj", ImVec2(bw, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { sound_stop(); ImGui::CloseCurrentPopup(); }
    if (take && sel && ev && br_take(*sel)) { sound_stop(); mark(); ev->file = sel->base; g_dirty = true; ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
}

/* ---------- the parts of the screen ---------- */
void ui_list(float fs) {
    float propsH = ImGui::GetFrameHeightWithSpacing() * 2 + ImGui::GetTextLineHeightWithSpacing() * 2;
    ImGui::BeginChild("anim_lista", ImVec2(0, std::max(fs * 4, ImGui::GetContentRegionAvail().y - propsH)), ImGuiChildFlags_Borders);
    for (int i = 0; i < (int)g_anims.size(); i++) {
        bool ev = false;
        for (const AStep& s : g_anims[i].steps) if (!s.ev.empty()) ev = true;
        std::string l = g_anims[i].name + (ev ? "  *" : "");
        if (ImGui::Selectable((l + "##" + std::to_string(i)).c_str(), i == g_anim)) choose_anim(i);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%d kier. x %d klatek, %d krokow%s", g_anims[i].dirs, g_anims[i].frames,
                                                      (int)g_anims[i].steps.size(), ev ? ", ma zdarzenia (*)" : "");
    }
    ImGui::EndChild();
    AAnim* a = cur();
    if (!a) return;
    char name[96]; snprintf(name, sizeof name, "%s", a->name.c_str());
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##nazwa", name, sizeof name)) { a->name = name; g_dirty = true; }
    if (ImGui::IsItemActivated()) mark();
    bool loop = a->loop;
    if (ImGui::Checkbox("Petla", &loop)) { mark(); a->loop = loop; }
    if (a->loop) {
        ImGui::SameLine();
        int j = a->jump + 1;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputInt("##skok", &j)) { mark(); a->jump = std::max(0, std::min(j - 1, (int)a->steps.size() - 1)); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("od ktorego kroku petla gra dalej");
    }
    int total = 0; for (const AStep& s : a->steps) total += s.ms;
    ImGui::TextDisabled("%dx%d kl., %.2f s", a->dirs, a->frames, total / 1000.0f);
}

void ui_preview(float fs, ImVec2 size) {
    AAnim* a = cur();
    float big = ImGui::GetFrameHeight();
    auto B = [&](const char* l, float w = 0) { bool r = ImGui::Button(l, ImVec2(w, big)); ImGui::SameLine(); return r; };
    if (B("|<")) { g_step = 0; g_clock = 0; }
    if (B("<")) { g_play = false; g_clock = 0; if (a && !a->steps.empty()) g_step = (g_step + (int)a->steps.size() - 1) % (int)a->steps.size(); }
    if (B(g_play ? "Pauza" : "Graj", fs * 4.5f)) { g_play = !g_play; if (g_play && a && !a->loop && g_step + 1 >= (int)a->steps.size()) { g_step = 0; g_clock = 0; } }
    if (B(">")) { g_play = false; g_clock = 0; if (a && !a->steps.empty()) g_step = (g_step + 1) % (int)a->steps.size(); }
    ImGui::NewLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("kier."); ImGui::SameLine();
    if (B("-##d") && a) g_dir = (g_dir + a->dirs - 1) % a->dirs;
    ImGui::Text("%d/%d", g_dir + 1, a ? a->dirs : 0); ImGui::SameLine();
    if (B("+##d") && a) g_dir = (g_dir + 1) % a->dirs;
    ImGui::TextDisabled(" zoom"); ImGui::SameLine();
    if (B("-##z")) g_zoom = std::max(1, g_zoom - 1);
    ImGui::Text("%dx", g_zoom); ImGui::SameLine();
    if (B("+##z")) g_zoom = std::min(8, g_zoom + 1);
    ImGui::NewLine();

    ImVec2 p0 = ImGui::GetCursorScreenPos(), box(size.x, std::max(50.0f, size.y - (ImGui::GetCursorScreenPos().y - ImGui::GetWindowPos().y)));
    ImGui::InvisibleButton("anim_podglad", box);
    if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0) g_zoom = std::max(1, std::min(8, g_zoom + (ImGui::GetIO().MouseWheel > 0 ? 1 : -1)));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p0, ImVec2(p0.x + box.x, p0.y + box.y), true);
    checker(dl, p0, box);
    ImVec2 at(std::floor(p0.x + box.x / 2), std::floor(p0.y + box.y * 0.72f));
    /* the ground: a diamond around the point (where the object stands) */
    float r = 24.0f * g_zoom;
    dl->AddQuad(ImVec2(at.x - r, at.y), ImVec2(at.x, at.y - r / 2), ImVec2(at.x + r, at.y), ImVec2(at.x, at.y + r / 2), IM_COL32(255, 255, 255, 40));
    if (a && !a->steps.empty())
        if (const AFrame* f = frame_of(*a, g_dir, a->steps[g_step].frame)) draw_frame(dl, *f, at, (float)g_zoom);
    ImU32 g = IM_COL32(60, 255, 120, 220);
    dl->AddLine(ImVec2(at.x - 10, at.y), ImVec2(at.x + 10, at.y), g, 1.5f);
    dl->AddLine(ImVec2(at.x, at.y - 10), ImVec2(at.x, at.y + 10), g, 1.5f);
    if (g_flashT > 0 && !g_flash.empty()) dl->AddText(ImVec2(p0.x + 10, p0.y + box.y - fs * 1.6f), IM_COL32(255, 170, 40, 255), g_flash.c_str());
    if (!a) dl->AddText(ImVec2(p0.x + 10, p0.y + 10), IM_COL32(200, 200, 200, 255), "Ten plik nie ma animacji (to obrazek).");
    dl->PopClipRect();
}

void ui_timeline(float fs, float h) {
    AAnim* a = cur();
    ImGui::BeginChild("anim_os", ImVec2(0, h), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    if (!a) { ImGui::EndChild(); return; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float pxPerMs = fs * 3.2f / 67.0f, th = h - fs * 3.2f;     /* a 67 ms step (15 per second) = 3.2 letters wide */
    for (int k = 0; k < (int)a->steps.size(); k++) {
        AStep& s = a->steps[k];
        float w = std::max(fs * 1.6f, s.ms * pxPerMs);
        ImGui::PushID(k);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        float grip = std::min(fs * 0.5f, w * 0.3f);
        if (ImGui::InvisibleButton("krok", ImVec2(w - grip, th + fs * 1.4f))) {
            if (ImGui::GetIO().KeyShift) { if (g_selA < 0) g_selA = g_step; g_selB = k; }   /* Shift = a range */
            else g_selA = g_selB = -1;
            g_step = k; g_clock = 0; g_play = false;
        }
        bool tip = ImGui::IsItemHovered();
        ImGui::SameLine(0, 0);
        ImGui::InvisibleButton("krawedz", ImVec2(grip, th + fs * 1.4f));      /* the right edge: drag = the step's time */
        bool edge = ImGui::IsItemHovered() || ImGui::IsItemActive();
        if (edge) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        if (ImGui::IsItemActivated()) { mark(); g_dragMs0 = (float)s.ms; g_step = k; g_play = false; }
        if (ImGui::IsItemActive()) {
            float v = g_dragMs0 + ImGui::GetMouseDragDelta(0, 0).x / pxPerMs;
            int snap = ImGui::GetIO().KeyShift ? 1 : 5;
            int ms = std::max(5, std::min(10000, (int)std::lround(v / snap) * snap));
            if (ms != s.ms) { s.ms = ms; g_dirty = true; }
            ImGui::SetTooltip("%d ms (Shift = co 1 ms)", s.ms);
        }
        if (tip) {
            std::string t = "krok " + std::to_string(k + 1) + ": klatka " + std::to_string(s.frame) + ", " + std::to_string(s.ms) + " ms";
            for (const AEv& e : s.ev) t += "\n" + e.name;
            ImGui::SetTooltip("%s", t.c_str());
        }
        bool sel = k == g_step;
        int lo, hi; sel_range(&lo, &hi);
        bool inRange = g_selA >= 0 && k >= lo && k <= hi;
        ImVec2 b0(p0.x, p0.y + fs * 1.4f), b1(p0.x + w - 2, p0.y + fs * 1.4f + th);
        dl->AddRectFilled(b0, b1, sel ? IM_COL32(70, 90, 140, 255) : inRange ? IM_COL32(55, 70, 105, 255) : IM_COL32(40, 42, 50, 255), 3);
        if (edge) dl->AddRectFilled(ImVec2(b1.x - 3, b0.y), ImVec2(b1.x + 1, b1.y), IM_COL32(255, 200, 80, 255));
        if (const AFrame* f = frame_of(*a, g_dir, s.frame)) {      /* the frame, fitted into the box */
            float z = std::min((w - 6) / std::max(1, f->w), (th - fs * 1.3f) / std::max(1, f->h));
            z = std::min(z, 1.0f);
            dl->PushClipRect(b0, b1, true);
            draw_frame(dl, *f, ImVec2(b0.x + (w - 2) / 2 - (f->w / 2.0f - f->px) * z, b0.y + 3 + f->py * z), z);
            dl->PopClipRect();
        }
        char lab[32]; snprintf(lab, sizeof lab, "%d %dms", s.frame, s.ms);
        dl->AddText(ImVec2(b0.x + 3, b1.y - fs * 1.15f), IM_COL32(210, 210, 220, 255), lab);
        if (sel) dl->AddRect(b0, b1, IM_COL32(140, 180, 255, 255), 3, 0, 2);
        if (a->loop && k == a->jump) dl->AddText(ImVec2(b0.x + 2, b0.y + 1), IM_COL32(120, 200, 255, 255), "od");
        if (!s.ev.empty()) {                                       /* the events: an orange mark with the first name */
            dl->AddTriangleFilled(ImVec2(p0.x + 2, p0.y + fs * 0.2f), ImVec2(p0.x + 2 + fs * 0.9f, p0.y + fs * 0.2f),
                                  ImVec2(p0.x + 2 + fs * 0.45f, p0.y + fs * 1.1f), IM_COL32(255, 160, 30, 255));
            std::string n = s.ev[0].name + (s.ev.size() > 1 ? " +" + std::to_string(s.ev.size() - 1) : "");
            dl->PushClipRect(ImVec2(p0.x + fs, p0.y), ImVec2(p0.x + w - 2, p0.y + fs * 1.4f), true);
            dl->AddText(ImVec2(p0.x + fs * 1.1f, p0.y + fs * 0.1f), IM_COL32(255, 180, 70, 255), n.c_str());
            dl->PopClipRect();
        }
        if (g_play && k == g_step && s.ms > 0)                        /* where the playing is inside the step */
            dl->AddLine(ImVec2(b0.x + (w - 2) * std::min(1.0f, g_clock / s.ms), b0.y), ImVec2(b0.x + (w - 2) * std::min(1.0f, g_clock / s.ms), b1.y), IM_COL32(255, 255, 255, 200), 2);
        ImGui::PopID();
        ImGui::SameLine(0, 0);
    }
    ImGui::NewLine();
    ImGui::EndChild();
}

void ui_step(float fs) {
    AAnim* a = cur();
    if (!a || a->steps.empty()) { ImGui::TextDisabled("Brak krokow."); return; }
    AStep& s = a->steps[g_step];
    ImGui::Text("Krok %d / %d", g_step + 1, (int)a->steps.size());
    ImGui::Separator();
    int fr = s.frame;
    ImGui::TextDisabled("Klatka (0-%d)", a->frames - 1);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderInt("##klatka", &fr, 0, a->frames - 1)) s.frame = fr, g_dirty = true;
    if (ImGui::IsItemActivated()) mark();
    int ms = s.ms;
    ImGui::TextDisabled("Czas (ms)");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputInt("##czas", &ms, 10, 100)) { if (!ImGui::IsItemActive()) mark(); s.ms = std::max(1, std::min(ms, 10000)); g_dirty = true; }
    if (ImGui::IsItemActivated()) mark();
    float hw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    if (ImGui::Button("Ten czas wszystkim", ImVec2(-1, 0))) { mark(); for (AStep& t : a->steps) t.ms = s.ms; }

    ImGui::Spacing(); ImGui::TextDisabled("Kroki");
    if (ImGui::Button("\xe2\x86\x90 Przesun", ImVec2(hw, 0)) && g_step > 0) { mark(); std::swap(a->steps[g_step], a->steps[g_step - 1]); g_step--; }
    ImGui::SameLine();
    if (ImGui::Button("Przesun \xe2\x86\x92", ImVec2(hw, 0)) && g_step + 1 < (int)a->steps.size()) { mark(); std::swap(a->steps[g_step], a->steps[g_step + 1]); g_step++; }
    if (ImGui::Button("Powiel", ImVec2(hw, 0))) { mark(); AStep c = a->steps[g_step]; a->steps.insert(a->steps.begin() + g_step + 1, c); g_step++; }
    ImGui::SameLine();
    ImGui::BeginDisabled(a->steps.size() < 2);
    if (ImGui::Button("Usun krok", ImVec2(hw, 0))) {
        mark(); a->steps.erase(a->steps.begin() + g_step); g_selA = g_selB = -1;
        if (a->jump >= (int)a->steps.size()) a->jump = 0;
        clamp_sel();
    }
    ImGui::EndDisabled();
    AStep& t = a->steps[g_step];

    ImGui::Spacing(); ImGui::TextDisabled("Zdarzenia przy tym kroku");
    int del = -1;
    for (int e = 0; e < (int)t.ev.size(); e++) {
        ImGui::PushID(e);
        char n[64]; snprintf(n, sizeof n, "%s", t.ev[e].name.c_str());
        ImGui::SetNextItemWidth(-fs * 2);
        if (ImGui::InputText("##ev", n, sizeof n)) { t.ev[e].name = n; g_dirty = true; }
        if (ImGui::IsItemActivated()) mark();
        ImGui::SameLine();
        if (ImGui::Button("x", ImVec2(-1, 0))) del = e;
        std::string ps;
        for (size_t q = 0; q < t.ev[e].p.size(); q++) ps += (q ? ", " : "") + std::to_string(t.ev[e].p[q]);
        char pb[96]; snprintf(pb, sizeof pb, "%s", ps.c_str());
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##p", "parametry: 1, 2, 3", pb, sizeof pb)) {
            t.ev[e].p.clear();
            for (const char* c = pb; *c;) { char* end; long v = strtol(c, &end, 10); if (end == c) { c++; continue; } t.ev[e].p.push_back((int)v); c = end; }
            g_dirty = true;
        }
        if (ImGui::IsItemActivated()) mark();
        bool pick = false;
        if (t.ev[e].name == "dzwiek" || !t.ev[e].file.empty()) {      /* the sound: a name from zasoby/dzwieki + listen */
            ImGui::SetNextItemWidth(-fs * 4.2f);
            if (ImGui::BeginCombo("##plik", t.ev[e].file.empty() ? "(bez pliku)" : t.ev[e].file.c_str())) {
                if (ImGui::Selectable("(bez pliku)", t.ev[e].file.empty())) { mark(); t.ev[e].file.clear(); }
                for (const std::string& n : g_sndNames)
                    if (ImGui::Selectable(n.c_str(), n == t.ev[e].file)) { mark(); t.ev[e].file = n; sound_play(n); }
                if (g_sndNames.empty()) ImGui::TextDisabled("pusto: %s", g_sndDir.c_str());
                ImGui::Separator();
                if (ImGui::Selectable("Inny dzwiek z dysku...")) pick = true;
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button("...##szukaj", ImVec2(fs * 2.2f - ImGui::GetStyle().ItemSpacing.x, 0))) pick = true;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Wybierz dzwiek: dowolny .wav z dysku (FT/dzwieki), kopiowany do zasoby/dzwieki");
            ImGui::SameLine();
            ImGui::BeginDisabled(t.ev[e].file.empty());
            if (ImGui::Button(">##graj", ImVec2(-1, 0))) sound_play(t.ev[e].file);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("odsluchaj (losowy wariant)");
        } else {
            if (ImGui::SmallButton("+ dzwiek")) pick = true;          /* any event (krok L/P too) can carry a sound */
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("podepnij dzwiek pod to zdarzenie");
        }
        if (pick) { g_brOpen = true; g_brAnim = g_anim; g_brStep = g_step; g_brEv = e; }
        ImGui::PopID();
    }
    ui_sound_picker(fs);
    if (del >= 0) { mark(); t.ev.erase(t.ev.begin() + del); }
    ImGui::SetNextItemWidth(-fs * 4.5f);
    if (ImGui::BeginCombo("##nowe", g_newEv)) {
        for (const char* k : KNOWN) if (ImGui::Selectable(k, !strcmp(k, g_newEv))) snprintf(g_newEv, sizeof g_newEv, "%s", k);
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Dodaj", ImVec2(-1, 0)) && g_newEv[0]) { mark(); t.ev.push_back({ g_newEv, {}, "" }); }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("klawisz E: to samo przy dowolnym kroku linii czasu");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##wlasne", "albo wpisz wlasna nazwe", g_newEv, sizeof g_newEv);

    /* a new animation from the chosen steps */
    int lo, hi; sel_range(&lo, &hi);
    ImGui::Spacing(); ImGui::Separator();
    ImGui::TextDisabled("Nowa animacja z krokow %d-%d", lo + 1, hi + 1);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Shift + klik na linii czasu zaznacza zakres krokow");
    if (!g_newName[0]) snprintf(g_newName, sizeof g_newName, "%s2", a->name.c_str());
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##nowa", "nazwa", g_newName, sizeof g_newName);
    ImGui::Checkbox("wspak", &g_newBack);
    ImGui::SameLine();
    if (ImGui::Button("Utworz", ImVec2(-1, 0)) && g_newName[0]) { new_from_steps(lo, hi, g_newBack, g_newName); g_newName[0] = 0; return; }   /* `a` moved */

    /* the events of this animation into others */
    ImGui::Spacing(); ImGui::Separator();
    if (ImGui::Button("Kopiuj zdarzenia do...", ImVec2(-1, 0))) { g_copyTo.assign(g_anims.size(), false); ImGui::OpenPopup("Kopiuj zdarzenia###kopiuj_zdarzenia"); }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("zdarzenia tej animacji trafiaja w to samo miejsce czasu innych animacji");
    ImGui::SetNextWindowSize(ImVec2(fs * 18, fs * 20), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Kopiuj zdarzenia###kopiuj_zdarzenia", nullptr, ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::Text("Zdarzenia z: %s", a->name.c_str());
        float bw = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
        if (ImGui::Button("Wszystkie", ImVec2(bw, 0))) for (size_t i = 0; i < g_copyTo.size(); i++) g_copyTo[i] = (int)i != g_anim;
        ImGui::SameLine();
        if (ImGui::Button("Zadna", ImVec2(bw, 0))) g_copyTo.assign(g_anims.size(), false);
        ImGui::BeginChild("cel", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 2.2f), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)g_anims.size() && i < (int)g_copyTo.size(); i++) {
            if (i == g_anim) continue;
            bool v = g_copyTo[i];
            if (ImGui::Checkbox((g_anims[i].name + "##c" + std::to_string(i)).c_str(), &v)) g_copyTo[i] = v;
        }
        ImGui::EndChild();
        ImGui::Checkbox("zastap ich zdarzenia", &g_copyReplace);
        int cnt = 0; for (bool b : g_copyTo) cnt += b;
        ImGui::BeginDisabled(cnt == 0);
        if (ImGui::Button("Kopiuj", ImVec2(bw, 0))) {
            mark();
            int n = 0;
            AAnim src = g_anims[g_anim];
            for (int i = 0; i < (int)g_anims.size() && i < (int)g_copyTo.size(); i++) if (g_copyTo[i] && i != g_anim) n += copy_events(src, g_anims[i], g_copyReplace);
            g_status = "skopiowane " + std::to_string(n) + " zdarzen do " + std::to_string(cnt) + " animacji";
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Anuluj", ImVec2(bw, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

} // namespace

bool anim_edit_active() { return g_on; }

bool anim_edit_open(SDL_Renderer* ren, const std::string& path, std::string* why) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { *why = "nie otwiera " + path; return false; }
    std::string text; char b[65536]; size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) text.append(b, n);
    fclose(f);
    JVal root;
    if (!json_parse(text, root) || root.t != 4) { *why = "to nie jest plik JSON z obiektem: " + path; return false; }
    const JVal* ram = root.get("Ramki");
    const JVal* ark = root.get("Arkusze");
    if (!ram || !ark) { *why = "to nie jest zasob (brak \"Ramki\" / \"Arkusze\"): " + path; return false; }
    free_sheets();
    g_ren = ren; g_root = root; g_path = path;
    size_t k = path.find_last_of('/');
    g_folder = k == std::string::npos ? "" : path.substr(0, k + 1);
    for (const JVal& s : ark->a) { Sheet sh; sh.file = s.s; g_sheets.push_back(sh); }
    g_frames.clear();
    for (const JVal& r : ram->a) {
        AFrame fr; fr.a = ival(&r, "A", 0); fr.x = ival(&r, "X", 0); fr.y = ival(&r, "Y", 0); fr.w = ival(&r, "W", 0); fr.h = ival(&r, "H", 0);
        fr.px = ival(&r, "PX", fr.w / 2); fr.py = ival(&r, "PY", fr.h); g_frames.push_back(fr);
    }
    if (!parse_anims(root.get("Animacje"))) { *why = "\"Animacje\" to nie lista"; return false; }
    g_undo.clear(); g_redo.clear(); g_dirty = false; g_status.clear();
    sounds_scan();
    g_anim = 0; g_dir = 0; g_step = 0; g_clock = 0; g_play = true;
    for (int i = 0; i < (int)g_anims.size(); i++) if (g_anims[i].name == "StandWalk" || g_anims[i].name == "Walk") { g_anim = i; break; }
    clamp_sel();
    g_on = true;
    return true;
}

bool anim_edit_ui() {
    if (!g_on) return false;
    if (!ImGui::IsAnyItemActive()) g_pre = g_anims;
    static bool wasPlay; static int wasAnim;
    if ((wasPlay && !g_play) || wasAnim != g_anim) sound_stop();         /* pause / another animation: the sound stops too */
    wasPlay = g_play; wasAnim = g_anim;
    tick();
    float fs = ImGui::GetFontSize(), sp = ImGui::GetStyle().ItemSpacing.x, big = ImGui::GetFrameHeight() * 1.3f;
    bool open = true;
    /* the top: back, the file, save */
    if (ImGui::Button("\xe2\x86\x90 Zasoby", ImVec2(0, big))) {
        if (g_dirty && !ImGui::GetIO().KeyShift) g_status = "Niezapisane zmiany: Zapisz albo Shift + klik = wyjdz bez zapisu";
        else open = false;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!g_dirty);
    if (ImGui::Button(g_dirty ? "Zapisz *" : "Zapisz", ImVec2(fs * 6, big))) save();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(g_undo.empty());
    if (ImGui::Button("Cofnij", ImVec2(0, big))) undo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(g_redo.empty());
    if (ImGui::Button("Ponow", ImVec2(0, big))) redo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s  %s", g_path.substr(g_path.find_last_of('/') + 1).c_str(), g_status.c_str());
    ImGuiIO& io = ImGui::GetIO();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) save();
    if (!io.WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) undo();
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) redo();
        if (ImGui::IsKeyPressed(ImGuiKey_Space)) g_play = !g_play;
        AAnim* a = cur();
        if (a && !a->steps.empty() && ImGui::IsKeyPressed(ImGuiKey_E) && g_newEv[0]) {      /* E = the chosen event onto this step */
            mark(); a->steps[g_step].ev.push_back({ g_newEv, {}, "" }); g_play = false;
            g_status = std::string("dodane \"") + g_newEv + "\" do kroku " + std::to_string(g_step + 1);
        }
        if (a && !a->steps.empty()) {
            if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) { g_play = false; g_clock = 0; g_step = (g_step + (int)a->steps.size() - 1) % (int)a->steps.size(); }
            if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) { g_play = false; g_clock = 0; g_step = (g_step + 1) % (int)a->steps.size(); }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && g_anim > 0) choose_anim(g_anim - 1);
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && g_anim + 1 < (int)g_anims.size()) choose_anim(g_anim + 1);
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    static float listW = 0, stepW = 0;                  /* dragged by the bars between the columns */
    if (listW == 0) { listW = std::max(fs * 9, avail.x * 0.2f); stepW = std::max(fs * 12, avail.x * 0.25f); }
    float lineH = std::max(fs * 6.0f, avail.y * 0.28f);
    float topH = avail.y - lineH - ImGui::GetStyle().ItemSpacing.y;
    ImGui::BeginChild("anim_lewa", ImVec2(listW, topH), ImGuiChildFlags_Borders);
    ui_list(fs);
    ImGui::EndChild();
    ui_splitter("##dziel_lewa", &listW, 1, topH, fs * 6, avail.x - stepW - fs * 10);
    float midW = avail.x - listW - stepW - sp * 2;
    ImGui::BeginChild("anim_srodek", ImVec2(midW, topH));
    ui_preview(fs, ImVec2(midW, topH));
    ImGui::EndChild();
    ui_splitter("##dziel_prawa", &stepW, -1, topH, fs * 8, avail.x - listW - fs * 10);
    ImGui::BeginChild("anim_prawa", ImVec2(stepW, topH), ImGuiChildFlags_Borders);
    ui_step(fs);
    ImGui::EndChild();
    ui_timeline(fs, lineH);
    if (!open) { g_on = false; free_sheets(); sound_stop(); }
    return open;
}
