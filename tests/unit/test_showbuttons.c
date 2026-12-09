/* Unit test: App.ShowButtons (lib/gfx.c) – a program can hide the host's Stop and console buttons drawn over its game
 * (lib_app_buttons_shown), show them again, and every new program (lib_gfx_reset) starts with them shown.
 * Prints "FAIL: ..." lines; exit code 0 = all passed. */
#include "ms.h"
#include "lib.h"
#include "gfx.h"
#include <stdio.h>

static int fails;
static void check(int cond, const char* what) { if (!cond) { fails++; printf("FAIL: %s\n", what); } }

static int run(const char* src) {
    char err[256];
    Program* p = ms_compile(src, err, sizeof err);
    if (!p) { printf("compile: %s\n", err); return 0; }
    VM* vm = vm_new(p);
    int ok = vm_call(vm, ms_entry(p, MS_ENTRY_MAIN));
    if (!ok) printf("run: %s\n", ms_vm_error(vm));
    vm_free(vm);
    ms_free_program(p);
    return ok;
}

int main(void) {
    lib_register_all();
    lib_gfx_reset();
    check(lib_app_buttons_shown() == 1, "a new program: the buttons are shown");
    check(run("class P { static void Main() { App.ShowButtons(false); } }"), "App.ShowButtons(false) runs");
    check(lib_app_buttons_shown() == 0, "App.ShowButtons(false) hides them");
    check(run("class P { static void Main() { App.ShowButtons(true); } }"), "App.ShowButtons(true) runs");
    check(lib_app_buttons_shown() == 1, "App.ShowButtons(true) shows them again");
    run("class P { static void Main() { App.ShowButtons(false); } }");
    lib_gfx_reset();
    check(lib_app_buttons_shown() == 1, "the next program starts with them shown");
    if (!fails) printf("showbuttons: ok\n");
    return fails ? 1 : 0;
}
