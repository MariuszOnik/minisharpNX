/* MiniSharpNX Studio (studio.h): programs on the left, the editor in the middle, the output below.
 * One ImGui window over the whole screen. A program runs in the same frame loop: Main at once (a long loop can be
 * stopped: Esc on the PC, + and - together on the Switch), Update / Draw one step per frame, Console.ReadLine
 * pauses it until the line is typed in the output panel. Games do not draw yet (N2 step c: GfxBackend on SDL). */
#include "studio.h"
#include <SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include "imgui_internal.h"     /* ImTextCharFromUtf8 */
#include "TextEditor.h"
#include "oskbd.h"
#include "studio_help.h"
#include "touch.h"
#include <cfloat>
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
#include "gfx.h"
#include "project.h"
}

/* the font, built into the program (FONT_FILE: the Makefile gives its full path) */
#define STR_(x) #x
#define STR(x) STR_(x)
#ifdef _WIN32
#define RODATA ".section .rdata,\"dr\"\n"
#else
#define RODATA ".section .rodata\n"
#endif
__asm__(RODATA ".global ms_font_ttf\n.balign 16\nms_font_ttf:\n.incbin \"" STR(FONT_FILE) "\"\n"
        ".global ms_font_ttf_end\nms_font_ttf_end:\n.byte 0\n.text\n");
extern "C" const unsigned char ms_font_ttf[], ms_font_ttf_end[];

namespace {

const StudioConfig* g_cfg;

/* ---------- the program's output ---------- */
std::string g_out;
bool g_outScroll;
void out_write(const char* s) {
    g_out += s;
    if (g_out.size() > 256 * 1024) g_out.erase(0, g_out.size() - 192 * 1024);
    g_outScroll = true;
    if (g_cfg && g_cfg->log) g_cfg->log(s);
}

/* ---------- files: programs (*.cs) and projects (folders) of the app folder ---------- */
struct Entry { std::string name, path; bool dir; std::vector<Entry> kids; };
std::vector<Entry> g_tree;

bool ends_with(const std::string& s, const char* e) {
    size_t n = strlen(e);
    return s.size() >= n && s.compare(s.size() - n, n, e) == 0;
}
bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }

std::vector<Entry> scan(const std::string& dir, bool root) {
    std::vector<Entry> v;
    DIR* d = opendir(dir.c_str());
    if (!d) return v;
    while (struct dirent* e = readdir(d)) {
        std::string n = e->d_name;
        if (n.empty() || n[0] == '.') continue;
        Entry x; x.name = n; x.path = dir + "/" + n; x.dir = is_dir(x.path);
        if (x.dir) {
            if (!root || n == "tests" || n == "themes" || n == "docs" || n == "logs" || n == "lib") continue;
            x.kids = scan(x.path, false);
        } else if (!ends_with(n, ".cs") && (root || !ends_with(n, ".txt"))) continue;
        v.push_back(x);
    }
    closedir(d);
    std::sort(v.begin(), v.end(), [](const Entry& a, const Entry& b) {
        if (a.dir != b.dir) return a.dir;
        return a.name < b.name;
    });
    return v;
}
void rescan() { g_tree = scan(g_cfg->appDir, true); }

std::string read_file(const std::string& p, bool* ok) {
    std::string s;
    FILE* f = fopen(p.c_str(), "rb");
    *ok = f != nullptr;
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

/* ---------- the editor ---------- */
TextEditor* g_edp;                  /* made after ImGui::CreateContext (its constructor uses ImGui) */
#define g_ed (*g_edp)
std::string g_path;                 /* the open file ("" none) */
int g_savedUndo;                    /* undo index when it was loaded or saved: different = changed */
std::string g_status;
bool g_showFiles = true, g_showOut = true;     /* the side panels; hidden = a narrow tab that opens them */

bool modified() { return !g_path.empty() && g_ed.GetUndoIndex() != g_savedUndo; }
void save() {
    if (g_path.empty()) return;
    std::string t = g_ed.GetText();
    if (write_file(g_path, t)) { g_savedUndo = g_ed.GetUndoIndex(); g_status = "zapisano " + g_path; }
    else g_status = "nie da sie zapisac " + g_path;
}
void open_file(const std::string& p) {
    if (modified()) save();
    bool ok; std::string s = read_file(p, &ok);
    if (!ok) { g_status = "nie da sie otworzyc " + p; return; }
    g_ed.SetText(s);
    g_ed.SetCursorPosition(0, 0);
    g_path = p;
    g_savedUndo = g_ed.GetUndoIndex();
    g_status = "";
}

/* ---------- running a program ---------- */
enum { PH_NONE, PH_MAIN, PH_FRAMES };
struct Run {
    Program* p = nullptr; VM* vm = nullptr; Project proj{};
    int mi = -1, up = -1, dr = -1, phase = PH_NONE, frame = 0;
    bool waiting = false;           /* stopped in Console.ReadLine */
    std::string file;               /* the file whose errors move the editor's cursor */
} g_run;
double g_ms;                        /* the game's clock: 1/60 s per Update step, as on the other hosts */
char g_input[512];
bool g_focusInput;

int frame_millis() { return (int)g_ms; }
int stop_pressed() {
    if (g_cfg->stopPressed && g_cfg->stopPressed()) return 1;
    SDL_PumpEvents();
    const Uint8* k = SDL_GetKeyboardState(nullptr);
    return k[SDL_SCANCODE_ESCAPE];
}

void jump_to_error(const char* msg) {
    /* "line 12: ..." (a single file) or "Player.cs line 12: ..." (a project): the cursor goes there */
    const char* l = strstr(msg, "line ");
    if (!l || g_path.empty()) return;
    std::string base = g_path.substr(g_path.find_last_of('/') + 1);
    if (l != msg) {
        std::string name(msg, l - msg);
        while (!name.empty() && name.back() == ' ') name.pop_back();
        if (name != base) return;
    } else if (g_run.file != g_path) return;
    int line = atoi(l + 5);
    if (line > 0) { g_ed.SetCursorPosition(line - 1, 0); g_ed.SetViewAtLine(line - 1, TextEditor::SetViewAtLineMode::Centered); }
}

void run_end(const char* error) {
    if (error && *error) {
        char m[1100]; snprintf(m, sizeof m, "%s", error);
        project_map_error(&g_run.proj, m, sizeof m);
        out_write("\n"); out_write(m); out_write("\n");
        const char* body = strncmp(m, "runtime error: ", 15) == 0 ? m + 15 : strncmp(m, "compile error: ", 15) == 0 ? m + 15 : m;
        jump_to_error(body);
        g_status = "blad - kursor na linii z bledem";
    } else g_status = "koniec programu";
    if (g_run.vm) vm_free(g_run.vm);
    if (g_run.p) ms_free_program(g_run.p);
    project_free(&g_run.proj);
    g_run = Run();
}

bool running() { return g_run.phase != PH_NONE; }

/* what follows the result r of the phase that just ran */
void after(int r) {
    if (r == MS_WAIT_INPUT) { g_run.waiting = true; g_focusInput = true; return; }
    g_run.waiting = false;
    if (!r) {
        if (ms_vm_quit_requested(g_run.vm)) { run_end(nullptr); return; }
        std::string e = std::string("runtime error: ") + ms_vm_error(g_run.vm);
        run_end(e.c_str());
        return;
    }
    if (g_run.phase == PH_MAIN) {
        if (g_run.up >= 0 || g_run.dr >= 0) { g_run.phase = PH_FRAMES; out_write("(Update/Draw dziala - ekran gry przyjdzie w kolejnym kroku; Stop = koniec)\n"); }
        else run_end(nullptr);
    }
}

void run_start() {
    if (g_path.empty() || running()) return;
    g_showOut = true;
    save();
    g_out.clear();
    std::string root = g_cfg->appDir;
    std::string dir = g_path.substr(0, g_path.find_last_of('/'));
    bool isProject = dir != root;               /* a file in a folder below the app folder = a project */
    char err[1024] = "";
    std::string src;
    if (isProject) {
        if (!project_load(dir.c_str(), &g_run.proj, err, sizeof err)) { out_write(err); out_write("\n"); return; }
        src = g_run.proj.src;
    } else {
        bool ok; src = read_file(g_path, &ok);
        g_run.file = g_path;
    }
    g_run.p = ms_compile(src.c_str(), err, sizeof err);
    if (!g_run.p) { std::string e = std::string("compile error: ") + err; g_run.phase = PH_MAIN; run_end(e.c_str()); return; }
    int si = ms_entry(g_run.p, MS_ENTRY_STATIC_INIT);
    g_run.mi = ms_entry(g_run.p, MS_ENTRY_MAIN);
    g_run.up = ms_hook(g_run.p, "Update"); g_run.dr = ms_hook(g_run.p, "Draw");
    g_run.phase = PH_MAIN;
    if (g_run.mi < 0 && g_run.up < 0 && g_run.dr < 0) {
        run_end("compile error: line 1: no entry point: add 'static void Main()', 'Update()' or 'Draw()'");
        return;
    }
    g_status = "dziala...";
    g_ms = 0;
    lib_gfx_reset();
    lib_set_dir(dir.c_str());
    g_run.vm = vm_new(g_run.p);
    /* static fields first; Console.ReadLine there is rare, so it is answered like the end of input */
    int r = si < 0 ? 1 : vm_call(g_run.vm, si);
    while (r == MS_WAIT_INPUT) r = vm_resume_input(g_run.vm, nullptr);
    if (!r) { after(r); return; }
    if (g_run.mi >= 0) after(vm_call(g_run.vm, g_run.mi));
    else after(1);
}

void run_frame() {                  /* one Update step of a running game */
    if (g_run.phase != PH_FRAMES || g_run.waiting) return;
    g_ms += 1000.0 / 60;
    lib_input_frame(0, 0, 0, 0);
    int r = g_run.up < 0 ? 1 : vm_call(g_run.vm, g_run.up);
    if (r == 1) r = vm_tick_coroutines(g_run.vm);
    lib_time_frame(1.0f / 60);
    int every = 60 / lib_draw_rate();
    if (r == 1 && g_run.dr >= 0 && g_run.frame % every == every - 1) { lib_draw_begin(); r = vm_call(g_run.vm, g_run.dr); }
    g_run.frame++;
    after(r);
}

void send_input(const char* line) {
    out_write(line); out_write("\n");
    g_run.waiting = false;
    after(vm_resume_input(g_run.vm, line));
}

/* ---------- new file / project ---------- */
char g_newName[64];
bool g_newProject;
void create_new() {
    std::string n = g_newName;
    while (!n.empty() && n.back() == ' ') n.pop_back();
    if (n.empty()) return;
    std::string path;
    if (g_newProject) {
        std::string dir = std::string(g_cfg->appDir) + "/" + n;
        MKDIR(dir.c_str());
        path = dir + "/Program.cs";
    } else {
        if (!ends_with(n, ".cs")) n += ".cs";
        std::string dir = g_path.empty() ? std::string(g_cfg->appDir) : g_path.substr(0, g_path.find_last_of('/'));
        path = dir + "/" + n;
    }
    FILE* f = fopen(path.c_str(), "rb");
    if (f) { fclose(f); g_status = "plik juz jest: " + path; open_file(path); return; }
    write_file(path, "using System;\n\nclass Program\n{\n    static void Main()\n    {\n        Console.WriteLine(\"Czesc!\");\n    }\n}\n");
    rescan();
    open_file(path);
}

/* ---------- the screen ---------- */
void tree_ui(const std::vector<Entry>& v) {
    for (const Entry& e : v) {
        if (e.dir) {
            if (ImGui::TreeNodeEx(e.path.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth, "[%s]", e.name.c_str())) {
                tree_ui(e.kids);
                ImGui::TreePop();
            }
        } else if (ImGui::Selectable(e.name.c_str(), e.path == g_path, 0, ImVec2(0, ImGui::GetFontSize() * 1.7f))) open_file(e.path);
    }
}

void insert_text(const char* s) {   /* through the clipboard: the editor has no public insert */
    std::string old = ImGui::GetClipboardText() ? ImGui::GetClipboardText() : "";
    ImGui::SetClipboardText(s);
    g_ed.Paste();
    ImGui::SetClipboardText(old.c_str());
}

Osk g_osk;
bool g_help;
bool g_openMenu;                        /* open Menu in the next frame */
/* selecting: a finger drag and the D-pad select text instead of scrolling / moving; a long press in the code turns it on,
   a short tap off (TextEditor keeps it), the Zaznacz button toggles it */
#define g_select (g_edp->mTouchSelect)
float g_fps = 60;

/* ---------- zoom: the size of all text, kept in <appDir>/studio.cfg ---------- */
int g_zoom = 24, g_zoomWanted = 24;     /* font pixels; A- / A+ change g_zoomWanted, the loop rebuilds the font */
std::string settings_path() { return std::string(g_cfg->appDir) + "/studio.cfg"; }
void load_settings() {
    FILE* f = fopen(settings_path().c_str(), "rb");
    if (!f) return;
    int z;
    if (fscanf(f, "zoom=%d", &z) == 1 && z >= 14 && z <= 56) g_zoom = g_zoomWanted = z;
    fclose(f);
}
void save_settings() {
    FILE* f = fopen(settings_path().c_str(), "wb");
    if (f) { fprintf(f, "zoom=%d\n", g_zoom); fclose(f); }
}
/* the font made at the exact size (sharp letters at every zoom), and a large one for the keyboard's labels */
void build_fonts(int px) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    /* Latin with Polish letters (Latin Extended-A), punctuation, arrows, box lines */
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0100, 0x017F, 0x2000, 0x206F, 0x2190, 0x21FF, 0x2500, 0x257F, 0 };
    ImFontConfig fc; fc.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF((void*)ms_font_ttf, (int)(ms_font_ttf_end - ms_font_ttf), (float)px, &fc, ranges);
    g_osk.font = io.Fonts->AddFontFromMemoryTTF((void*)ms_font_ttf, (int)(ms_font_ttf_end - ms_font_ttf), 44.0f, &fc, ranges);
}

/* what the on-screen keyboard typed: into the Console.ReadLine line while a program waits, else into the editor */
void osk_events() {
    for (const OskEvent& e : g_osk.events) {
        if (g_run.waiting) {
            size_t n = strlen(g_input);
            if (e.kind == OSK_TEXT && n + e.text.size() < sizeof g_input) strcat(g_input, e.text.c_str());
            else if (e.kind == OSK_BACKSPACE && n) { do n--; while (n && ((unsigned char)g_input[n] & 0xC0) == 0x80); g_input[n] = 0; }
            else if (e.kind == OSK_ENTER) { std::string l = g_input; g_input[0] = 0; send_input(l.c_str()); }
            continue;
        }
        if (g_path.empty() || g_help) continue;
        if (e.kind == OSK_TEXT) {
            const char* t = e.text.c_str();
            while (*t) { unsigned int c; t += ImTextCharFromUtf8(&c, t, nullptr); g_ed.TypeCharacter((ImWchar)c); }
        } else if (e.kind == OSK_BACKSPACE) g_ed.TypeBackspace();
        else if (e.kind == OSK_ENTER) g_ed.TypeCharacter('\n');
        else g_ed.TypeMove(e.dx, e.dy, g_select);
    }
    g_osk.events.clear();
}

/* a Help example: a copy in pomoc.cs next to the programs, opened in the editor */
void try_example(const std::string& code) {
    if (running()) return;
    std::string p = std::string(g_cfg->appDir) + "/pomoc.cs";
    if (modified()) save();
    write_file(p, code);
    rescan();
    open_file(p);
    g_help = false;
    g_status = "przyklad z pomocy w pomoc.cs - Run uruchamia";
}

void output_ui(float h) {
    ImGui::BeginChild("wynik", ImVec2(0, h), ImGuiChildFlags_Borders);
    float inputH = g_run.waiting ? ImGui::GetFrameHeightWithSpacing() : 0;
    ImGui::BeginChild("tekst", ImVec2(0, -inputH));
    touch_scroll();
    ImGui::TextUnformatted(g_out.c_str(), g_out.c_str() + g_out.size());
    if (g_outScroll) { ImGui::SetScrollHereY(1.0f); g_outScroll = false; }
    ImGui::EndChild();
    if (g_run.waiting) {
        if (g_focusInput && !g_osk.visible) { ImGui::SetKeyboardFocusHere(); g_focusInput = false; }
        ImGui::SetNextItemWidth(-ImGui::GetFontSize() * (g_cfg->askText ? 9 : 5));
        bool enter = ImGui::InputText("##in", g_input, sizeof g_input, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (enter || ImGui::Button("Enter")) { std::string l = g_input; g_input[0] = 0; send_input(l.c_str()); }
        if (g_cfg->askText && g_run.waiting) {
            ImGui::SameLine();
            if (ImGui::Button("Systemowa")) { char t[512] = ""; if (g_cfg->askText("Console.ReadLine", t, sizeof t)) send_input(t); }
        }
    }
    ImGui::EndChild();
}

bool frame_ui() {
    bool quit = false;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("Studio", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);
    /* the bar: few large buttons (easy to hit with a finger), the rest in Menu; it scrolls sideways with a finger
       when it does not fit (a large zoom) */
    float big = ImGui::GetFrameHeight() * 1.5f;
    bool openNew = false;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2, 2));
    ImGui::BeginChild("pasek", ImVec2(0, big + 4), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleVar();
    touch_scroll(true);
    auto B = [&](const char* label, bool first = false) { if (!first) ImGui::SameLine(); return ImGui::Button(label, ImVec2(0, big)); };
    ImGui::PushStyleColor(ImGuiCol_Button, running() ? ImVec4(0.55f, 0.18f, 0.18f, 1) : ImVec4(0.16f, 0.45f, 0.22f, 1));
    if (!running()) { if (B("  Run  ", true)) run_start(); }
    else if (B("  Stop  ", true)) { out_write("\n(zatrzymano)\n"); run_end(nullptr); g_status = "zatrzymano"; }
    ImGui::PopStyleColor();
    if (B("Zapisz")) save();
    if (B("Cofnij")) g_ed.Undo();
    if (B("Ponów")) g_ed.Redo();
    /* selecting text: a finger drag over the code (and the D-pad) selects; Copy / Cut / Paste right next to it */
    if (g_select) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.55f, 0.1f, 1));
    bool selClicked = B(g_select ? "Zaznaczanie: tak" : "Zaznacz");
    if (g_select) ImGui::PopStyleColor();
    if (selClicked) g_select = !g_select;
    if (g_select) {
        if (B("Kopiuj")) { g_ed.Copy(); g_select = false; g_status = "skopiowano"; }
        if (B("Wytnij")) { g_ed.Cut(); g_select = false; }
        if (B("Wklej")) { g_ed.Paste(); g_select = false; }
    }
    if (B(g_osk.visible ? "Schowaj klaw." : "Klawiatura")) g_osk.visible = !g_osk.visible;
    if (B(g_help ? "Zamknij pomoc" : "Pomoc")) g_help = !g_help;
    if (B(" A- ")) g_zoomWanted = std::max(14, g_zoom - 2);
    if (B(" A+ ")) g_zoomWanted = std::min(56, g_zoom + 2);
    if (B("Menu") || g_openMenu) { ImGui::OpenPopup("menu"); g_openMenu = false; }
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextDisabled("%s%s", g_path.empty() ? "(brak pliku)" : g_path.c_str(), modified() ? " *" : "");
    ImGui::TextDisabled("%s   %.0f kl/s", g_status.c_str(), g_fps);
    ImGui::EndGroup();
    /* Menu: the less frequent actions, two large buttons a row */
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, ImGui::GetMainViewport()->WorkSize.y * 0.85f));
    if (ImGui::BeginPopup("menu")) {
        touch_scroll();
        float w = ImGui::GetFontSize() * 11;
        int n = 0;
        auto M = [&](const char* label) { if (n++ % 2) ImGui::SameLine(); return ImGui::Button(label, ImVec2(w, big)); };
        if (M("Nowy plik")) { g_newName[0] = 0; g_newProject = false; openNew = true; ImGui::CloseCurrentPopup(); }
        if (M("Nowy projekt")) { g_newName[0] = 0; g_newProject = true; openNew = true; ImGui::CloseCurrentPopup(); }
        if (M("Kopiuj")) { g_ed.Copy(); ImGui::CloseCurrentPopup(); }
        if (M("Wytnij")) { g_ed.Cut(); ImGui::CloseCurrentPopup(); }
        if (M("Wklej")) { g_ed.Paste(); ImGui::CloseCurrentPopup(); }
        if (M("Zaznacz wszystko")) { g_ed.SelectAll(); ImGui::CloseCurrentPopup(); }
        if (M(g_showFiles || g_showOut ? "Sam kod" : "Pokaż panele")) {    /* the code (and the keyboard) over the whole screen */
            bool any = g_showFiles || g_showOut;
            g_showFiles = g_showOut = !any;
            ImGui::CloseCurrentPopup();
        }
        if (M("Odśwież pliki")) { rescan(); ImGui::CloseCurrentPopup(); }
        if (g_cfg->askText && M("Klaw. systemowa")) {
            ImGui::CloseCurrentPopup();
            char t[1024] = ""; if (g_cfg->askText("Wpisz tekst", t, sizeof t)) insert_text(t);
        }
        if (M("Wyjdź")) quit = true;
        if (M("Zamknij menu")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::EndChild();
    if (openNew) ImGui::OpenPopup("nowy");
    if (ImGui::BeginPopup("nowy")) {
        ImGui::Text(g_newProject ? "Nazwa projektu (folderu):" : "Nazwa pliku (.cs):");
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        bool enter = ImGui::InputText("##n", g_newName, sizeof g_newName, ImGuiInputTextFlags_EnterReturnsTrue);
        if (g_cfg->askText) { ImGui::SameLine(); if (ImGui::Button("...")) g_cfg->askText("Nazwa", g_newName, sizeof g_newName); }
        if (enter || ImGui::Button("Utworz")) { create_new(); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine(); if (ImGui::Button("Anuluj")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) save();
    if (ImGui::IsKeyPressed(ImGuiKey_F5) && !running()) run_start();

    {   /* typing on the on-screen keyboard: the console steps aside so the code keeps its room (back when it is hidden) */
        static bool prevKb = false, outBefore = true;
        if (g_osk.visible != prevKb) {
            if (g_osk.visible) { outBefore = g_showOut; g_showOut = false; }
            else g_showOut = outBefore;
            prevKb = g_osk.visible;
        }
    }
    if (g_run.waiting) g_showOut = true;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    /* the programs, or a narrow tab when they are hidden */
    if (g_showFiles) {
        ImGui::BeginChild("pliki", ImVec2(ImGui::GetFontSize() * 11, avail.y), ImGuiChildFlags_Borders);
        touch_scroll();
        if (ImGui::Button("\xe2\x86\x90 schowaj", ImVec2(-1, ImGui::GetFrameHeight() * 1.3f))) g_showFiles = false;
        tree_ui(g_tree);
        ImGui::EndChild();
    } else {
        ImGui::BeginChild("pliki_tab", ImVec2(ImGui::GetFontSize() * 2.2f, avail.y), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
        if (ImGui::Button("\xe2\x86\x92", ImVec2(-1, ImGui::GetFontSize() * 3))) g_showFiles = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pliki");
        ImGui::EndChild();
    }
    ImGui::SameLine();
    /* the editor and the output */
    ImGui::BeginChild("prawa", ImVec2(0, avail.y));
    float sp = ImGui::GetStyle().ItemSpacing.y;
    float kbH = g_osk.visible ? avail.y * 0.44f : 0;
    float mainH = avail.y - (kbH > 0 ? kbH + sp : 0);
    if (g_help) {
        ImGui::BeginChild("pomoc", ImVec2(0, mainH));
        help_ui(g_cfg->docsDir ? g_cfg->docsDir : "sdk/docs", try_example);
        ImGui::EndChild();
    } else if (g_osk.visible && running()) output_ui(mainH);    /* typing for Console.ReadLine: the output gets the room */
    else {
        float tabH = ImGui::GetFrameHeight() * 1.2f;   /* the console's tab: open / hide */
        float outH = !g_showOut ? 0 : g_osk.visible ? mainH * 0.25f : mainH * 0.32f;
        float edH = mainH - outH - tabH - sp * (g_showOut ? 2 : 1);
        if (!g_path.empty()) g_ed.Render("kod", false, ImVec2(0, edH), true);
        else {
            ImGui::BeginChild("kod0", ImVec2(0, edH), ImGuiChildFlags_Borders);
            ImGui::TextWrapped("Wybierz program z listy po lewej albo utworz nowy. Pomoc: przycisk Pomoc.");
            ImGui::EndChild();
        }
        if (ImGui::Button(g_showOut ? "\xe2\x86\x93 Konsola (schowaj)" : "\xe2\x86\x91 Konsola", ImVec2(0, tabH))) g_showOut = !g_showOut;
        if (!g_showOut && !g_out.empty()) { ImGui::SameLine(); ImGui::TextDisabled("(jest wynik)"); }
        if (g_showOut) output_ui(outH);
    }
    if (g_osk.visible) g_osk.Draw(ImGui::GetContentRegionAvail().x, kbH);
    ImGui::EndChild();
    ImGui::End();
    return quit;
}

} // namespace

extern "C" int studio_run(const StudioConfig* cfg) {
    g_cfg = cfg;
    if (const char* sc = getenv("MS_STUDIO_SCREEN"))     /* a check without a window: classes of Help's API list without a description */
        if (!strcmp(sc, "apicheck")) {
            std::string names;
            int n = api_missing(&names);
            printf("api bez opisu: %d %s\n", n, names.c_str());
            return n ? 2 : 0;
        }
    lib_set_output(out_write);
    ms_set_clock(frame_millis);
    ms_set_interrupt(stop_pressed);

#ifdef __SWITCH__
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");     /* the touch screen works as the mouse */
#else
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");     /* a laptop touchpad must not click by itself */
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        if (cfg->log) { cfg->log("SDL_Init: "); cfg->log(SDL_GetError()); cfg->log("\n"); }
        return 1;
    }
    SDL_Window* win = SDL_CreateWindow("MiniSharpNX Studio", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
                                       (cfg->fullscreen ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_RESIZABLE) | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer* ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!ren) {
        if (cfg->log) { cfg->log("SDL window: "); cfg->log(SDL_GetError()); cfg->log("\n"); }
        SDL_Quit();
        return 1;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    /* keyboard navigation only: the pad's D-pad moves the text cursor in the code (oskbd), touch does the rest */
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.ScaleAllSizes(1.4f);
    st.FrameRounding = 4; st.ChildRounding = 4; st.PopupRounding = 4;
    st.ScrollbarSize = 30; st.GrabMinSize = 40;     /* scroll bars for a finger */
    st.SelectableTextAlign = ImVec2(0, 0.5f);       /* tall list rows: the name in the middle */
    st.TouchExtraPadding = ImVec2(4, 4);            /* a finger is less exact than a mouse */
    io.MouseDoubleClickMaxDist = 30;                /* a double tap (selects a word in the code): two taps of a finger */
    io.MouseDoubleClickTime = 0.45f;
    load_settings();
    build_fonts(g_zoom);
    ImGui_ImplSDL2_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer2_Init(ren);
#ifdef __SWITCH__
    ImGui::GetPlatformIO().Platform_SetImeDataFn = nullptr;   /* no system keyboard popping up on its own */
#endif

    g_edp = new TextEditor();
    g_ed.SetLanguageDefinition(TextEditor::LanguageDefinitionId::Cs);
    g_ed.SetPalette(TextEditor::PaletteId::Dark);
    g_ed.SetTabSize(4);
    g_ed.SetShowWhitespacesEnabled(false);
    rescan();
    bool openMenu = false;
    if (const char* sc = getenv("MS_STUDIO_SCREEN")) {   /* for screenshots: start on one screen (api, words, keys, menu) */
        std::string v = sc;
        if (v == "api" || v == "words" || v == "help") { g_help = true; help_set_tab(v == "api" ? 1 : v == "words" ? 2 : 0); }
        if (v == "keys") g_osk.visible = true;
        if (v == "menu") openMenu = true;
    }
    {   /* start with main.cs when it is there */
        std::string m = std::string(cfg->appDir) + "/main.cs";
        FILE* f = fopen(m.c_str(), "rb");
        if (f) { fclose(f); open_file(m); }
    }

    bool quit = false;
    while (!quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            if (ev.type == SDL_QUIT) quit = true;
            if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_CLOSE && ev.window.windowID == SDL_GetWindowID(win)) quit = true;
        }
        if (cfg->quitRequested && cfg->quitRequested()) quit = true;
        {   /* the on-screen keyboard reads the pad itself; ImGui's gamepad navigation only while it is hidden */
            static Uint32 last = SDL_GetTicks();
            Uint32 now = SDL_GetTicks();
            float dt = (now - last) / 1000.0f; last = now;
            if (dt > 0.1f) dt = 0.1f;
            g_osk.Input(dt);
        }
        if (g_zoomWanted != g_zoom) {   /* A- / A+: the font again at the new size (outside the frame) */
            g_zoom = g_zoomWanted;
            build_fonts(g_zoom);
            ImGui_ImplSDLRenderer2_DestroyFontsTexture();   /* NewFrame makes it again */
            save_settings();
        }
        run_frame();
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        if (openMenu) { g_openMenu = true; openMenu = false; }
        if (frame_ui()) quit = true;
        if (io.MouseDown[0] && io.MouseSource == ImGuiMouseSource_TouchScreen)   /* a dot where the finger is: the touch got here */
            ImGui::GetForegroundDrawList()->AddCircleFilled(io.MousePos, g_select ? 22.0f : 14.0f,
                                                            g_select ? IM_COL32(255, 140, 30, 170) : IM_COL32(255, 220, 80, 140), 20);
        g_fps = g_fps * 0.95f + (io.DeltaTime > 0 ? 1.0f / io.DeltaTime : 60) * 0.05f;
        osk_events();
        ImGui::Render();
        SDL_RenderSetScale(ren, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(ren, 20, 22, 28, 255);
        SDL_RenderClear(ren);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), ren);
        SDL_RenderPresent(ren);
    }
    if (running()) run_end(nullptr);
    if (modified()) save();
    delete g_edp; g_edp = nullptr;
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
