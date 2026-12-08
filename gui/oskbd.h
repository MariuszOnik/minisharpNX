/* MiniSharpNX Studio - the on-screen keyboard: touch, and a "shadow" cursor moved over the keys with a stick
 * (left or right), like on consoles: it speeds up while the stick is held and is pulled gently to the middle of the
 * nearest key when it moves slowly or stops. A presses the key under the cursor. Buttons (Switch labels):
 *   A key   B backspace   Y space   X next layer (abc / symbols / Polish letters)   L / R text cursor left / right
 *   ZR Enter   ZL hide / show   D-pad text cursor   (held B and the D-pad repeat)
 *   With the keyboard hidden: A / B = take / close the suggestion list (D-pad up / down chooses in it).
 * The D-pad and L / R move the text cursor also while the keyboard is hidden (the code is edited with the pad).
 * The pad is read from SDL directly (not through ImGui navigation, which Studio turns off while the keyboard is
 * shown). What was typed comes out as events; Studio sends them to the editor or to the Console.ReadLine line. */
#ifndef MS_OSKBD_H
#define MS_OSKBD_H

#include <string>
#include <vector>

struct ImFont;

enum OskKind { OSK_TEXT, OSK_BACKSPACE, OSK_ENTER, OSK_MOVE, OSK_ACCEPT, OSK_CANCEL };   /* ACCEPT / CANCEL: A / B with the keyboard hidden */
struct OskEvent { OskKind kind; std::string text; int dx, dy; };   /* OSK_TEXT: UTF-8 text; OSK_MOVE: dx / dy */

/* tuning (one place, to be adjusted on the console) */
struct OskTuning {
    float deadzone = 0.18f;     /* stick values below this are ignored */
    float speedMin = 260.0f;    /* px per second at a full tilt just after the start */
    float speedMax = 1150.0f;   /* ... after holding it for rampTime */
    float rampTime = 0.55f;     /* seconds from speedMin to speedMax */
    float curve = 1.6f;         /* tilt^curve: a small tilt moves very slowly (precision) */
    float pullIdle = 14.0f;     /* pull to the key's middle when the stick is released (1/s) */
    float pullSlow = 4.0f;      /* ... while moving slowly (below slowTilt) */
    float slowTilt = 0.45f;
    float repeatDelay = 0.35f, repeatRate = 0.06f;  /* held B / D-pad */
};

class Osk {
public:
    bool visible = false;
    OskTuning tune;
    ImFont* font = nullptr;  /* the labels' font (a large one), nullptr = the current one */
    std::vector<OskEvent> events;   /* filled by Frame, emptied by the caller */

    /* once per frame before the ImGui frame is drawn: reads the pad (ZL toggles even when hidden) */
    void Input(float dt);
    /* draws the keyboard in the current ImGui window, in a box w x h at the cursor; touch on the keys */
    void Draw(float w, float h);

private:
    struct Key { std::string label, text; float x, w; int row; int special; };
    int layer = 0;                  /* 0 letters, 1 symbols for code, 2 Polish letters */
    bool shift = false;
    float cx = -1, cy = -1;         /* the shadow cursor, in the keyboard's own pixels (-1: not placed yet) */
    float holdTime = 0;             /* how long the stick has been tilted */
    float boxW = 0, boxH = 0;
    bool stickActive = false;       /* the cursor is shown only after the stick was used */
    float repeatT[8] = {};
    void *pad = nullptr;            /* SDL_GameController* */
    std::vector<Key> keys;
    int builtLayer = -1; bool builtShift = false; float builtW = 0;
    void Build(float w);
    int KeyAt(float x, float y) const;
    void Press(const Key& k);
    void Emit(OskKind kind, const std::string& text = "", int dx = 0, int dy = 0);
    bool Repeat(int slot, bool held, float dt);
};

#endif
