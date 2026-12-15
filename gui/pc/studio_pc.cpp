/* MiniSharpNX Studio PC (PLAN-STUDIO.md, krok 0): nowe Studio tylko na PC, układ paneli jak w Unity.
 *   studio_pc [folder]     projekty z folderu (domyślnie build/studio_home)
 * Ekran startowy: Nowy projekt / lista projektów (Edytuj, Graj). Okno projektu: Hierarchia (lewo), Scena (środek),
 * Inspektor (prawo), na dole Zasoby projektu / Biblioteka / Konsola; przegrody przeciąga mysz, układ zapisany
 * w <folder>/studio_pc.cfg. Graj uruchamia Program.cs projektu (jak Run starego Studia) z obrazem gry w panelu
 * Scena. Moduły gry (studio_game.cpp: Gfx, studio_gui.cpp: Gui) są te same co w starym Studiu.
 * Krok 1: dół = Zasoby projektu i Biblioteka (pc_assets.cpp), zaznaczony zasób w Inspektorze.
 * Krok 2: „Eksportuj grę” (pc_export.cpp: paczka .zip + FTP na konsolę); gra chodzi przez gui/game_run.cpp.
 * Krok 3: Scena = edytor map (studio_map.cpp, map_pc_*): Hierarchia = sceny projektu + obiekty otwartej sceny,
 * Inspektor = zaznaczony obiekt / kafel w ręce / scena, pasek narzędzi nad sceną; ▶ Graj = otwarta scena od jej
 * startu, Graj stąd = gracz w klikniętym miejscu (start.json gry pisany na czas gry i potem przywracany);
 * niezapisana scena = pytanie przed Graj / zmianą sceny / zamknięciem. Widok gry: Maksymalizuj, Dopasuj / 1:1, F11.
 * Do zrzutów: MS_STUDIO_PC_PROJECT=<nazwa> otwiera projekt, MS_STUDIO_PC_PLAY=1 od razu Graj,
 * MS_STUDIO_PC_PLAY=tu:x,y,z = Graj stąd, MS_STUDIO_MAP_SEL=1 zaznacza obiekt najbliżej środka sceny,
 * MS_STUDIO_PC_TAB=biblioteka|konsola wybiera zakładkę dołu,
 * MS_STUDIO_SHOT=<plik.bmp> zapisuje okno po MS_STUDIO_PC_FRAMES klatkach (domyślnie 90) i kończy. */
#define SDL_MAIN_HANDLED                /* main() jest nasze, bez SDL2main */
#include <SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include "imgui_internal.h"
#include "studio_game.h"
#include "studio_gui.h"
#include "splitter.h"
#include "pc_assets.h"
#include "pc_export.h"
#include "pc_remote.h"
#include "game_run.h"
#include "studio_map.h"
#include "pc_open.h"
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif
extern "C" {
#ifdef _WIN32                           /* bez windows.h (makra min/max): tylko to, czego trzeba do DPI */
extern "C" __declspec(dllimport) void* __stdcall LoadLibraryA(const char*);
extern "C" __declspec(dllimport) void* __stdcall GetProcAddress(void*, const char*);
#endif
#include "ms.h"
#include "lib.h"
#include "modules.h"
#include "gfx.h"
#include "audio.h"
#include "project.h"
}

/* czcionka wbudowana w program (FONT_FILE: pełna ścieżka z Makefile) */
#define STR_(x) #x
#define STR(x) STR_(x)
#ifdef _WIN32
#define RODATA ".section .rdata,\"dr\"\n"
#else
#define RODATA ".section .rodata\n"
#endif
__asm__(RODATA ".global pc_font_ttf\n.balign 16\npc_font_ttf:\n.incbin \"" STR(FONT_FILE) "\"\n"
        ".global pc_font_ttf_end\npc_font_ttf_end:\n.byte 0\n.text\n");
extern "C" const unsigned char pc_font_ttf[], pc_font_ttf_end[];

namespace {

std::string g_home;                     /* folder projektów (build/studio_home) */
ImFont* g_font;                         /* panele */
ImFont* g_fontBig;                      /* ekran startowy, tytuły */

/* ---------- pliki ---------- */
bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool is_file(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && !S_ISDIR(st.st_mode); }
long file_size(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 ? (long)st.st_size : 0; }
std::string read_file(const std::string& p, bool* ok = nullptr) {
    std::string s;
    FILE* f = fopen(p.c_str(), "rb");
    if (ok) *ok = f != nullptr;
    if (!f) return s;
    char buf[8192]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    fclose(f);
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) s.erase(0, 3);
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}
bool write_file(const std::string& p, const std::string& s) {
    FILE* f = fopen(p.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
    return fclose(f) == 0 && ok;
}
std::vector<std::string> list_dir(const std::string& dir, bool dirs) {
    std::vector<std::string> v;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n == "." || n == "..") continue;
            if (is_dir(dir + "/" + n) == dirs) v.push_back(n);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end(), [](const std::string& a, const std::string& b) {
        std::string x = a, y = b;
        for (auto& c : x) c = (char)tolower((unsigned char)c);
        for (auto& c : y) c = (char)tolower((unsigned char)c);
        return x < y;
    });
    return v;
}
std::string size_text(long b) {
    char t[32];
    if (b < 1024) snprintf(t, sizeof t, "%ld B", b);
    else if (b < 1024 * 1024) snprintf(t, sizeof t, "%.1f KB", b / 1024.0);
    else snprintf(t, sizeof t, "%.1f MB", b / 1048576.0);
    return t;
}

/* ---------- konsola (wyjście programu) ---------- */
std::string g_out;
bool g_outScroll;
void out_write(const char* s) {
    g_out += s;
    if (g_out.size() > 256 * 1024) g_out.erase(0, g_out.size() - 192 * 1024);
    g_outScroll = true;
    fputs(s, stdout); fflush(stdout);
}

/* ---------- ustawienia: układ paneli i ostatni projekt (<home>/studio_pc.cfg) ---------- */
float g_leftW = 260, g_rightW = 320, g_bottomH = 240;
std::string g_lastProject;
bool g_maximize;                        /* gra przy Graj na całe okno Studia (zapamiętane) */
bool g_oneToOne;                        /* skala gry 1:1 (piksel w piksel 1280x720), inaczej Dopasuj */
bool g_winMax = true;                   /* okno Studia zmaksymalizowane (zapamiętane przy wyjściu) */
float g_uiScaleCfg;                     /* skala interfejsu z studio_pc.cfg: 0 = Auto (wg DPI ekranu) */
float g_uiScale = 1;                    /* skala w użyciu; szerokości paneli w cfg są bez niej */
float g_uiScaleWant = -1;               /* zmiana z menu: wykonana przed następną klatką (nowe czcionki) */
std::string cfg_path() { return g_home + "/studio_pc.cfg"; }
void load_settings() {
    bool ok;
    std::string s = read_file(cfg_path(), &ok);
    size_t p = 0;
    while (ok && p < s.size()) {
        size_t e = s.find('\n', p);
        std::string l = s.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? s.size() : e + 1;
        size_t eq = l.find('=');
        if (eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        float f = (float)atof(v.c_str());
        if (k == "uklad.lewy" && f >= 120) g_leftW = f;
        if (k == "uklad.prawy" && f >= 120) g_rightW = f;
        if (k == "uklad.dol" && f >= 80) g_bottomH = f;
        if (k == "okno.maks") g_winMax = v == "1";
        if (k == "ui.skala") g_uiScaleCfg = v == "auto" ? 0 : std::max(0.5f, std::min(4.0f, f / 100));
        if (k == "projekt") g_lastProject = v;
        if (k == "graj.maks") g_maximize = v == "1";
        if (k == "graj.skala") g_oneToOne = v == "1:1";
    }
}
void save_settings() {
    char t[640], sk[16];
    if (g_uiScaleCfg > 0) snprintf(sk, sizeof sk, "%.0f", g_uiScaleCfg * 100); else snprintf(sk, sizeof sk, "auto");
    snprintf(t, sizeof t, "uklad.lewy=%.0f\nuklad.prawy=%.0f\nuklad.dol=%.0f\nprojekt=%s\ngraj.maks=%d\ngraj.skala=%s\nui.skala=%s\nokno.maks=%d\n",
             g_leftW / g_uiScale, g_rightW / g_uiScale, g_bottomH / g_uiScale, g_lastProject.c_str(), g_maximize ? 1 : 0,
             g_oneToOne ? "1:1" : "dopasuj", sk, g_winMax ? 1 : 0);
    write_file(cfg_path(), t);
}

/* ---------- projekty: foldery <home>/<Nazwa> z Program.cs ---------- */
std::vector<std::string> g_projects;
void scan_projects() {
    g_projects.clear();
    for (auto& n : list_dir(g_home, true))
        if (is_file(g_home + "/" + n + "/Program.cs")) g_projects.push_back(n);
}

std::string g_project;                  /* otwarty projekt (nazwa), "" = ekran startowy */
std::string g_projDir;
std::vector<std::string> g_scenes;      /* na razie: mapy/<m> projektu (krok 5: sceny/<nazwa>.json) */
std::string g_startScene;               /* mapa ze start.json */
enum { SEL_NONE, SEL_PROJECT, SEL_SCENE, SEL_ASSET, SEL_OBJECT };   /* SEL_OBJECT: obiekt sceny (albo sama scena) */
int g_selKind = SEL_NONE;
std::string g_sel;                      /* scena (nazwa); zasób zaznacza pc_assets */

void open_project(const std::string& name) {
    g_project = name;
    g_projDir = g_home + "/" + name;
    pc_assets_open_project(g_projDir);
    pc_remote_set_project(g_projDir);
    g_scenes = is_dir(g_projDir + "/mapy") ? list_dir(g_projDir + "/mapy", true) : std::vector<std::string>();
    g_startScene.clear();
    std::string st = read_file(g_projDir + "/start.json");
    size_t m = st.find("mapy/");
    if (m != std::string::npos) { size_t e = st.find('/', m + 5); if (e != std::string::npos) g_startScene = st.substr(m + 5, e - m - 5); }
    g_selKind = SEL_PROJECT; g_sel.clear();
    g_lastProject = name;
    save_settings();
    /* start.json zostawiony przez Graj (Studio zamknięte w czasie gry): wraca */
    std::string bak = g_projDir + "/start.json.graj.bak";
    if (is_file(bak)) { remove((g_projDir + "/start.json").c_str()); rename(bak.c_str(), (g_projDir + "/start.json").c_str()); }
    /* otwarta scena: startowa, inaczej pierwsza */
    std::string sc = !g_startScene.empty() && is_dir(g_projDir + "/mapy/" + g_startScene) ? g_startScene : g_scenes.empty() ? "" : g_scenes[0];
    map_pc_open(sc.empty() ? "" : g_projDir + "/mapy/" + sc, g_home);
}
std::string open_scene_name() {
    std::string d = map_pc_dir();
    return d.empty() ? "" : d.substr(d.find_last_of('/') + 1);
}

/* ---------- uruchamianie gry: gui/game_run.cpp (wspólne z odtwarzaczem na konsoli) ---------- */
char g_input[512];
bool g_focusInput, g_showConsole, g_showLibrary, g_showSwitch;
bool g_playOnly;                        /* „Graj” z ekranu startowego: gra na całe okno, Stop wraca do startu */

int stop_pressed() { SDL_PumpEvents(); return SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_ESCAPE]; }
bool running() { return gr_running(); }
void on_wait() { g_focusInput = true; g_showConsole = true; }
void on_error() { g_showConsole = true; }

void play(const std::string& dir) {
    if (running()) return;
    g_out.clear();
    pc_export_play_begin(dir);
    gr_play(dir);
}
/* gra w prostokącie (panel Scena albo całe okno); jej okna Gui.* nad obrazem – po zamknięciu okna Studia */
void game_in_rect(ImDrawList* dl, ImVec2 p, ImVec2 sz) { gr_render(dl, p.x, p.y, sz.x, sz.y, g_font); }
void game_stop() { out_write("\n(zatrzymano)\n"); gr_stop(); }

/* ▶ Graj / Graj stąd ze sceny: gra czyta start.json (jaka mapa, gdzie gracz) – Studio pisze go na czas gry
   (map_pc_play_prepare), a po Stop przywraca poprzedni (kopia w start.json.graj.bak, gdyby Studio padło w trakcie) */
bool g_restoreStart;
void restore_start() {
    if (!g_restoreStart) return;
    g_restoreStart = false;
    std::string sj = g_projDir + "/start.json", bak = sj + ".graj.bak";
    remove(sj.c_str());
    if (is_file(bak)) rename(bak.c_str(), sj.c_str());
}
void play_scene(const float* here) {
    if (running()) return;
    if (map_pc_loaded()) {
        std::string sj = g_projDir + "/start.json", bak = sj + ".graj.bak";
        remove(bak.c_str());
        if (is_file(sj)) {
            bool ok; std::string old;
            if (FILE* f = fopen(sj.c_str(), "rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) old.append(b, n); fclose(f); ok = true; }
            else ok = false;
            if (!ok || !write_file(bak, old)) { out_write("nie umiem zrobić kopii start.json - gram bez zmiany startu\n"); play(g_projDir); return; }
        }
        g_restoreStart = true;
        map_pc_play_prepare(here);
    }
    play(g_projDir);
    if (here && running()) {
        char t[128]; snprintf(t, sizeof t, "Graj stąd: gracz w X %g  Y %g  Z %g\n", here[0], here[1], here[2]);
        out_write(t);
    }
    if (!running()) restore_start();
}

/* niezapisana scena: pytanie przed Graj / inną sceną / zamknięciem (nic nie zapisuje się samo) */
enum { ACT_NONE, ACT_PLAY, ACT_PLAY_HERE, ACT_OPEN_SCENE, ACT_CLOSE, ACT_QUIT };
int g_ask;
float g_askPt[3];
std::string g_askScene;
bool g_quitNow;
void close_project() { map_pc_close(); g_project.clear(); scan_projects(); }
void do_action(int a) {
    if (a == ACT_PLAY) play_scene(nullptr);
    if (a == ACT_PLAY_HERE) play_scene(g_askPt);
    if (a == ACT_OPEN_SCENE) { map_pc_open(g_projDir + "/mapy/" + g_askScene, g_home); g_selKind = SEL_OBJECT; }
    if (a == ACT_CLOSE) close_project();
    if (a == ACT_QUIT) g_quitNow = true;
}
void request(int a, const float* pt = nullptr, const std::string& scene = "") {
    if (pt) memcpy(g_askPt, pt, sizeof g_askPt);
    g_askScene = scene;
    if (map_pc_dirty()) g_ask = a; else do_action(a);
}
void ask_ui() {
    if (!g_ask) return;
    if (!ImGui::IsPopupOpen("Niezapisane zmiany")) ImGui::OpenPopup("Niezapisane zmiany");
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Niezapisane zmiany", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        bool play = g_ask == ACT_PLAY || g_ask == ACT_PLAY_HERE;
        ImGui::Text("Scena %s ma niezapisane zmiany.", open_scene_name().c_str());
        if (play) ImGui::TextDisabled("Gra czyta scenę z pliku: bez zapisu zagrasz w wersję z dysku (zmiany zostają w edytorze).");
        ImGui::Spacing();
        int a = g_ask;
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.45f, 0.22f, 1));
        bool save = ImGui::Button(play ? "Zapisz i graj" : "Zapisz", ImVec2(220, 0));
        ImGui::PopStyleColor();
        ImGui::SameLine();
        bool skip = ImGui::Button(play ? "Graj bez zapisu" : "Odrzuć zmiany", ImVec2(220, 0));
        ImGui::SameLine();
        bool cancel = ImGui::Button("Anuluj", ImVec2(140, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
        if (save) {
            if (map_pc_save()) { g_ask = 0; ImGui::CloseCurrentPopup(); do_action(a); }
            else out_write(("nie zapisano: " + map_pc_status() + "\n").c_str());
        }
        if (skip) { g_ask = 0; ImGui::CloseCurrentPopup(); do_action(a); }
        if (cancel) { g_ask = 0; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
}

/* obraz gry: Dopasuj (cały prostokąt) albo 1:1 (1280x720 piksel w piksel, przewijane, gdy się nie mieści) */
void game_view(ImVec2 p, ImVec2 sz) {
    if (!g_oneToOne) { game_in_rect(ImGui::GetWindowDrawList(), p, sz); return; }
    ImGui::SetCursorScreenPos(p);
    ImGui::BeginChild("##gra11", sz, 0, ImGuiWindowFlags_HorizontalScrollbar);
    ImVec2 av = ImGui::GetContentRegionAvail(), q = ImGui::GetCursorScreenPos();
    float ox = std::max(0.0f, (av.x - 1280) / 2), oy = std::max(0.0f, (av.y - 720) / 2);
    ImGui::GetWindowDrawList()->AddRectFilled(q, ImVec2(q.x + std::max(av.x, 1280.0f), q.y + std::max(av.y, 720.0f)), IM_COL32(10, 10, 12, 255));
    ImGui::Dummy(ImVec2(1280 + ox, 720 + oy));
    game_in_rect(ImGui::GetWindowDrawList(), ImVec2(q.x + ox, q.y + oy), ImVec2(1280, 720));
    ImGui::EndChild();
}
/* przełączniki widoku gry (na pasku w czasie gry) */
void game_view_switches() {
    ImGui::SameLine();
    if (ImGui::Checkbox("Maksymalizuj", &g_maximize)) save_settings();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("gra na całe okno Studia; Stop / Esc wraca do układu");
    ImGui::SameLine();
    if (ImGui::RadioButton("Dopasuj", !g_oneToOne)) { g_oneToOne = false; save_settings(); }
    ImGui::SameLine();
    if (ImGui::RadioButton("1:1", g_oneToOne)) { g_oneToOne = true; save_settings(); }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("piksel w piksel 1280x720 – jak na telewizorze ze Switchem (wielkość napisów i sprajtów)");
    ImGui::SameLine(0, 16);
    ImGui::TextDisabled("F11 = pełny ekran");
    ImGui::SameLine(0, 16);
}
void send_input(const char* line) { gr_send_input(line); }


/* ---------- ekran startowy ---------- */
char g_newName[64];
std::string g_startMsg;
bool create_project(const std::string& name) {
    if (name.empty() || name.find_first_of("/\\:*?\"<>|") != std::string::npos) { g_startMsg = "zła nazwa projektu"; return false; }
    std::string dir = g_home + "/" + name;
    if (is_dir(dir)) { g_startMsg = "projekt " + name + " już jest"; return false; }
    MKDIR(dir.c_str());
    bool ok = write_file(dir + "/Program.cs",
        "using System;\n\n// " + name + " - nowy projekt MiniSharpNX Studio\nclass Program\n{\n"
        "    static void Main()\n    {\n        Console.WriteLine(\"Start gry " + name + "\");\n    }\n\n"
        "    static void Draw()\n    {\n        Gfx.Clear(Color.Black);\n"
        "        Gfx.Text(\"" + name + "\", 40, 40, Color.White);\n    }\n}\n");
    if (!ok) { g_startMsg = "nie udało się zapisać " + dir + "/Program.cs"; return false; }
    scan_projects();
    return true;
}

void start_screen() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("##start", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);
    float w = std::min(760.0f, vp->WorkSize.x - 40);
    ImGui::SetCursorPosX((vp->WorkSize.x - w) / 2);
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(0, 30));
    ImGui::PushFont(g_fontBig);
    ImGui::TextUnformatted("MiniSharpNX Studio");
    ImGui::PopFont();
    ImGui::TextDisabled("folder projektów: %s", g_home.c_str());
    ImGui::Dummy(ImVec2(0, 16));

    ImGui::SeparatorText("Nowy projekt");
    ImGui::SetNextItemWidth(w - 160);
    bool enter = ImGui::InputTextWithHint("##nazwa", "nazwa projektu", g_newName, sizeof g_newName, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if ((ImGui::Button("Utwórz", ImVec2(150, 0)) || enter) && create_project(g_newName)) {
        std::string n = g_newName; g_newName[0] = 0; g_startMsg.clear(); open_project(n);
    }
    if (!g_startMsg.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", g_startMsg.c_str());
    ImGui::Dummy(ImVec2(0, 12));

    ImGui::SeparatorText("Projekty");
    float rowH = ImGui::GetFrameHeight() * 1.5f;
    ImGui::BeginChild("##lista", ImVec2(w, std::max(200.0f, vp->WorkSize.y - ImGui::GetCursorPosY() - 40)), ImGuiChildFlags_Borders);
    for (auto& n : g_projects) {
        ImGui::PushID(n.c_str());
        bool last = n == g_lastProject;
        ImGui::AlignTextToFramePadding();
        if (last) ImGui::TextColored(ImVec4(1, 0.8f, 0.35f, 1), "%s", n.c_str());
        else ImGui::TextUnformatted(n.c_str());
        if (last) { ImGui::SameLine(); ImGui::TextDisabled("(ostatni)"); }
        ImGui::SameLine(w - 250);
        if (ImGui::Button("Edytuj", ImVec2(110, rowH * 0.7f))) open_project(n);
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.22f, 1));
        if (ImGui::Button("Graj", ImVec2(110, rowH * 0.7f))) { g_playOnly = true; play(g_home + "/" + n); }
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    if (g_projects.empty()) ImGui::TextDisabled("brak projektów (folder z Program.cs)");
    ImGui::EndChild();
    ImGui::EndGroup();
    ImGui::End();
}

/* ---------- okno projektu ---------- */
/* przegroda pozioma (między górą a dołem): *h = wysokość dolnego panelu */
void splitter_h(const char* id, float* h, float minH, float maxH) {
    float bh = ImGui::GetStyle().ItemSpacing.y;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::InvisibleButton(id, ImVec2(w, bh));
    bool on = ImGui::IsItemHovered() || ImGui::IsItemActive();
    if (on) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    if (ImGui::IsItemActive()) *h -= ImGui::GetIO().MouseDelta.y;
    if (ImGui::IsItemDeactivated()) save_settings();
    *h = std::max(minH, std::min(*h, std::max(minH, maxH)));
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x + 4, p.y + bh / 2 - 1), ImVec2(p.x + w - 4, p.y + bh / 2 + 1),
                                              on ? IM_COL32(255, 200, 80, 255) : IM_COL32(255, 255, 255, 35));
}

void panel_title(const char* t) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.75f, 1, 1));
    ImGui::TextUnformatted(t);
    ImGui::PopStyleColor();
    ImGui::Separator();
}

/* "+ Nowa scena": mapy/<nazwa>/mapa.json (empty, "Grunt": 0 = a ground to stand on) and iso.json with the start
   scene's iso world (Kafel, Proporcja, Kat, JednostkaZ) - the same look; the scene's tiles are added when saved */
char g_newScene[48];
bool g_newSceneOn;
std::string iso_num(const std::string& js, const char* key, const char* def) {
    size_t k = js.find(std::string("\"") + key + "\"");
    if (k == std::string::npos) return def;
    size_t c = js.find(':', k);
    if (c == std::string::npos) return def;
    size_t a = js.find_first_not_of(" \t\r\n", c + 1), b = js.find_first_of(",}", a);
    std::string v = a == std::string::npos ? "" : js.substr(a, b - a);
    return v.empty() ? def : v;
}
bool new_scene(const std::string& name, std::string* why) {
    for (char ch : name)
        if (!(isalnum((unsigned char)ch) || ch == '_' || ch == '-')) { *why = "nazwa: litery bez polskich znaków, cyfry, _ i -"; return false; }
    if (name.empty()) { *why = "wpisz nazwę"; return false; }
    std::string dir = g_projDir + "/mapy/" + name;
    if (is_dir(dir)) { *why = "taka scena już jest"; return false; }
    bool ok;
    std::string iso = g_startScene.empty() ? std::string() : read_file(g_projDir + "/mapy/" + g_startScene + "/iso.json", &ok);
    MKDIR((g_projDir + "/mapy").c_str());
    MKDIR(dir.c_str());
    std::string isoNew = "{\"Kafel\":" + iso_num(iso, "Kafel", "6") + ",\"Proporcja\":" + iso_num(iso, "Proporcja", "0.5") +
                         ",\"Kat\":" + iso_num(iso, "Kat", "45") + ",\"JednostkaZ\":" + iso_num(iso, "JednostkaZ", "7") + ",\"Obrazy\":[]}";
    if (!write_file(dir + "/iso.json", isoNew) || !write_file(dir + "/mapa.json", "{\"Katalog\":\"iso.json\",\"Grunt\":0,\"Obiekty\":[]}")) {
        *why = "nie umiem zapisać w " + dir; return false;
    }
    g_scenes.push_back(name);
    std::sort(g_scenes.begin(), g_scenes.end());
    out_write(("nowa scena: " + dir + "\n").c_str());
    return true;
}
void hierarchy_ui() {
    panel_title("Hierarchia");
    ImGuiTreeNodeFlags pf = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (g_selKind == SEL_PROJECT) pf |= ImGuiTreeNodeFlags_Selected;
    bool open = ImGui::TreeNodeEx(g_project.c_str(), pf);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { g_selKind = SEL_PROJECT; g_sel.clear(); }
    if (open) {
        for (auto& s : g_scenes) {
            ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
            bool open = s == open_scene_name();
            if (g_selKind == SEL_SCENE && g_sel == s) f |= ImGuiTreeNodeFlags_Selected;
            std::string label = (open ? "▸ " : "  ") + s + (open && map_pc_dirty() ? " *" : "") + (s == g_startScene ? "  (start)" : "");
            if (open) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.85f, 0.45f, 1));
            ImGui::TreeNodeEx(s.c_str(), f, "%s", label.c_str());
            if (open) ImGui::PopStyleColor();
            if (ImGui::IsItemClicked()) {
                g_selKind = SEL_SCENE; g_sel = s;
                if (!open && !running()) request(ACT_OPEN_SCENE, nullptr, s);
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(open ? "otwarta w panelu Scena" : "klik = otwórz w panelu Scena");
        }
        if (g_scenes.empty()) ImGui::TextDisabled("brak scen");
        static std::string why;
        if (!g_newSceneOn) {
            if (ImGui::SmallButton("+ Nowa scena") && !running()) { g_newSceneOn = true; g_newScene[0] = 0; why.clear(); ImGui::SetKeyboardFocusHere(1); }
        } else {
            ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 5);
            bool enter = ImGui::InputTextWithHint("##nowascena", "nazwa sceny", g_newScene, sizeof g_newScene, ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::SameLine();
            if (ImGui::SmallButton("Utwórz") || enter) {
                std::string n = g_newScene;
                if (new_scene(n, &why)) { g_newSceneOn = false; request(ACT_OPEN_SCENE, nullptr, n); }
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("×")) g_newSceneOn = false;
            if (!why.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.5f, 1), "%s", why.c_str());
        }
        ImGui::TreePop();
    }
    if (map_pc_loaded()) {
        ImGui::SeparatorText(("Obiekty: " + open_scene_name()).c_str());
        map_pc_hierarchy();
    }
}

bool g_escStop;                         /* Esc zatrzymał grę w tej klatce (nie odznacza w scenie) */
void scene_ui() {
    ImVec2 p = ImGui::GetCursorScreenPos(), sz = ImGui::GetContentRegionAvail();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (gr_in_frames()) { game_view(p, sz); return; }
    if (map_pc_loaded() && !running()) {
        map_pc_tools();
        bool keys = !g_escStop && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) && !g_ask;
        map_pc_scene(keys);
        return;
    }
    panel_title("Scena");
    dl->AddRectFilled(ImGui::GetCursorScreenPos(), ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(28, 30, 38, 255));
    ImGui::Dummy(ImVec2(0, 20));
    if (running()) ImGui::TextDisabled("  Gra działa (wyjście w zakładce Konsola). ■ Stop albo Esc ją zatrzymuje.");
    else {
        ImGui::TextDisabled("  %s", map_pc_status().c_str());
        ImGui::TextDisabled("  ▶ Graj uruchamia Program.cs projektu tutaj, ■ Stop albo Esc ją zatrzymuje.");
    }
}

void inspector_ui() {
    panel_title("Inspektor");
    if (g_selKind == SEL_PROJECT) {
        ImGui::Text("Projekt: %s", g_project.c_str());
        ImGui::TextDisabled("%s", g_projDir.c_str());
        ImGui::Separator();
        ImGui::Text("Scena startowa: %s", g_startScene.empty() ? "(brak start.json)" : g_startScene.c_str());
        ImGui::Text("Sceny: %d", (int)g_scenes.size());
        std::string uses = read_file(g_projDir + "/uses.txt");
        if (!uses.empty()) { ImGui::SeparatorText("uses.txt"); ImGui::TextWrapped("%s", uses.c_str()); }
    } else if (g_selKind == SEL_SCENE && g_sel == open_scene_name()) {
        map_pc_scene_inspector();
    } else if (g_selKind == SEL_SCENE) {
        ImGui::Text("Scena: %s", g_sel.c_str());
        std::string d = g_projDir + "/mapy/" + g_sel;
        ImGui::TextDisabled("mapy/%s", g_sel.c_str());
        for (auto& f : list_dir(d, false)) ImGui::BulletText("%s  %s", f.c_str(), size_text(file_size(d + "/" + f)).c_str());
        if (!running() && ImGui::Button("Otwórz w panelu Scena")) request(ACT_OPEN_SCENE, nullptr, g_sel);
    } else if (g_selKind == SEL_OBJECT) {
        if (!map_pc_inspector()) map_pc_scene_inspector();
    } else if (g_selKind == SEL_ASSET) {
        pc_assets_inspector();
    } else ImGui::TextDisabled("nic nie zaznaczono");
}

void console_ui() {
    float inputH = gr_waiting() ? ImGui::GetFrameHeightWithSpacing() : 0;
    ImGui::BeginChild("##tekst", ImVec2(0, -inputH));
    ImGui::TextUnformatted(g_out.c_str(), g_out.c_str() + g_out.size());
    if (g_outScroll) { ImGui::SetScrollHereY(1.0f); g_outScroll = false; }
    ImGui::EndChild();
    if (gr_waiting()) {
        if (g_focusInput) { ImGui::SetKeyboardFocusHere(); g_focusInput = false; }
        ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 5);
        bool enter = ImGui::InputText("##in", g_input, sizeof g_input, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (enter || ImGui::Button("Enter")) { std::string l = g_input; g_input[0] = 0; send_input(l.c_str()); }
    }
}

void bottom_ui() {
    if (ImGui::BeginTabBar("##dol")) {
        if (ImGui::BeginTabItem("Zasoby projektu")) {
            pc_assets_project_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Biblioteka", nullptr, g_showLibrary ? ImGuiTabItemFlags_SetSelected : 0)) {
            pc_assets_library_tab();
            ImGui::EndTabItem();
        }
        g_showLibrary = false;
        if (pc_assets_take_click()) { g_selKind = SEL_ASSET; g_sel.clear(); }
        ImGuiTabItemFlags cf = g_showConsole ? ImGuiTabItemFlags_SetSelected : 0;
        g_showConsole = false;
        if (ImGui::BeginTabItem("Konsola", nullptr, cf)) {
            console_ui();
            ImGui::EndTabItem();
        }
        pc_remote_take_news();
        ImGuiTabItemFlags sf = g_showSwitch ? ImGuiTabItemFlags_SetSelected : 0;
        g_showSwitch = false;
        std::string sw = std::string(pc_remote_connected() ? "Konsola Switch ●" : "Konsola Switch") + "###switch";
        if (ImGui::BeginTabItem(sw.c_str(), nullptr, sf)) {
            pc_remote_tab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void toolbar_ui() {
    float bh = ImGui::GetFrameHeight();
    if (!running()) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.22f, 1));
        if (ImGui::Button("▶ Graj", ImVec2(110, bh))) request(ACT_PLAY);
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(map_pc_loaded() ? "otwarta scena od startu gracza (start projektu wraca po Stop)" : "Program.cs projektu");
        ImGui::SameLine();
        ImGui::BeginDisabled(!map_pc_loaded());
        bool here = map_pc_here_mode_on();
        if (here) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.56f, 1));
        if (ImGui::Button("Graj stąd", ImVec2(110, bh))) map_pc_here_mode(!here);
        if (here) ImGui::PopStyleColor();
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("kliknij potem podłogę w scenie: tam stanie gracz (albo prawy klik w scenie → Graj stąd)");
        ImGui::SameLine();
        if (ImGui::Button("Eksportuj grę", ImVec2(150, bh))) pc_export_open(g_projDir, g_project);
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.32f, 0.5f, 1));
        if (ImGui::Button("▶ Graj na konsoli", ImVec2(170, bh))) { pc_export_play_on_console(g_projDir, g_project); g_showSwitch = true; }
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Paczka (z polem „Dołącz” z okna eksportu) → wysyłka samych zmian → gra rusza na konsoli.\n"
                              "Na konsoli musi być otwarta lista gier (MiniSharpNX). Wyjście gry: zakładka Konsola Switch.");
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.18f, 0.18f, 1));
        if (ImGui::Button("■ Stop", ImVec2(110, bh))) game_stop();
        ImGui::PopStyleColor();
        game_view_switches();
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", gr_status().c_str());
    bool ok;
    std::string st = pc_export_status(&ok);
    ImGui::SameLine(0, 24);
    ImGui::TextColored(pc_remote_connected() ? ImVec4(0.5f, 0.9f, 0.5f, 1) : ImVec4(0.5f, 0.5f, 0.55f, 1), pc_remote_connected() ? "● Switch" : "○ Switch");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip(pc_remote_connected() ? "połączono z odtwarzaczem na konsoli" : "konsola niepołączona (uruchom na niej MiniSharpNX)");
    if (!st.empty()) {
        ImGui::SameLine();
        std::string shown = st.size() > 110 ? st.substr(0, 107) + "..." : st;
        ImGui::TextColored(ok ? ImVec4(0.5f, 0.9f, 0.5f, 1) : ImVec4(1, 0.5f, 0.45f, 1), "%s", shown.c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", st.c_str());
    }
}

void ui_scale_menu();
bool project_screen() {        /* false = zamknij Studio */
    bool quit = false;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("##projekt", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoScrollbar);
    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("Plik")) {
            if (ImGui::MenuItem("Zapisz scenę", "Ctrl+S", false, map_pc_loaded() && !running())) map_pc_save();
            if (ImGui::MenuItem("Eksportuj grę...", nullptr, false, !running())) pc_export_open(g_projDir, g_project);
            ui_scale_menu();
            ImGui::Separator();
            if (ImGui::MenuItem("Zamknij projekt", nullptr, false, !running())) request(ACT_CLOSE);
            if (ImGui::MenuItem("Wyjście")) request(ACT_QUIT);
            ImGui::EndMenu();
        }
        ImGui::TextDisabled("  %s", g_project.c_str());
        ImGui::EndMenuBar();
    }
    if (g_project.empty()) { ImGui::End(); return !quit; }
    toolbar_ui();
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float sp = ImGui::GetStyle().ItemSpacing.y;
    g_bottomH = std::max(80.0f, std::min(g_bottomH, avail.y - 160));
    float topH = avail.y - g_bottomH - sp;
    float maxSide = avail.x - 300;
    ImGuiChildFlags cf = ImGuiChildFlags_Borders;
    ImGui::BeginChild("##hier", ImVec2(g_leftW, topH), cf);
    hierarchy_ui();
    ImGui::EndChild();
    ui_splitter("##s1", &g_leftW, +1, topH, 120, maxSide - g_rightW);
    if (ImGui::IsItemDeactivated()) save_settings();
    float midW = avail.x - g_leftW - g_rightW - 2 * ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, running() ? ImVec2(0, 0) : ImGui::GetStyle().WindowPadding);
    ImGui::BeginChild("##scena", ImVec2(midW, topH), cf, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    scene_ui();
    ImGui::EndChild();
    ui_splitter("##s2", &g_rightW, -1, topH, 120, maxSide - g_leftW);
    if (ImGui::IsItemDeactivated()) save_settings();
    ImGui::BeginChild("##insp", ImVec2(0, topH), cf);
    inspector_ui();
    ImGui::EndChild();
    splitter_h("##s3", &g_bottomH, 80, avail.y - 160);
    ImGui::BeginChild("##dol", ImVec2(0, 0), cf);
    bottom_ui();
    ImGui::EndChild();
    ImGui::End();
    return !quit;
}

void play_only_screen() {       /* „Graj” z ekranu startowego */
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##graj", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (gr_in_frames() && !gr_waiting()) game_in_rect(ImGui::GetWindowDrawList(), vp->WorkPos, vp->WorkSize);
    else {                      /* Console.ReadLine albo sama konsola (program bez Draw) */
        ImGui::SetCursorPos(ImVec2(12, 12));
        ImGui::BeginChild("##konsola", ImVec2(vp->WorkSize.x - 24, vp->WorkSize.y - 24));
        console_ui();
        ImGui::EndChild();
    }
    ImGui::End();
}

/* ▶ Graj z „Maksymalizuj”: gra na całe okno Studia, nad nią wąski pasek (Stop, skala); Stop / Esc wraca do układu */
void play_max_screen() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("##grajmaks", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.18f, 0.18f, 1));
    if (ImGui::Button("■ Stop", ImVec2(110, 0))) game_stop();
    ImGui::PopStyleColor();
    game_view_switches();
    ImGui::SameLine(0, 24);
    ImGui::TextDisabled("%s  –  %s", g_project.c_str(), gr_status().c_str());
    ImVec2 p = ImGui::GetCursorScreenPos(), sz = ImGui::GetContentRegionAvail();
    if (gr_in_frames() && !gr_waiting()) game_view(p, sz);
    else { ImGui::BeginChild("##konsola", sz); console_ui(); ImGui::EndChild(); }
    ImGui::End();
}

void build_fonts(float sc) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0100, 0x017F, 0x2000, 0x206F, 0x2190, 0x21FF, 0x2200, 0x22FF, 0x2500, 0x257F, 0x25A0, 0x25FF, 0x2700, 0x27BF, 0 };
    ImFontConfig fc; fc.FontDataOwnedByAtlas = false;
    g_font = io.Fonts->AddFontFromMemoryTTF((void*)pc_font_ttf, (int)(pc_font_ttf_end - pc_font_ttf), 18.0f * sc, &fc, ranges);
    g_fontBig = io.Fonts->AddFontFromMemoryTTF((void*)pc_font_ttf, (int)(pc_font_ttf_end - pc_font_ttf), 34.0f * sc, &fc, ranges);
}
/* the interface's scale: Auto = the screen's DPI / 96 (Windows "Skala 150%" -> 1.5) */
SDL_Window* g_win;
float auto_ui_scale() {
    float d = 0;
    if (g_win && SDL_GetDisplayDPI(SDL_GetWindowDisplayIndex(g_win), &d, nullptr, nullptr) == 0 && d > 0)
        return std::max(1.0f, std::min(4.0f, std::round(d / 96 * 4) / 4));
    return 1;
}
/* fonts, the style's sizes and the panels' widths for scale sc (called outside a frame) */
void apply_ui_scale(float sc, bool texture) {
    static ImGuiStyle base;
    static bool haveBase;
    if (!haveBase) { base = ImGui::GetStyle(); haveBase = true; }
    ImGui::GetStyle() = base;
    ImGui::GetStyle().ScaleAllSizes(sc);
    float r = sc / g_uiScale;
    g_leftW *= r; g_rightW *= r; g_bottomH *= r;
    g_uiScale = sc;
    build_fonts(sc);
    if (texture) { ImGui_ImplSDLRenderer2_DestroyFontsTexture(); ImGui_ImplSDLRenderer2_CreateFontsTexture(); }
    game_set_font(g_font);
}
void ui_scale_menu() {
    if (!ImGui::BeginMenu("Skala interfejsu")) return;
    char t[48];
    snprintf(t, sizeof t, "Auto (wg ekranu: %.0f%%)", auto_ui_scale() * 100);
    if (ImGui::MenuItem(t, nullptr, g_uiScaleCfg == 0)) { g_uiScaleCfg = 0; g_uiScaleWant = auto_ui_scale(); }
    static const int P[] = { 100, 125, 150, 175, 200, 250, 300 };
    for (int v : P) {
        snprintf(t, sizeof t, "%d%%", v);
        if (ImGui::MenuItem(t, nullptr, g_uiScaleCfg > 0 && std::fabs(g_uiScaleCfg * 100 - v) < 1)) { g_uiScaleCfg = v / 100.0f; g_uiScaleWant = g_uiScaleCfg; }
    }
    ImGui::EndMenu();
}

bool save_shot(SDL_Renderer* ren, const char* path) {
    int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    bool ok = sf && SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch) == 0 && SDL_SaveBMP(sf, path) == 0;
    if (sf) SDL_FreeSurface(sf);
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    g_home = argc > 1 ? argv[1] : "build/studio_home";
    MKDIR("build");
    MKDIR(g_home.c_str());
    ms_set_system_culture("");
    lib_register_all();
    modules_register_all();
    ms_register_hook("Update");
    ms_register_hook("Draw");
    ms_register_hook("OnGui");
    lib_set_output(out_write);
    ms_set_clock(gr_frame_millis);
    gr_init(GameRunHost{ out_write, on_wait, on_error });
    ms_set_interrupt(stop_pressed);

    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    /* prawdziwe piksele: bez tego przy skali Windows 125% okno jest rysowane mniejsze i rozciągane (rozmazane);
       wprost z user32 (sama podpowiedź SDL tu nie działała), Auto w Plik -> Skala interfejsu wyrównuje wielkość */
#ifdef _WIN32
    if (void* u = LoadLibraryA("user32.dll")) {
        typedef int (__stdcall *Ctx)(void*);
        typedef int (__stdcall *Old)(void);
        if (Ctx f = (Ctx)GetProcAddress(u, "SetProcessDpiAwarenessContext")) f((void*)(intptr_t)-4);   /* PER_MONITOR_AWARE_V2 */
        else if (Old g = (Old)GetProcAddress(u, "SetProcessDPIAware")) g();
    }
#endif
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    load_settings();                            /* okno.maks potrzebne przed utworzeniem okna (niżej czytane drugi raz) */
    int winW = 1600, winH = 900;
    SDL_Rect desk;
    if (SDL_GetDisplayUsableBounds(0, &desk) == 0 && desk.w > 1400) { winW = desk.w * 9 / 10; winH = desk.h * 9 / 10; }
    SDL_Window* win = SDL_CreateWindow("MiniSharpNX Studio PC", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, winW, winH,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (g_winMax ? SDL_WINDOW_MAXIMIZED : 0));
    g_win = win;
    SDL_Renderer* ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!ren) { fprintf(stderr, "SDL window: %s\n", SDL_GetError()); SDL_Quit(); return 1; }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;                   /* układ zapisujemy sami (studio_pc.cfg) */
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.FrameRounding = 4; st.ChildRounding = 4; st.PopupRounding = 4; st.TabRounding = 4;
    st.ScrollbarSize = 14; st.GrabMinSize = 12;
    build_fonts(1);
    ImGui_ImplSDL2_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer2_Init(ren);
    game_init(ren);
    game_set_font(g_font);
    gui_init(nullptr);
    map_editor_init(ren);
    pc_assets_init(ren, g_home);
    pc_remote_init();
    pc_export_init(g_home);

    load_settings();
    apply_ui_scale(g_uiScaleCfg > 0 ? g_uiScaleCfg : auto_ui_scale(), false);   /* przed pierwszą klatką: tekstura czcionek jeszcze nie powstała */
    scan_projects();
    if (const char* p = getenv("MS_STUDIO_PC_PROJECT")) {
        open_project(p);
        if (const char* pl = getenv("MS_STUDIO_PC_PLAY")) {    /* 1 = ▶ Graj, "tu:x,y,z" = Graj stąd */
            float h[3] = { 0, 0, 0 };
            if (!strncmp(pl, "tu:", 3) && sscanf(pl + 3, "%f,%f,%f", &h[0], &h[1], &h[2]) == 3) play_scene(h);
            else play_scene(nullptr);
        }
        if (getenv("MS_STUDIO_PC_EXPORT") && !getenv("MS_STUDIO_PC_EXPORT_AT")) pc_export_open(g_projDir, g_project);
        if (getenv("MS_STUDIO_PC_KONSOLA")) { pc_export_play_on_console(g_projDir, g_project); g_showSwitch = true; }   /* test */
        if (const char* t = getenv("MS_STUDIO_PC_TAB")) { g_showLibrary = !strcmp(t, "biblioteka"); g_showConsole = !strcmp(t, "konsola"); }
    }
    const char* shot = getenv("MS_STUDIO_SHOT");
    int shotFrames = getenv("MS_STUDIO_PC_FRAMES") ? atoi(getenv("MS_STUDIO_PC_FRAMES")) : 90, frame = 0;

    bool quit = false;
    while (!quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            bool close = ev.type == SDL_QUIT ||
                         (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_CLOSE && ev.window.windowID == SDL_GetWindowID(win));
            if (close) { if (map_pc_dirty() && !shot) request(ACT_QUIT); else quit = true; }
            if (ev.type == SDL_WINDOWEVENT && (ev.window.event == SDL_WINDOWEVENT_MAXIMIZED || ev.window.event == SDL_WINDOWEVENT_RESTORED)) {
                bool m = ev.window.event == SDL_WINDOWEVENT_MAXIMIZED;
                if (m != g_winMax && !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)) { g_winMax = m; save_settings(); }
            }
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.scancode == SDL_SCANCODE_F11 && !ev.key.repeat) {   /* pełny ekran okna Studia */
                bool full = (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP;
                SDL_SetWindowFullscreen(win, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
            }
        }
        if (g_uiScaleWant > 0) { apply_ui_scale(g_uiScaleWant, true); g_uiScaleWant = -1; save_settings(); }
        gr_frame();
        if (g_playOnly && !running()) g_playOnly = false;
        if (!running()) restore_start();
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        gr_new_frame();
        g_escStop = false;
        if (running() && ImGui::IsKeyPressed(ImGuiKey_Escape) && !io.WantTextInput) { game_stop(); g_escStop = true; }
        if (g_playOnly) play_only_screen();
        else if (g_project.empty()) start_screen();
        else if (running() && g_maximize) play_max_screen();
        else if (!project_screen()) quit = true;
        if (!g_project.empty()) {
            float here[3];
            if (map_pc_take_play_here(here)) request(ACT_PLAY_HERE, here);
            if (map_pc_take_select()) g_selKind = SEL_OBJECT;
            std::string code;
            if (map_editor_code_request(&code)) {
                std::string how;
                bool ok = pc_open_code(code, g_projDir, &how);
                out_write(((ok ? "otwarto " : "nie umiem otworzyć ") + code + (how.empty() ? "" : " (" + how + ")") + "\n").c_str());
            }
        }
        ask_ui();
        if (g_quitNow) quit = true;
        pc_export_window();
        gr_gui_after();
        std::string title = g_project.empty() ? "MiniSharpNX Studio PC" : "MiniSharpNX Studio PC – " + g_project;
        if (map_pc_loaded()) title += " – " + open_scene_name() + (map_pc_dirty() ? " *" : "");
        SDL_SetWindowTitle(win, title.c_str());
        ImGui::Render();
        SDL_RenderSetScale(ren, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(ren, 20, 22, 28, 255);
        SDL_RenderClear(ren);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), ren);
        if (const char* at = getenv("MS_STUDIO_PC_EXPORT_AT"))    /* test: eksport po <n> klatkach gry (Studio widzi, po co sięgała) */
            if (frame + 1 == atoi(at)) { game_stop(); pc_export_open(g_projDir, g_project); }
        if (shot && ++frame >= shotFrames) { save_shot(ren, shot); quit = true; }
        SDL_RenderPresent(ren);
    }
    gr_stop();
    restore_start();
    save_settings();
    gui_shutdown();
    pc_remote_shutdown();
    pc_assets_shutdown();
    game_shutdown();
    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    lib_set_output(nullptr);
    ms_set_interrupt(nullptr);
    return 0;
}
