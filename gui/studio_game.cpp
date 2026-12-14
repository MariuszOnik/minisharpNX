/* MiniSharpNX Studio - the game screen (studio_game.h). */
#include "studio_game.h"
#include "studio_gui.h"
#include <SDL.h>
#include "imgui.h"
#include "imgui_internal.h"     /* ImDrawList::_Data (the white pixel for plain triangles) */
#include <cfloat>
#include <cmath>
#include <string>
#include <vector>
extern "C" {
#include "gfx.h"
#include "audio.h"
}

namespace {

enum { C_CLEAR, C_RECT, C_CIRCLE, C_LINE, C_TEXT, C_IMAGE, C_TRIS };
struct Cmd {
    int kind;
    ImU32 col;
    float f[10];
    int id, n;                  /* C_IMAGE: the picture; C_TRIS: first float in tris and the triangle count */
    std::string text;
};
std::vector<Cmd> g_cmds;
std::vector<float> g_tris;
SDL_Renderer* g_ren;
ImFont* g_font;
struct Tex { SDL_Texture* t; int w, h; };
std::vector<Tex> g_tex;
float g_rx, g_ry, g_rs = 1;     /* where the last game_render put the game */

ImU32 col32(uint32_t argb) {
    return IM_COL32((argb >> 16) & 255, (argb >> 8) & 255, argb & 255, (argb >> 24) & 255);
}
Cmd& add(int kind, uint32_t argb) {
    g_cmds.push_back(Cmd());
    Cmd& c = g_cmds.back();
    c.kind = kind; c.col = col32(argb);
    return c;
}

void b_select(int) {}
void b_clear(uint32_t argb) { add(C_CLEAR, argb); }
void b_rect(float x, float y, float w, float h, uint32_t argb) {
    Cmd& c = add(C_RECT, argb); c.f[0] = x; c.f[1] = y; c.f[2] = w; c.f[3] = h;
}
void b_circle(float x, float y, float r, uint32_t argb) {
    Cmd& c = add(C_CIRCLE, argb); c.f[0] = x; c.f[1] = y; c.f[2] = r;
}
void b_line(float x1, float y1, float x2, float y2, float w, uint32_t argb) {
    Cmd& c = add(C_LINE, argb); c.f[0] = x1; c.f[1] = y1; c.f[2] = x2; c.f[3] = y2; c.f[4] = w;
}
void b_text(float x, float y, const char* s, float size, uint32_t argb) {
    Cmd& c = add(C_TEXT, argb); c.f[0] = x; c.f[1] = y; c.f[2] = size; c.text = s;
}
float b_text_width(const char* s, float size) {
    ImFont* f = g_font ? g_font : ImGui::GetFont();
    return f ? f->CalcTextSizeA(size, FLT_MAX, 0, s).x : 0;
}
std::vector<int> g_texDead;      /* freed by Gfx.FreeImage: destroyed at the next game_begin_draw (the last frame may use them) */
int b_image_create(const unsigned char* rgba, int w, int h) {
    if (!g_ren) return -1;
    SDL_Texture* t = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);   /* RGBA bytes */
    if (!t) return -1;
    SDL_UpdateTexture(t, nullptr, rgba, w * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);      /* pixel art stays sharp when scaled */
    for (size_t i = 0; i < g_tex.size(); i++)              /* a place left by a destroyed texture */
        if (!g_tex[i].t) { g_tex[i] = { t, w, h }; return (int)i; }
    g_tex.push_back({ t, w, h });
    return (int)g_tex.size() - 1;
}
void b_image_free(int id) { if (id >= 0 && id < (int)g_tex.size()) g_texDead.push_back(id); }
static void destroy_dead_textures() {
    for (int id : g_texDead)
        if (id < (int)g_tex.size() && g_tex[id].t) { SDL_DestroyTexture(g_tex[id].t); g_tex[id].t = nullptr; }
    g_texDead.clear();
}
void b_image(int id, float sx, float sy, float sw, float sh, float dx, float dy, float dw, float dh, float angle, uint32_t argb) {
    Cmd& c = add(C_IMAGE, argb);
    c.id = id;
    float v[10] = { sx, sy, sw, sh, dx, dy, dw, dh, angle, 0 };
    for (int i = 0; i < 10; i++) c.f[i] = v[i];
}
void b_image_free_all() {
    for (Tex& t : g_tex) if (t.t) SDL_DestroyTexture(t.t);
    g_tex.clear();
    g_texDead.clear();
    g_cmds.clear();
}
void b_triangles(const float* xy, int n, uint32_t argb) {
    Cmd& c = add(C_TRIS, argb);
    c.id = (int)g_tris.size(); c.n = n;
    g_tris.insert(g_tris.end(), xy, xy + n * 6);
}

GfxBackend g_backend = { 1, { GAME_W, 0 }, { GAME_H, 0 }, b_select, b_clear, b_rect, b_circle, b_line, b_text, b_text_width,
                         b_image_create, b_image, b_image_free_all, 0, b_triangles, b_image_free };

/* sound: one SDL audio device, 48000 Hz stereo, filled by the library's mixer (lib/audio.c) */
SDL_AudioDeviceID g_audio;
void audio_fill(void*, Uint8* stream, int len) { lib_audio_mix((int16_t*)stream, len / 4); }
void audio_lock() { SDL_LockAudioDevice(g_audio); }
void audio_unlock() { SDL_UnlockAudioDevice(g_audio); }
const AudioBackend g_audioBackend = { audio_lock, audio_unlock };

} // namespace

void game_init(SDL_Renderer* ren) {
    g_ren = ren;
    lib_set_gfx(&g_backend);
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {      /* no sound card: the programs still run, silent */
        SDL_AudioSpec want, got;
        SDL_zero(want);
        want.freq = AUDIO_RATE; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024;
        want.callback = audio_fill;
        g_audio = SDL_OpenAudioDevice(nullptr, 0, &want, &got, 0);
        if (g_audio) { lib_set_audio(&g_audioBackend); SDL_PauseAudioDevice(g_audio, 0); }
    }
}
void game_shutdown(void) {
    if (g_audio) { SDL_CloseAudioDevice(g_audio); g_audio = 0; }
    lib_set_audio(nullptr);
    lib_audio_reset();
    b_image_free_all(); lib_set_gfx(nullptr); g_ren = nullptr;
}
void game_begin_draw(void) { g_cmds.clear(); g_tris.clear(); destroy_dead_textures(); }
void game_set_font(ImFont* font) { g_font = font; }

void game_render(ImDrawList* dl, float ox, float oy, float s, ImFont* font) {
    g_rx = ox; g_ry = oy; g_rs = s;
    g_font = font;
    auto P = [&](float x, float y) { return ImVec2(ox + x * s, oy + y * s); };
    dl->PushClipRect(P(0, 0), P(GAME_W, GAME_H), true);
    for (const Cmd& c : g_cmds) {
        const float* f = c.f;
        switch (c.kind) {
        case C_CLEAR: dl->AddRectFilled(P(0, 0), P(GAME_W, GAME_H), c.col); break;
        case C_RECT: dl->AddRectFilled(P(f[0], f[1]), P(f[0] + f[2], f[1] + f[3]), c.col); break;
        case C_CIRCLE: dl->AddCircleFilled(P(f[0], f[1]), f[2] * s, c.col); break;
        case C_LINE: dl->AddLine(P(f[0], f[1]), P(f[2], f[3]), c.col, std::max(1.0f, f[4] * s)); break;
        case C_TEXT: if (font) dl->AddText(font, f[2] * s, P(f[0], f[1]), c.col, c.text.c_str()); break;
        case C_IMAGE: {
            if (c.id < 0 || c.id >= (int)g_tex.size() || !g_tex[c.id].t) break;
            const Tex& t = g_tex[c.id];
            float sx = f[0], sy = f[1], sw = f[2], sh = f[3], dx = f[4], dy = f[5], dw = f[6], dh = f[7], ang = f[8];
            /* a negative width / height mirrors: the picture still starts at dx, dy (lib/gfx.c) */
            float u0 = sx / t.w, v0 = sy / t.h, u1 = (sx + sw) / t.w, v1 = (sy + sh) / t.h;
            if (dw < 0) { dw = -dw; std::swap(u0, u1); }
            if (dh < 0) { dh = -dh; std::swap(v0, v1); }
            float cx = dx + dw / 2, cy = dy + dh / 2, cs = std::cos(ang), sn = std::sin(ang);
            auto R = [&](float x, float y) { float rx = x - cx, ry = y - cy; return P(cx + rx * cs - ry * sn, cy + rx * sn + ry * cs); };
            dl->AddImageQuad((ImTextureID)(intptr_t)t.t, R(dx, dy), R(dx + dw, dy), R(dx + dw, dy + dh), R(dx, dy + dh),
                             ImVec2(u0, v0), ImVec2(u1, v0), ImVec2(u1, v1), ImVec2(u0, v1), c.col);
            break;
        }
        case C_TRIS: {          /* plain triangles without ImGui's soft edges: the two halves of a wall meet without a seam */
            ImVec2 uv = dl->_Data->TexUvWhitePixel;
            const float* t = &g_tris[c.id];
            dl->PrimReserve(c.n * 3, c.n * 3);
            for (int i = 0; i < c.n * 3; i++) dl->PrimVtx(P(t[i * 2], t[i * 2 + 1]), uv, c.col);
            break;
        }
        }
    }
    dl->PopClipRect();
}

uint32_t game_buttons(void) {
    uint32_t b = 0;
    float lx = 0, ly = 0, rx = 0, ry = 0;
    static SDL_GameController* gc;
    if (gc && !SDL_GameControllerGetAttached(gc)) { SDL_GameControllerClose(gc); gc = nullptr; }
    if (!gc)
        for (int i = 0; i < SDL_NumJoysticks() && !gc; i++)
            if (SDL_IsGameController(i)) gc = SDL_GameControllerOpen(i);
    if (gc) {
        static const struct { SDL_GameControllerButton sdl; uint32_t btn; } MAP[] = {
#ifdef __SWITCH__
            /* SDL na Switchu podaje przyciski wg pozycji pada Xboxa (A = dolny = B na Switchu); gra dostaje napisy z pada */
            { SDL_CONTROLLER_BUTTON_B, BTN_A }, { SDL_CONTROLLER_BUTTON_A, BTN_B }, { SDL_CONTROLLER_BUTTON_Y, BTN_X },
            { SDL_CONTROLLER_BUTTON_X, BTN_Y },
#else
            { SDL_CONTROLLER_BUTTON_A, BTN_A }, { SDL_CONTROLLER_BUTTON_B, BTN_B }, { SDL_CONTROLLER_BUTTON_X, BTN_X },
            { SDL_CONTROLLER_BUTTON_Y, BTN_Y },
#endif
            { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, BTN_L },
            { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, BTN_R }, { SDL_CONTROLLER_BUTTON_START, BTN_START },
            { SDL_CONTROLLER_BUTTON_BACK, BTN_SELECT }, { SDL_CONTROLLER_BUTTON_DPAD_UP, BTN_UP },
            { SDL_CONTROLLER_BUTTON_DPAD_DOWN, BTN_DOWN }, { SDL_CONTROLLER_BUTTON_DPAD_LEFT, BTN_LEFT },
            { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, BTN_RIGHT }, { SDL_CONTROLLER_BUTTON_LEFTSTICK, BTN_LSTICK },
            { SDL_CONTROLLER_BUTTON_RIGHTSTICK, BTN_RSTICK } };
        for (auto& m : MAP) if (SDL_GameControllerGetButton(gc, m.sdl)) b |= m.btn;
        /* the sticks: Input.StickX... (a small dead zone), the left one also works as the D-pad */
        float st[4];
        static const SDL_GameControllerAxis AX[4] = { SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY,
                                                     SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY };
        for (int i = 0; i < 4; i++) {
            float v = SDL_GameControllerGetAxis(gc, AX[i]) / 32767.0f;
            st[i] = std::fabs(v) < 0.12f ? 0 : v;
        }
        if (st[0] < -0.5f) b |= BTN_LEFT;
        if (st[0] > 0.5f) b |= BTN_RIGHT;
        if (st[1] < -0.5f) b |= BTN_UP;
        if (st[1] > 0.5f) b |= BTN_DOWN;
        lx = st[0]; ly = st[1]; rx = st[2]; ry = st[3];
        if (SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000) b |= BTN_ZL;
        if (SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000) b |= BTN_ZR;
    }
    /* the PC keyboard: arrows, X = A, Z = B, S = X, A = Y, Q / W = L / R, 1 / 2 = ZL / ZR, Enter = Start, Backspace = Select */
    const Uint8* k = SDL_GetKeyboardState(nullptr);
    static const struct { SDL_Scancode sc; uint32_t btn; } KEYS[] = {
        { SDL_SCANCODE_UP, BTN_UP }, { SDL_SCANCODE_DOWN, BTN_DOWN }, { SDL_SCANCODE_LEFT, BTN_LEFT },
        { SDL_SCANCODE_RIGHT, BTN_RIGHT }, { SDL_SCANCODE_X, BTN_A }, { SDL_SCANCODE_Z, BTN_B }, { SDL_SCANCODE_S, BTN_X },
        { SDL_SCANCODE_A, BTN_Y }, { SDL_SCANCODE_Q, BTN_L }, { SDL_SCANCODE_W, BTN_R }, { SDL_SCANCODE_RETURN, BTN_START },
        { SDL_SCANCODE_BACKSPACE, BTN_SELECT }, { SDL_SCANCODE_1, BTN_ZL }, { SDL_SCANCODE_2, BTN_ZR } };
    for (auto& m : KEYS) if (k[m.sc]) b |= m.btn;
    /* no stick moved: the arrows act as the left stick (PC without a pad) */
    if (lx == 0 && ly == 0) {
        lx = (k[SDL_SCANCODE_RIGHT] ? 1.0f : 0.0f) - (k[SDL_SCANCODE_LEFT] ? 1.0f : 0.0f);
        ly = (k[SDL_SCANCODE_DOWN] ? 1.0f : 0.0f) - (k[SDL_SCANCODE_UP] ? 1.0f : 0.0f);
    }
    lib_input_sticks(lx, ly, rx, ry);
    return b;
}

void* game_texture(int id, int* w, int* h) {
    if (id < 0 || id >= (int)g_tex.size() || !g_tex[id].t) return nullptr;
    *w = g_tex[id].w; *h = g_tex[id].h;
    return g_tex[id].t;
}

int game_touch(int* x, int* y) {
    ImGuiIO& io = ImGui::GetIO();
    bool blocked = gui_touch_blocked() != 0;    /* every frame: it must also see the finger lifted */
    if (!io.MouseDown[0] || g_rs <= 0 || blocked) return 0;   /* a touch begun on a Gui window is not the game's */
    float gx = (io.MousePos.x - g_rx) / g_rs, gy = (io.MousePos.y - g_ry) / g_rs;
    if (gx < 0 || gy < 0 || gx >= GAME_W || gy >= GAME_H) return 0;
    *x = (int)gx; *y = (int)gy;
    return 1;
}

/* the mouse over the game picture (Input.HasMouse / MouseX / MouseY): also without a button, for a cursor in the game */
void game_mouse() {
#ifdef __SWITCH__
    lib_input_mouse(0, 0, 0);                   /* the console's touch screen is not a mouse */
#else
    ImGuiIO& io = ImGui::GetIO();
    float gx = (io.MousePos.x - g_rx) / g_rs, gy = (io.MousePos.y - g_ry) / g_rs;
    bool on = g_rs > 0 && ImGui::IsMousePosValid() && gx >= 0 && gy >= 0 && gx < GAME_W && gy < GAME_H;
    lib_input_mouse(on ? 1 : 0, on ? (int)gx : 0, on ? (int)gy : 0);
#endif
}
