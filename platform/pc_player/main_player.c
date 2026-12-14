/* MiniSharpNX - odtwarzacz gier na PC (gui/player.cpp), ten sam co na konsoli: do zrzutów i testów paczek bez Switcha.
 *   player [folder]     folder jak sdmc:/minisharpnx (domyślnie build/player_home); gry w <folder>/gry/
 * Budowanie: make player -> build/player(.exe). Zrzut: MS_PLAYER_SHOT=<plik.bmp> po MS_PLAYER_FRAMES klatkach. */
#include "ms.h"
#include "lib.h"
#include "modules.h"
#include "player.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif

static void log_out(const char* s) { fputs(s, stdout); fflush(stdout); }

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : "build/player_home";
    MKDIR("build");
    MKDIR(dir);
    ms_set_system_culture("");
    lib_register_all();
    modules_register_all();
    ms_register_hook("Update");
    ms_register_hook("Draw");
    ms_register_hook("OnGui");
    StudioConfig cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.appDir = dir;
    cfg.log = log_out;
    int r = player_run(&cfg);
    return r == PLAYER_SDL_FAILED ? 1 : 0;
}
