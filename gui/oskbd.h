/* MiniSharpNX Studio - the on-screen keyboard: touch, and a "shadow" cursor moved over the keys with a stick
 * (left or right), like on consoles: it speeds up while the stick is held and is pulled gently to the middle of the
 * nearest key when it moves slowly or stops. The pad's buttons are assigned to actions (PadAct) and can be changed
 * on Studio's "Przyciski" screen (kept in studio.cfg). Held ZL or ZR + a button = a shortcut (another action).
 * Defaults (Switch labels): B key under the cursor  A Enter  X backspace  Y space  L / R text cursor left / right
 *   ZL+B shift  ZL+A next layer  ZL+X A-  ZL+Y A+  ZL+L undo  ZL+R redo  ZR+X Menu  ZR+Y keyboard  ZR+A Run / Stop
 *   ZR+B save. The D-pad always moves the text cursor (and chooses in the suggestion list); held buttons repeat.
 * The pad is read from SDL directly (not through ImGui navigation). What was typed comes out as events; Studio sends
 * them to the editor or to the Console.ReadLine line, and does the Studio actions (OSK_ACTION). */
#ifndef MS_OSKBD_H
#define MS_OSKBD_H

#include <string>
#include <vector>

struct ImFont;

enum OskKind { OSK_TEXT, OSK_BACKSPACE, OSK_ENTER, OSK_MOVE, OSK_ACTION };
struct OskEvent { OskKind kind; std::string text; int dx, dy; };   /* OSK_TEXT: UTF-8 text; OSK_MOVE: dx / dy; OSK_ACTION: dx = PadAct */

/* what a pad button can do; the first group is done by the keyboard itself, from PA_MENU on Studio gets OSK_ACTION */
enum PadAct {
    PA_KEY, PA_ENTER, PA_BACKSPACE, PA_SPACE, PA_LEFT, PA_RIGHT, PA_SHIFT, PA_LAYER, PA_KEYBOARD,
    PA_MENU, PA_ZOOM_OUT, PA_ZOOM_IN, PA_RUN, PA_SAVE, PA_UNDO, PA_REDO, PA_HELP, PA_SELECT, PA_FILES,
    PA_COUNT
};
struct PadActInfo { const char* id; const char* label; };   /* id: the name in studio.cfg; label: Polish, for the screen */
extern const PadActInfo PAD_ACTS[PA_COUNT];
/* a binding = modifier * 100 + button (PAD_BUTTONS index), -1 = none; modifier 0 none, 1 ZL, 2 ZR */
enum { PAD_NBUTTONS = 10 };
extern const char* PAD_BUTTONS[PAD_NBUTTONS];               /* "A", "B", ... (Switch labels) */
std::string pad_binding_name(int b);                         /* "ZL+B", "A", "" */
int pad_binding_parse(const std::string& s);                 /* the other way; -1 when unknown */
void pad_default_bindings(int* bind);                        /* bind[PA_COUNT] */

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
    int bind[PA_COUNT];             /* the pad's buttons (pad_default_bindings at the start) */
    int capture = -1;               /* >= 0: the next button press (with ZL / ZR held: a shortcut) is assigned to this action */
    bool captured = false;          /* set when a capture took a button: Studio saves the settings */
    bool padSeen = false;           /* a pad is connected */
    bool wantKeys = false;          /* the pad typed while the keyboard was not drawn (the console in its place): Studio shows it */
    Osk();

    /* once per frame before the ImGui frame is drawn: reads the pad (the buttons work also while it is hidden) */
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
    float repeatT[8 + PAD_NBUTTONS] = {};
    bool prevBtn[PAD_NBUTTONS] = {};
    int heldAct[PAD_NBUTTONS];      /* the action a held button started (it repeats), -1 none */
    void Do(int act);
    void *pad = nullptr;            /* SDL_GameController* */
    std::vector<Key> keys;
    int drawnFrame = -10;           /* the ImGui frame it was last drawn in */
    int builtLayer = -1; bool builtShift = false; float builtW = 0;
    void Build(float w);
    int KeyAt(float x, float y) const;
    void Press(const Key& k);
    void Emit(OskKind kind, const std::string& text = "", int dx = 0, int dy = 0);
    bool Repeat(int slot, bool held, float dt);
};

#endif
