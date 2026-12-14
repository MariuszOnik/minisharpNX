/* MiniSharpNX Studio PC (PLAN-STUDIO.md, krok 0): nowe Studio tylko na PC, układ paneli jak w Unity.
 *   studio_pc [folder]     projekty z folderu (domyślnie build/studio_home)
 * Ekran startowy: Nowy projekt / lista projektów (Edytuj, Graj). Okno projektu: Hierarchia (lewo), Scena (środek),
 * Inspektor (prawo), na dole Zasoby projektu / Biblioteka / Konsola; przegrody przeciąga mysz, układ zapisany
 * w <folder>/studio_pc.cfg. Graj uruchamia Program.cs projektu (jak Run starego Studia) z obrazem gry w panelu
 * Scena. Moduły gry (studio_game.cpp: Gfx, studio_gui.cpp: Gui) są te same co w starym Studiu.
 * Do zrzutów: MS_STUDIO_PC_PROJECT=<nazwa> otwiera projekt, MS_STUDIO_PC_PLAY=1 od razu Graj,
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
        if (k == "projekt") g_lastProject = v;
    }
}
void save_settings() {
    char t[512];
    snprintf(t, sizeof t, "uklad.lewy=%.0f\nuklad.prawy=%.0f\nuklad.dol=%.0f\nprojekt=%s\n", g_leftW, g_rightW, g_bottomH,
             g_lastProject.c_str());
    write_file(cfg_path(), t);
}

/* ---------- projekty: foldery <home>/<Nazwa> z Program.cs ---------- */
std::vector<std::string> g_projects;
void scan_projects() {
    g_projects.clear();
    for (auto& n : list_dir(g_home, true))
        if (is_file(g_home + "/" + n + "/Program.cs")) g_projects.push_back(n);
}

struct FileNode { std::string name, path; bool dir; long size; std::vector<FileNode> kids; };
FileNode scan_tree(const std::string& path, const std::string& name, int depth = 0) {
    FileNode n{ name, path, true, 0, {} };
    if (depth > 6) return n;
    for (auto& d : list_dir(path, true)) if (d[0] != '.') n.kids.push_back(scan_tree(path + "/" + d, d, depth + 1));
    for (auto& f : list_dir(path, false)) n.kids.push_back({ f, path + "/" + f, false, file_size(path + "/" + f), {} });
    return n;
}

std::string g_project;                  /* otwarty projekt (nazwa), "" = ekran startowy */
std::string g_projDir;
FileNode g_files;                       /* Zasoby projektu: drzewo plików */
std::vector<std::string> g_scenes;      /* na razie: mapy/<m> projektu (krok 5: sceny/<nazwa>.json) */
std::string g_startScene;               /* mapa ze start.json */
enum { SEL_NONE, SEL_PROJECT, SEL_SCENE, SEL_FILE };
int g_selKind = SEL_NONE;
std::string g_sel;                      /* scena (nazwa) albo plik (ścieżka) */

void open_project(const std::string& name) {
    g_project = name;
    g_projDir = g_home + "/" + name;
    g_files = scan_tree(g_projDir, name);
    g_scenes = is_dir(g_projDir + "/mapy") ? list_dir(g_projDir + "/mapy", true) : std::vector<std::string>();
    g_startScene.clear();
    std::string st = read_file(g_projDir + "/start.json");
    size_t m = st.find("mapy/");
    if (m != std::string::npos) { size_t e = st.find('/', m + 5); if (e != std::string::npos) g_startScene = st.substr(m + 5, e - m - 5); }
    g_selKind = SEL_PROJECT; g_sel.clear();
    g_lastProject = name;
    save_settings();
}

/* ---------- uruchamianie gry (jak Run starego Studia: Main, potem Update / Draw co klatkę) ---------- */
enum { PH_NONE, PH_MAIN, PH_FRAMES };
struct Run {
    Program* p = nullptr; VM* vm = nullptr; Project proj{};
    int mi = -1, up = -1, dr = -1, gu = -1, phase = PH_NONE, drawSteps = 0;
    bool waiting = false;               /* Console.ReadLine: czeka na linię w Konsoli */
} g_run;
double g_ms;
char g_input[512];
bool g_focusInput, g_showConsole;
bool g_playOnly;                        /* „Graj” z ekranu startowego: gra na całe okno, Stop wraca do startu */
std::string g_status;

int frame_millis() { return (int)g_ms; }
int stop_pressed() { SDL_PumpEvents(); return SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_ESCAPE]; }
bool running() { return g_run.phase != PH_NONE; }

void run_end(const char* error) {
    if (error && *error) {
        char m[1100]; snprintf(m, sizeof m, "%s", error);
        int pre = strncmp(m, "runtime error: ", 15) == 0 || strncmp(m, "compile error: ", 15) == 0 ? 15 : 0;
        project_map_error(&g_run.proj, m + pre, (int)sizeof m - pre);
        out_write("\n"); out_write(m); out_write("\n");
        g_status = "błąd – szczegóły w Konsoli";
        g_showConsole = true;
    } else g_status = "koniec gry";
    lib_audio_stop_all();
    if (g_run.vm) vm_free(g_run.vm);
    if (g_run.p) ms_free_program(g_run.p);
    project_free(&g_run.proj);
    g_run = Run();
}

void after(int r) {
    if (r == MS_WAIT_INPUT) { g_run.waiting = true; g_focusInput = true; g_showConsole = true; return; }
    g_run.waiting = false;
    if (!r) {
        if (ms_vm_quit_requested(g_run.vm)) { run_end(nullptr); return; }
        std::string e = std::string("runtime error: ") + ms_vm_error(g_run.vm);
        run_end(e.c_str());
        return;
    }
    if (g_run.phase == PH_MAIN) {
        if (g_run.up >= 0 || g_run.dr >= 0 || g_run.gu >= 0) { g_run.phase = PH_FRAMES; g_status = "gra działa – Stop albo Esc"; }
        else run_end(nullptr);
    }
}

void play(const std::string& dir) {
    if (running()) return;
    g_out.clear();
    char err[1024] = "";
    if (!project_load(dir.c_str(), &g_run.proj, err, sizeof err)) { out_write(err); out_write("\n"); g_showConsole = true; return; }
    g_run.p = ms_compile(g_run.proj.src, err, sizeof err);
    g_run.phase = PH_MAIN;
    if (!g_run.p) { std::string e = std::string("compile error: ") + err; run_end(e.c_str()); return; }
    int si = ms_entry(g_run.p, MS_ENTRY_STATIC_INIT);
    g_run.mi = ms_entry(g_run.p, MS_ENTRY_MAIN);
    g_run.up = ms_hook(g_run.p, "Update"); g_run.dr = ms_hook(g_run.p, "Draw"); g_run.gu = ms_hook(g_run.p, "OnGui");
    if (g_run.mi < 0 && g_run.up < 0 && g_run.dr < 0 && g_run.gu < 0) {
        run_end("compile error: line 1: no entry point: add 'static void Main()', 'Update()' or 'Draw()'");
        return;
    }
    g_status = "uruchamianie...";
    g_ms = 0;
    lib_gfx_reset();
    lib_set_dir(dir.c_str());
    g_run.vm = vm_new(g_run.p);
    int r = si < 0 ? 1 : vm_call(g_run.vm, si);
    while (r == MS_WAIT_INPUT) r = vm_resume_input(g_run.vm, nullptr);
    if (!r) { after(r); return; }
    after(g_run.mi >= 0 ? vm_call(g_run.vm, g_run.mi) : 1);
}

void game_stop() { out_write("\n(zatrzymano)\n"); run_end(nullptr); g_status = "zatrzymano"; }

void run_frame() {
    if (g_run.phase != PH_FRAMES || g_run.waiting) return;
    double now = SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency();
    int n = lib_frame_steps(now), r = 1;
    int tx = 0, ty = 0, touch = game_touch(&tx, &ty);
    game_mouse();
    uint32_t buttons = game_buttons();
    for (int i = 0; i < n && r == 1; i++) {
        g_ms += 1000.0 / 60;
        lib_input_frame(buttons, touch, tx, ty);
        r = g_run.up < 0 ? 1 : vm_call(g_run.vm, g_run.up);
        if (r == 1) r = vm_tick_coroutines(g_run.vm);
        lib_time_frame(1.0f / 60);
        g_run.drawSteps++;
    }
    int every = 60 / lib_draw_rate();
    if (r == 1 && g_run.dr >= 0 && g_run.drawSteps >= every) {
        g_run.drawSteps = 0;
        game_begin_draw(); lib_draw_begin(); r = vm_call(g_run.vm, g_run.dr);
    }
    after(r);
}

void send_input(const char* line) {
    out_write(line); out_write("\n");
    g_run.waiting = false;
    after(vm_resume_input(g_run.vm, line));
}

/* gra w prostokącie (panel Scena albo całe okno); jej okna Gui.* nad obrazem – po zamknięciu okna Studia */
bool g_gameRect;
float g_gox, g_goy, g_gs;
void game_in_rect(ImDrawList* dl, ImVec2 p, ImVec2 sz) {
    dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(0, 0, 0, 255));
    float s = std::min(sz.x / GAME_W, sz.y / GAME_H);
    g_gox = p.x + (sz.x - GAME_W * s) / 2; g_goy = p.y + (sz.y - GAME_H * s) / 2; g_gs = s;
    game_render(dl, g_gox, g_goy, s, g_font);
    g_gameRect = true;
}
void game_gui_after() {
    if (!g_gameRect || g_run.phase != PH_FRAMES || g_run.waiting || g_run.gu < 0) return;
    gui_frame_begin(g_gox, g_goy, g_gs, 0);
    int r = vm_call(g_run.vm, g_run.gu);
    gui_frame_end();
    if (r != 1) after(r);
}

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

void hierarchy_ui() {
    panel_title("Hierarchia");
    ImGuiTreeNodeFlags pf = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (g_selKind == SEL_PROJECT) pf |= ImGuiTreeNodeFlags_Selected;
    bool open = ImGui::TreeNodeEx(g_project.c_str(), pf);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { g_selKind = SEL_PROJECT; g_sel.clear(); }
    if (open) {
        for (auto& s : g_scenes) {
            ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
            if (g_selKind == SEL_SCENE && g_sel == s) f |= ImGuiTreeNodeFlags_Selected;
            std::string label = s + (s == g_startScene ? "  (start)" : "");
            ImGui::TreeNodeEx(s.c_str(), f, "%s", label.c_str());
            if (ImGui::IsItemClicked()) { g_selKind = SEL_SCENE; g_sel = s; }
        }
        if (g_scenes.empty()) ImGui::TextDisabled("brak scen");
        ImGui::TreePop();
    }
    ImGui::Dummy(ImVec2(0, 8));
    ImGui::TextDisabled("Obiekty sceny: krok 3.");
}

void scene_ui() {
    ImVec2 p = ImGui::GetCursorScreenPos(), sz = ImGui::GetContentRegionAvail();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (running() && g_run.phase == PH_FRAMES) { game_in_rect(dl, p, sz); return; }
    panel_title("Scena");
    dl->AddRectFilled(ImGui::GetCursorScreenPos(), ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(28, 30, 38, 255));
    ImGui::Dummy(ImVec2(0, 20));
    ImGui::TextDisabled("  Widok sceny (edytor map) przyjdzie w kroku 3.");
    ImGui::TextDisabled("  ▶ Graj uruchamia grę tutaj, ■ Stop albo Esc ją zatrzymuje.");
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
    } else if (g_selKind == SEL_SCENE) {
        ImGui::Text("Scena: %s", g_sel.c_str());
        std::string d = g_projDir + "/mapy/" + g_sel;
        ImGui::TextDisabled("mapy/%s", g_sel.c_str());
        for (auto& f : list_dir(d, false)) ImGui::BulletText("%s  %s", f.c_str(), size_text(file_size(d + "/" + f)).c_str());
    } else if (g_selKind == SEL_FILE) {
        std::string n = g_sel.substr(g_sel.find_last_of('/') + 1);
        ImGui::Text("Plik: %s", n.c_str());
        ImGui::TextDisabled("%s", g_sel.substr(g_projDir.size() + 1).c_str());
        ImGui::Text("Rozmiar: %s", size_text(file_size(g_sel)).c_str());
    } else ImGui::TextDisabled("nic nie zaznaczono");
}

void file_tree(const FileNode& n) {
    for (auto& k : n.kids) {
        if (k.dir) {
            if (ImGui::TreeNodeEx(k.path.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth, "%s/", k.name.c_str())) { file_tree(k); ImGui::TreePop(); }
        } else {
            ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
            if (g_selKind == SEL_FILE && g_sel == k.path) f |= ImGuiTreeNodeFlags_Selected;
            ImGui::TreeNodeEx(k.path.c_str(), f, "%s", k.name.c_str());
            if (ImGui::IsItemClicked()) { g_selKind = SEL_FILE; g_sel = k.path; }
            ImGui::SameLine(ImGui::GetContentRegionMax().x - 90);
            ImGui::TextDisabled("%s", size_text(k.size).c_str());
        }
    }
}

void console_ui() {
    float inputH = g_run.waiting ? ImGui::GetFrameHeightWithSpacing() : 0;
    ImGui::BeginChild("##tekst", ImVec2(0, -inputH));
    ImGui::TextUnformatted(g_out.c_str(), g_out.c_str() + g_out.size());
    if (g_outScroll) { ImGui::SetScrollHereY(1.0f); g_outScroll = false; }
    ImGui::EndChild();
    if (g_run.waiting) {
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
            if (ImGui::SmallButton("Odśwież")) g_files = scan_tree(g_projDir, g_project);
            ImGui::BeginChild("##pliki");
            file_tree(g_files);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Biblioteka")) {
            ImGui::TextDisabled("Biblioteka (Assets, tylko do odczytu) i „Dodaj do projektu” – krok 1.");
            ImGui::EndTabItem();
        }
        ImGuiTabItemFlags cf = g_showConsole ? ImGuiTabItemFlags_SetSelected : 0;
        g_showConsole = false;
        if (ImGui::BeginTabItem("Konsola", nullptr, cf)) {
            console_ui();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void toolbar_ui() {
    float bh = ImGui::GetFrameHeight();
    if (!running()) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.22f, 1));
        if (ImGui::Button("▶ Graj", ImVec2(110, bh))) play(g_projDir);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::BeginDisabled();
        ImGui::Button("Graj stąd", ImVec2(110, bh));   /* krok 3 */
        ImGui::EndDisabled();
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.18f, 0.18f, 1));
        if (ImGui::Button("■ Stop", ImVec2(110, bh))) game_stop();
        ImGui::PopStyleColor();
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", g_status.c_str());
}

bool project_screen() {        /* false = zamknij Studio */
    bool quit = false;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("##projekt", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoScrollbar);
    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("Plik")) {
            if (ImGui::MenuItem("Zamknij projekt", nullptr, false, !running())) { g_project.clear(); scan_projects(); }
            if (ImGui::MenuItem("Wyjście")) quit = true;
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
    if (g_run.phase == PH_FRAMES && !g_run.waiting) game_in_rect(ImGui::GetWindowDrawList(), vp->WorkPos, vp->WorkSize);
    else {                      /* Console.ReadLine albo sama konsola (program bez Draw) */
        ImGui::SetCursorPos(ImVec2(12, 12));
        ImGui::BeginChild("##konsola", ImVec2(vp->WorkSize.x - 24, vp->WorkSize.y - 24));
        console_ui();
        ImGui::EndChild();
    }
    ImGui::End();
}

void build_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0100, 0x017F, 0x2000, 0x206F, 0x2190, 0x21FF, 0x2200, 0x22FF, 0x2500, 0x257F, 0x25A0, 0x25FF, 0 };
    ImFontConfig fc; fc.FontDataOwnedByAtlas = false;
    g_font = io.Fonts->AddFontFromMemoryTTF((void*)pc_font_ttf, (int)(pc_font_ttf_end - pc_font_ttf), 18.0f, &fc, ranges);
    g_fontBig = io.Fonts->AddFontFromMemoryTTF((void*)pc_font_ttf, (int)(pc_font_ttf_end - pc_font_ttf), 34.0f, &fc, ranges);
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
    ms_set_clock(frame_millis);
    ms_set_interrupt(stop_pressed);

    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    int winW = 1600, winH = 900;
    SDL_Rect desk;
    if (SDL_GetDisplayUsableBounds(0, &desk) == 0 && desk.w > 1400) { winW = desk.w * 9 / 10; winH = desk.h * 9 / 10; }
    SDL_Window* win = SDL_CreateWindow("MiniSharpNX Studio PC", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, winW, winH,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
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
    build_fonts();
    ImGui_ImplSDL2_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer2_Init(ren);
    game_init(ren);
    game_set_font(g_font);
    gui_init(nullptr);

    load_settings();
    scan_projects();
    if (const char* p = getenv("MS_STUDIO_PC_PROJECT")) {
        open_project(p);
        if (getenv("MS_STUDIO_PC_PLAY")) play(g_projDir);
    }
    const char* shot = getenv("MS_STUDIO_SHOT");
    int shotFrames = getenv("MS_STUDIO_PC_FRAMES") ? atoi(getenv("MS_STUDIO_PC_FRAMES")) : 90, frame = 0;

    bool quit = false;
    while (!quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            if (ev.type == SDL_QUIT) quit = true;
            if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_CLOSE && ev.window.windowID == SDL_GetWindowID(win)) quit = true;
        }
        run_frame();
        if (g_playOnly && !running()) g_playOnly = false;
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        g_gameRect = false;
        if (running() && ImGui::IsKeyPressed(ImGuiKey_Escape) && !io.WantTextInput) game_stop();
        if (g_playOnly) play_only_screen();
        else if (g_project.empty()) start_screen();
        else if (!project_screen()) quit = true;
        game_gui_after();
        std::string title = g_project.empty() ? "MiniSharpNX Studio PC" : "MiniSharpNX Studio PC – " + g_project;
        SDL_SetWindowTitle(win, title.c_str());
        ImGui::Render();
        SDL_RenderSetScale(ren, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(ren, 20, 22, 28, 255);
        SDL_RenderClear(ren);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), ren);
        if (shot && ++frame >= shotFrames) { save_shot(ren, shot); quit = true; }
        SDL_RenderPresent(ren);
    }
    if (running()) run_end(nullptr);
    save_settings();
    gui_shutdown();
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
