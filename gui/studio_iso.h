/* MiniSharpNX Studio - the editor of isometric sprites' sorting boxes (Menu -> "Sprajty iso").
 * Made for the console's small screen: the sprite fills the screen, a narrow strip on the right has big buttons.
 * The box's outline over the sprite with handles to drag (anchor, size x / y / z, bottom); the seen pixels outside
 * the box are red (there the sorting cannot know the order: flicker). "Dopasuj" computes the anchor Y, the height
 * and, if needed, a longer base so that the whole picture is in the box. Komorki / Liczby / Podglad take the
 * sprite's place when chosen. Each picture may have a Skala (the game draws it that much bigger).
 * Reads and writes iso.json in the folder of the pictures (format: Help, chapter 32). The projection is the one of
 * module Iso (iso_sort.c), so what is seen here is what the sorting sees. */
#ifndef MS_STUDIO_ISO_H
#define MS_STUDIO_ISO_H

#include <string>

struct SDL_Renderer;

void iso_editor_init(SDL_Renderer* ren);
/* folder: where to start (the folder of the open file); appDir: where the other folders with pictures are looked for */
void iso_editor_open(const std::string& folder, const std::string& appDir);
/* the screen in the current ImGui window; askText = the system keyboard (Switch) or NULL; returns false = closed */
bool iso_editor_ui(int (*askText)(const char* header, char* out, int cap));
/* the D-pad on this screen: left / right = the previous / next cell */
void iso_editor_pad(int dx, int dy);

#endif
