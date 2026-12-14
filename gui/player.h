/* MiniSharpNX - odtwarzacz gier na konsoli (PLAN-STUDIO.md, krok 2; decyzja 3: na konsoli tylko odtwarzacz).
 * Lista gier z <appDir>/gry/: paczki <Nazwa>.zip ze Studia PC („Eksportuj grę”) i rozpakowane foldery <Nazwa>/.
 * „Graj” rozpakowuje paczkę do gry/<Nazwa>/ (pierwszy raz albo gdy paczka jest nowsza – pole "Data" w gra.json)
 * i uruchamia gry/<Nazwa>/projekt (biblioteki obok: gry/<Nazwa>/lib/<X>). „Usuń” kasuje paczkę i folder (z pytaniem).
 * Gra na cały ekran; + i − razem (PC: Esc) = Stop. Ten sam StudioConfig co stare Studio (gui/studio.h).
 * Test bez pada: plik <appDir>/gry/auto.txt = "<Nazwa> [klatek]" - rozpakuj, graj tyle klatek (domyślnie 600),
 * wpisz wynik do logu i wyjdź; "-studio" = od razu stare Studio (test drugiego SDL_Init). */
#ifndef MS_PLAYER_H
#define MS_PLAYER_H

#include "studio.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { PLAYER_QUIT = 0, PLAYER_SDL_FAILED = 1, PLAYER_OLD_STUDIO = 2 };
int player_run(const StudioConfig* cfg);

#ifdef __cplusplus
}
#endif

#endif
