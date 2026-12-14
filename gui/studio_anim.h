/* MiniSharpNX Studio - the animation editor (studio_anim.cpp): a file of the neutral format (<name>.json, PLAN.md
 * "STAN 2026-12-14"): the animations' steps on a time line, the time of each step, events pinned to a step (like Unity),
 * saved back into the same file. Opened from "Zasoby" (a .json on the list or "Edytuj animacje" by an exported sprite). */
#ifndef MS_STUDIO_ANIM_H
#define MS_STUDIO_ANIM_H

#include <string>
struct SDL_Renderer;

bool anim_edit_open(SDL_Renderer* ren, const std::string& path, std::string* why);
bool anim_edit_active();
/* draws the editor in the current window; false = closed (back to the list) */
bool anim_edit_ui();

#endif
