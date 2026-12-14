/* MiniSharpNX - the first Nintendo Switch host (libnx text console), like the first 3DS build of MiniSharp2:
 *   menu     the programs and projects of sdmc:/minisharpnx (app/files.c: a .cs file = a program, a folder with .cs
 *            files = a project, all its files compiled together; lib/<Name> = shared libraries found by 'using Name;')
 *   Up/Down  choose, L/R a page; A run it: Console output on the screen and in the log, Console.ReadLine asks with the
 *            system keyboard (swkbd); Y read the card again (after copying files by FTP)
 *   On the first start main.cs, the project example/ and the library lib/Score are made.
 *   X        the tests from sdmc:/minisharpnx/tests/ (the .cs files there and in errors/, the folders in projects/),
 *            each result to tests/out/<name>.txt (stdout and errors together, like 2>&1 on the PC);
 *            tools/nx_tests.sh compares them with tests/expected/ on the PC
 *   +        quit
 * Log: sdmc:/minisharpnx/log.txt gets the Console output and errors of every run (appended, flushed at once, moved to
 * log.old.txt past 512 KB). Started with 'nxlink -s MiniSharpNX.nro' the same text also goes live to the PC (stderr).
 * + and - held together = the Stop button: a running loop stops with "stopped by the user".
 * If sdmc:/minisharpnx/tests/auto exists, the tests run at start, the file is removed and the app quits (emulator runs).
 * Graphics (Gfx) are not drawn yet: a game's Update/Draw run without a screen until + is pressed. The screen layer comes
 * with the GUI decision (PLAN.md, stage N2). */
#include <switch.h>
#include "ms.h"
#include "lib.h"
#include "modules.h"
#include "project.h"
#include "gfx.h"
#include "files.h"
#include "studio.h"
#include "player.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <arpa/inet.h>     /* struct in_addr of __nxlink_host */

#define APP_DIR   "sdmc:/minisharpnx"
#define MAIN_CS   APP_DIR "/main.cs"
#define LOG_FILE  APP_DIR "/log.txt"
#define TESTS_DIR APP_DIR "/tests"
#define OUT_DIR   TESTS_DIR "/out"

#ifndef BUILD_ID
#define BUILD_ID "?"
#endif

static PadState g_pad;
static FILE* g_out;            /* where Console output and errors go besides the screen (log or a test's result file) */
static int g_screen = 1;       /* 0 while running tests: only the file */
static int g_tests;
static FILE* g_in;             /* answers for Console.ReadLine while running the tests (tests/input/<name>.txt) */

/* the game's clock: 60 frames per second, like the PC host, so WaitForSeconds matches */
static double g_ms;
static int frame_millis(void) { return (int)g_ms; }
static u64 g_boot;
static int real_millis(void) { return (int)(armTicksToNs(armGetSystemTick() - g_boot) / 1000000); }

static int stop_pressed(void) {
    padUpdate(&g_pad);
    u64 h = padGetButtons(&g_pad);
    return (h & HidNpadButton_Plus) && (h & HidNpadButton_Minus);
}

static FILE* g_log;            /* sdmc:/minisharpnx/log.txt, appended for the whole session, flushed after each write */
static int g_nxlink;           /* started by 'nxlink -s': a copy of everything goes to the PC through stderr */

static void log_write(const char* s) {
    if (g_log) { fputs(s, g_log); fflush(g_log); }      /* flushed: a crash loses nothing */
    if (g_nxlink) fputs(s, stderr);
}

static void out_write(const char* s) {
    if (g_screen) { fputs(s, stdout); consoleUpdate(NULL); log_write(s); }
    if (g_out) fputs(s, g_out);
}

/* the log of the previous sessions is kept until it is bigger than LOG_MAX, then moved to log.old.txt */
#define LOG_MAX (512 * 1024)
static void log_open(void) {
    struct stat st;
    if (!stat(LOG_FILE, &st) && st.st_size > LOG_MAX) { remove(APP_DIR "/log.old.txt"); rename(LOG_FILE, APP_DIR "/log.old.txt"); }
    g_log = fopen(LOG_FILE, "a");
    /* sockets only while nxlink is connected: left open at exit they crash the system's bsdsocket module (2162-0002) */
    if (__nxlink_host.s_addr && R_SUCCEEDED(socketInitializeDefault())) {
        g_nxlink = nxlinkConnectToHost(false, true) >= 0;
        if (!g_nxlink) socketExit();
    }
    char head[160];
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    snprintf(head, sizeof head, "\n===== MiniSharpNX %s, start %04d-%02d-%02d %02d:%02d:%02d%s =====\n", BUILD_ID,
             t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec,
             g_nxlink ? " (nxlink)" : __nxlink_host.s_addr ? " (nxlink: no connection to the PC - firewall?)" : "");
    log_write(head);
}
static void log_close(void) {
    log_write("===== exit =====\n");
    if (g_log) { fclose(g_log); g_log = NULL; }
    if (g_nxlink) { fflush(stderr); socketExit(); g_nxlink = 0; }
}

static char* read_file(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char* s = (char*)malloc(n + 1);
    if (!s || fread(s, 1, n, f) != (size_t)n) { fclose(f); free(s); return NULL; }
    s[n] = 0; fclose(f);
    return s;
}

/* Console.ReadLine of a program run by the user: the system keyboard; NULL = cancelled (end of input) */
static int ask_swkbd(char* out, size_t cap) {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return 0;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, "Console.ReadLine");
    Result rc = swkbdShow(&kbd, out, cap);
    swkbdClose(&kbd);
    return R_SUCCEEDED(rc);
}

/* Studio (gui/studio.cpp): a line from the system keyboard, starting with what out holds */
static int ask_text(const char* header, char* out, int cap) {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return 0;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, header);
    if (out[0]) swkbdConfigSetInitialText(&kbd, out);
    char buf[1024];
    Result rc = swkbdShow(&kbd, buf, sizeof buf);
    swkbdClose(&kbd);
    if (R_FAILED(rc)) return 0;
    snprintf(out, cap, "%s", buf);
    return 1;
}
static int quit_requested(void) { return !appletMainLoop(); }

/* vm_call; Console.ReadLine reads g_in (tests) or asks with the system keyboard */
static int call(VM* vm, int func) {
    int r = vm_call(vm, func);
    while (r == MS_WAIT_INPUT) {
        char line[1024];
        if (g_screen) {
            if (ask_swkbd(line, sizeof line)) { out_write(line); out_write("\n"); r = vm_resume_input(vm, line); }
            else r = vm_resume_input(vm, NULL);
        } else if (g_in && fgets(line, sizeof line, g_in)) {
            line[strcspn(line, "\r\n")] = 0;
            r = vm_resume_input(vm, line);
        } else r = vm_resume_input(vm, NULL);       /* a test without answers: like stdin from /dev/null */
    }
    return r;
}

static void run_fail(const char* fmt, const char* a) {
    char msg[400];
    snprintf(msg, sizeof msg, fmt, a);
    out_write(msg);
    out_write("\n");
}

/* frames > 0: a fixed number of frames (tests); frames < 0: until + (a program run by the user) */
static void run(const char* path, int isProject, int frames) {
    char err[300];
    Project proj;
    memset(&proj, 0, sizeof proj);
    char* src;
    if (isProject) {
        if (!project_load(path, &proj, err, sizeof err)) { run_fail("%s", err); return; }
        src = proj.src; proj.src = NULL;
    } else {
        src = read_file(path);
        if (!src) { run_fail("cannot read %s", path); return; }
    }
    Program* p = ms_compile(src, err, sizeof err);
    free(src);
    if (!p) {
        project_map_error(&proj, err, sizeof err);
        run_fail("compile error: %s", err);
        project_free(&proj);
        return;
    }
    int si = ms_entry(p, MS_ENTRY_STATIC_INIT), mi = ms_entry(p, MS_ENTRY_MAIN);
    int up = ms_hook(p, "Update"), dr = ms_hook(p, "Draw");
    if (mi < 0 && up < 0 && dr < 0) {
        run_fail("%s", "compile error: line 1: no entry point: add 'static void Main()', 'Update()' or 'Draw()'");
        ms_free_program(p); project_free(&proj);
        return;
    }
    g_ms = 0;
    lib_gfx_reset();                            /* no screen yet (lib_set_gfx(NULL)): Gfx draws nothing */
    {                                           /* File.ReadAllBytes("x.bin"): in the project or next to the .cs file */
        char dir[512];
        snprintf(dir, sizeof dir, "%s", path);
        char* slash = isProject ? NULL : strrchr(dir, '/');
        if (slash) *slash = 0;
        lib_set_dir(dir);
    }
    VM* vm = vm_new(p);
    int ok = si < 0 || call(vm, si);
    if (ok && mi >= 0) ok = call(vm, mi);
    if (ok && (up >= 0 || dr >= 0)) {
        if (frames < 0) out_write("(the program runs without a screen for now; + = stop)\n");
        for (int f = 0; (frames < 0 || f < frames) && ok; f++) {
            if (frames < 0) {
                if (!appletMainLoop()) break;
                padUpdate(&g_pad);
                if (padGetButtonsDown(&g_pad) & HidNpadButton_Plus) break;
                consoleUpdate(NULL);            /* waits for the next frame */
            }
            g_ms += 1000.0 / 60;
            lib_input_frame(0, 0, 0, 0);
            ok = up < 0 || call(vm, up);
            if (ok) ok = vm_tick_coroutines(vm);
            lib_time_frame(1.0f / 60);
            int every = 60 / lib_draw_rate();
            if (ok && dr >= 0 && f % every == every - 1) { lib_draw_begin(); ok = call(vm, dr); }
        }
    }
    if (!ok && !ms_vm_quit_requested(vm)) {
        snprintf(err, sizeof err, "%s", ms_vm_error(vm));
        project_map_error(&proj, err, sizeof err);
        run_fail("runtime error: %s", err);
    }
    vm_free(vm);
    ms_free_program(p);
    project_free(&proj);
}

/* "--frames N" for this test from tests/opcje.txt (copied next to the tests), else 60 like the PC host */
static int test_frames(const char* name) {
    int frames = 60;
    FILE* f = fopen(TESTS_DIR "/opcje.txt", "r");
    if (!f) return frames;
    char line[200];
    size_t nl = strlen(name);
    while (fgets(line, sizeof line, f)) {
        const char* a;
        if (strncmp(line, name, nl) || line[nl] != ' ') continue;
        if ((a = strstr(line, "--frames "))) frames = atoi(a + 9);
    }
    fclose(f);
    return frames;
}

static int ends_with(const char* s, const char* end) {
    size_t a = strlen(s), b = strlen(end);
    return a >= b && !strcmp(s + a - b, end);
}

/* runs every .cs in dir (or every subfolder as a project); results go to OUT_DIR/<prefix><name>.txt */
static int run_dir(const char* dir, const char* prefix, int projects) {
    DIR* d = opendir(dir);
    if (!d) return 0;
    int n = 0;
    struct dirent* e;
    while ((e = readdir(d))) {
        char path[300], name[128], outp[300], inp[300];
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(path, &st)) continue;
        int isDir = S_ISDIR(st.st_mode);
        if (projects ? !isDir : (isDir || !ends_with(e->d_name, ".cs"))) continue;
        snprintf(name, sizeof name, "%s", e->d_name);
        if (!projects) name[strlen(name) - 3] = 0;
        snprintf(outp, sizeof outp, OUT_DIR "/%s%s.txt", prefix, name);
        printf("\x1b[6;1H\x1b[2K test %d: %.60s", ++g_tests, name);
        consoleUpdate(NULL);
        g_out = fopen(outp, "w");
        snprintf(inp, sizeof inp, TESTS_DIR "/input/%s.txt", name);
        g_in = projects ? NULL : fopen(inp, "r");
        run(path, projects, test_frames(name));
        if (g_out) { fclose(g_out); g_out = NULL; }
        if (g_in) { fclose(g_in); g_in = NULL; }
        n++;
    }
    closedir(d);
    char msg[200];
    snprintf(msg, sizeof msg, "tests in %s: %d run\n", dir, n);
    log_write(msg);
    return n;
}

static char g_culture[9];                   /* the console's language (CultureInfo.CurrentCulture of programs) */

static int run_tests(void) {
    mkdir(OUT_DIR, 0777);
    ms_set_system_culture("");              /* the tests expect the invariant culture, as on the PC (MS_CULTURE=invariant) */
    g_screen = 0;
    g_tests = 0;
    consoleClear();
    printf("Running the tests from " TESTS_DIR "\n(the results are compared on the PC: tools/nx_tests.sh)\n");
    consoleUpdate(NULL);
    int n = run_dir(TESTS_DIR, "", 0);
    n += run_dir(TESTS_DIR "/errors", "error_", 0);
    n += run_dir(TESTS_DIR "/projects", "", 1);
    ms_set_system_culture(g_culture);
    g_screen = 1;
    return n;
}

static void ensure_main(void) {
    FILE* f = fopen(MAIN_CS, "r");
    if (f) { fclose(f); return; }
    f = fopen(MAIN_CS, "w");
    if (!f) return;
    fputs("class Program\n{\n    static void Main()\n    {\n        Console.WriteLine(\"Hello from MiniSharpNX!\");\n"
          "        for (int i = 1; i <= 5; i++)\n            Console.WriteLine(i + \" * \" + i + \" = \" + i * i);\n    }\n}\n", f);
    fclose(f);
}

/* the example project and shared library, made once (when lib/ is missing) */
static void write_new(const char* path, const char* text) {
    FILE* f = fopen(path, "r");
    if (f) { fclose(f); return; }
    if ((f = fopen(path, "w"))) { fputs(text, f); fclose(f); }
}
static void ensure_example(void) {
    struct stat st;
    if (!stat(APP_DIR "/lib", &st)) return;
    mkdir(APP_DIR "/lib", 0777);
    mkdir(APP_DIR "/lib/Score", 0777);
    write_new(APP_DIR "/lib/Score/Score.cs",
        "// A shared library: every project gets it with 'using Score;' (the folder lib/Score next to the projects).\n"
        "namespace Score\n{\n    static class Points\n    {\n"
        "        public static int ForHit(int damage) { return damage * 10; }\n    }\n}\n");
    mkdir(APP_DIR "/example", 0777);
    write_new(APP_DIR "/example/Program.cs",
        "// A project is a folder: all its .cs files are compiled together (Player is in Player.cs).\n"
        "using System;\nusing Score;\n\nclass Program\n{\n    static void Main()\n    {\n"
        "        Player p = new Player(\"Ada\");\n        p.Hit(3);\n        p.Hit(5);\n"
        "        Console.WriteLine(p.name + \" has \" + p.score + \" points\");\n    }\n}\n");
    write_new(APP_DIR "/example/Player.cs",
        "using Score;\n\nclass Player\n{\n    public string name;\n    public int score;\n"
        "    public Player(string name) { this.name = name; }\n"
        "    public void Hit(int damage) { score += Points.ForHit(damage); }\n}\n");
}

/* examples built into the .nro (sdk/examples, .incbin like Studio's font; EX_DIR: the Makefile gives the path from the
   build folder): each written once into its own folder when that folder is missing, so a deleted example comes back
   but an edited one stays */
#define STR_(x) #x
#define STR(x) STR_(x)
#define EX_FILE(sym, file) \
    __asm__(".section .rodata\n.global " #sym "\n.balign 16\n" #sym ":\n.incbin \"" STR(EX_DIR) "/" file "\"\n" \
            ".global " #sym "_end\n" #sym "_end:\n.byte 0\n.text\n"); \
    extern const char sym[], sym##_end[];
EX_FILE(ex_iso, "IsoMiasto/Program.cs")
EX_FILE(ex_isog, "IsoMiastoGrafika/Program.cs")
EX_FILE(ex_isog_png, "IsoMiastoGrafika/miasto.png")
EX_FILE(ex_isog_lic, "IsoMiastoGrafika/Licencja-Kenney.txt")
EX_FILE(ex_isog_json, "IsoMiastoGrafika/iso.json")
EX_FILE(ex_obrys, "IsoObrys/Program.cs")
EX_FILE(ex_snd, "Dzwieki/Program.cs")
EX_FILE(ex_loch, "Loch/Program.cs")
EX_FILE(ex_ms, "MiastoSkrypty/Program.cs")
EX_FILE(ex_ms_skr, "MiastoSkrypty/Skrypty.cs")
EX_FILE(ex_ms_png, "MiastoSkrypty/miasto.png")
EX_FILE(ex_ms_json, "MiastoSkrypty/iso.json")
EX_FILE(ex_ms_lic, "MiastoSkrypty/Licencja-Kenney.txt")
EX_FILE(ex_isomapa, "lib/IsoMapa/IsoMapa.cs")
static const struct { const char* folder; const char* name; const char* data; const char* end; } EXAMPLES[] = {
    { "IsoMiasto", "Program.cs", ex_iso, ex_iso_end },
    { "IsoMiastoGrafika", "Program.cs", ex_isog, ex_isog_end },
    { "IsoMiastoGrafika", "miasto.png", ex_isog_png, ex_isog_png_end },
    { "IsoMiastoGrafika", "Licencja-Kenney.txt", ex_isog_lic, ex_isog_lic_end },
    { "IsoMiastoGrafika", "iso.json", ex_isog_json, ex_isog_json_end },
    { "IsoObrys", "Program.cs", ex_obrys, ex_obrys_end },
    { "Dzwieki", "Program.cs", ex_snd, ex_snd_end },
    { "Loch", "Program.cs", ex_loch, ex_loch_end },
    { "MiastoSkrypty", "Program.cs", ex_ms, ex_ms_end },
    { "MiastoSkrypty", "Skrypty.cs", ex_ms_skr, ex_ms_skr_end },
    { "MiastoSkrypty", "miasto.png", ex_ms_png, ex_ms_png_end },
    { "MiastoSkrypty", "iso.json", ex_ms_json, ex_ms_json_end },
    { "MiastoSkrypty", "Licencja-Kenney.txt", ex_ms_lic, ex_ms_lic_end },
    { "lib/IsoMapa", "IsoMapa.cs", ex_isomapa, ex_isomapa_end },      /* using IsoMapa; (biblioteka map) */
};
static void ensure_builtin_examples(void) {
    struct stat st;
    char dir[256], path[512];
    const char* fresh = "";             /* the folder made in this run: its files are written */
    mkdir(APP_DIR "/lib", 0777);        /* shared libraries (lib/IsoMapa): their parent first */
    for (size_t i = 0; i < sizeof EXAMPLES / sizeof EXAMPLES[0]; i++) {
        snprintf(dir, sizeof dir, APP_DIR "/%s", EXAMPLES[i].folder);
        if (strcmp(fresh, EXAMPLES[i].folder)) {
            if (!stat(dir, &st)) continue;
            mkdir(dir, 0777);
            fresh = EXAMPLES[i].folder;
        }
        snprintf(path, sizeof path, "%s/%s", dir, EXAMPLES[i].name);
        FILE* f = fopen(path, "wb");
        if (f) { fwrite(EXAMPLES[i].data, 1, (size_t)(EXAMPLES[i].end - EXAMPLES[i].data), f); fclose(f); }
    }
}

/* the menu: the list of app/files.c (projects first, then programs) with the chosen one marked */
#define MENU_ROWS 30
static Files* g_files;
static int g_sel, g_top;

/* the full path of entry i ("Game/" -> APP_DIR/Game); returns 1 for a project */
static int entry_path(int i, char* path, size_t cap) {
    const char* nm = files_name(g_files, i);
    int isProj = nm[0] && nm[strlen(nm) - 1] == '/';
    snprintf(path, cap, APP_DIR "/%.*s", (int)strlen(nm) - isProj, nm);
    return isProj;
}

static void menu(const char* status) {
    files_scan(g_files);
    int n = files_count(g_files);
    if (g_sel >= n) g_sel = n ? n - 1 : 0;
    if (g_sel < 0) g_sel = 0;
    if (g_sel < g_top) g_top = g_sel;
    if (g_sel >= g_top + MENU_ROWS) g_top = g_sel - MENU_ROWS + 1;
    consoleClear();
    printf("MiniSharpNX  (" BUILD_ID ")   " APP_DIR "\n\n");
    printf("  Up/Down choose   A run   Y read the card again   X tests   + quit\n");
    printf("  (+ and - held = Stop a running program)\n\n");
    if (!n) printf("  (no programs: put a .cs file or a project folder in " APP_DIR ")\n");
    for (int i = g_top; i < n && i < g_top + MENU_ROWS; i++) {
        char path[320];
        int isProj = entry_path(i, path, sizeof path);
        int ncs = isProj ? project_count_cs(path) : 0;
        printf(i == g_sel ? "\x1b[7m > %-40s\x1b[0m" : "   %-40s", files_name(g_files, i));
        if (isProj) {
            if (ncs) printf("  project, %d file%s", ncs, ncs == 1 ? "" : "s");
            else printf("  (no .cs files)");
        }
        printf("\n");
    }
    if (g_top + MENU_ROWS < n) printf("   ... %d more\n", n - g_top - MENU_ROWS);
    if (status && *status) printf("\n%s\n", status);
    consoleUpdate(NULL);
}

/* runs the chosen program or project, then waits for A/B/+ */
static void run_chosen(void) {
    if (g_sel >= files_count(g_files)) return;
    char path[320], line[400];
    int isProj = entry_path(g_sel, path, sizeof path);
    consoleClear();
    snprintf(line, sizeof line, "--- run %s%s ---\n", path, isProj ? " (project)" : "");
    log_write(line);
    run(path, isProj, -1);
    log_write("--- end ---\n");
    printf("\n(A = back to the menu)\n");
    consoleUpdate(NULL);
    while (appletMainLoop()) {
        padUpdate(&g_pad);
        if (padGetButtonsDown(&g_pad) & (HidNpadButton_A | HidNpadButton_B | HidNpadButton_Plus)) break;
        consoleUpdate(NULL);
    }
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    g_boot = armGetSystemTick();
    mkdir(APP_DIR, 0777);
    log_open();
    ensure_main();
    ensure_example();
    ensure_builtin_examples();

    ms_set_clock(frame_millis);
    lib_set_real_clock(real_millis);
    ms_set_interrupt(stop_pressed);
    {   /* CultureInfo.CurrentCulture = the console's language ("en-US", "de", "ja"...; the Switch has no Polish) */
        u64 code = 0; char name[9] = "";
        if (R_SUCCEEDED(setInitialize())) {
            if (R_SUCCEEDED(setGetSystemLanguage(&code))) memcpy(name, &code, 8);
            setExit();
        }
        ms_set_system_culture(name);
        memcpy(g_culture, name, sizeof g_culture);
        char line[40]; snprintf(line, sizeof line, "culture: '%s'\n", name); log_write(line);
    }
    lib_register_all();
    modules_register_all();
    lib_set_output(out_write);
    ms_register_hook("Update");
    ms_register_hook("Draw");
    ms_register_hook("OnGui");

    FILE* autof = fopen(TESTS_DIR "/auto", "r");
    if (!autof) {                                   /* Studio: the editor (SDL2 + Dear ImGui); the text menu if it fails */
        StudioConfig cfg;
        memset(&cfg, 0, sizeof cfg);
        cfg.appDir = APP_DIR;
        cfg.log = log_write;
        cfg.fullscreen = 1;
        cfg.docsDir = "romfs:/";          /* sdk/docs, built into the .nro (Makefile: --romfsdir) */
        romfsInit();
        cfg.stopPressed = stop_pressed;
        cfg.quitRequested = quit_requested;
        cfg.askText = ask_text;
        /* PLAN-STUDIO krok 2: na konsoli odtwarzacz gier (gui/player.cpp); „−” w nim = stare Studio */
        log_write("gracz: start\n");
        int rc = player_run(&cfg);
        if (rc == PLAYER_OLD_STUDIO) {
            log_write("studio: start\n");
            rc = studio_run(&cfg);
        }
        if (rc == 0) { log_close(); return 0; }
        log_write("studio: SDL failed, the text menu instead\n");
        lib_set_output(out_write);
    }
    consoleInit(NULL);
    if (autof) {                                    /* the emulator runs: the tests at once, then quit */
        fclose(autof);
        remove(TESTS_DIR "/auto");
        run_tests();
        log_close();
        consoleExit(NULL);
        return 0;
    }

    g_files = files_new(APP_DIR);
    char status[200] = "";
    menu(status);
    while (appletMainLoop()) {
        padUpdate(&g_pad);
        u64 down = padGetButtonsDown(&g_pad);
        if (down & HidNpadButton_Plus) break;
        int move = ((down & (HidNpadButton_Down | HidNpadButton_StickLDown)) ? 1 : 0)
                 - ((down & (HidNpadButton_Up | HidNpadButton_StickLUp)) ? 1 : 0)
                 + ((down & HidNpadButton_R) ? MENU_ROWS : 0) - ((down & HidNpadButton_L) ? MENU_ROWS : 0);
        if (move) {
            g_sel += move;
            menu(status);
        } else if (down & HidNpadButton_A) {
            run_chosen();
            status[0] = 0;
            menu(status);
        } else if (down & HidNpadButton_Y) {
            snprintf(status, sizeof status, "the card was read again");
            menu(status);
        } else if (down & HidNpadButton_X) {
            int n = run_tests();
            if (n) snprintf(status, sizeof status, "%d tests run, results in " OUT_DIR, n);
            else snprintf(status, sizeof status, "no tests in " TESTS_DIR " (sh tools/nx_tests.sh prepare <sd>)");
            menu(status);
        }
        consoleUpdate(NULL);
    }
    files_free(g_files);
    log_close();
    consoleExit(NULL);
    return 0;
}
