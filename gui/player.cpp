/* MiniSharpNX - odtwarzacz gier (player.h). Dear ImGui nad SDL2 jak Studio; gra przez game_run.cpp, paczki przez
 * game_pack.cpp. Sterowanie: pad (D-pad, A, X, Y, +, −) albo dotyk; na PC klawiatura jak w grach (strzałki,
 * X = A, S = X, A = Y, Enter = +, Backspace = −) i mysz. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include "player.h"
#include "game_run.h"
#include "game_pack.h"
#include "player_net.h"
#include "studio_game.h"
#include "studio_gui.h"
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdarg>
#include <dirent.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include <sys/stat.h>
extern "C" {
#include "ms.h"
#include "lib.h"
#include "gfx.h"
}

#define STR_(x) #x
#define STR(x) STR_(x)
#ifdef _WIN32
#define RODATA ".section .rdata,\"dr\"\n"
#else
#define RODATA ".section .rodata\n"
#endif
__asm__(RODATA ".global pl_font_ttf\n.balign 16\npl_font_ttf:\n.incbin \"" STR(FONT_FILE) "\"\n"
        ".global pl_font_ttf_end\npl_font_ttf_end:\n.byte 0\n.text\n");
extern "C" const unsigned char pl_font_ttf[], pl_font_ttf_end[];

namespace {

const StudioConfig* g_cfg;
std::string g_gry;                      /* <appDir>/gry */
ImFont* g_font;
ImFont* g_fontBig;

void logf(const char* fmt, ...) {
    char b[600];
    va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if (g_cfg->log) g_cfg->log(b); else fputs(b, stdout);
    pn_log(b);                          /* Studio PC: Konsola Switch */
}

/* ---------- pliki ---------- */
bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool is_file(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && !S_ISDIR(st.st_mode); }
long long file_size(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 ? (long long)st.st_size : 0; }
std::string read_text(const std::string& p) {
    std::string s; FILE* f = fopen(p.c_str(), "rb");
    if (!f) return s;
    char b[4096]; size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
    fclose(f);
    return s;
}
std::string size_text(long long b) {
    char t[32];
    if (b < 1024 * 1024) snprintf(t, sizeof t, "%.0f KB", b / 1024.0);
    else snprintf(t, sizeof t, "%.1f MB", b / 1048576.0);
    return t;
}

/* ---------- lista gier ---------- */
struct Game {
    std::string name, zipData, dirData, wersja;
    bool zip = false, dir = false;
    long long zipSize = 0;
    std::string zipErr;
};
std::vector<Game> g_games;
int g_sel;
bool g_scrollToSel;

std::string zip_of(const Game& g) { return g_gry + "/" + g.name + ".zip"; }
std::string dir_of(const Game& g) { return g_gry + "/" + g.name; }
bool needs_unpack(const Game& g) { return g.zip && (!g.dir || g.zipData != g.dirData); }

Game* find(const std::string& name) {
    for (auto& g : g_games) if (g.name == name) return &g;
    return nullptr;
}

void scan() {
    std::string keep = g_sel >= 0 && g_sel < (int)g_games.size() ? g_games[g_sel].name : "";
    g_games.clear();
    if (DIR* d = opendir(g_gry.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name, p = g_gry + "/" + n;
            if (n.empty() || n[0] == '.') continue;
            if (is_dir(p)) {
                if (!is_file(p + "/gra.json") && !is_dir(p + "/projekt")) continue;
                Game* g = find(n);
                if (!g) { g_games.push_back(Game()); g = &g_games.back(); g->name = n; }
                g->dir = true;
                std::string j = read_text(p + "/gra.json");
                g->dirData = pack_json_str(j, "Data");
                if (g->wersja.empty()) g->wersja = pack_json_str(j, "Wersja");
            } else if (n.size() > 4 && n.compare(n.size() - 4, 4, ".zip") == 0) {
                std::string nm = n.substr(0, n.size() - 4);
                Game* g = find(nm);
                if (!g) { g_games.push_back(Game()); g = &g_games.back(); g->name = nm; }
                g->zip = true;
                g->zipSize = file_size(p);
                std::string j, why;
                if (pack_read_text(p, "gra.json", j, &why)) { g->zipData = pack_json_str(j, "Data"); g->wersja = pack_json_str(j, "Wersja"); }
                else g->zipErr = why;
            }
        }
        closedir(d);
    }
    std::sort(g_games.begin(), g_games.end(), [](const Game& a, const Game& b) { return a.name < b.name; });
    g_sel = 0;
    for (int i = 0; i < (int)g_games.size(); i++) if (g_games[i].name == keep) g_sel = i;
    g_scrollToSel = true;
}

/* ---------- ekrany ---------- */
enum Screen { S_LIST, S_UNPACK, S_LOADING, S_PLAY, S_END, S_CONFIRM };
Screen g_screen = S_LIST;
std::string g_playing;                  /* nazwa gry */
std::string g_out;                      /* wyjście gry (Console.Write) */
bool g_outScroll;
std::string g_msg; bool g_msgErr;
bool g_endError;

void out_write(const char* s) {
    g_out += s;
    if (g_out.size() > 128 * 1024) g_out.erase(0, g_out.size() - 96 * 1024);
    g_outScroll = true;
    if (g_cfg->log) g_cfg->log(s);
    pn_log(s);
}
void on_wait() {}
void on_error() { g_endError = true; }

/* auto-test (gry/auto.txt) */
std::string g_autoName;
int g_autoFrames = -1, g_frames;
bool g_quit, g_autoStudio;

/* ---------- rozpakowanie w wątku ---------- */
struct Unpack {
    SDL_Thread* th = nullptr;
    volatile float progress = 0;
    volatile bool done = false;
    bool ok = false; int n = 0, removed = 0;
    std::string zip, dest, why;
    Uint32 t0 = 0;
} g_up;

int unpack_thread(void*) {
    std::string why;
    /* cała paczka albo paczka zmian: pack_apply sprawdza spis z tym, co już jest; potem .zip niepotrzebny (gra = folder) */
    g_up.ok = pack_apply(g_up.zip, g_up.dest, &why, &g_up.progress, &g_up.n, &g_up.removed);
    if (g_up.ok) remove(g_up.zip.c_str());
    g_up.why = why;
    g_up.done = true;
    return 0;
}

void end_with(const std::string& msg, bool err) {
    g_screen = S_END; g_endError = err;
    if (!msg.empty()) { out_write(msg.c_str()); out_write("\n"); }
    logf("gracz: koniec %s: %s\n", g_playing.c_str(), err ? "BŁĄD" : gr_status().c_str());
    if (g_autoFrames >= 0) g_quit = true;
}

/* ekran „Ładowanie…” jest najpierw pokazany (jedna klatka), potem start gry (kompilacja i Main stoją w miejscu) */
Uint32 g_loadT0, g_firstFrameT0;
int g_loadShown;
void launch() {
    std::string dir = g_gry + "/" + g_playing + "/projekt";
    if (!is_file(dir + "/Program.cs")) { end_with("brak " + dir + "/Program.cs (paczka bez projektu?)", true); return; }
    g_screen = S_LOADING; g_loadShown = 0; g_loadT0 = SDL_GetTicks();
}
void launch_now() {
    std::string dir = g_gry + "/" + g_playing + "/projekt";
    g_endError = false;
    g_frames = 0;
    logf("gracz: start %s\n", dir.c_str());
    g_screen = S_PLAY;
    bool ok = gr_play(dir);
    logf("gracz: ładowanie %s: %s\n", g_playing.c_str(), gr_load_times().c_str());
    g_firstFrameT0 = SDL_GetTicks();
    if (!ok) { end_with("", true); return; }
    if (!gr_running()) end_with("", g_endError);
}

void play(int i) {
    if (i < 0 || i >= (int)g_games.size()) return;
    Game& g = g_games[i];
    g_playing = g.name;
    g_out.clear();
    g_msg.clear();
    if (!g.zipErr.empty() && !g.dir) { g_msg = g.name + ": " + g.zipErr; g_msgErr = true; return; }
    if (g.zip && !needs_unpack(g)) { remove(zip_of(g).c_str()); g.zip = false; }   /* ta sama wersja co w folderze (stary odtwarzacz zostawiał .zip) */
    if (needs_unpack(g)) {
        g_up = Unpack();
        g_up.zip = zip_of(g); g_up.dest = dir_of(g); g_up.t0 = SDL_GetTicks();
        g_screen = S_UNPACK;
        logf("gracz: rozpakowuję %s -> %s\n", g_up.zip.c_str(), g_up.dest.c_str());
        g_up.th = SDL_CreateThread(unpack_thread, "rozpakuj", nullptr);
        if (!g_up.th) { g_screen = S_LIST; g_msg = "nie ruszył wątek rozpakowania"; g_msgErr = true; }
        return;
    }
    launch();
}

void unpack_poll() {
    if (g_screen != S_UNPACK || !g_up.done) return;
    SDL_WaitThread(g_up.th, nullptr);
    g_up.th = nullptr;
    float sec = (SDL_GetTicks() - g_up.t0) / 1000.0f;
    if (!g_up.ok) {
        logf("gracz: rozpakowanie nieudane: %s\n", g_up.why.c_str());
        scan();
        g_screen = S_LIST; g_msg = "Nie rozpakowano " + g_playing + ": " + g_up.why; g_msgErr = true;
        if (g_autoFrames >= 0) g_quit = true;
        return;
    }
    logf("gracz: rozpakowano %d plików w %.1f s%s\n", g_up.n, sec, g_up.removed ? (", usunięto " + std::to_string(g_up.removed)).c_str() : "");
    scan();
    launch();
}

void remove_game(const std::string& name) {
    Game* g = find(name);
    if (!g) return;
    bool ok = true;
    if (g->dir) ok = pack_remove_dir(dir_of(*g)) && ok;
    if (g->zip) ok = (remove(zip_of(*g).c_str()) == 0) && ok;
    logf("gracz: usunięto %s%s\n", name.c_str(), ok ? "" : " (nie wszystko)");
    g_msg = ok ? "Usunięto " + name : "Nie wszystko usunięto: " + name; g_msgErr = !ok;
    scan();
}

/* ---------- pad: wciśnięte w tej klatce ---------- */
uint32_t g_held, g_prev;
bool pressed(uint32_t b) { return (g_held & b) && !(g_prev & b); }

const ImVec4 DIM(0.6f, 0.65f, 0.72f, 1), GOLD(1, 0.82f, 0.4f, 1), RED(1, 0.5f, 0.45f, 1), GREEN(0.55f, 0.9f, 0.55f, 1);

void full_window(const char* id, bool pad = true) {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    if (!pad) ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | (pad ? 0 : ImGuiWindowFlags_NoScrollWithMouse));
    if (!pad) ImGui::PopStyleVar();
}

void hint_bar(const char* text) {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float h = ImGui::GetFontSize() + 16;
    ImVec2 a(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - h);
    dl->AddRectFilled(a, ImVec2(a.x + vp->WorkSize.x, a.y + h), IM_COL32(30, 36, 50, 255));
    dl->AddText(g_font, 21.0f, ImVec2(a.x + 16, a.y + 10), IM_COL32(190, 200, 215, 255), text);
}

int list_screen() {                     /* PLAYER_* gdy wyjść, -1 = zostań */
    int ret = -1;
    int n = (int)g_games.size();
    if (pressed(BTN_DOWN) && g_sel < n - 1) { g_sel++; g_scrollToSel = true; }
    if (pressed(BTN_UP) && g_sel > 0) { g_sel--; g_scrollToSel = true; }
    if (pressed(BTN_A) && n) play(g_sel);
    else if (pressed(BTN_X) && n) g_screen = S_CONFIRM;
    else if (pressed(BTN_Y)) { scan(); g_msg = "Odświeżono listę"; g_msgErr = false; }
    else if (pressed(BTN_START)) ret = PLAYER_QUIT;
    else if (pressed(BTN_SELECT)) ret = PLAYER_OLD_STUDIO;
    if (g_screen != S_LIST) return ret;

    full_window("##lista");
    ImGui::PushFont(g_fontBig);
    ImGui::TextUnformatted("MiniSharpNX – gry");
    ImGui::PopFont();
    {   /* przyciski do prawej krawędzi */
        const char* b[3] = { "Odśwież (Y)", "Stare Studio (−)", "Wyjście (+)" };
        float w = 0, pad = ImGui::GetStyle().FramePadding.x * 2, sp = ImGui::GetStyle().ItemSpacing.x;
        for (auto t : b) w += ImGui::CalcTextSize(t).x + pad + sp;
        ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - w + sp);
    }
    if (ImGui::Button("Odśwież (Y)")) scan();
    ImGui::SameLine();
    if (ImGui::Button("Stare Studio (−)")) ret = PLAYER_OLD_STUDIO;
    ImGui::SameLine();
    if (ImGui::Button("Wyjście (+)")) ret = PLAYER_QUIT;
    ImGui::TextColored(DIM, "%s", g_gry.c_str());
    {   /* odbiór paczek ze Studia PC przez Wi-Fi (player_net) */
        std::string rxName; float rxProg = 0;
        if (pn_receiving(&rxName, &rxProg)) ImGui::TextColored(GOLD, "Odbieram ze Studia: %s  %d%%", rxName.c_str(), (int)(rxProg * 100));
        else if (!pn_address().empty()) ImGui::TextColored(GREEN, "Studio PC może wysyłać gry przez Wi-Fi: %s (bez ftpd)", pn_address().c_str());
        else ImGui::TextColored(DIM, "Odbiór przez Wi-Fi nie działa – wysyłaj przez ftpd");
    }
    ImGui::Separator();
    float hintH = ImGui::GetFontSize() + 16;
    float msgH = g_msg.empty() ? 0 : ImGui::GetTextLineHeightWithSpacing() + 6;
    ImGui::BeginChild("##gry", ImVec2(0, -(hintH + msgH + 8)));
    if (!n) {
        ImGui::Dummy(ImVec2(0, 20));
        ImGui::TextWrapped("Brak gier. W Studiu PC: Plik → Eksportuj grę → „Wyślij na konsolę” (przy tym ekranie idzie prosto przez Wi-Fi), albo skopiuj <Nazwa>.zip do %s.", g_gry.c_str());
    }
    float rowH = ImGui::GetFontSize() * 3.2f;
    for (int i = 0; i < n; i++) {
        Game& g = g_games[i];
        ImGui::PushID(i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        bool on = i == g_sel;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH - 6), on ? IM_COL32(45, 74, 128, 255) : IM_COL32(28, 34, 48, 255), 6);
        if (on) dl->AddRect(p, ImVec2(p.x + w, p.y + rowH - 6), IM_COL32(255, 255, 255, 200), 6, 0, 2);
        if (ImGui::InvisibleButton("##wiersz", ImVec2(w - 300, rowH - 6))) g_sel = i;
        if (on && g_scrollToSel) { ImGui::SetScrollHereY(0.5f); g_scrollToSel = false; }
        ImGui::SetCursorScreenPos(ImVec2(p.x + 16, p.y + 8));
        ImGui::TextUnformatted(g.name.c_str());
        ImGui::SetCursorScreenPos(ImVec2(p.x + 16, p.y + 8 + ImGui::GetTextLineHeightWithSpacing()));
        std::string st;
        if (!g.zipErr.empty() && !g.dir) st = "paczka uszkodzona: " + g.zipErr;
        else if (!g.dir) st = "nowa – rozpakuję przy Graj";
        else if (needs_unpack(g)) st = "nowsza paczka – rozpakuję przy Graj";
        else if (g.zip) st = "gotowa";
        else st = "rozpakowana (bez paczki)";
        std::string info = (g.wersja.empty() ? "" : "wersja " + g.wersja + "   ") + (g.zip ? size_text(g.zipSize) + "   " : "") + st;
        ImGui::TextColored(on ? ImVec4(0.85f, 0.9f, 1, 1) : DIM, "%s", info.c_str());
        float bh = rowH - 30;
        ImGui::SetCursorScreenPos(ImVec2(p.x + w - 290, p.y + (rowH - 6 - bh) / 2));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.22f, 1));
        if (ImGui::Button("Graj (A)", ImVec2(150, bh))) { g_sel = i; play(i); }
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.45f, 0.18f, 0.18f, 1));
        if (ImGui::Button("Usuń (X)", ImVec2(120, bh))) { g_sel = i; g_screen = S_CONFIRM; }
        ImGui::PopStyleColor();
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + rowH));
        ImGui::Dummy(ImVec2(0, 0));
        ImGui::PopID();
    }
    ImGui::EndChild();
    if (!g_msg.empty()) ImGui::TextColored(g_msgErr ? RED : GREEN, "%s", g_msg.c_str());
    hint_bar("D-pad wybór   A Graj   X Usuń   Y Odśwież   − Stare Studio   + Wyjście   |   w grze: + i − razem = Stop");
    ImGui::End();
    return ret;
}

void confirm_screen() {
    if (g_sel < 0 || g_sel >= (int)g_games.size()) { g_screen = S_LIST; return; }
    std::string name = g_games[g_sel].name;
    bool yes = pressed(BTN_A), no = pressed(BTN_B);
    full_window("##usun");
    ImGui::Dummy(ImVec2(0, 120));
    ImGui::PushFont(g_fontBig);
    ImGui::Text("Usunąć grę %s?", name.c_str());
    ImGui::PopFont();
    ImGui::TextColored(DIM, "Znikną paczka %s.zip i rozpakowane pliki (folder gry, z zapisami gry w nim).", name.c_str());
    ImGui::Dummy(ImVec2(0, 30));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.18f, 0.18f, 1));
    if (ImGui::Button("Usuń (A)", ImVec2(220, 70))) yes = true;
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 30);
    if (ImGui::Button("Anuluj (B)", ImVec2(220, 70))) no = true;
    ImGui::End();
    if (yes) { g_screen = S_LIST; remove_game(name); }
    else if (no) g_screen = S_LIST;
}

void loading_screen() {
    full_window("##laduje");
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 c(vp->WorkPos.x + vp->WorkSize.x / 2, vp->WorkPos.y + vp->WorkSize.y / 2 - 40);
    float a0 = SDL_GetTicks() / 160.0f;             /* kręciołek */
    dl->PathArcTo(c, 34, a0, a0 + 4.4f, 32);
    dl->PathStroke(IM_COL32(230, 200, 110, 255), 0, 7);
    std::string t = "Ładowanie " + g_playing + "...";
    ImGui::PushFont(g_fontBig);
    ImVec2 ts = ImGui::CalcTextSize(t.c_str());
    ImGui::SetCursorScreenPos(ImVec2(c.x - ts.x / 2, c.y + 60));
    ImGui::TextUnformatted(t.c_str());
    ImGui::PopFont();
    ImGui::End();
}

void unpack_screen() {
    full_window("##rozpakuj");
    ImGui::Dummy(ImVec2(0, 200));
    ImGui::PushFont(g_fontBig);
    ImGui::Text("Rozpakowuję %s...", g_playing.c_str());
    ImGui::PopFont();
    ImGui::ProgressBar(g_up.progress, ImVec2(-1, 40));
    ImGui::TextColored(DIM, "do %s", g_up.dest.c_str());
    ImGui::End();
}

void console_text(float h) {
    ImGui::BeginChild("##wyjscie", ImVec2(0, h), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted(g_out.c_str(), g_out.c_str() + g_out.size());
    if (g_outScroll) { ImGui::SetScrollHereY(1.0f); g_outScroll = false; }
    ImGui::EndChild();
}

void play_screen() {
    full_window("##gra", false);
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    if (gr_in_frames() && !gr_waiting()) gr_render(ImGui::GetWindowDrawList(), vp->WorkPos.x, vp->WorkPos.y, vp->WorkSize.x, vp->WorkSize.y, g_font);
    else {                              /* sama konsola: program bez Draw albo Console.ReadLine */
        ImGui::SetCursorPos(ImVec2(16, 16));
        ImGui::BeginChild("##k", ImVec2(vp->WorkSize.x - 32, vp->WorkSize.y - 32));
        console_text(gr_waiting() ? -ImGui::GetFrameHeightWithSpacing() * 2 : 0);
        if (gr_waiting()) {
            static char line[512];
            ImGui::SetNextItemWidth(-260);
            bool enter = ImGui::InputText("##in", line, sizeof line, ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::SameLine();
            if (enter || ImGui::Button("Enter")) { std::string l = line; line[0] = 0; gr_send_input(l.c_str()); }
            if (g_cfg->askText) {
                ImGui::SameLine();
                if (ImGui::Button("Klawiatura")) { char t[512] = ""; gr_send_input(g_cfg->askText("Console.ReadLine", t, sizeof t) ? t : nullptr); }
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

int end_screen() {
    bool again = pressed(BTN_A), back = pressed(BTN_B) || pressed(BTN_START);
    full_window("##koniec");
    ImGui::PushFont(g_fontBig);
    if (g_endError) ImGui::TextColored(RED, "Błąd w grze %s", g_playing.c_str());
    else ImGui::Text("Koniec gry %s", g_playing.c_str());
    ImGui::PopFont();
    ImGui::TextColored(DIM, "%s", gr_status().c_str());
    float hintH = ImGui::GetFontSize() + 16;
    console_text(-(hintH + ImGui::GetFrameHeightWithSpacing() + 16));
    if (ImGui::Button("Zagraj jeszcze raz (A)", ImVec2(300, 0))) again = true;
    ImGui::SameLine();
    if (ImGui::Button("Lista gier (B)", ImVec2(240, 0))) back = true;
    hint_bar("A Zagraj jeszcze raz    B Lista gier");
    ImGui::End();
    if (again) { g_out.clear(); launch(); }
    else if (back) { g_screen = S_LIST; scan(); }
    return -1;
}

int stop_keys() {                       /* przerwanie długiej pętli gry: host (+ i −) albo Esc na PC */
    if (g_cfg->stopPressed && g_cfg->stopPressed()) return 1;
    SDL_PumpEvents();
    return SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_ESCAPE];
}

void build_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0100, 0x017F, 0x2000, 0x206F, 0x2190, 0x21FF, 0x2200, 0x22FF, 0x2500, 0x257F, 0x25A0, 0x25FF, 0x2700, 0x27BF, 0 };
    ImFontConfig fc; fc.FontDataOwnedByAtlas = false;
    g_font = io.Fonts->AddFontFromMemoryTTF((void*)pl_font_ttf, (int)(pl_font_ttf_end - pl_font_ttf), 26.0f, &fc, ranges);
    g_fontBig = io.Fonts->AddFontFromMemoryTTF((void*)pl_font_ttf, (int)(pl_font_ttf_end - pl_font_ttf), 44.0f, &fc, ranges);
}

bool save_shot(SDL_Renderer* ren, const char* path) {
    int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_Surface* sf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    bool ok = sf && SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch) == 0 && SDL_SaveBMP(sf, path) == 0;
    if (sf) SDL_FreeSurface(sf);
    return ok;
}

} // namespace

extern "C" int player_run(const StudioConfig* cfg) {
    g_cfg = cfg;
    g_gry = std::string(cfg->appDir) + "/gry";
#ifdef _WIN32
    mkdir(g_gry.c_str());
#else
    mkdir(g_gry.c_str(), 0777);
#endif
    lib_set_output(out_write);
    ms_set_clock(gr_frame_millis);
    ms_set_interrupt(stop_keys);
    gr_init(GameRunHost{ out_write, on_wait, on_error });

#ifdef __SWITCH__
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
#else
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) { logf("gracz: SDL_Init: %s\n", SDL_GetError()); return PLAYER_SDL_FAILED; }
    SDL_Window* win = SDL_CreateWindow("MiniSharpNX – gry", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
                                       (cfg->fullscreen ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_RESIZABLE) | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer* ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!ren) { logf("gracz: okno: %s\n", SDL_GetError()); SDL_Quit(); return PLAYER_SDL_FAILED; }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.FrameRounding = 6; st.ChildRounding = 6; st.ScrollbarSize = 26; st.GrabMinSize = 30;
    st.FramePadding = ImVec2(14, 8); st.ItemSpacing = ImVec2(12, 10);
    st.WindowPadding = ImVec2(24, 18);
    build_fonts();
    ImGui_ImplSDL2_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer2_Init(ren);
#ifdef __SWITCH__
    ImGui::GetPlatformIO().Platform_SetImeDataFn = nullptr;
#endif
    game_init(ren);
    game_set_font(g_font);
    gui_init(cfg->askText);
    logf("gracz: start, gry w %s\n", g_gry.c_str());
    if (!getenv("MS_PLAYER_BEZ_SIECI")) {
        if (pn_start(g_gry)) logf("gracz: odbiór paczek przez Wi-Fi: %s\n", pn_address().c_str());
        else logf("gracz: odbiór przez Wi-Fi nie ruszył (port %d zajęty albo brak sieci)\n", PN_PORT);
    }

    scan();
    {   /* auto-test: gry/auto.txt = "<Nazwa> [klatek]" */
        std::string a = read_text(g_gry + "/auto.txt");
        if (!a.empty()) {
            remove((g_gry + "/auto.txt").c_str());
            while (!a.empty() && (a.back() == '\n' || a.back() == '\r' || a.back() == ' ')) a.pop_back();
            size_t sp = a.rfind(' ');
            g_autoFrames = 600;
            if (sp != std::string::npos && a.substr(sp + 1) == "graj") { g_autoFrames = -1; a = a.substr(0, sp); }   /* Studio PC: „Testuj paczkę na PC” */
            else if (sp != std::string::npos && atoi(a.c_str() + sp + 1) > 0) { g_autoFrames = atoi(a.c_str() + sp + 1); a = a.substr(0, sp); }
            g_autoName = a;
            if (a == "-studio") { logf("gracz: auto-test: przejście do starego Studia\n"); g_autoName.clear(); g_quit = g_autoStudio = true; }
            else if (g_autoFrames < 0) logf("gracz: od razu gra %s (bez limitu klatek)\n", a.c_str());
            else logf("gracz: auto-test %s, %d klatek\n", a.c_str(), g_autoFrames);
            bool found = g_autoName.empty();
            for (int i = 0; i < (int)g_games.size(); i++) if (g_games[i].name == a) { g_sel = i; play(i); found = true; }
            if (!found) { logf("gracz: auto-test: nie ma gry %s\n", a.c_str()); g_quit = true; }
        }
    }
    const char* shot = getenv("MS_PLAYER_SHOT");
    int shotFrames = getenv("MS_PLAYER_FRAMES") ? atoi(getenv("MS_PLAYER_FRAMES")) : 60, frame = 0;

    int ret = g_autoStudio ? PLAYER_OLD_STUDIO : PLAYER_QUIT;
    g_held = ~0u;                       /* przycisk trzymany przy starcie nie liczy się jako wciśnięty */
    while (!g_quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            if (ev.type == SDL_QUIT) g_quit = true;
        }
        if (cfg->quitRequested && cfg->quitRequested()) g_quit = true;
        g_prev = g_held;
        g_held = game_buttons();
        if (g_screen == S_LOADING && g_loadShown >= 2) launch_now();
        if (g_screen == S_PLAY) {
            bool stop = (g_held & (BTN_START | BTN_SELECT)) == (BTN_START | BTN_SELECT) || SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_ESCAPE];
            if (stop) { out_write("\n(zatrzymano)\n"); gr_stop(); end_with("", false); }
            else {
                gr_frame();
                if (g_frames == 0) logf("gracz: pierwsza klatka gry %u ms (od wejścia: %u ms)\n", SDL_GetTicks() - g_firstFrameT0, SDL_GetTicks() - g_loadT0);
                g_frames++;
                if (!gr_running()) end_with("", g_endError);
                else if (gr_waiting() && cfg->askText) {
                    char t[512] = "";
                    gr_send_input(cfg->askText("Console.ReadLine", t, sizeof t) ? t : nullptr);
                }
                if (g_autoFrames >= 0 && g_frames >= g_autoFrames && gr_running()) {
                    logf("gracz: auto-test: %d klatek bez błędu (%s)\n", g_frames, gr_status().c_str());
                    gr_stop(); g_quit = true;
                }
            }
        }
        unpack_poll();
        {
            std::string m; bool e = false;
            if (pn_poll(&m, &e)) { logf("gracz: %s\n", m.c_str()); g_msg = m; g_msgErr = e; if (g_screen == S_LIST || g_screen == S_END) scan(); }
            /* polecenia ze Studia PC: Stop / Graj (PLAY przy rozpakowywaniu czeka na koniec) */
            static std::string pendingPlay;
            std::string pl; bool st = false;
            if (pn_take_command(&pl, &st)) {
                if (st && g_screen == S_PLAY) { logf("gracz: Stop ze Studia\n"); out_write("\n(zatrzymano ze Studia)\n"); gr_stop(); end_with("", false); }
                if (!pl.empty()) pendingPlay = pl;
            }
            if (!pendingPlay.empty() && g_screen != S_UNPACK && g_screen != S_LOADING) {
                if (g_screen == S_PLAY) { out_write("\n(zatrzymano – Studio uruchamia grę)\n"); gr_stop(); end_with("", false); }
                std::string name = pendingPlay; pendingPlay.clear();
                scan();
                int idx = -1;
                for (int i = 0; i < (int)g_games.size(); i++) if (g_games[i].name == name) idx = i;
                if (idx < 0) { g_msg = "Studio chce uruchomić " + name + ", a nie ma jej na liście"; g_msgErr = true; logf("gracz: %s\n", g_msg.c_str()); }
                else { logf("gracz: Graj ze Studia: %s\n", name.c_str()); g_screen = S_LIST; g_sel = idx; play(idx); }
            }
        }
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        gr_new_frame();
        int r = -1;
        switch (g_screen) {
            case S_LIST: r = list_screen(); break;
            case S_CONFIRM: confirm_screen(); break;
            case S_UNPACK: unpack_screen(); break;
            case S_LOADING: loading_screen(); g_loadShown++; break;
            case S_PLAY: play_screen(); break;
            case S_END: r = end_screen(); break;
        }
        gr_gui_after();
        if (r >= 0) { ret = r; g_quit = true; }
        ImGui::Render();
        SDL_RenderSetScale(ren, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(ren, 16, 18, 24, 255);
        SDL_RenderClear(ren);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), ren);
        if (shot && ++frame >= shotFrames) { save_shot(ren, shot); g_quit = true; }
        SDL_RenderPresent(ren);
    }
    if (g_up.th) SDL_WaitThread(g_up.th, nullptr);
    pn_stop();                          /* sockety zamknięte przed wyjściem (Switch: inaczej pada bsdsocket) */
    gr_stop();
    logf("gracz: wyjście (%s)\n", ret == PLAYER_OLD_STUDIO ? "stare Studio" : "koniec");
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
    return ret;
}
