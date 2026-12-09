/* MiniSharpNX Studio - Gui for programs (studio_gui.h). */
#include "studio_gui.h"
#include "studio_game.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "touch.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <string>
extern "C" {
#include "gui.h"
}

namespace {

int (*g_ask)(const char*, char*, int);
bool g_active;                  /* inside OnGui */
int g_depth;                    /* windows begun and not yet ended */
float g_ox, g_oy, g_s = 1;      /* the game on the window */
float g_top;                    /* screen pixels above the right bar kept free (Studio's Stop and console buttons) */
bool g_wants, g_wantsPrev;      /* a finger on a Gui window: this frame (so far) / the last frame */
float g_rightW, g_rightPrev;    /* the width of the right bar (this / the last frame): the drawer stops before it */
bool g_owned, g_wasDown;        /* the touch now down began on a Gui window */

float fs() { return ImGui::GetFontSize(); }

/* the end of a window: does the finger touch it (or work an item in it)? then the style and End */
void close_window() {
    ImGuiContext& g = *ImGui::GetCurrentContext();
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
        (g.ActiveIdWindow && g.ActiveIdWindow->RootWindow == w->RootWindow))
        g_wants = true;
    ImGui::PopStyleVar(2);
    ImGui::End();
    g_depth--;
}

int b_active() { return g_active; }

int b_window(const char* title, int kind, float x, float y, float w, float h) {
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoSavedSettings;
    ImGuiCond once = ImGuiCond_FirstUseEver;
    float gw = GAME_W * g_s, gh = GAME_H * g_s;
    switch (kind) {
    case GUI_WIN_FREE:
        fl |= ImGuiWindowFlags_AlwaysAutoResize;
        break;
    case GUI_WIN_RECT:
        ImGui::SetNextWindowPos(ImVec2(g_ox + x * g_s, g_oy + y * g_s), once);
        ImGui::SetNextWindowSize(ImVec2(w * g_s, h * g_s), once);
        break;
    case GUI_WIN_RIGHT:
        if (w <= 0) w = 240;
        ImGui::SetNextWindowPos(ImVec2(g_ox + gw - w * g_s, g_oy + g_top));
        ImGui::SetNextWindowSize(ImVec2(w * g_s, gh - g_top));
        fl |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;
        g_rightW = w * g_s;
        break;
    case GUI_WIN_BOTTOM:
        if (h <= 0) h = 160;
        ImGui::SetNextWindowPos(ImVec2(g_ox, g_oy + gh - h * g_s));
        ImGui::SetNextWindowSize(ImVec2(gw - g_rightPrev, h * g_s));
        fl |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;
        break;
    }
    bool open = ImGui::Begin(title, nullptr, fl);
    g_depth++;
    /* sized for a finger: tall frames, wide gaps */
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(fs() * 0.6f, fs() * 0.45f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(fs() * 0.5f, fs() * 0.45f));
    if (!open) { close_window(); return 0; }
    touch_scroll(kind == GUI_WIN_BOTTOM);   /* the drawer scrolls sideways (a row of pictures) */
    return 1;
}
void b_end() { if (g_depth > 0) close_window(); }
void b_label(const char* s) { ImGui::TextWrapped("%s", s); }
int b_button(const char* s, float w) { return ImGui::Button(s, ImVec2(w * g_s, 0)); }
float item_width() { return ImGui::GetContentRegionAvail().x * 0.6f; }
int b_slider_int(const char* s, int v, int mn, int mx) {
    ImGui::SetNextItemWidth(item_width());
    ImGui::SliderInt(s, &v, mn, mx);
    return v;
}
float b_slider_float(const char* s, float v, float mn, float mx) {
    ImGui::SetNextItemWidth(item_width());
    ImGui::SliderFloat(s, &v, mn, mx, "%.2f");
    return v;
}
int b_checkbox(const char* s, int v) { bool b = v != 0; ImGui::Checkbox(s, &b); return b; }
int b_text(const char* s, const char* value, char* out, int cap) {
    if (g_ask) {            /* the Switch: a tap opens the system keyboard with the text */
        std::string lab = std::string(*value ? value : " ") + "##" + s;
        ImGui::SetNextItemWidth(item_width());
        bool tap = ImGui::Button(lab.c_str(), ImVec2(item_width(), 0));
        ImGui::SameLine();
        ImGui::TextUnformatted(s, ImGui::FindRenderedTextEnd(s));
        if (!tap) return 0;
        snprintf(out, cap, "%s", value);
        return g_ask(s, out, cap) && strcmp(out, value) != 0;
    }
    snprintf(out, cap, "%s", value);
    ImGui::SetNextItemWidth(item_width());
    return ImGui::InputText(s, out, cap);
}
/* a drop-down list; its items in a child with touch_scroll: a finger drag scrolls (and glides on) instead of choosing
   the item under the finger when it is lifted (ImGui::Combo chose on release and closed) */
int b_list(const char* s, int sel, const char* const* items, int n) {
    ImGui::SetNextItemWidth(item_width());
    const char* shown = sel >= 0 && sel < n ? items[sel] : "";
    /* the list as wide as its longest item (names are not cut), not see-through (the window under it is busy) */
    float wide = ImGui::CalcItemWidth();
    for (int i = 0; i < n; i++) wide = std::max(wide, ImGui::CalcTextSize(items[i]).x);
    wide += ImGui::GetStyle().WindowPadding.x * 2 + ImGui::GetStyle().ScrollbarSize + ImGui::GetStyle().ItemSpacing.x;
    wide = std::min(wide, ImGui::GetIO().DisplaySize.x * 0.6f);
    ImGui::SetNextWindowSizeConstraints(ImVec2(wide, 0), ImVec2(wide, FLT_MAX));
    ImGui::SetNextWindowBgAlpha(1.0f);
    if (!ImGui::BeginCombo(s, shown, ImGuiComboFlags_HeightLargest)) return sel;
    bool appearing = ImGui::IsWindowAppearing();
    int vis = n < 12 ? n : 12;
    float rowH = ImGui::GetTextLineHeightWithSpacing();
    ImGui::BeginChild("##items", ImVec2(0, vis * rowH + ImGui::GetStyle().WindowPadding.y), 0);
    touch_scroll();
    for (int i = 0; i < n; i++) {
        ImGui::PushID(i);
        bool chosen = i == sel;
        if (ImGui::Selectable(items[i], chosen)) { sel = i; ImGui::CloseCurrentPopup(); }
        if (chosen && appearing) ImGui::SetScrollHereY(0.5f);   /* opened at the chosen item */
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::EndCombo();
    return sel;
}
int b_image(int img, float size) {
    int w = 0, h = 0;
    void* t = game_texture(img, &w, &h);
    if (!t || w <= 0 || h <= 0) return 0;
    float k = size * g_s / (w > h ? w : h);
    char id[32]; snprintf(id, sizeof id, "##img%d", img);
    return ImGui::ImageButton(id, (ImTextureID)(intptr_t)t, ImVec2(w * k, h * k));
}
void b_same_line() { ImGui::SameLine(); }
void b_separator() { ImGui::Separator(); }
int b_wants_touch() { return g_wantsPrev || g_owned; }

const GuiBackend g_backend = { b_active, b_window, b_end, b_label, b_button, b_slider_int, b_slider_float, b_checkbox,
                               b_text, b_list, b_image, b_same_line, b_separator, b_wants_touch };

} // namespace

void gui_init(int (*askText)(const char*, char*, int)) { g_ask = askText; lib_set_gui(&g_backend); }
void gui_shutdown(void) { lib_set_gui(nullptr); }

void gui_frame_begin(float ox, float oy, float s, float topRight) {
    g_top = topRight;
    g_ox = ox; g_oy = oy; g_s = s > 0 ? s : 1;
    g_wants = false; g_rightW = 0; g_depth = 0;
    g_active = true;
}
void gui_frame_end(void) {
    while (g_depth > 0) close_window();
    g_active = false;
    g_wantsPrev = g_wants;
    g_rightPrev = g_rightW;
}

int gui_touch_blocked(void) {
    bool down = ImGui::GetIO().MouseDown[0];
    if (down && !g_wasDown) g_owned = g_wantsPrev;      /* the touch began: on a Gui window or on the game */
    if (!down) g_owned = false;
    g_wasDown = down;
    return g_owned;
}
