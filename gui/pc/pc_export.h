/* MiniSharpNX Studio PC (PLAN-STUDIO.md, krok 2): „Eksportuj grę” -> <home>/eksport/<Nazwa>.zip (gui/game_pack.h)
 * i wysłanie na konsolę przez FTP (sdmc:/minisharpnx/gry/<Nazwa>.zip; odtwarzacz rozpakowuje przy „Graj”).
 * Przed eksportem sprawdzenie: kompilacja, pliki paczki (tylko pliki projektu + biblioteki z 'using'), a jawnie jako
 * BRAK: czego gra szuka spoza projektu (ścieżki z ostatniego ▶ Graj tego projektu i napisy w kodzie z "../", "sdmc:",
 * "C:/") - zasada Mańka „bez cichych powiązań”: Studio pokazuje, decyduje użytkownik. */
#ifndef MS_PC_EXPORT_H
#define MS_PC_EXPORT_H

#include <string>

void pc_export_init(const std::string& home);
void pc_export_open(const std::string& projDir, const std::string& name);   /* okno + sprawdzenie */
void pc_export_window();                                                      /* co klatkę (rysuje, gdy otwarte) */
/* ▶ Graj projektu: od teraz zapisuje ścieżki plików spoza projektu (lib_set_path_watch) */
void pc_export_play_begin(const std::string& projDir);
/* „▶ Graj na konsoli”: sprawdzenie, paczka, wysyłka zmian, uruchomienie w odtwarzaczu (wszystko w tle) */
void pc_export_play_on_console(const std::string& projDir, const std::string& name);
std::string pc_export_status(bool* ok);       /* postęp / wynik ostatniego „Graj na konsoli” ("" = nic) */

#endif
