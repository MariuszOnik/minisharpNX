/* MiniSharpNX - uruchamianie gry projektu (game_run.h). Wyjęte ze Studia PC (krok 0), żeby odtwarzacz na
 * konsoli uruchamiał grę tym samym kodem co ▶ Graj w Studiu. */
#include <SDL.h>
#include "imgui.h"
#include "game_run.h"
#include "studio_game.h"
#include "studio_gui.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
extern "C" {
#include "ms.h"
#include "lib.h"
#include "gfx.h"
#include "audio.h"
#include "project.h"
}

namespace {

enum { PH_NONE, PH_MAIN, PH_FRAMES };
struct Run {
    Program* p = nullptr; VM* vm = nullptr; Project proj{};
    int mi = -1, up = -1, dr = -1, gu = -1, phase = PH_NONE, drawSteps = 0;
    bool waiting = false;
} g_run;
GameRunHost g_host;
double g_ms;
std::string g_status;
std::string g_loadTimes;
bool g_rect;                            /* obraz gry narysowany w tej klatce (OnGui ma gdzie się rysować) */
float g_x, g_y, g_s;

void out(const char* s) { if (g_host.out) g_host.out(s); }

void run_end(const char* error) {
    if (error && *error) {
        char m[1100]; snprintf(m, sizeof m, "%s", error);
        int pre = strncmp(m, "runtime error: ", 15) == 0 || strncmp(m, "compile error: ", 15) == 0 ? 15 : 0;
        project_map_error(&g_run.proj, m + pre, (int)sizeof m - pre);
        out("\n"); out(m); out("\n");
        g_status = "błąd – szczegóły w Konsoli";
        if (g_host.onError) g_host.onError();
    } else g_status = "koniec gry";
    lib_audio_stop_all();
    if (g_run.vm) vm_free(g_run.vm);
    if (g_run.p) ms_free_program(g_run.p);
    project_free(&g_run.proj);
    g_run = Run();
}

void after(int r) {
    if (r == MS_WAIT_INPUT) { g_run.waiting = true; if (g_host.onWait) g_host.onWait(); return; }
    g_run.waiting = false;
    if (!r) {
        if (ms_vm_quit_requested(g_run.vm)) { run_end(nullptr); return; }
        std::string e = std::string("runtime error: ") + ms_vm_error(g_run.vm);
        run_end(e.c_str());
        return;
    }
    if (g_run.phase == PH_MAIN) {
        if (g_run.up >= 0 || g_run.dr >= 0 || g_run.gu >= 0) { g_run.phase = PH_FRAMES; g_status = "gra działa"; }
        else run_end(nullptr);
    }
}

} // namespace

void gr_init(const GameRunHost& host) { g_host = host; }
bool gr_running() { return g_run.phase != PH_NONE; }
bool gr_in_frames() { return g_run.phase == PH_FRAMES; }
bool gr_waiting() { return g_run.waiting; }
const std::string& gr_status() { return g_status; }
const std::string& gr_load_times() { return g_loadTimes; }
int gr_frame_millis() { return (int)g_ms; }

bool gr_play(const std::string& dir) {
    if (gr_running()) return false;
    char err[1024] = "";
    Uint32 t0 = SDL_GetTicks();
    g_loadTimes.clear();
    if (!project_load(dir.c_str(), &g_run.proj, err, sizeof err)) {
        out(err); out("\n");
        g_status = "błąd – szczegóły w Konsoli";
        if (g_host.onError) g_host.onError();
        project_free(&g_run.proj); g_run = Run();
        return false;
    }
    Uint32 t1 = SDL_GetTicks();
    g_run.p = ms_compile(g_run.proj.src, err, sizeof err);
    Uint32 t2 = SDL_GetTicks();
    g_loadTimes = "pliki projektu " + std::to_string(t1 - t0) + " ms, kompilacja " + std::to_string(t2 - t1) + " ms";
    g_run.phase = PH_MAIN;
    if (!g_run.p) { std::string e = std::string("compile error: ") + err; run_end(e.c_str()); return false; }
    int si = ms_entry(g_run.p, MS_ENTRY_STATIC_INIT);
    g_run.mi = ms_entry(g_run.p, MS_ENTRY_MAIN);
    g_run.up = ms_hook(g_run.p, "Update"); g_run.dr = ms_hook(g_run.p, "Draw"); g_run.gu = ms_hook(g_run.p, "OnGui");
    if (g_run.mi < 0 && g_run.up < 0 && g_run.dr < 0 && g_run.gu < 0) {
        run_end("compile error: line 1: no entry point: add 'static void Main()', 'Update()' or 'Draw()'");
        return false;
    }
    g_status = "uruchamianie...";
    g_ms = 0;
    lib_gfx_reset();
    lib_set_dir(dir.c_str());
    g_run.vm = vm_new(g_run.p);
    int r = si < 0 ? 1 : vm_call(g_run.vm, si);
    while (r == MS_WAIT_INPUT) r = vm_resume_input(g_run.vm, nullptr);
    if (!r) { after(r); return gr_running(); }
    Uint32 t3 = SDL_GetTicks();
    after(g_run.mi >= 0 ? vm_call(g_run.vm, g_run.mi) : 1);
    g_loadTimes += ", start gry (pola static + Main) " + std::to_string(SDL_GetTicks() - t2) + " ms";
    (void)t3;
    return true;
}

void gr_stop() { if (gr_running()) { run_end(nullptr); g_status = "zatrzymano"; } }

void gr_frame() {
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

void gr_send_input(const char* line) {
    if (!g_run.waiting) return;
    if (line) { out(line); out("\n"); }
    g_run.waiting = false;
    after(vm_resume_input(g_run.vm, line));
}

void gr_new_frame() { g_rect = false; }

void gr_render(ImDrawList* dl, float x, float y, float w, float h, ImFont* font) {
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(0, 0, 0, 255));
    float s = std::min(w / GAME_W, h / GAME_H);
    g_x = x + (w - GAME_W * s) / 2; g_y = y + (h - GAME_H * s) / 2; g_s = s;
    game_render(dl, g_x, g_y, s, font);
    g_rect = true;
}

void gr_gui_after() {
    if (!g_rect || g_run.phase != PH_FRAMES || g_run.waiting || g_run.gu < 0) return;
    gui_frame_begin(g_x, g_y, g_s, 0);
    int r = vm_call(g_run.vm, g_run.gu);
    gui_frame_end();
    if (r != 1) after(r);
}
