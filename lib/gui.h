/* MiniSharp - Gui: windows, buttons and sliders for programs (tools such as a map editor, a game's menus), PLAN.md
 * stage "edytor map iso" (1). The MiniSharp API (class Gui) is written once here; a host with a real interface
 * (Studio: Dear ImGui, gui/studio_gui.cpp) fills a GuiBackend. Without one (the PC tests, the text menu of the
 * Switch) every call does nothing: Okno / Przycisk give false, Suwak / Tekst / Zaznacz give back the value passed.
 *
 * The calls belong in 'static void OnGui()' (a hook the host calls once per displayed frame, after Draw's picture):
 *   if (Gui.Okno("Mapa")) { if (Gui.Przycisk("Zapisz")) Zapisz(); skala = Gui.Suwak("Skala", skala, 0.25f, 4); Gui.Koniec(); }
 * Gui.Koniec only after an Okno / Pasek / Szuflada that gave true. Sizes and positions are game pixels (1280 x 720). */
#ifndef MS_GUI_H
#define MS_GUI_H

enum { GUI_WIN_FREE, GUI_WIN_RECT, GUI_WIN_RIGHT, GUI_WIN_BOTTOM };

typedef struct {
    int (*active)(void);        /* 1 = inside OnGui (the calls may run); 0 = elsewhere: the native reports an error */
    /* a window: FREE (placed by the user), RECT (x, y, w, h on first use), RIGHT (a bar w wide along the right edge),
       BOTTOM (a drawer h high along the bottom edge); 1 = open (Koniec must follow), 0 = folded or hidden */
    int (*window)(const char* title, int kind, float x, float y, float w, float h);
    void (*end)(void);
    void (*label)(const char* s);
    int (*button)(const char* s, float w);          /* w 0 = as wide as its text */
    int (*sliderInt)(const char* s, int v, int mn, int mx);
    float (*sliderFloat)(const char* s, float v, float mn, float mx);
    int (*checkbox)(const char* s, int v);
    /* a text field: 1 = changed, the new text in out (cap bytes with the NUL) */
    int (*text)(const char* s, const char* value, char* out, int cap);
    int (*list)(const char* s, int sel, const char* const* items, int n);   /* the chosen item */
    int (*image)(int img, float size);              /* a Gfx.LoadImage picture as a button, size = its longer side */
    void (*sameLine)(void);
    void (*separator)(void);
    int (*wantsTouch)(void);    /* a finger / the mouse is on a Gui window (the game should not react to it) */
} GuiBackend;

void lib_set_gui(const GuiBackend* b);     /* NULL = none (the default) */
void lib_register_gui(void);               /* Gui (lib_register_all calls it) */

#endif
