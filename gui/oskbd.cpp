/* MiniSharpNX Studio - the on-screen keyboard (oskbd.h). */
#include "oskbd.h"
#include <SDL.h>
#include "imgui.h"
#include <cmath>
#include <cfloat>
#include <algorithm>
#include <cstring>
#include <cstdio>

namespace {
/* rows of 11 units; {name:w} = a special key w units wide, other tokens are typed as they are */
const char* ROWS[3][5] = {
    { "1 2 3 4 5 6 7 8 9 0 {bs}", "q w e r t y u i o p {tab}", "a s d f g h j k l ; {enter}",
      "{shift:2} z x c v b n m , .", "{layer:2} {space:5} {left} {right} {up} {down}" },
    { "! @ # $ % ^ & * ( ) {bs}", "{ } [ ] < > = + - _ {tab}", "\" ' ` : ; ? | \\ ~ / {enter}",
      "=> == != <= >= && || ++ -- . ,", "{layer:2} {space:5} {left} {right} {up} {down}" },
    { "\xc4\x85 \xc4\x87 \xc4\x99 \xc5\x82 \xc5\x84 \xc3\xb3 \xc5\x9b \xc5\xba \xc5\xbc {bs:2}",
      "q w e r t y u i o p {tab}", "a s d f g h j k l ; {enter}",
      "{shift:2} z x c v b n m , .", "{layer:2} {space:5} {left} {right} {up} {down}" },
};
enum { SP_NONE, SP_BS, SP_TAB, SP_ENTER, SP_SHIFT, SP_LAYER, SP_SPACE, SP_LEFT, SP_RIGHT, SP_UP, SP_DOWN };
const char* SPECIAL[] = { "", "bs", "tab", "enter", "shift", "layer", "space", "left", "right", "up", "down" };
const char* LAYER_LABEL[3] = { "#+=", "\xc4\x85\xc4\x99", "abc" };   /* the name of the next layer */

/* capital letters: a-z and the Polish ones */
std::string upper(const std::string& s) {
    static const char* PL[][2] = {
        { "\xc4\x85", "\xc4\x84" }, { "\xc4\x87", "\xc4\x86" }, { "\xc4\x99", "\xc4\x98" }, { "\xc5\x82", "\xc5\x81" },
        { "\xc5\x84", "\xc5\x83" }, { "\xc3\xb3", "\xc3\x93" }, { "\xc5\x9b", "\xc5\x9a" }, { "\xc5\xba", "\xc5\xb9" },
        { "\xc5\xbc", "\xc5\xbb" } };
    if (s.size() == 1 && s[0] >= 'a' && s[0] <= 'z') return std::string(1, (char)(s[0] - 32));
    for (auto& p : PL) if (s == p[0]) return p[1];
    return s;
}
float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
}

void Osk::Emit(OskKind kind, const std::string& text, int dx, int dy) {
    OskEvent e; e.kind = kind; e.text = text; e.dx = dx; e.dy = dy;
    events.push_back(e);
}

void Osk::Build(float w) {
    keys.clear();
    float unit = w / 11.0f;
    for (int r = 0; r < 5; r++) {
        const char* p = ROWS[layer][r];
        float x = 0;
        while (*p) {
            while (*p == ' ') p++;
            if (!*p) break;
            const char* s = p;
            while (*p && *p != ' ') p++;
            std::string tok(s, p - s);
            Key k; k.row = r; k.special = SP_NONE; float units = 1;
            if (tok.size() > 2 && tok[0] == '{' && tok.back() == '}') {
                std::string name = tok.substr(1, tok.size() - 2);
                size_t c = name.find(':');
                if (c != std::string::npos) { units = (float)atof(name.c_str() + c + 1); name = name.substr(0, c); }
                for (int i = 1; i <= SP_DOWN; i++) if (name == SPECIAL[i]) k.special = i;
                if (k.special == SP_SPACE && c == std::string::npos) units = 1;
            }
            switch (k.special) {
                case SP_NONE: k.text = shift ? upper(tok) : tok; k.label = k.text; break;
                case SP_BS: k.label = "\xe2\x86\x90 usu\xc5\x84"; break;          /* ← usuń */
                case SP_TAB: k.label = "tab"; break;
                case SP_ENTER: k.label = "enter"; break;
                case SP_SHIFT: k.label = shift ? "ABC" : "abc\xe2\x86\x91"; break;   /* abc↑ */
                case SP_LAYER: k.label = LAYER_LABEL[layer]; break;
                case SP_SPACE: k.label = "spacja"; break;
                case SP_LEFT: k.label = "\xe2\x86\x90"; break;
                case SP_RIGHT: k.label = "\xe2\x86\x92"; break;
                case SP_UP: k.label = "\xe2\x86\x91"; break;
                case SP_DOWN: k.label = "\xe2\x86\x93"; break;
            }
            k.x = x * unit; k.w = units * unit;
            x += units;
            keys.push_back(k);
        }
    }
    builtLayer = layer; builtShift = shift; builtW = w;
}

int Osk::KeyAt(float x, float y) const {
    if (boxH <= 0) return -1;
    int row = (int)(y / (boxH / 5));
    row = row < 0 ? 0 : row > 4 ? 4 : row;
    int best = -1; float bestD = 1e9f;
    for (int i = 0; i < (int)keys.size(); i++) {
        if (keys[i].row != row) continue;
        if (x >= keys[i].x && x < keys[i].x + keys[i].w) return i;
        float d = std::fabs(x - (keys[i].x + keys[i].w / 2));
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void Osk::Press(const Key& k) {
    switch (k.special) {
        case SP_NONE: Emit(OSK_TEXT, k.text); if (shift) shift = false; break;
        case SP_BS: Emit(OSK_BACKSPACE); break;
        case SP_TAB: Emit(OSK_TEXT, "    "); break;
        case SP_ENTER: Emit(OSK_ENTER); break;
        case SP_SHIFT: shift = !shift; break;
        case SP_LAYER: layer = (layer + 1) % 3; shift = false; break;
        case SP_SPACE: Emit(OSK_TEXT, " "); break;
        case SP_LEFT: Emit(OSK_MOVE, "", -1, 0); break;
        case SP_RIGHT: Emit(OSK_MOVE, "", 1, 0); break;
        case SP_UP: Emit(OSK_MOVE, "", 0, -1); break;
        case SP_DOWN: Emit(OSK_MOVE, "", 0, 1); break;
    }
}

/* true on the press and then every repeatRate after repeatDelay while held */
bool Osk::Repeat(int slot, bool held, float dt) {
    float& t = repeatT[slot];
    if (!held) { t = 0; return false; }
    if (t == 0) { t = -tune.repeatDelay; return true; }
    t += dt;
    if (t >= tune.repeatRate) { t -= tune.repeatRate; return true; }
    return false;
}

void Osk::Input(float dt) {
    SDL_GameController* gc = (SDL_GameController*)pad;
    if (gc && !SDL_GameControllerGetAttached(gc)) { SDL_GameControllerClose(gc); gc = nullptr; pad = nullptr; }
    if (!gc)
        for (int i = 0; i < SDL_NumJoysticks() && !gc; i++)
            if (SDL_IsGameController(i)) { gc = SDL_GameControllerOpen(i); pad = gc; }
    if (!gc) return;
    auto btn = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(gc, b) != 0; };
    auto axis = [&](SDL_GameControllerAxis a) { return SDL_GameControllerGetAxis(gc, a) / 32767.0f; };
    static bool prevZL, prevZR, prevA, prevY, prevX;
    bool zl = axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 0.5f, zr = axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 0.5f;
    if (zl && !prevZL) visible = !visible;
    prevZL = zl;
    bool a = btn(SDL_CONTROLLER_BUTTON_A), y = btn(SDL_CONTROLLER_BUTTON_Y), x = btn(SDL_CONTROLLER_BUTTON_X);
    /* the text cursor: D-pad and L / R, also while the keyboard is hidden */
    if (Repeat(1, btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) || btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT), dt)) Emit(OSK_MOVE, "", -1, 0);
    if (Repeat(2, btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) || btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT), dt)) Emit(OSK_MOVE, "", 1, 0);
    if (Repeat(3, btn(SDL_CONTROLLER_BUTTON_DPAD_UP), dt)) Emit(OSK_MOVE, "", 0, -1);
    if (Repeat(4, btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN), dt)) Emit(OSK_MOVE, "", 0, 1);
    if (!visible) {             /* the keyboard hidden: A takes a suggestion, B closes the list (Studio ignores them otherwise) */
        static bool prevB;
        bool b = btn(SDL_CONTROLLER_BUTTON_B);
        if (a && !prevA) Emit(OSK_ACCEPT);
        if (b && !prevB) Emit(OSK_CANCEL);
        prevB = b; prevZR = zr; prevA = a; prevY = y; prevX = x; return;
    }

    /* the shadow cursor: the stronger of the two sticks */
    float lx = axis(SDL_CONTROLLER_AXIS_LEFTX), ly = axis(SDL_CONTROLLER_AXIS_LEFTY);
    float rx = axis(SDL_CONTROLLER_AXIS_RIGHTX), ry = axis(SDL_CONTROLLER_AXIS_RIGHTY);
    float sx = lx, sy = ly;
    if (rx * rx + ry * ry > lx * lx + ly * ly) { sx = rx; sy = ry; }
    float mag = std::sqrt(sx * sx + sy * sy);
    if (boxW > 0 && !keys.empty()) {
        if (cx < 0) { cx = boxW / 2; cy = boxH * 0.5f; }
        float pull = tune.pullIdle;
        if (mag > tune.deadzone) {
            stickActive = true;
            holdTime += dt;
            float tilt = clampf((mag - tune.deadzone) / (1 - tune.deadzone), 0, 1);
            float ramp = clampf(holdTime / tune.rampTime, 0, 1);
            float speed = (tune.speedMin + (tune.speedMax - tune.speedMin) * ramp) * std::pow(tilt, tune.curve);
            cx += sx / mag * speed * dt;
            cy += sy / mag * speed * dt;
            cx = clampf(cx, 0, boxW - 1); cy = clampf(cy, 0, boxH - 1);
            pull = tilt < tune.slowTilt ? tune.pullSlow : 0;
        } else holdTime = 0;
        if (pull > 0) {         /* the gentle pull to the middle of the key under the cursor */
            int k = KeyAt(cx, cy);
            if (k >= 0) {
                float rowH = boxH / 5, f = 1 - std::exp(-pull * dt);
                cx += (keys[k].x + keys[k].w / 2 - cx) * f;
                cy += ((keys[k].row + 0.5f) * rowH - cy) * f;
            }
        }
        if (a && !prevA) { stickActive = true; int k = KeyAt(cx, cy); if (k >= 0) Press(keys[k]); }
    }
    if (Repeat(0, btn(SDL_CONTROLLER_BUTTON_B), dt)) Emit(OSK_BACKSPACE);
    if (y && !prevY) Emit(OSK_TEXT, " ");
    if (x && !prevX) { layer = (layer + 1) % 3; shift = false; }
    if (zr && !prevZR) Emit(OSK_ENTER);
    prevZR = zr; prevA = a; prevY = y; prevX = x;
}

void Osk::Draw(float w, float h) {
    if (w <= 0 || h <= 0) return;
    if (builtLayer != layer || builtShift != shift || builtW != w) {
        if (builtW > 0 && builtW != w && cx >= 0) { cx *= w / builtW; cy *= h / (boxH > 0 ? boxH : h); }
        Build(w);
    }
    boxW = w; boxH = h;
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##osk", ImVec2(w, h));
    if (ImGui::IsItemActivated()) {                     /* touch / mouse: the key under the finger */
        ImVec2 m = ImGui::GetIO().MousePos;
        int k = KeyAt(m.x - o.x, m.y - o.y);
        if (k >= 0) Press(keys[k]);
        stickActive = false;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float rowH = h / 5, pad = 3;
    int hot = stickActive ? KeyAt(cx, cy) : -1;
    int touched = -1;
    if (ImGui::IsItemActive()) { ImVec2 m = ImGui::GetIO().MousePos; touched = KeyAt(m.x - o.x, m.y - o.y); }
    dl->AddRectFilled(o, ImVec2(o.x + w, o.y + h), IM_COL32(8, 9, 12, 255), 6);
    ImFont* f = font ? font : ImGui::GetFont();
    for (int i = 0; i < (int)keys.size(); i++) {
        const Key& k = keys[i];
        ImVec2 a(o.x + k.x + pad, o.y + k.row * rowH + pad), b(o.x + k.x + k.w - pad, o.y + (k.row + 1) * rowH - pad);
        /* dark keys, white letters (high contrast); special keys darker blue with yellow labels */
        ImU32 col = k.special ? IM_COL32(30, 40, 62, 255) : IM_COL32(44, 48, 58, 255);
        ImU32 txt = k.special ? IM_COL32(255, 214, 110, 255) : IM_COL32(255, 255, 255, 255);
        if ((k.special == SP_SHIFT && shift)) col = IM_COL32(70, 110, 170, 255);
        if (i == hot) { col = IM_COL32(230, 236, 250, 255); txt = IM_COL32(10, 12, 18, 255); }       /* inverted */
        if (i == touched) { col = IM_COL32(120, 180, 255, 255); txt = IM_COL32(0, 0, 0, 255); }
        dl->AddRectFilled(a, b, col, 6);
        dl->AddRect(a, b, IM_COL32(90, 98, 116, 255), 6, 0, 1.0f);
        /* the label as large as the key allows */
        float fs = std::min((b.y - a.y) * 0.62f, f->FontSize * 1.0f);
        ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0, k.label.c_str());
        if (ts.x > (b.x - a.x) - 6) { float sc = ((b.x - a.x) - 6) / ts.x; fs *= sc; ts.x *= sc; ts.y *= sc; }
        dl->AddText(f, fs, ImVec2((a.x + b.x - ts.x) / 2, (a.y + b.y - ts.y) / 2), txt, k.label.c_str());
    }
    if (stickActive && cx >= 0) {                       /* the shadow cursor */
        ImVec2 c(o.x + cx, o.y + cy);
        float r = rowH * 0.22f;
        dl->AddCircleFilled(c, r, IM_COL32(255, 255, 255, 70), 24);
        dl->AddCircle(c, r, IM_COL32(255, 255, 255, 170), 24, 2.0f);
    }
}
