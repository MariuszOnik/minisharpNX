/* MiniSharpNX Studio - the asset browser (Menu -> "Zasoby").
 * Walks folders and the archives inside them (.bos / .zip of Fallout Tactics), shows pictures (.zar of FT, .png) big
 * on a checkerboard, a tap sets the picture's point (the cursor's tip; FT's gui/cursors.cfg gives it at once), and
 * "Eksportuj" writes the picture into a game project in the one neutral format the games read:
 *   <project>/zasoby/<the source folder's name>/<name>.png + <name>.json  ({"Zrodlo","W","H","Punkt":{"X","Y"}})
 * so a game never reads FT's formats itself and FT's pictures can later be swapped for own ones with the same names. */
#ifndef MS_STUDIO_ASSETS_H
#define MS_STUDIO_ASSETS_H

#include <string>

struct SDL_Renderer;

void assets_init(SDL_Renderer* ren);
/* appDir: the programs' folder (the start and where the projects are) */
void assets_open(const std::string& appDir);
/* the screen in the current ImGui window; returns false = closed */
bool assets_ui();
/* the D-pad on this screen: the previous / next picture of the folder */
void assets_pad(int dx, int dy);

#endif
