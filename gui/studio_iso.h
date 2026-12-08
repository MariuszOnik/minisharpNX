/* MiniSharpNX Studio - the editor of isometric sprites' sorting boxes (Menu -> "Sprajty iso").
 * The same job as the example program IsoObrys, with a finger and a mouse instead of the pad: the box's outline over
 * the sprite with handles to drag (anchor, move, size x / y / z, bottom), number fields (drag, - / +, typing) and a
 * 3 x 3 preview. Reads and writes iso.json in the folder of the pictures (format: Help, chapter 32). The projection is
 * the one of module Iso (iso_sort.c), so what is seen here is what the sorting sees. */
#ifndef MS_STUDIO_ISO_H
#define MS_STUDIO_ISO_H

#include <string>

struct SDL_Renderer;

void iso_editor_init(SDL_Renderer* ren);
/* folder: where to start (the folder of the open file); appDir: where the other folders with pictures are looked for */
void iso_editor_open(const std::string& folder, const std::string& appDir);
/* the screen in the current ImGui window; askText = the system keyboard (Switch) or NULL; returns false = closed */
bool iso_editor_ui(int (*askText)(const char* header, char* out, int cap));

#endif
