/* MiniSharpNX - paczki ze Studia PC prosto do odtwarzacza przez Wi-Fi (bez ftpd): odtwarzacz słucha na porcie
 * PN_PORT, Studio się łączy. Jedno połączenie = jedno polecenie, linia tekstu i ewentualnie bajty:
 *   "MSNX PING\n"                    -> "OK <opis>\n"
 *   "MSNX GET <Nazwa>\n"             -> "OK <rozmiar>\n" + gry/<Nazwa>/pliki.txt   albo "NO\n" (gry jeszcze nie ma)
 *   "MSNX PUT <Nazwa> <rozmiar>\n" + bajty -> zapis gry/<Nazwa>.zip (najpierw .part) -> "OK\n" albo "ERR <powód>\n"
 *   "MSNX PLAY <Nazwa>\n" / "MSNX STOP\n" -> "OK\n"; odtwarzacz uruchamia / zatrzymuje grę (pn_take_command)
 *   "MSNX LOG\n"                     -> połączenie zostaje: najpierw ostatnie ~32 KB, potem na żywo wyjście gry i log
 * Ten sam kod na Switchu (BSD sockety libnx) i na PC (winsock). */
#ifndef MS_PLAYER_NET_H
#define MS_PLAYER_NET_H

#include <string>

#define PN_PORT 5100

/* ---- odtwarzacz (serwer w osobnym wątku) ---- */
bool pn_start(const std::string& gryDir);      /* false = nie słucha (zajęty port, brak sieci) */
void pn_stop();                                 /* zamyka gniazda i czeka na wątek (przed wyjściem z programu!) */
std::string pn_address();                       /* "192.168.1.22:5100" ("" = nie słucha) */
bool pn_receiving(std::string* name, float* progress);
bool pn_poll(std::string* msg, bool* err);      /* true = coś przyszło (odśwież listę), msg do pokazania */
void pn_log(const char* s);                     /* tekst dla Studia (Konsola Switch): wyjście gry i log odtwarzacza */
bool pn_take_command(std::string* play, bool* stop);   /* polecenie ze Studia: play = nazwa gry albo stop */

/* ---- Studio (klient) ---- */
bool pn_ping(const std::string& ip, int timeoutMs);
/* spis gry z konsoli; false + *missing = gry tam nie ma; false bez missing = błąd sieci (why) */
bool pn_get_manifest(const std::string& ip, const std::string& name, std::string& out, bool* missing, std::string* why);
bool pn_put(const std::string& ip, const std::string& name, const std::string& zipPath, volatile float* progress, std::string* why);
bool pn_play(const std::string& ip, const std::string& name, std::string* why);
bool pn_stop_game(const std::string& ip, std::string* why);
/* czyta log konsoli na żywo (blokuje do rozłączenia albo *stop); onText z tego wątku (s = NULL: właśnie połączono);
 * false = nie połączył */
bool pn_log_stream(const std::string& ip, volatile bool* stop, void (*onText)(const char* s, size_t n, void* u), void* u);

#endif
