/* MiniSharpNX Studio - Help: the chapters of sdk/docs (NN-name.md) in a panel. The small Markdown of the docs
 * (sdk/docs/README.md): # title, ## section, paragraphs, "- " lists, `code`, **bold**, ```cs programs (with a button
 * "Wyprobuj" that opens a copy in the editor), ```wynik / ```wejscie / ```text blocks, "> **Dla zaawansowanych:**". */
#ifndef MS_HELP_H
#define MS_HELP_H

#include <string>
#include <functional>

/* dir: the folder of the chapters (PC: sdk/docs, Switch: romfs:/); tryIt gets the text of a ```cs example */
void help_ui(const std::string& dir, const std::function<void(const std::string&)>& tryIt);
void help_rescan();

#endif
