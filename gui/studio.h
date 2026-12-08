/* MiniSharpNX Studio - the code editor on the console and the PC: Dear ImGui over SDL2 (SDL_Renderer).
 * Programs and projects from the app folder, an editor with C# colours, Run / Stop, the program's output and
 * Console.ReadLine in a panel. The host (platform/switch, platform/pc_studio) registers the library, sets the
 * clocks and calls studio_run; everything else (window, input, fonts) is here. */
#ifndef MS_STUDIO_H
#define MS_STUDIO_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char* appDir;                 /* programs (*.cs) and projects (folders), e.g. sdmc:/minisharpnx */
    void (*log)(const char* s);         /* a copy of the program's output and of errors (log file), or NULL */
    const char* docsDir;                /* the Help chapters (sdk/docs; Switch: romfs:/ in the .nro) */
    int fullscreen;                     /* 1 on the Switch (1280x720), 0 = a window on the PC */
    int (*stopPressed)(void);           /* the Stop buttons held while a long Main runs (Switch: + and -), or NULL */
    int (*quitRequested)(void);         /* the system asks the app to close (Switch: appletMainLoop() == 0), or NULL */
    /* a line of text from the system keyboard (Switch: swkbd): 1 = typed into out, 0 = cancelled; NULL = none */
    int (*askText)(const char* header, char* out, int cap);
} StudioConfig;

/* runs until the user quits (Switch: + in the Studio menu, PC: closing the window); 0 = ok, 1 = SDL failed */
int studio_run(const StudioConfig* cfg);

#ifdef __cplusplus
}
#endif

#endif
