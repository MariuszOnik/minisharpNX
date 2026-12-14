/* MiniSharpNX Studio PC - konsola Switcha na żywo (pc_remote.h). */
#include "pc_remote.h"
#include "pc_open.h"
#include "pc_files.h"
#include "player_net.h"
#include <SDL.h>
#include "imgui.h"
#include <vector>
#include <cstring>
#include <cstdlib>

using namespace pcf;

namespace {

SDL_Thread* g_th;
SDL_mutex* g_mx;
volatile bool g_stop;
std::string g_ip, g_projDir;                /* pod g_mx */
std::string g_in;                           /* przyszło, jeszcze nie w liniach (pod g_mx) */
volatile bool g_conn;
bool g_news;

std::vector<std::string> g_lines;           /* tylko wątek główny */
std::string g_part;                         /* niedokończona linia */
bool g_scroll, g_follow = true;
std::string g_msg;

void on_text(const char* s, size_t n, void*) {
    if (!s) { g_conn = true; return; }
    SDL_LockMutex(g_mx);
    g_in.append(s, n);
    if (g_in.size() > 1024 * 1024) g_in.erase(0, g_in.size() - 512 * 1024);
    SDL_UnlockMutex(g_mx);
}

int thread_fn(void*) {
    while (!g_stop) {
        SDL_LockMutex(g_mx); std::string ip = g_ip; SDL_UnlockMutex(g_mx);
        if (!ip.empty()) {
            pn_log_stream(ip, &g_stop, on_text, nullptr);
            if (g_conn) { g_conn = false; { const char* m = "\n(rozłączono z konsolą)\n"; on_text(m, strlen(m), nullptr); }; }
        }
        for (int i = 0; i < 20 && !g_stop; i++) SDL_Delay(100);    /* co 2 s próba (odtwarzacz włączony później) */
    }
    return 0;
}

void take_in() {
    SDL_LockMutex(g_mx);
    std::string in; in.swap(g_in);
    SDL_UnlockMutex(g_mx);
    if (in.empty()) return;
    g_news = true; g_scroll = true;
    g_part += in;
    size_t p = 0, e;
    while ((e = g_part.find('\n', p)) != std::string::npos) {
        std::string l = g_part.substr(p, e - p);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        g_lines.push_back(l);
        p = e + 1;
    }
    g_part.erase(0, p);
    if (g_lines.size() > 20000) g_lines.erase(g_lines.begin(), g_lines.begin() + 5000);
}

/* "skrypty/Gracz.cs line 34" -> plik i linia (0 = nie błąd z miejscem) */
int error_place(const std::string& l, std::string* file) {
    size_t k = l.find(".cs line ");
    if (k == std::string::npos) return 0;
    size_t b = k;
    while (b > 0 && l[b - 1] != ' ' && l[b - 1] != ':' && l[b - 1] != '(' && l[b - 1] != '\'') b--;
    *file = l.substr(b, k + 3 - b);
    return atoi(l.c_str() + k + 9);
}

void open_place(const std::string& rel, int line) {
    SDL_LockMutex(g_mx); std::string proj = g_projDir; SDL_UnlockMutex(g_mx);
    std::string f = proj.empty() ? "" : proj + "/" + rel;
    if (f.empty() || !is_file(f)) { g_msg = "nie ma w otwartym projekcie: " + rel; return; }
    std::string how;
    g_msg = pc_open_code(f, proj, &how, line) ? "otwarto " + rel + ":" + std::to_string(line) + " w " + how : "nie otworzył " + f;
}

} // namespace

void pc_remote_init() {
    if (g_th) return;
    g_mx = SDL_CreateMutex();
    g_stop = false;
    g_th = SDL_CreateThread(thread_fn, "konsola-switch", nullptr);
}

void pc_remote_shutdown() {
    if (!g_th) return;
    g_stop = true;
    SDL_WaitThread(g_th, nullptr); g_th = nullptr;
    SDL_DestroyMutex(g_mx); g_mx = nullptr;
}

void pc_remote_set_ip(const std::string& ip) { if (!g_mx) return; SDL_LockMutex(g_mx); g_ip = ip; SDL_UnlockMutex(g_mx); }
void pc_remote_set_project(const std::string& d) { if (!g_mx) return; SDL_LockMutex(g_mx); g_projDir = d; SDL_UnlockMutex(g_mx); }
bool pc_remote_connected() { return g_conn; }
bool pc_remote_take_news() { if (g_mx) take_in(); bool n = g_news; g_news = false; return n; }
void pc_remote_clear() { g_lines.clear(); g_part.clear(); }

void pc_remote_tab() {
    if (g_mx) take_in();
    SDL_LockMutex(g_mx); std::string ip = g_ip; SDL_UnlockMutex(g_mx);
    if (g_conn) ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.5f, 1), "● połączono z konsolą %s:%d", ip.c_str(), PN_PORT);
    else ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.75f, 1), "○ szukam konsoli %s:%d – uruchom na niej MiniSharpNX (lista gier)", ip.c_str(), PN_PORT);
    ImGui::SameLine();
    ImGui::BeginDisabled(!g_conn);
    if (ImGui::SmallButton("■ Stop gry na konsoli")) { std::string why; g_msg = pn_stop_game(ip, &why) ? "zatrzymano grę na konsoli" : why; }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::SmallButton("Wyczyść")) pc_remote_clear();
    ImGui::SameLine();
    ImGui::Checkbox("przewijaj", &g_follow);
    if (!g_msg.empty()) { ImGui::SameLine(); ImGui::TextDisabled("%s", g_msg.c_str()); }
    ImGui::BeginChild("##sw", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    ImGuiListClipper clip;
    int n = (int)g_lines.size() + (g_part.empty() ? 0 : 1);
    clip.Begin(n);
    while (clip.Step())
        for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
            const std::string& l = i < (int)g_lines.size() ? g_lines[i] : g_part;
            std::string file;
            int line = error_place(l, &file);
            bool err = line > 0 || l.find("error") != std::string::npos || l.find("BŁĄD") != std::string::npos;
            bool gr = l.compare(0, 6, "gracz:") == 0;
            if (line > 0) {
                ImGui::PushID(i);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.5f, 0.45f, 1));
                if (ImGui::Selectable(l.c_str())) open_place(file, line);
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("otwórz %s w linii %d", file.c_str(), line);
                ImGui::PopID();
            } else if (err) ImGui::TextColored(ImVec4(1, 0.5f, 0.45f, 1), "%s", l.c_str());
            else if (gr) ImGui::TextColored(ImVec4(0.6f, 0.65f, 0.72f, 1), "%s", l.c_str());
            else ImGui::TextUnformatted(l.c_str());
        }
    if (g_scroll && g_follow) ImGui::SetScrollHereY(1.0f);
    g_scroll = false;
    ImGui::EndChild();
}
