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

/* ---- Studio PC (PLAN-STUDIO krok 3): the same editor in Unity-like panels; map_editor_init first ---- */
void map_pc_open(const std::string& mapDir, const std::string& appDir);  /* loads mapDir/mapa.json ("" = none) */
void map_pc_close();
bool map_pc_loaded();
std::string map_pc_dir();               /* the open scene's folder, "" = none */
bool map_pc_dirty();                    /* unsaved changes */
bool map_pc_save();                     /* false = not saved (map_pc_status says why) */
const std::string& map_pc_status();
void map_pc_scene(bool keys);           /* canvas + palette in the current window; keys: the editor's keyboard */
void map_pc_tools();                    /* the context toolbar (two rows) */
void map_pc_hierarchy();                /* the scene's objects: select, hide, find */
bool map_pc_inspector();                /* the tile in hand / the selected object; false = nothing selected */
void map_pc_scene_inspector();          /* the scene itself (start of the player, zones, events and variables) */
bool map_pc_take_select();              /* the selection changed in the scene or Hierarchy (once) */
bool map_pc_selected();                 /* something selected or in hand */
void map_pc_here_mode(bool on);         /* "Graj stąd": the next click in the scene picks the player's place */
bool map_pc_here_mode_on();
bool map_pc_take_play_here(float p[3]); /* the place was picked (click or the right-click menu): play from there */
/* writes the game's start.json (+ Skrypty.cs, uses.txt) for the open scene; here = the player's place or null */
bool map_pc_play_prepare(const float* here);

#endif
