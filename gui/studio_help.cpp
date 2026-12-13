/* MiniSharpNX Studio - Help (studio_help.h). */
#include "studio_help.h"
#include "imgui.h"
#include "touch.h"
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <dirent.h>

namespace {
struct Chapter { std::string file, title, text; };
std::vector<Chapter> g_ch;
bool g_scanned;
int g_sel = -1;
bool g_scrollTop;

std::string slurp(const std::string& p) {
    std::string s;
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return s;
    char buf[8192]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    fclose(f);
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

void scan(const std::string& dir) {
    g_ch.clear();
    DIR* d = opendir(dir.c_str());
    if (d) {
        while (struct dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() < 6 || n.compare(n.size() - 3, 3, ".md") || !(n[0] >= '0' && n[0] <= '9')) continue;
            Chapter c; c.file = dir + (dir.empty() || dir.back() == '/' ? "" : "/") + n;
            c.text = slurp(c.file);
            c.title = n;
            if (c.text.compare(0, 2, "# ") == 0) c.title = n.substr(0, 2) + ". " + c.text.substr(2, c.text.find('\n') - 2);
            g_ch.push_back(c);
        }
        closedir(d);
    }
    std::sort(g_ch.begin(), g_ch.end(), [](const Chapter& a, const Chapter& b) { return a.file < b.file; });
    g_scanned = true;
}

/* a line of text without the Markdown marks the panel cannot show (`code`, **bold**) */
std::string plain(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '`') continue;
        if (s[i] == '*' && i + 1 < s.size() && s[i + 1] == '*') { i++; continue; }
        o += s[i];
    }
    return o;
}

void show(const Chapter& c, const std::function<void(const std::string&)>& tryIt) {
    std::vector<std::string> lines;
    size_t p = 0;
    while (p <= c.text.size()) {
        size_t e = c.text.find('\n', p);
        if (e == std::string::npos) e = c.text.size();
        lines.push_back(c.text.substr(p, e - p));
        p = e + 1;
    }
    std::string para;
    int block = 0;
    auto flush = [&]() {
        if (para.empty()) return;
        bool adv = para.compare(0, 2, "> ") == 0;
        std::string t = plain(adv ? para.substr(2) : para);
        if (adv) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.65f, 0.75f, 0.9f, 1));
        ImGui::TextWrapped("%s", t.c_str());
        if (adv) ImGui::PopStyleColor();
        ImGui::Spacing();
        para.clear();
    };
    for (size_t i = 0; i < lines.size(); i++) {
        const std::string& l = lines[i];
        if (l.compare(0, 3, "```") == 0) {
            flush();
            std::string kind = l.substr(3), code;
            size_t j = i + 1;
            for (; j < lines.size() && lines[j].compare(0, 3, "```") != 0; j++) code += lines[j] + "\n";
            i = j;
            ImVec4 bg = kind == "cs" ? ImVec4(0.10f, 0.12f, 0.16f, 1) : ImVec4(0.06f, 0.07f, 0.08f, 1);
            ImVec4 fg = kind == "cs" ? ImVec4(0.85f, 0.9f, 1, 1) : kind == "wynik" ? ImVec4(0.6f, 0.9f, 0.6f, 1) : ImVec4(0.8f, 0.8f, 0.8f, 1);
            ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
            ImGui::PushStyleColor(ImGuiCol_Text, fg);
            int n = (int)std::count(code.begin(), code.end(), '\n');
            float h = n * ImGui::GetTextLineHeight() + ImGui::GetStyle().WindowPadding.y * 2 + 4;
            ImGui::PushID(++block);
            ImGui::BeginChild("blok", ImVec2(0, h), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            ImGui::TextUnformatted(code.c_str());
            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            if (kind == "cs" && ImGui::Button("Wypróbuj w edytorze", ImVec2(0, ImGui::GetFrameHeight() * 1.3f))) tryIt(code);
            ImGui::PopID();
            ImGui::Spacing();
            continue;
        }
        if (l.compare(0, 2, "# ") == 0) { flush(); ImGui::SetWindowFontScale(1.3f); ImGui::TextWrapped("%s", plain(l.substr(2)).c_str()); ImGui::SetWindowFontScale(1); ImGui::Separator(); continue; }
        if (l.compare(0, 3, "## ") == 0) { flush(); ImGui::Spacing(); ImGui::SetWindowFontScale(1.15f); ImGui::TextColored(ImVec4(1, 0.85f, 0.5f, 1), "%s", plain(l.substr(3)).c_str()); ImGui::SetWindowFontScale(1); continue; }
        if (l.compare(0, 4, "### ") == 0) { flush(); ImGui::Spacing(); ImGui::TextColored(ImVec4(0.75f, 0.9f, 1, 1), "%s", plain(l.substr(4)).c_str()); continue; }
        /* list items: "- text" or "1. text"; the next lines indented by spaces belong to the same item */
        size_t num = 0;
        while (num < l.size() && l[num] >= '0' && l[num] <= '9') num++;
        bool numbered = num > 0 && num < 4 && l.compare(num, 2, ". ") == 0;
        if (l.compare(0, 2, "- ") == 0 || numbered) {
            flush();
            std::string item = numbered ? l.substr(num + 2) : l.substr(2);
            while (i + 1 < lines.size() && lines[i + 1].compare(0, 2, "  ") == 0 && lines[i + 1].find_first_not_of(' ') != std::string::npos) {
                i++;
                item += ' ' + lines[i].substr(lines[i].find_first_not_of(' '));
            }
            if (numbered) ImGui::TextUnformatted(l.substr(0, num + 1).c_str()); else ImGui::Bullet();
            ImGui::SameLine();
            ImGui::TextWrapped("%s", plain(item).c_str());
            continue;
        }
        if (l.empty()) { flush(); continue; }
        if (!para.empty()) para += ' ';
        para += para.compare(0, 2, "> ") == 0 && l.compare(0, 2, "> ") == 0 ? l.substr(2) : l;   /* a tip on many lines */
    }
    flush();
}
}

void help_rescan() { g_scanned = false; }

void chapters_ui(const std::string& dir, const std::function<void(const std::string&)>& tryIt);

static int g_tab = 0;
void help_set_tab(int tab) { g_tab = tab; }

void help_ui(const std::string& dir, const std::function<void(const std::string&)>& tryIt) {
    int& tab = g_tab;
    static const char* names[] = { "Rozdziały", "Spis API (klasy i metody)", "Słowa kluczowe" };
    float h = ImGui::GetFrameHeight() * 1.5f;
    for (int i = 0; i < 3; i++) {
        if (i) ImGui::SameLine();
        bool on = tab == i;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        if (ImGui::Button(names[i], ImVec2(0, h))) tab = i;
        if (on) ImGui::PopStyleColor();
    }
    if (tab == 1) api_ui();
    else if (tab == 2) keywords_ui();
    else chapters_ui(dir, tryIt);
}

void chapters_ui(const std::string& dir, const std::function<void(const std::string&)>& tryIt) {
    if (!g_scanned) scan(dir);
    if (g_ch.empty()) { ImGui::TextWrapped("Brak rozdzialow pomocy w %s.", dir.c_str()); return; }
    static bool envDone;                /* MS_STUDIO_HELP=35: that chapter open (screenshots) */
    if (!envDone) {
        envDone = true;
        if (const char* e = getenv("MS_STUDIO_HELP"))
            for (size_t i = 0; i < g_ch.size(); i++) if (g_ch[i].file.find(std::string("/") + e) != std::string::npos) g_sel = (int)i;
    }
    if (g_sel < 0 || g_sel >= (int)g_ch.size()) g_sel = 0;
    float listW = ImGui::GetFontSize() * 13;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    ImGui::BeginChild("rozdzialy", ImVec2(listW, avail.y), ImGuiChildFlags_Borders);
    touch_scroll();
    float rowH = ImGui::GetFontSize() * 1.7f;     /* tall rows: easy to hit with a finger */
    for (int i = 0; i < (int)g_ch.size(); i++) {
        ImGui::PushID(i);
        if (ImGui::Selectable(g_ch[i].title.c_str(), i == g_sel, 0, ImVec2(0, rowH))) { g_sel = i; g_scrollTop = true; }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("tresc", ImVec2(0, avail.y), ImGuiChildFlags_Borders);
    touch_scroll();
    if (g_scrollTop) { ImGui::SetScrollY(0); g_scrollTop = false; }
    show(g_ch[g_sel], tryIt);
    ImGui::EndChild();
}
