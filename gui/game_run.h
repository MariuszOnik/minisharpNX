/* MiniSharpNX - uruchamianie gry projektu (PLAN-STUDIO krok 2): wspólne dla Studia PC (gui/pc/studio_pc.cpp,
 * ▶ Graj) i odtwarzacza gier na konsoli (gui/player.cpp). Jak Run starego Studia: inicjalizacja statyczna, Main,
 * potem co klatkę Update / Draw (lib_frame_steps), OnGui nad obrazem gry. Obraz rysuje studio_game.cpp.
 * Wyjście programu (Console.Write) idzie przez lib_set_output hosta; host ustawia też ms_set_clock(gr_frame_millis)
 * i ms_set_interrupt (przycisk Stop). */
#ifndef MS_GAME_RUN_H
#define MS_GAME_RUN_H

#include <string>

struct ImDrawList;
struct ImFont;

struct GameRunHost {
    void (*out)(const char* s);         /* komunikaty uruchamiania i błędy (tam, gdzie wyjście programu) */
    void (*onWait)();                   /* Console.ReadLine czeka na linię (gr_send_input) */
    void (*onError)();                  /* błąd kompilacji / wykonania wypisany przez out */
};

void gr_init(const GameRunHost& host);
bool gr_play(const std::string& dir);   /* projekt z folderu dir; false = nie ruszył (błąd już wypisany) */
void gr_frame();                        /* raz na klatkę okna: kroki Update + Draw, gdy trzeba */
void gr_stop();                         /* zatrzymaj (bez komunikatu) */
bool gr_running();                      /* Main albo klatki */
bool gr_in_frames();                    /* gra ma Update/Draw/OnGui i chodzi */
bool gr_waiting();                      /* Console.ReadLine czeka */
void gr_send_input(const char* line);   /* linia dla Console.ReadLine; NULL = koniec wejścia */
const std::string& gr_load_times();     /* ostatnie gr_play: „projekt 5 ms, kompilacja 300 ms, Main 900 ms” */
const std::string& gr_status();         /* „gra działa”, „koniec gry”, „błąd…” */
int gr_frame_millis();                  /* zegar gry (60 klatek/s) dla ms_set_clock */

/* obraz gry w prostokącie p..p+sz (dopasowany 1280x720); po narysowaniu okien hosta gr_gui_after() woła OnGui */
void gr_new_frame();                    /* na początku klatki ImGui */
void gr_render(ImDrawList* dl, float x, float y, float w, float h, ImFont* font);
void gr_gui_after();

#endif
