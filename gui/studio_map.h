/* MiniSharpNX Studio - the map editor (Menu -> "Edytor mapy"), prototype E1 (PLAN.md).
 * Reads a folder with mapa.json + its catalog (iso.json + sheets), draws it with the sorting of module Iso
 * (iso_sort.c, the same as the game), as sprites, boxes or both. A layer of height = every `layerH` units from the
 * ground; layers above the chosen one are hidden, the ones below dimmed. A tap selects an object (its box), the D-pad
 * moves it along the iso axes by the chosen step (the sprite's size / 6 / 1); boxes may not intersect: a move stops
 * where the object touches another one. Undo, save (mapa.json.bak first). */
#ifndef MS_STUDIO_MAP_H
#define MS_STUDIO_MAP_H

#include <string>

struct SDL_Renderer;

void map_editor_init(SDL_Renderer* ren);
/* folder: a folder with mapa.json (or a folder to look in); appDir: where other maps are looked for */
void map_editor_open(const std::string& folder, const std::string& appDir);
/* the screen in the current ImGui window; returns false = closed; askText: the console's keyboard (null on the PC) */
bool map_editor_ui(int (*askText)(const char* header, char* out, int cap));
/* "Graj" was pressed (the map saved, GrajMapa/ written): the game's Program.cs for Studio to run, once */
bool map_editor_code_request(std::string* path);    /* "Edytuj kod" of a script: the file to open, once */
void map_editor_play();          /* the same as pressing "Graj" */
bool map_editor_play_request(std::string* program);
/* the D-pad: moves the selected object (or the cursor) along the map's axes */
void map_editor_pad(int dx, int dy);

#endif
