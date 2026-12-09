/* MiniSharpNX Studio - the on-screen keyboard (oskbd.h). */
#include "oskbd.h"
#include <SDL.h>
#include "imgui.h"
#include <cmath>
#include <cfloat>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cstdlib>

namespace {
/* the rows; a row's keys share its width ({name:w} = a special key w units wide, other tokens are typed as they are).
   The first row is the same on every layer: the characters C# code needs most (the code row). */
enum { NROWS = 6 };
#define CODE_ROW "( ) { } [ ] ; = \" < > +"
const char* ROWS[3][NROWS] = {
    { CODE_ROW, "1 2 3 4 5 6 7 8 9 0 {bs}", "q w e r t y u i o p {tab}", "a s d f g h j k l ; {enter}",
      "{shift:2} z x c v b n m , .", "{layer:2} {space:5} {left} {right} {up} {down}" },
    { CODE_ROW, "! @ # $ % ^ & * ( ) {bs}", "1 2 3 4 5 6 7 8 9 0 {tab}", "\" ' ` : ; ? | \\ ~ / {enter}",
      "=> == != <= >= && || ++ -- . ,", "{layer:2} {space:5} {left} {right} {up} {down}" },
    { CODE_ROW, "\xc4\x85 \xc4\x87 \xc4\x99 \xc5\x82 \xc5\x84 \xc3\xb3 \xc5\x9b \xc5\xba \xc5\xbc {bs:2}",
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
/* the width of a row in units: 1 a key, {name:w} w */
float RowUnits(const char* p) {
    float u = 0;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char* s = p;
        while (*p && *p != ' ') p++;
        const char* c = (const char*)memchr(s, ':', p - s);
        u += (*s == '{' && p - s > 2 && c) ? (float)atof(c + 1) : 1.0f;
    }
    return u > 0 ? u : 1;
}
}

void Osk::Emit(OskKind kind, const std::string& text, int dx, int dy) {
    OskEvent e; e.kind = kind; e.text = text; e.dx = dx; e.dy = dy;
    events.push_back(e);
}

void Osk::Build(float w) {
    keys.clear();
    for (int r = 0; r < NROWS; r++) {
        const char* p = ROWS[layer][r];
        float x = 0, unit = w / RowUnits(p);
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
    int row = (int)(y / (boxH / NROWS));
    row = row < 0 ? 0 : row > NROWS - 1 ? NROWS - 1 : row;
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

/* ---------- the pad's buttons ---------- */
const PadActInfo PAD_ACTS[PA_COUNT] = {
    { "key", "Wpisz znak spod kursora klawiatury" }, { "enter", "Enter (nowa linia, wybór podpowiedzi)" },
    { "backspace", "Usuń znak (Backspace)" }, { "space", "Spacja" }, { "left", "Kursor w lewo" }, { "right", "Kursor w prawo" },
    { "shift", "Shift (wielkie litery)" }, { "layer", "Następna warstwa klawiatury (abc / #+= / ąę)" },
    { "keyboard", "Pokaż / schowaj klawiaturę" }, { "menu", "Menu" }, { "zoomout", "A- (mniejszy tekst)" },
    { "zoomin", "A+ (większy tekst)" }, { "run", "Run / Stop" }, { "save", "Zapisz" }, { "undo", "Cofnij" },
    { "redo", "Ponów" }, { "help", "Pomoc" }, { "select", "Zaznaczanie tak / nie" }, { "files", "Pliki (Menu)" },
};
const char* PAD_BUTTONS[PAD_NBUTTONS] = { "A", "B", "X", "Y", "L", "R", "+", "-", "L3", "R3" };
namespace {
const SDL_GameControllerButton PAD_SDL[PAD_NBUTTONS] = {
    SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK };
const char* PAD_MODS[3] = { "", "ZL+", "ZR+" };
bool repeats(int act) { return act == PA_BACKSPACE || act == PA_LEFT || act == PA_RIGHT || act == PA_SPACE; }
}

std::string pad_binding_name(int b) {
    if (b < 0 || b / 100 > 2 || b % 100 >= PAD_NBUTTONS) return "";
    return std::string(PAD_MODS[b / 100]) + PAD_BUTTONS[b % 100];
}
int pad_binding_parse(const std::string& s) {
    for (int m = 0; m < 3; m++)
        for (int i = 0; i < PAD_NBUTTONS; i++)
            if (s == std::string(PAD_MODS[m]) + PAD_BUTTONS[i]) return m * 100 + i;
    return -1;
}
void pad_default_bindings(int* bind) {
    for (int i = 0; i < PA_COUNT; i++) bind[i] = -1;
    enum { A, B, X, Y, L, R };
    bind[PA_KEY] = B; bind[PA_ENTER] = A; bind[PA_BACKSPACE] = X; bind[PA_SPACE] = Y; bind[PA_LEFT] = L; bind[PA_RIGHT] = R;
    bind[PA_SHIFT] = 100 + B; bind[PA_LAYER] = 100 + A; bind[PA_ZOOM_OUT] = 100 + X; bind[PA_ZOOM_IN] = 100 + Y;
    bind[PA_UNDO] = 100 + L; bind[PA_REDO] = 100 + R;
    bind[PA_MENU] = 200 + X; bind[PA_KEYBOARD] = 200 + Y; bind[PA_RUN] = 200 + A; bind[PA_SAVE] = 200 + B;
}

Osk::Osk() {
    pad_default_bindings(bind);
    for (int& a : heldAct) a = -1;
}

void Osk::Do(int act) {
    switch (act) {
        case PA_KEY:
            if (visible && drawnFrame < ImGui::GetFrameCount() - 2) { wantKeys = true; break; }   /* not on screen: show it first */
            if (visible && boxW > 0 && !keys.empty()) { stickActive = true; int k = KeyAt(cx, cy); if (k >= 0) Press(keys[k]); }
            break;
        case PA_ENTER: Emit(OSK_ENTER); break;
        case PA_BACKSPACE: Emit(OSK_BACKSPACE); break;
        case PA_SPACE: Emit(OSK_TEXT, " "); break;
        case PA_LEFT: Emit(OSK_MOVE, "", -1, 0); break;
        case PA_RIGHT: Emit(OSK_MOVE, "", 1, 0); break;
        case PA_SHIFT: shift = !shift; break;
        case PA_LAYER: layer = (layer + 1) % 3; shift = false; break;
        case PA_KEYBOARD: visible = !visible; break;
        default: if (act >= 0 && act < PA_COUNT) Emit(OSK_ACTION, "", act); break;
    }
}

void Osk::Input(float dt) {
    SDL_GameController* gc = (SDL_GameController*)pad;
    if (gc && !SDL_GameControllerGetAttached(gc)) { SDL_GameControllerClose(gc); gc = nullptr; pad = nullptr; }
    if (!gc)
        for (int i = 0; i < SDL_NumJoysticks() && !gc; i++)
            if (SDL_IsGameController(i)) { gc = SDL_GameControllerOpen(i); pad = gc; }
    padSeen = gc != nullptr;
    if (!gc) return;
    auto btn = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(gc, b) != 0; };
    auto axis = [&](SDL_GameControllerAxis a) { return SDL_GameControllerGetAxis(gc, a) / 32767.0f; };
    /* ZL / ZR held = the modifier of the button pressed now (ZL wins when both are held) */
    bool zl = axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 0.5f, zr = axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 0.5f;
    int mod = zl ? 1 : zr ? 2 : 0;
    /* the D-pad: the text cursor (and the suggestion list), also while the keyboard is hidden */
    if (Repeat(1, btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT), dt)) Emit(OSK_MOVE, "", -1, 0);
    if (Repeat(2, btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT), dt)) Emit(OSK_MOVE, "", 1, 0);
    if (Repeat(3, btn(SDL_CONTROLLER_BUTTON_DPAD_UP), dt)) Emit(OSK_MOVE, "", 0, -1);
    if (Repeat(4, btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN), dt)) Emit(OSK_MOVE, "", 0, 1);
    /* the assigned buttons */
    for (int i = 0; i < PAD_NBUTTONS; i++) {
        bool held = btn(PAD_SDL[i]);
        bool pressed = held && !prevBtn[i];
        prevBtn[i] = held;
        if (pressed && capture >= 0) {      /* the "Przyciski" screen: this button goes to the action being set */
            int nb = mod * 100 + i, old = bind[capture];
            for (int a = 0; a < PA_COUNT; a++) if (a != capture && bind[a] == nb) bind[a] = old;   /* swap */
            bind[capture] = nb;
            capture = -1; captured = true;
            heldAct[i] = -1;
            continue;
        }
        if (pressed) {
            heldAct[i] = -1;
            for (int a = 0; a < PA_COUNT; a++) if (bind[a] == mod * 100 + i) { heldAct[i] = a; break; }
            if (heldAct[i] >= 0 && !repeats(heldAct[i])) Do(heldAct[i]);
        }
        if (!held) heldAct[i] = -1;
        bool rep = held && heldAct[i] >= 0 && repeats(heldAct[i]);
        if (Repeat(8 + i, rep, dt)) Do(heldAct[i]);
    }
    if (!visible) return;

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
                float rowH = boxH / NROWS, f = 1 - std::exp(-pull * dt);
                cx += (keys[k].x + keys[k].w / 2 - cx) * f;
                cy += ((keys[k].row + 0.5f) * rowH - cy) * f;
            }
        }
    }
}

void Osk::Draw(float w, float h) {
    if (w <= 0 || h <= 0) return;
    if (builtLayer != layer || builtShift != shift || builtW != w) {
        if (builtW > 0 && builtW != w && cx >= 0) { cx *= w / builtW; cy *= h / (boxH > 0 ? boxH : h); }
        Build(w);
    }
    boxW = w; boxH = h;
    drawnFrame = ImGui::GetFrameCount();
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##osk", ImVec2(w, h));
    if (ImGui::IsItemActivated()) {                     /* touch / mouse: the key under the finger */
        ImVec2 m = ImGui::GetIO().MousePos;
        int k = KeyAt(m.x - o.x, m.y - o.y);
        if (k >= 0) Press(keys[k]);
        stickActive = false;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float rowH = h / NROWS, pad = 3;
    int hot = stickActive ? KeyAt(cx, cy) : -1;
    int touched = -1;
    if (ImGui::IsItemActive()) { ImVec2 m = ImGui::GetIO().MousePos; touched = KeyAt(m.x - o.x, m.y - o.y); }
    dl->AddRectFilled(o, ImVec2(o.x + w, o.y + h), IM_COL32(8, 9, 12, 255), 6);
    ImFont* f = font ? font : ImGui::GetFont();
    for (int i = 0; i < (int)keys.size(); i++) {
        const Key& k = keys[i];
        ImVec2 a(o.x + k.x + pad, o.y + k.row * rowH + pad), b(o.x + k.x + k.w - pad, o.y + (k.row + 1) * rowH - pad);
        /* dark keys, white letters (high contrast); special keys darker blue with yellow labels */
        /* the code row: green keys */
        ImU32 col = k.special ? IM_COL32(30, 40, 62, 255) : k.row == 0 ? IM_COL32(30, 58, 48, 255) : IM_COL32(44, 48, 58, 255);
        ImU32 txt = k.special ? IM_COL32(255, 214, 110, 255) : k.row == 0 ? IM_COL32(150, 245, 200, 255) : IM_COL32(255, 255, 255, 255);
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
