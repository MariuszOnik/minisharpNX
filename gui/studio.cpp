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
#include "studio_game.h"
#include "touch.h"
#include "http.h"
#include "studio_iso.h"
#include "studio_ai.h"
#include "json_mini.h"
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
#include "audio.h"
#include "project.h"
#include "service.h"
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
/* in a project folder every file is listed: text files open in the editor, the rest (pictures, sounds...) are shown
   dimmed with their kind and size */
struct Entry { std::string name, path; bool dir; bool text = true; long size = 0; std::vector<Entry> kids; };
std::vector<Entry> g_tree;

bool ends_with(const std::string& s, const char* e) {
    size_t n = strlen(e);
    return s.size() >= n && s.compare(s.size() - n, n, e) == 0;
}
bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
long file_size(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 ? (long)st.st_size : 0; }

std::string lower_ext(const std::string& n) {
    size_t d = n.find_last_of('.');
    std::string e = d == std::string::npos ? "" : n.substr(d + 1);
    for (char& c : e) c = (char)tolower((unsigned char)c);
    return e;
}
bool is_text_file(const std::string& n) {
    static const char* T[] = { "cs", "txt", "json", "md", "csv", "xml", "ini", "cfg", "lua", "glsl" };
    std::string e = lower_ext(n);
    for (const char* t : T) if (e == t) return true;
    return false;
}
std::string size_text(long b) {
    char s[32];
    if (b < 1024) snprintf(s, sizeof s, "%ld B", b);
    else if (b < 1024 * 1024) snprintf(s, sizeof s, "%ld KB", (b + 512) / 1024);
    else snprintf(s, sizeof s, "%.1f MB", b / (1024.0 * 1024.0));
    return s;
}

std::vector<Entry> scan(const std::string& dir, bool root, int depth = 0) {
    std::vector<Entry> v;
    DIR* d = opendir(dir.c_str());
    if (!d) return v;
    while (struct dirent* e = readdir(d)) {
        std::string n = e->d_name;
        if (n.empty() || n[0] == '.') continue;
        Entry x; x.name = n; x.path = dir + "/" + n; x.dir = is_dir(x.path);
        if (x.dir) {
            if (root && (n == "tests" || n == "themes" || n == "docs" || n == "logs" || n == "lib")) continue;
            if (depth >= 4) continue;
            x.kids = scan(x.path, false, depth + 1);
        } else if (root) {
            if (!ends_with(n, ".cs")) continue;      /* the app folder: only programs (no studio.cfg, log.txt, openai.key) */
        } else {
            x.text = is_text_file(n);
            x.size = file_size(x.path);
        }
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

/* ---------- suggestions: after "expr." a list of its members (lang/service.h), the call's signature above ---------- */
MsService* g_svc;                   /* text 0 = the editor, then the project's other files */
struct Sug {
    bool open = false, skip = false; /* skip: the next text change (taking a suggestion) does not open the list again */
    int sel = 0, n = 0, start = 0, cursor = 0;      /* start..cursor = the typed part of the word (bytes in g_svcText) */
    bool scrollToSel = false;
    char words[64][SVC_WORD];
    char sig[256] = ""; int sigArg = 0;
    int undo = -1, lines = -1, cl = -1, ci = -1;    /* what was seen last frame: a change = look again */
} g_sug;
std::string g_svcText;

void svc_load(const std::string& path, const std::string& text) {
    /* a file of a project: the other .cs files of its folder too (their classes and methods are suggested) */
    if (!g_svc) g_svc = svc_new();
    std::vector<std::string> others;
    std::string dir = path.substr(0, path.find_last_of('/'));
    if (dir != g_cfg->appDir)
        if (DIR* d = opendir(dir.c_str())) {
            while (struct dirent* e = readdir(d)) {
                std::string p = dir + "/" + e->d_name;
                bool ok;
                if (ends_with(p, ".cs") && p != path) { std::string t = read_file(p, &ok); if (ok) others.push_back(t); }
            }
            closedir(d);
        }
    std::vector<const char*> all{ text.c_str() };
    for (const std::string& o : others) all.push_back(o.c_str());
    svc_set_texts(g_svc, all.data(), (int)all.size());
    g_svcText = text;
    g_sug = Sug();
}

void sug_close() { g_sug.open = false; g_edp->mPopupKeys = false; }

void sug_take(int i) {
    if (!g_sug.open || i < 0 || i >= g_sug.n) return;
    g_ed.SelectBeforeCursor(g_sug.cursor - g_sug.start);    /* the typed part is replaced by the whole name */
    std::string old = ImGui::GetClipboardText() ? ImGui::GetClipboardText() : "";
    ImGui::SetClipboardText(g_sug.words[i]);
    g_ed.Paste();
    ImGui::SetClipboardText(old.c_str());
    sug_close();
    g_sug.skip = true;
    g_ed.Focus();
}

void sug_move(int d) {
    if (!g_sug.n) return;
    g_sug.sel = (g_sug.sel + d + g_sug.n) % g_sug.n;
    g_sug.scrollToSel = true;
}

/* after the editor's frame: when the text or the cursor changed, ask the language service again */
void sug_update() {
    int cl, ci;
    g_ed.GetCursorCharIndex(cl, ci);
    int undo = g_ed.GetUndoIndex(), lines = g_ed.GetLineCount();
    bool textChanged = undo != g_sug.undo || lines != g_sug.lines;
    if (!textChanged && cl == g_sug.cl && ci == g_sug.ci) return;
    g_sug.undo = undo; g_sug.lines = lines; g_sug.cl = cl; g_sug.ci = ci;
    if (textChanged) { g_svcText = g_ed.GetText(); svc_set_text(g_svc, 0, g_svcText.c_str()); }
    size_t off = 0;
    for (int l = 0; l < cl && off < g_svcText.size(); l++) {
        size_t nl = g_svcText.find('\n', off);
        if (nl == std::string::npos) { off = g_svcText.size(); break; }
        off = nl + 1;
    }
    int cursor = (int)std::min(off + ci, g_svcText.size());
    if (!svc_signature(g_svc, 0, cursor, g_sug.sig, sizeof g_sug.sig, &g_sug.sigArg)) g_sug.sig[0] = 0;
    /* the list opens when typing (not when only the cursor moves: the D-pad must stay free), and stays while
       the cursor is in the same word */
    bool skip = textChanged && g_sug.skip;
    if (textChanged) g_sug.skip = false;
    if (!textChanged && !g_sug.open) return;
    if (skip) { sug_close(); return; }
    int start = cursor;
    int n = svc_complete(g_svc, 0, cursor, &start, g_sug.words, 64);
    bool member = start > 0 && g_svcText[start - 1] == '.';
    int typed = cursor - start;
    if (n == 1 && (int)strlen(g_sug.words[0]) == typed && !strncmp(g_sug.words[0], g_svcText.c_str() + start, typed)) n = 0;  /* already whole */
    if (!member || n <= 0) { sug_close(); return; }
    if (!g_sug.open || start != g_sug.start) g_sug.sel = 0;
    g_sug.n = n; g_sug.start = start; g_sug.cursor = cursor;
    if (g_sug.sel >= n) g_sug.sel = 0;
    g_sug.open = true; g_edp->mPopupKeys = true;
    g_sug.scrollToSel = true;
}

/* the list under the cursor (above it when there is no room below), and the signature above the cursor's line;
   area = the editor's rectangle */
void sug_ui(ImVec2 areaMin, ImVec2 areaMax) {
    if (!g_edp->mCursorShown) return;
    float lh = g_ed.GetLineHeight(), fs = ImGui::GetFontSize();
    ImVec2 c = g_edp->mCursorScreen;
    if (g_sug.sig[0] && !g_sug.open) {      /* "void WriteLine(string)" while typing the arguments */
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        ImVec2 ts = ImGui::CalcTextSize(g_sug.sig);
        ImVec2 p(std::min(c.x, areaMax.x - ts.x - 12), c.y - ts.y - 10);
        if (p.y < areaMin.y) p.y = c.y + lh + 4;
        p.x = std::max(p.x, areaMin.x);
        dl->AddRectFilled(ImVec2(p.x - 6, p.y - 4), ImVec2(p.x + ts.x + 6, p.y + ts.y + 4), IM_COL32(40, 44, 58, 235), 4);
        dl->AddRect(ImVec2(p.x - 6, p.y - 4), ImVec2(p.x + ts.x + 6, p.y + ts.y + 4), IM_COL32(110, 120, 150, 255), 4);
        dl->AddText(p, IM_COL32(220, 225, 240, 255), g_sug.sig);
    }
    if (!g_sug.open) return;
    ImGuiIO& io = ImGui::GetIO();
    /* the PC keyboard: Up / Down choose, Enter / Tab take, Esc closes (the editor leaves these keys alone) */
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) sug_move(1);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) sug_move(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { sug_close(); return; }
    if (!io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter) || ImGui::IsKeyPressed(ImGuiKey_Tab))) {
        sug_take(g_sug.sel); return;
    }
    float rowH = fs * 1.7f, pad = ImGui::GetStyle().WindowPadding.y;
    float w = 0;
    for (int i = 0; i < g_sug.n; i++) w = std::max(w, ImGui::CalcTextSize(g_sug.words[i]).x);
    w += fs * 2.5f + ImGui::GetStyle().ScrollbarSize;
    int rows = std::min(g_sug.n, 7);
    float h = rows * (rowH + ImGui::GetStyle().ItemSpacing.y) - ImGui::GetStyle().ItemSpacing.y + pad * 2;
    /* the list starts under the first letter of the word */
    ImVec2 p(c.x - ImGui::CalcTextSize(g_svcText.c_str() + g_sug.start, g_svcText.c_str() + g_sug.cursor).x - fs * 0.4f -
             ImGui::GetStyle().WindowPadding.x, c.y + lh + 2);
    /* below the line, or above it when there is more room there; shorter when neither side has room (the typed
       line stays visible) */
    float below = areaMax.y - (c.y + lh + 2), above = c.y - 2 - areaMin.y;
    if (h > below && above > below) { h = std::min(h, above); p.y = c.y - 2 - h; }
    else h = std::min(h, std::max(below, rowH + pad * 2));
    p.x = std::max(areaMin.x, std::min(p.x, areaMax.x - w));
    ImGui::SetNextWindowPos(p);
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.12f, 0.13f, 0.18f, 0.97f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.45f, 0.5f, 0.65f, 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2);
    ImGui::Begin("##podpowiedzi", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                 ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
    touch_scroll();
    int typed = g_sug.cursor - g_sug.start;
    for (int i = 0; i < g_sug.n; i++) {
        ImGui::PushID(i);
        bool sel = i == g_sug.sel;
        if (ImGui::Selectable("##w", sel, 0, ImVec2(0, rowH))) sug_take(i);
        /* the typed letters bright, the rest of the name in the list's colour */
        ImVec2 r = ImGui::GetItemRectMin();
        ImVec2 tp(r.x + fs * 0.4f, r.y + (rowH - fs) * 0.5f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const char* wd = g_sug.words[i];
        int k = std::min(typed, (int)strlen(wd));
        dl->AddText(tp, IM_COL32(255, 210, 90, 255), wd, wd + k);
        dl->AddText(ImVec2(tp.x + ImGui::CalcTextSize(wd, wd + k).x, tp.y), sel ? IM_COL32(255, 255, 255, 255) : IM_COL32(200, 205, 220, 255), wd + k);
        if (sel && g_sug.scrollToSel) { ImGui::SetScrollHereY(0.5f); g_sug.scrollToSel = false; }
        ImGui::PopID();
    }
    if (ImGui::IsWindowFocused() && !ImGui::IsMouseDown(0)) g_ed.Focus();   /* a finger scrolled the list: typing goes on in the code */
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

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
    svc_load(p, s);
    g_path = p;
    g_savedUndo = g_ed.GetUndoIndex();
    g_status = "";
}

/* ---------- running a program ---------- */
enum { PH_NONE, PH_MAIN, PH_FRAMES };
struct Run {
    Program* p = nullptr; VM* vm = nullptr; Project proj{};
    int mi = -1, up = -1, dr = -1, phase = PH_NONE, frame = 0, drawSteps = 0;
    bool waiting = false;           /* stopped in Console.ReadLine */
    std::string file;               /* the file whose errors move the editor's cursor */
} g_run;
bool g_lastError;                   /* the last run ended with an error (the console offers the AI's help) */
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
        g_lastError = true;
    } else g_status = "koniec programu";
    lib_audio_stop_all();               /* the program ended: its sounds stop with it */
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
        if (g_run.up >= 0 || g_run.dr >= 0) { g_run.phase = PH_FRAMES; g_status = "gra dziala - Stop (albo + i - razem, Esc na PC)"; }
        else run_end(nullptr);
    }
}

void run_start() {
    if (g_path.empty() || running()) return;
    g_lastError = false;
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

void game_stop() { out_write("\n(zatrzymano)\n"); run_end(nullptr); g_status = "zatrzymano"; }

void run_frame() {                  /* the Update steps of this displayed frame (60 a second on every display), then Draw */
    if (g_run.phase != PH_FRAMES || g_run.waiting) return;
    if (g_cfg->stopPressed && g_cfg->stopPressed()) { game_stop(); return; }
    double now = SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency();
    int n = lib_frame_steps(now), r = 1;
    int tx = 0, ty = 0, touch = game_touch(&tx, &ty);
    uint32_t buttons = game_buttons();
    for (int i = 0; i < n && r == 1; i++) {
        g_ms += 1000.0 / 60;
        lib_input_frame(buttons, touch, tx, ty);
        r = g_run.up < 0 ? 1 : vm_call(g_run.vm, g_run.up);
        if (r == 1) r = vm_tick_coroutines(g_run.vm);
        lib_time_frame(1.0f / 60);
        g_run.frame++;
        g_run.drawSteps++;
    }
    int every = 60 / lib_draw_rate();       /* Gfx.FrameRate(30): Draw after every second step */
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
        } else if (e.text) {
            if (ImGui::Selectable(e.name.c_str(), e.path == g_path, 0, ImVec2(0, ImGui::GetFontSize() * 1.7f))) open_file(e.path);
        } else {   /* picture, sound...: not for the editor, only shown */
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::Selectable((e.name + "  " + size_text(e.size) + "##" + e.path).c_str(),
                              false, ImGuiSelectableFlags_Disabled, ImVec2(0, ImGui::GetFontSize() * 1.7f));
            ImGui::PopStyleColor();
        }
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
bool g_isoScreen;                       /* Menu -> Sprajty iso (studio_iso.cpp) */
bool g_aiScreen;                        /* Menu -> Asystent AI (studio_ai.cpp) */
std::string g_aiModel;                  /* ai.model in studio.cfg; "" = the default */
bool g_openMenu;                        /* open Menu in the next frame */
/* selecting: a finger drag and the D-pad select text instead of scrolling / moving; a long press in the code turns it on,
   a short tap off (TextEditor keeps it), the Zaznacz button toggles it */
#define g_select (g_edp->mTouchSelect)
float g_fps = 60;

/* ---------- zoom: each panel has its own text size; A- / A+ change the panel touched last (g_zoomOf) ----------
   kept in <appDir>/studio.cfg with the pad's buttons */
enum { Z_UI, Z_CODE, Z_HELP, Z_OUT, Z_N };
const char* Z_NAMES[Z_N] = { "ui", "code", "help", "out" };
const char* Z_LABELS[Z_N] = { "przyciski i listy", "kod", "pomoc", "konsola" };
int g_zoom[Z_N] = { 24, 24, 24, 24 }, g_zoomWanted[Z_N] = { 24, 24, 24, 24 };   /* font pixels; the loop rebuilds the fonts */
ImFont* g_font[Z_N];
int g_zoomOf = Z_CODE;                  /* the panel A- / A+ work on: the one touched last (its frame is lit) */
bool g_padScreen;                       /* the "Przyciski" screen */
std::string settings_path() { return std::string(g_cfg->appDir) + "/studio.cfg"; }

/* the OpenAI key: one line in <appDir>/openai.key (never in the .nro or the repo); empty = none */
std::string ai_key_load() {
    std::string k;
    FILE* f = fopen((std::string(g_cfg->appDir) + "/openai.key").c_str(), "rb");
    if (!f) f = fopen((std::string(g_cfg->appDir) + "/openai.key.txt").c_str(), "rb");   /* Windows hides the .txt */
    if (f) {
        char b[512]; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f);
        k.assign(b, n);
    }
    while (!k.empty() && (unsigned char)k.back() <= ' ') k.pop_back();
    size_t s = 0; while (s < k.size() && (unsigned char)k[s] <= ' ') s++;
    if (s >= 3 && (unsigned char)k[0] == 0xEF) s = 3;        /* BOM from Notepad */
    return k.substr(s);
}
void load_settings() {
    FILE* f = fopen(settings_path().c_str(), "rb");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string l = line;
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
        size_t eq = l.find('=');
        if (eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        int z = atoi(v.c_str());
        if (k == "zoom" && z >= 14 && z <= 56)          /* the older file: one size for everything */
            for (int i = 0; i < Z_N; i++) g_zoom[i] = g_zoomWanted[i] = z;
        for (int i = 0; i < Z_N; i++)
            if (k == std::string("zoom.") + Z_NAMES[i] && z >= 14 && z <= 56) g_zoom[i] = g_zoomWanted[i] = z;
        if (k == "ai.model") g_aiModel = v;
        if (k.compare(0, 4, "pad.") == 0)
            for (int a = 0; a < PA_COUNT; a++)
                if (k.substr(4) == PAD_ACTS[a].id) g_osk.bind[a] = v.empty() ? -1 : pad_binding_parse(v);
    }
    fclose(f);
}
void save_settings() {
    FILE* f = fopen(settings_path().c_str(), "wb");
    if (!f) return;
    for (int i = 0; i < Z_N; i++) fprintf(f, "zoom.%s=%d\n", Z_NAMES[i], g_zoom[i]);
    if (!g_aiModel.empty()) fprintf(f, "ai.model=%s\n", g_aiModel.c_str());
    for (int a = 0; a < PA_COUNT; a++) fprintf(f, "pad.%s=%s\n", PAD_ACTS[a].id, pad_binding_name(g_osk.bind[a]).c_str());
    fclose(f);
}
/* the fonts made at the exact sizes (sharp letters at every zoom): one per panel, and a large one for the keyboard */
void build_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    /* Latin with Polish letters (Latin Extended-A), punctuation, arrows, box lines */
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0100, 0x017F, 0x2000, 0x206F, 0x2190, 0x21FF, 0x2500, 0x257F, 0 };
    ImFontConfig fc; fc.FontDataOwnedByAtlas = false;
    for (int i = 0; i < Z_N; i++)       /* the first = the default font (the bar, the lists, the menus) */
        g_font[i] = io.Fonts->AddFontFromMemoryTTF((void*)ms_font_ttf, (int)(ms_font_ttf_end - ms_font_ttf), (float)g_zoom[i], &fc, ranges);
    g_osk.font = io.Fonts->AddFontFromMemoryTTF((void*)ms_font_ttf, (int)(ms_font_ttf_end - ms_font_ttf), 44.0f, &fc, ranges);
}
void zoom_by(int d) {
    int& z = g_zoomWanted[g_zoomOf];
    z = std::max(14, std::min(56, z + d));
    g_status = std::string("tekst: ") + Z_LABELS[g_zoomOf] + " " + std::to_string(z);
}
/* call right after a panel's child window ended: a touch in it makes it the panel A- / A+ work on; the lit frame */
void zoom_panel(int which, ImVec2 a, ImVec2 b) {
    bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
    if (ImGui::IsMouseClicked(0) && ImGui::IsMouseHoveringRect(a, b) && !popup) g_zoomOf = which;
    /* over the panel's own window (a child is drawn after its parent), not over an open menu */
    if (g_zoomOf == which && !popup) ImGui::GetForegroundDrawList()->AddRect(a, b, IM_COL32(255, 200, 70, 230), 4, 0, 3);
}

/* what a pad button asked for (the Studio actions; typing comes as text events) */
void pad_action(int act) {
    switch (act) {
        case PA_MENU: g_openMenu = true; break;
        case PA_ZOOM_OUT: zoom_by(-2); break;
        case PA_ZOOM_IN: zoom_by(2); break;
        case PA_RUN: if (!running()) run_start(); else { out_write("\n(zatrzymano)\n"); run_end(nullptr); g_status = "zatrzymano"; } break;
        case PA_SAVE: save(); break;
        case PA_UNDO: if (!g_path.empty()) g_ed.Undo(); break;
        case PA_REDO: if (!g_path.empty()) g_ed.Redo(); break;
        case PA_HELP: g_help = !g_help; break;
        case PA_SELECT: if (g_edp) g_select = !g_select; break;
        case PA_FILES: { bool any = g_showFiles || g_showOut; g_showFiles = g_showOut = !any; } break;
    }
}

/* what the on-screen keyboard typed: into the Console.ReadLine line while a program waits, else into the editor */
void osk_events() {
    for (const OskEvent& e : g_osk.events) {
        if (e.kind == OSK_ACTION) { pad_action(e.dx); continue; }
        if (g_run.waiting) {
            size_t n = strlen(g_input);
            if (e.kind == OSK_TEXT && n + e.text.size() < sizeof g_input) strcat(g_input, e.text.c_str());
            else if (e.kind == OSK_BACKSPACE && n) { do n--; while (n && ((unsigned char)g_input[n] & 0xC0) == 0x80); g_input[n] = 0; }
            else if (e.kind == OSK_ENTER) { std::string l = g_input; g_input[0] = 0; send_input(l.c_str()); }
            continue;
        }
        if (g_aiScreen) {                   /* the assistant: into the question (studio_ai.cpp) */
            if (e.kind == OSK_TEXT) ai_type(AI_KEY_TEXT, e.text.c_str());
            else if (e.kind == OSK_BACKSPACE) ai_type(AI_KEY_BACKSPACE, nullptr);
            else if (e.kind == OSK_ENTER) ai_type(AI_KEY_ENTER, nullptr);
            continue;
        }
        if (g_isoScreen) {          /* the on-screen keyboard types into the number field being edited */
            ImGuiIO& io = ImGui::GetIO();
            if (!io.WantTextInput) continue;
            if (e.kind == OSK_TEXT) io.AddInputCharactersUTF8(e.text.c_str());
            else if (e.kind == OSK_BACKSPACE || e.kind == OSK_ENTER) {
                ImGuiKey k = e.kind == OSK_ENTER ? ImGuiKey_Enter : ImGuiKey_Backspace;
                io.AddKeyEvent(k, true); io.AddKeyEvent(k, false);
            }
            continue;
        }
        if (g_path.empty() || g_help || g_padScreen) continue;
        if (g_sug.open) {           /* the suggestion list: D-pad up / down chooses, Enter takes, left / right closes */
            if (e.kind == OSK_MOVE && e.dy) { sug_move(e.dy); continue; }
            if (e.kind == OSK_ENTER) { sug_take(g_sug.sel); continue; }
            if (e.kind == OSK_MOVE) sug_close();
        }
        if (e.kind == OSK_TEXT) {
            const char* t = e.text.c_str();
            while (*t) { unsigned int c; t += ImTextCharFromUtf8(&c, t, nullptr); g_ed.TypeCharacter((ImWchar)c); }
        } else if (e.kind == OSK_BACKSPACE) g_ed.TypeBackspace();
        else if (e.kind == OSK_ENTER) g_ed.TypeCharacter('\n');
        else g_ed.TypeMove(e.dx, e.dy, g_select);
    }
    g_osk.events.clear();
}

/* the "Przyciski" screen: every action with its button; a tap on the button = press the new one on the pad */
void pad_screen_ui() {
    ImGui::BeginChild("przyciski", ImVec2(0, 0), ImGuiChildFlags_Borders);
    touch_scroll();
    float big = ImGui::GetFrameHeight() * 1.4f, fs = ImGui::GetFontSize();
    if (ImGui::Button("Zamknij", ImVec2(fs * 8, big))) { g_padScreen = false; g_osk.capture = -1; }
    ImGui::SameLine();
    if (ImGui::Button("Domyślne", ImVec2(fs * 8, big))) { pad_default_bindings(g_osk.bind); g_osk.capture = -1; save_settings(); }
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextWrapped("Stuknij przycisk przy czynności i wciśnij nowy na padzie. Trzymaj ZL albo ZR, żeby ustawić skrót "
                       "(np. ZL+X). Krzyżak zawsze przesuwa kursor; gałka = kursor na klawiaturze.%s",
                       g_osk.padSeen ? "" : "  (Nie widzę pada.)");
    ImGui::EndGroup();
    ImGui::Separator();
    if (ImGui::BeginTable("akcje", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthFixed, fs * 9);
        ImGui::TableSetupColumn("c", ImGuiTableColumnFlags_WidthFixed, fs * 4);
        for (int a = 0; a < PA_COUNT; a++) {
            ImGui::PushID(a);
            ImGui::TableNextRow(0, big + 4);
            ImGui::TableNextColumn();
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (big - fs) * 0.5f);
            ImGui::TextUnformatted(PAD_ACTS[a].label);
            ImGui::TableNextColumn();
            bool cap = g_osk.capture == a;
            std::string name = pad_binding_name(g_osk.bind[a]);
            if (cap) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.55f, 0.1f, 1));
            if (ImGui::Button(cap ? "wciśnij..." : name.empty() ? "-" : name.c_str(), ImVec2(-1, big))) g_osk.capture = cap ? -1 : a;
            if (cap) ImGui::PopStyleColor();
            ImGui::TableNextColumn();
            if (ImGui::Button("brak", ImVec2(-1, big))) { g_osk.bind[a] = -1; g_osk.capture = -1; save_settings(); }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
    if (g_osk.captured) { g_osk.captured = false; save_settings(); }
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
    ImGui::PushFont(g_font[Z_OUT]);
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
    ImGui::PopFont();
    zoom_panel(Z_OUT, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
}

/* a running game (Update / Draw): its picture over the whole window, Stop and the console on top */
bool g_gameOut;                         /* the console shown over the game */
bool game_shown() { return g_run.phase == PH_FRAMES && !g_run.waiting; }
void game_ui() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Gra", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = vp->WorkPos, sz = vp->WorkSize;
    dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(0, 0, 0, 255));
    float s = std::min(sz.x / GAME_W, sz.y / GAME_H);           /* the whole game, centred */
    float ox = p.x + (sz.x - GAME_W * s) / 2, oy = p.y + (sz.y - GAME_H * s) / 2;
    game_render(dl, ox, oy, s, g_osk.font);
    /* small buttons in the top right corner (a finger): Stop, the console */
    float bw = ImGui::GetFontSize() * 5, bh = ImGui::GetFrameHeight() * 1.2f;
    ImGui::SetCursorScreenPos(ImVec2(p.x + sz.x - bw * 2 - 12, p.y + 6));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.18f, 0.18f, 0.8f));
    if (ImGui::Button("Stop", ImVec2(bw, bh)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) game_stop();
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.25f, 0.35f, 0.8f));
    if (ImGui::Button(g_gameOut ? "Schowaj" : "Konsola", ImVec2(bw, bh))) g_gameOut = !g_gameOut;
    ImGui::PopStyleColor();
    if (g_gameOut && running()) {       /* Console.WriteLine of the game, over its lower part */
        ImGui::SetCursorScreenPos(ImVec2(p.x + 8, p.y + sz.y * 0.6f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0.7f));
        output_ui(sz.y * 0.4f - 8);
        ImGui::PopStyleColor();
    }
    ImGui::End();
}

bool frame_ui() {
    if (game_shown()) { game_ui(); return false; }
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
    if (B(" A- ")) zoom_by(-2);     /* the panel with the lit frame (touched last) */
    if (B(" A+ ")) zoom_by(2);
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
        if (M("Przyciski pada")) { g_padScreen = true; g_help = false; ImGui::CloseCurrentPopup(); }
        if (M("Sprajty iso")) {     /* the boxes of isometric sprites, in the folder of the open file */
            std::string d = g_path.empty() ? std::string(g_cfg->appDir) : g_path.substr(0, g_path.find_last_of('/'));
            iso_editor_open(d, g_cfg->appDir);
            g_isoScreen = true; g_help = false; g_padScreen = false; g_showFiles = false;   /* the editor needs the width */
            ImGui::CloseCurrentPopup();
        }
        if (M("Asystent AI")) {     /* a chat with an OpenAI model about MiniSharp (the key: <appDir>/openai.key) */
            g_aiScreen = true; g_isoScreen = false; g_help = false; g_padScreen = false; g_showFiles = false;
            ImGui::CloseCurrentPopup();
        }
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
        zoom_panel(Z_UI, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());   /* the files' size = the bar's and the menus' */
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
    if (g_aiScreen) {
        ImGui::BeginChild("ai_box", ImVec2(0, mainH));
        if (!ai_ui(g_cfg->askText)) g_aiScreen = false;
        ImGui::EndChild();
    } else if (g_isoScreen) {
        ImGui::BeginChild("iso_box", ImVec2(0, mainH));
        if (!iso_editor_ui(g_cfg->askText)) g_isoScreen = false;
        ImGui::EndChild();
    } else if (g_padScreen) {
        ImGui::BeginChild("przyciski_box", ImVec2(0, mainH));
        pad_screen_ui();
        ImGui::EndChild();
    } else if (g_help) {
        ImGui::PushFont(g_font[Z_HELP]);
        ImGui::BeginChild("pomoc", ImVec2(0, mainH));
        help_ui(g_cfg->docsDir ? g_cfg->docsDir : "sdk/docs", try_example);
        ImGui::EndChild();
        ImGui::PopFont();
        zoom_panel(Z_HELP, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    } else if (g_osk.visible && running()) output_ui(mainH);    /* typing for Console.ReadLine: the output gets the room */
    else {
        float tabH = ImGui::GetFrameHeight() * 1.2f;   /* the console's tab: open / hide */
        float outH = !g_showOut ? 0 : g_osk.visible ? mainH * 0.25f : mainH * 0.32f;
        float edH = mainH - outH - tabH - sp * (g_showOut ? 2 : 1);
        if (!g_path.empty()) {
            ImGui::PushFont(g_font[Z_CODE]);
            /* the cursor stays visible while the on-screen keyboard or the pad types (a tap on a key takes ImGui's focus) */
            g_ed.mShowCursorAlways = g_osk.visible || g_osk.padSeen;
            g_ed.Render("kod", false, ImVec2(0, edH), true);
            ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            sug_update();
            sug_ui(a, b);
            ImGui::PopFont();
            zoom_panel(Z_CODE, a, b);
        }
        else {
            ImGui::BeginChild("kod0", ImVec2(0, edH), ImGuiChildFlags_Borders);
            ImGui::TextWrapped("Wybierz program z listy po lewej albo utworz nowy. Pomoc: przycisk Pomoc.");
            ImGui::EndChild();
        }
        if (ImGui::Button(g_showOut ? "\xe2\x86\x93 Konsola (schowaj)" : "\xe2\x86\x91 Konsola", ImVec2(0, tabH))) g_showOut = !g_showOut;
        if (!g_showOut && !g_out.empty()) { ImGui::SameLine(); ImGui::TextDisabled("(jest wynik)"); }
        if (g_lastError && !running()) {    /* the program ended with an error: ask the assistant about it */
            ImGui::SameLine();
            if (ImGui::Button("Zapytaj AI o błąd", ImVec2(0, tabH))) { g_aiScreen = true; g_help = false; ai_fix_error(); }
        }
        if (g_showOut) output_ui(outH);
    }
    if (g_osk.visible) g_osk.Draw(ImGui::GetContentRegionAvail().x, kbH);
    ImGui::EndChild();
    ImGui::End();
    return quit;
}

/* the AI assistant (studio_ai.cpp): what it may see and do in the editor */
void ai_setup() {
    AiHost h;
    h.appDir = g_cfg->appDir;
    h.docsDir = g_cfg->docsDir ? g_cfg->docsDir : "sdk/docs";
    h.key = [] { return ai_key_load(); };
    h.code = [] { return g_path.empty() ? std::string() : g_ed.GetText(); };
    h.fileName = [] { return g_path.empty() ? std::string() : g_path.substr(g_path.find_last_of('/') + 1); };
    h.consoleTail = [] { return g_out.size() > 1500 ? g_out.substr(g_out.size() - 1500) : g_out; };
    h.insert = [](const std::string& t) { if (!g_path.empty()) insert_text(t.c_str()); };
    h.replaceAll = [](const std::string& t) { if (!g_path.empty()) { g_ed.SelectAll(); insert_text(t.c_str()); } };
    h.compile = [](const std::string& src, std::string& err) {
        char e[1024] = "";
        Program* p = ms_compile(src.c_str(), e, sizeof e);
        if (p) ms_free_program(p); else err = e;
        return p != nullptr;
    };
    h.opened = [](const std::string& path) { rescan(); open_file(path); g_aiScreen = false; };
    h.model = [] { return g_aiModel; };
    h.setModel = [](const std::string& m) { g_aiModel = m; save_settings(); };
    h.folder = [] { return g_path.empty() ? std::string(g_cfg->appDir) : g_path.substr(0, g_path.find_last_of('/')); };
    h.refresh = [] { rescan(); };
    h.keyboard = [] { g_osk.visible = !g_osk.visible; };
    h.keyboardShown = [] { return g_osk.visible; };
    ai_init(h);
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
        } else if (!strcmp(sc, "apitext")) {             /* the class list exactly as the AI assistant gets it */
            fputs(api_text().c_str(), stdout);
            return 0;
        } else if (!strcmp(sc, "aitest")) {              /* one question to the AI assistant, the answer on stdout */
            load_settings();
            ai_setup();
            const char* qf = getenv("MS_STUDIO_AI_QFILE");     /* the question in a UTF-8 file (Windows' getenv is not UTF-8) */
            bool ok = false;
            std::string q = qf ? read_file(qf, &ok) : "";
            return ai_test(ok && !q.empty() ? q : "Napisz krótki program, który wypisuje tabliczkę mnożenia do 5.");
        } else if (!strcmp(sc, "imgtest")) {             /* one picture from MS_STUDIO_AI_QFILE into appDir */
            load_settings();
            ai_setup();
            const char* qf = getenv("MS_STUDIO_AI_QFILE");
            bool ok = false;
            std::string q = qf ? read_file(qf, &ok) : "";
            return ai_image_test(ok && !q.empty() ? q : "a small red apple, pixel art game sprite");
        } else if (!strcmp(sc, "nettest")) {             /* HTTPS to OpenAI + the key from <appDir>/openai.key */
            std::string key = ai_key_load();
            std::vector<std::string> h;
            if (!key.empty()) h.push_back("Authorization: Bearer " + key);
            HttpResult r;
            http_request("https://api.openai.com/v1/models", h, nullptr, r, 30);
            printf("klucz: %s\n", key.empty() ? "brak pliku openai.key" : "wczytany");
            if (!r.status) printf("brak polaczenia: %s\n", r.error.c_str());
            else printf("HTTP %ld - %s\n", r.status, r.status == 200 ? "polaczenie i klucz OK"
                        : r.status == 401 ? "polaczenie OK, klucz zly albo brak" : "polaczenie OK, inny blad");
            JVal j;
            if (r.status == 200 && json_parse(r.body, j))       /* the chat models this key may use */
                if (const JVal* d = j.get("data")) {
                    std::vector<std::string> ids;
                    for (const JVal& m : d->a) { std::string id = m.str("id"); if (id.compare(0, 3, "gpt") == 0) ids.push_back(id); }
                    std::sort(ids.begin(), ids.end());
                    for (auto& id : ids) printf("  %s\n", id.c_str());
                }
            return r.status == 200 ? 0 : 3;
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
    build_fonts();
    ImGui_ImplSDL2_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer2_Init(ren);
    game_init(ren);                     /* Gfx draws on the game screen (studio_game.cpp) */
    iso_editor_init(ren);
    ai_setup();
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
        if (v == "pad") g_padScreen = true;
        if (v == "ai") {
            g_aiScreen = true; g_showFiles = false;
            if (const char* d = getenv("MS_STUDIO_AI_DEMO")) { ai_demo(); g_osk.visible = strcmp(d, "2") != 0; }   /* 2 = without the keyboard */
        }
        if (v == "iso") { iso_editor_open(getenv("MS_STUDIO_ISO") ? getenv("MS_STUDIO_ISO") : cfg->appDir, cfg->appDir); g_isoScreen = true; g_showFiles = false; }
    }
    {   /* start with main.cs when it is there */
        std::string m = std::string(cfg->appDir) + "/main.cs";
        FILE* f = fopen(m.c_str(), "rb");
        if (f) { fclose(f); open_file(m); }
    }
    if (const char* t = getenv("MS_STUDIO_TYPE"))       /* for screenshots: typed at the end of line 6 as from the keyboard */
        if (!g_path.empty()) {
            g_ed.SetCursorPosition(5, 999);
            std::string s;
            for (const char* p = t; *p; p++) s += (p[0] == '\\' && p[1] == 'n') ? (p++, '\n') : *p;
            g_osk.events.push_back({ OSK_TEXT, s, 0, 0 });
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
            if (!game_shown()) g_osk.Input(dt);   /* a running game reads the pad itself (Input.Held...) */
        }
        if (memcmp(g_zoomWanted, g_zoom, sizeof g_zoom)) {   /* A- / A+: the fonts again at the new sizes (outside the frame) */
            memcpy(g_zoom, g_zoomWanted, sizeof g_zoom);
            build_fonts();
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
    ai_shutdown();
    delete g_edp; g_edp = nullptr;
    game_shutdown();
    if (g_svc) { svc_free(g_svc); g_svc = nullptr; }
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
