/* MiniSharpNX Studio on the PC (Windows / Linux): the same editor as on the Switch (gui/studio.cpp), in a window.
 *   studio [folder]     programs and projects of the folder (default: build/studio_home, made with a main.cs)
 * The program's output also goes to this console (stdout). Built with `make studio` -> build/studio(.exe). */
#include "ms.h"
#include "lib.h"
#include "modules.h"
#include "studio.h"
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
    const char* dir = argc > 1 ? argv[1] : "build/studio_home";
    MKDIR("build");
    MKDIR(dir);
    char mainPath[512];
    snprintf(mainPath, sizeof mainPath, "%s/main.cs", dir);
    FILE* f = fopen(mainPath, "rb");
    if (f) fclose(f);
    else if ((f = fopen(mainPath, "wb"))) {
        fputs("using System;\n\nclass Program\n{\n    static void Main()\n    {\n        Console.WriteLine(\"Czesc z MiniSharpNX Studio!\");\n"
              "        Console.Write(\"Jak masz na imie? \");\n        string imie = Console.ReadLine();\n"
              "        Console.WriteLine($\"Milo mi, {imie}!\");\n    }\n}\n", f);
        fclose(f);
    }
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
    cfg.docsDir = "sdk/docs";
    return studio_run(&cfg);
}
