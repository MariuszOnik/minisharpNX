/* MiniSharp - Gui (lib/gui.h): the natives over the host's GuiBackend. */
#include "gui.h"
#include "libvalue.h"
#include "lib.h"
#include "gfx.h"
#include <string.h>

static const GuiBackend* gui;

void lib_set_gui(const GuiBackend* b) { gui = b; }

/* 1 = the backend may be called; 0 = no backend (the caller returns its quiet default) or the error is set */
static int ready(VM* vm, const char* fn) {
    if (!gui) return 0;
    if (gui->active()) return 1;
    ms_vm_fail(vm, "Gui.%s: call Gui only in 'static void OnGui()' (it runs every frame, after Draw)", fn);
    return 0;
}

static Value n_okno(VM* vm, Value* a) {
    return vbool(ready(vm, "Okno") && gui->window(vstr(a[0]), GUI_WIN_FREE, 0, 0, 0, 0));
}
static Value n_okno5(VM* vm, Value* a) {
    return vbool(ready(vm, "Okno") && gui->window(vstr(a[0]), GUI_WIN_RECT, a[1].as.f, a[2].as.f, a[3].as.f, a[4].as.f));
}
static Value n_pasek(VM* vm, Value* a) {
    return vbool(ready(vm, "Pasek") && gui->window(vstr(a[0]), GUI_WIN_RIGHT, 0, 0, a[1].as.f, 0));
}
static Value n_szuflada(VM* vm, Value* a) {
    return vbool(ready(vm, "Szuflada") && gui->window(vstr(a[0]), GUI_WIN_BOTTOM, 0, 0, 0, a[1].as.f));
}
static Value n_koniec(VM* vm, Value* a) { (void)a; if (ready(vm, "Koniec")) gui->end(); return vnone(); }
static Value n_napis(VM* vm, Value* a) { if (ready(vm, "Napis")) gui->label(vstr(a[0])); return vnone(); }
static Value n_przycisk(VM* vm, Value* a) { return vbool(ready(vm, "Przycisk") && gui->button(vstr(a[0]), 0)); }
static Value n_przycisk2(VM* vm, Value* a) { return vbool(ready(vm, "Przycisk") && gui->button(vstr(a[0]), a[1].as.f)); }
static Value n_suwaki(VM* vm, Value* a) {
    return ready(vm, "Suwak") ? vint(gui->sliderInt(vstr(a[0]), a[1].as.i, a[2].as.i, a[3].as.i)) : a[1];
}
static Value n_suwakf(VM* vm, Value* a) {
    return ready(vm, "Suwak") ? vfloat(gui->sliderFloat(vstr(a[0]), a[1].as.f, a[2].as.f, a[3].as.f)) : a[1];
}
static Value n_zaznacz(VM* vm, Value* a) {
    return ready(vm, "Zaznacz") ? vbool(gui->checkbox(vstr(a[0]), a[1].as.i != 0)) : a[1];
}
static Value n_tekst(VM* vm, Value* a) {
    char out[1024];
    if (!ready(vm, "Tekst") || !gui->text(vstr(a[0]), vstr(a[1]), out, sizeof out)) return a[1];
    return vm_make_string(vm, out, (int)strlen(out));
}
static Value n_lista(VM* vm, Value* a) {
    if (!ready(vm, "Lista")) return a[1];
    if (a[2].t != V_OBJ) { ms_vm_fail(vm, "Gui.Lista: the items are null"); return a[1]; }
    ObjArray* arr = (ObjArray*)a[2].as.o;
    enum { MAX = 256 };
    const char* items[MAX];
    int n = arr->len < MAX ? arr->len : MAX;
    for (int i = 0; i < n; i++) items[i] = arr->items[i].t == V_OBJ ? vstr(arr->items[i]) : "";
    return vint(gui->list(vstr(a[0]), a[1].as.i, items, n));
}
static Value n_obrazek(VM* vm, Value* a) {
    if (!ready(vm, "Obrazek")) return vbool(0);
    int id = lib_image_backend_id(a[0].as.i);
    if (id < 0) { ms_vm_fail(vm, "Gui.Obrazek: %d is not a picture from Gfx.LoadImage", a[0].as.i); return vbool(0); }
    return vbool(gui->image(id, a[1].as.f));
}
static Value n_obok(VM* vm, Value* a) { (void)a; if (ready(vm, "Obok")) gui->sameLine(); return vnone(); }
static Value n_linia(VM* vm, Value* a) { (void)a; if (ready(vm, "Linia")) gui->separator(); return vnone(); }
/* asked from Update too (the game decides whether a touch is its own), so no OnGui check */
static Value n_zajmuje(VM* vm, Value* a) { (void)vm; (void)a; return vbool(gui && gui->wantsTouch()); }

static const NativeDef gui_natives[] = {
    {"Gui", "Okno", 1, {S}, B, n_okno},
    {"Gui", "Okno", 5, {S, F, F, F, F}, B, n_okno5},
    {"Gui", "Pasek", 2, {S, F}, B, n_pasek},
    {"Gui", "Szuflada", 2, {S, F}, B, n_szuflada},
    {"Gui", "Koniec", 0, {0}, VD, n_koniec},
    {"Gui", "Napis", 1, {S}, VD, n_napis},
    {"Gui", "Przycisk", 1, {S}, B, n_przycisk},
    {"Gui", "Przycisk", 2, {S, F}, B, n_przycisk2},
    {"Gui", "Suwak", 4, {S, I, I, I}, I, n_suwaki},
    {"Gui", "Suwak", 4, {S, F, F, F}, F, n_suwakf},
    {"Gui", "Zaznacz", 2, {S, B}, B, n_zaznacz},
    {"Gui", "Tekst", 2, {S, S}, S, n_tekst},
    {"Gui", "Lista", 3, {S, I, SA}, I, n_lista},
    {"Gui", "Obrazek", 2, {I, F}, B, n_obrazek},
    {"Gui", "Obok", 0, {0}, VD, n_obok},
    {"Gui", "Linia", 0, {0}, VD, n_linia},
    {"Gui", "ZajmujeDotyk", 0, {0}, B, n_zajmuje},
};

void lib_register_gui(void) { MS_REGISTER(gui_natives); }
