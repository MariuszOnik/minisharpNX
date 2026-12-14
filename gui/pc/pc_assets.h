/* MiniSharpNX Studio PC (PLAN-STUDIO.md, krok 1): Biblioteka i Zasoby projektu.
 * Biblioteka = <home>/Assets (tylko do odczytu; układa ją tools/biblioteka.ps1), Zasoby projektu = pliki projektu.
 * Przeglądarka: drzewo folderów + kafelki z miniaturami, typy zasobów (Obraz, Kafle, Sprajt animowany, Dźwięk, Skrypt,
 * Scena, Prefab, Model 3D), filtr typu i szukanie (w podfolderach). Zasób = plik główny + pliki towarzyszące
 * (arkusze PNG sprajta, <nazwa>_N.png, <nazwa>.3d.json, folder <nazwa>/, dźwięki z animacji).
 * „Dodaj do projektu” kopiuje zasób z Biblioteki do projektu i zapisuje pochodzenie i sumy plików
 * w <projekt>/biblioteka.json; „Przywróć z Biblioteki” (zawsze z pytaniem) nadpisuje kopię oryginałem. */
#ifndef MS_PC_ASSETS_H
#define MS_PC_ASSETS_H

#include <string>

struct SDL_Renderer;

void pc_assets_init(SDL_Renderer* ren, const std::string& home);
void pc_assets_shutdown();
/* otwarty projekt (folder); "" = brak */
void pc_assets_open_project(const std::string& projDir);
/* zakładki dolnego panelu */
void pc_assets_project_tab();
void pc_assets_library_tab();
/* true = w tej klatce kliknięto zasób (Inspektor ma pokazać pc_assets_inspector) */
bool pc_assets_take_click();
/* Inspektor zaznaczonego zasobu */
void pc_assets_inspector();

#endif
