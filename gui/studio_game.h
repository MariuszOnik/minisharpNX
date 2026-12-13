/* MiniSharpNX Studio - the game screen: the GfxBackend (lib/gfx.h) of the Studio. A program's Draw records what it
 * draws (one list per Draw); Studio replays the list every frame through ImGui into the game rectangle (1280 x 720
 * logical pixels, scaled to fit the window), so a game at Gfx.FrameRate(30) keeps its picture between Draws.
 * Pictures (Gfx.LoadImage) are SDL textures. The pad and the PC keyboard give Input's buttons and sticks, a touch /
 * the mouse in the game rectangle gives Input.Touch. Sound: an SDL audio device plays lib_audio_mix (lib/audio.h). */
#ifndef MS_STUDIO_GAME_H
#define MS_STUDIO_GAME_H

#include <stdint.h>

struct SDL_Renderer;
struct ImDrawList;
struct ImFont;

void game_init(SDL_Renderer* ren);      /* once: lib_set_gfx with the game screen */
void game_shutdown(void);               /* the textures go */
void game_begin_draw(void);             /* before lib_draw_begin + Draw: a new list */
/* replays the last list into dl at x, y, scale s (the game's 1280 x 720 -> 1280*s x 720*s); font = for Gfx.Text */
void game_render(ImDrawList* dl, float x, float y, float s, ImFont* font);
void game_set_font(ImFont* font);       /* the font Gfx.TextWidth measures with (rebuilt fonts: call again) */
/* this frame's buttons (Btn.* bits) from the pad and the PC keyboard, also lib_input_sticks with the sticks (the
   arrows when no stick moves); touch: 1 and x, y in game pixels when the
   finger / the left mouse button is down inside the game rectangle given to the last game_render */
uint32_t game_buttons(void);
int game_touch(int* x, int* y);
/* the mouse over the game (Input.HasMouse / MouseX / MouseY), every frame */
void game_mouse();
/* a Gfx.LoadImage picture as an SDL texture (for Gui.Obrazek), NULL = no such picture */
void* game_texture(int id, int* w, int* h);
enum { GAME_W = 1280, GAME_H = 720 };

#endif
