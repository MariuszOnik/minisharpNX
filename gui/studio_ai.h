/* MiniSharpNX Studio - the AI assistant (Menu -> "Asystent AI"): a chat with an OpenAI model about MiniSharp.
 * The model gets a description of the language (the cheat sheets of sdk/docs and the list of built-in classes), the
 * question and, if wanted, the open file. Code in an answer is compiled at once (one automatic fix when it does not
 * compile) and has buttons: insert at the cursor, replace the file, copy, save as. "Napraw blad" sends the code and the
 * console's last lines. The key: one line in <appDir>/openai.key (never in the .nro or the repo, never shown).
 * The request runs in its own thread (http.cpp), so the screen keeps working; Stop cancels it. */
#ifndef MS_STUDIO_AI_H
#define MS_STUDIO_AI_H

#include <string>
#include <functional>

struct AiHost {
    std::string appDir, docsDir;
    std::function<std::string()> key;                           /* the key, "" = none */
    std::function<std::string()> code, fileName, consoleTail;    /* the open file, its name, the console's end */
    std::function<void(const std::string&)> insert, replaceAll;   /* into the editor (undo keeps working) */
    std::function<bool(const std::string& src, std::string& err)> compile;
    std::function<void(const std::string& path)> opened;          /* a new file was saved: show it in the editor */
    std::function<std::string()> model;                           /* from studio.cfg */
    std::function<void(const std::string&)> setModel;
    std::function<std::string()> folder;                          /* where pictures go: the open file's folder */
    std::function<void()> refresh;                                /* a new file appeared: the file list again */
    std::function<void()> keyboard;                               /* show / hide the Studio's on-screen keyboard */
    std::function<bool()> keyboardShown;
};

/* the Studio's on-screen keyboard typing on this screen: into the question (or the file name while saving) */
enum { AI_KEY_TEXT, AI_KEY_BACKSPACE, AI_KEY_ENTER };
void ai_type(int kind, const char* text);
void ai_demo();             /* a sample question and answer without the network (MS_STUDIO_AI_DEMO, for screenshots) */

void ai_init(const AiHost& host);
void ai_fix_error();        /* asks about the open file and the error in the console (opens the screen) */
/* the screen in the current ImGui window; askText = the system keyboard (Switch) or NULL; returns false = closed */
bool ai_ui(int (*askText)(const char* header, char* out, int cap));
void ai_shutdown();         /* stops a request still running (before the app quits) */
/* MS_STUDIO_SCREEN=aitest: one question without a window, the answer on stdout; 0 = a program that compiles came */
int ai_test(const std::string& question);
int ai_image_test(const std::string& prompt);     /* MS_STUDIO_SCREEN=imgtest: one picture; 0 = saved */

#endif
