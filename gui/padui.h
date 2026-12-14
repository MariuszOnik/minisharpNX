/* MiniSharpNX Studio - the pad for the console screens (pad first, touch as a help).
 * One reader per screen: update() once a frame, then pressed / repeat. On the PC the keyboard stands in for the pad
 * (to try the console layout there, MS_STUDIO_KONSOLA=1): arrows = D-pad, Enter = A, Backspace = B, X, Y, Q = L, W = R,
 * Tab = minus, Escape = plus. With ZL or ZR held the buttons are the keyboard's shortcuts (oskbd.cpp), not the screen's.
 * studio_compact(): the console layout (one panel at a time, a hint bar with the buttons at the bottom). */
#ifndef MS_PADUI_H
#define MS_PADUI_H

#include <SDL.h>
#include "imgui.h"
#include <cstdlib>
#include <cstdio>

enum PadB { PB_A, PB_B, PB_X, PB_Y, PB_L, PB_R, PB_MINUS, PB_PLUS, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_N };

inline bool studio_compact() {
#ifdef __SWITCH__
    return true;
#else
    static int on = -1;
    if (on < 0) on = getenv("MS_STUDIO_KONSOLA") ? 1 : 0;
    return on == 1;
#endif
}

struct PadUI {
    SDL_GameController* gc = nullptr;
    bool now[PB_N] = {}, prev[PB_N] = {};
    float held[PB_N] = {}, next[PB_N] = {};
    bool mod = false;                   /* ZL / ZR held: the buttons belong to the keyboard's shortcuts */
    int frame = -1;

    void update() {
        if (frame == ImGui::GetFrameCount()) return;
        frame = ImGui::GetFrameCount();
        if (gc && !SDL_GameControllerGetAttached(gc)) { SDL_GameControllerClose(gc); gc = nullptr; }
        if (!gc) for (int i = 0; i < SDL_NumJoysticks() && !gc; i++) if (SDL_IsGameController(i)) gc = SDL_GameControllerOpen(i);
        static const SDL_GameControllerButton SB[PB_N] = {
            SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
            SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_BACK,
            SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
            SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT };
        static const ImGuiKey KB[PB_N] = { ImGuiKey_Enter, ImGuiKey_Backspace, ImGuiKey_X, ImGuiKey_Y, ImGuiKey_Q, ImGuiKey_W,
                                           ImGuiKey_Tab, ImGuiKey_Escape, ImGuiKey_UpArrow, ImGuiKey_DownArrow,
                                           ImGuiKey_LeftArrow, ImGuiKey_RightArrow };
        mod = gc && (SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000 ||
                     SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000);
        bool typing = ImGui::GetIO().WantTextInput;
        float dt = ImGui::GetIO().DeltaTime > 0 ? ImGui::GetIO().DeltaTime : 1.0f / 60;
        for (int i = 0; i < PB_N; i++) {
            prev[i] = now[i];
            now[i] = (gc && SDL_GameControllerGetButton(gc, SB[i])) || (!typing && ImGui::IsKeyDown(KB[i]));
            held[i] = now[i] ? held[i] + dt : 0;
        }
    }
    bool pressed(int b) const { return !mod && now[b] && !prev[b]; }
    /* pressed, and again and again while held (the lists, moving a point) */
    bool repeat(int b) {
        if (mod || !now[b]) return false;
        if (!prev[b]) { next[b] = 0.35f; return true; }
        if (held[b] >= next[b]) { next[b] = held[b] + 0.06f; return true; }
        return false;
    }
};

/* the hint bar at the bottom: "[A] Otworz  [B] Wyzej ..." - each is also a button for touch; returns the one tapped or -1 */
struct PadHint { const char* button; const char* text; int id; };
inline int pad_hints(const PadHint* h, int n, float height) {
    int hit = -1;
    /* the buttons share the width: each as wide as its text, all together at most the line */
    float pad = ImGui::GetFontSize() * 0.4f, sp = ImGui::GetStyle().ItemSpacing.x, need = 0;
    char l[16][96];
    if (n > 16) n = 16;
    for (int i = 0; i < n; i++) {
        snprintf(l[i], sizeof l[i], "%s %s", h[i].button, h[i].text);
        need += ImGui::CalcTextSize(l[i]).x + pad * 2 + (i ? sp : 0);
    }
    float k = need > ImGui::GetContentRegionAvail().x ? ImGui::GetContentRegionAvail().x / need : 1;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(pad, 0));
    for (int i = 0; i < n; i++) {
        if (i) ImGui::SameLine();
        ImGui::PushID(i);
        float w = (ImGui::CalcTextSize(l[i]).x + pad * 2) * k;
        if (ImGui::Button(l[i], ImVec2(w, height))) hit = h[i].id;
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    return hit;
}

#endif
