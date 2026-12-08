/* MiniSharpNX Studio - Help: the chapters of sdk/docs (NN-name.md) in a panel. The small Markdown of the docs
 * (sdk/docs/README.md): # title, ## section, paragraphs, "- " lists, `code`, **bold**, ```cs programs (with a button
 * "Wyprobuj" that opens a copy in the editor), ```wynik / ```wejscie / ```text blocks, "> **Dla zaawansowanych:**".
 * Every list and text scrolls with a finger (touch.h). */
#ifndef MS_HELP_H
#define MS_HELP_H

#include <string>
#include <functional>

/* dir: the folder of the chapters (PC: sdk/docs, Switch: romfs:/); tryIt gets the text of a ```cs example */
void help_ui(const std::string& dir, const std::function<void(const std::string&)>& tryIt);
void help_rescan();
/* the tabs of the Help panel: chapters, the list of built-in classes and methods (studio_api.cpp), the keywords;
 * help_ui draws the tab bar and the chosen one */
void api_ui();
void keywords_ui();
void help_set_tab(int tab);     /* 0 chapters, 1 API, 2 keywords */
/* classes of the API list without a description (names: space separated); MS_STUDIO_SCREEN=apicheck prints them */
int api_missing(std::string* names);
/* the list of classes and members as plain text, one class a line (the AI assistant sends it to the model) */
std::string api_text();

#endif
