/* MiniSharpNX Studio - Gui for programs (lib/gui.h) on Dear ImGui: the windows a program opens in its OnGui() lie
 * over the game picture. Sized for a finger: large buttons from the font size, scrolling with a finger, a bar on
 * the right and a drawer at the bottom. On the Switch a text field opens the system keyboard. */
#ifndef MS_STUDIO_GUI_H
#define MS_STUDIO_GUI_H

/* once: lib_set_gui; askText = the system keyboard (Switch) or NULL (the PC: typing into the field) */
void gui_init(int (*askText)(const char* header, char* out, int cap));
void gui_shutdown(void);
/* around the program's OnGui (inside an ImGui frame): where the game lies on the window (game_render's x, y, s);
   gui_frame_end closes the windows the program left open (an error, a missing Gui.Koniec) */
void gui_frame_begin(float ox, float oy, float s, float topRight);   /* topRight: the right bar starts this far down (Stop) */
void gui_frame_end(void);
/* 1 = the touch now down began on a Gui window: the game does not get it (Input.Touching...); call it every frame */
int gui_touch_blocked(void);

#endif
