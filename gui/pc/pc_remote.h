/* MiniSharpNX Studio PC - konsola Switcha na żywo (zakładka „Konsola Switch”): Studio samo łączy się z odtwarzaczem
 * na konsoli (gui/player_net, port 5100) i pokazuje wyjście gry i log; błąd „plik.cs line N” – klik otwiera w VS Code.
 * Graj / Stop na konsoli idą tą samą drogą (pc_export: „▶ Graj na konsoli”). */
#ifndef MS_PC_REMOTE_H
#define MS_PC_REMOTE_H
#include <string>

void pc_remote_init();
void pc_remote_shutdown();
void pc_remote_set_ip(const std::string& ip);          /* adres konsoli (z okna eksportu) */
void pc_remote_set_project(const std::string& dir);    /* do klikania błędów */
bool pc_remote_connected();
bool pc_remote_take_news();                            /* przyszedł tekst (zakładka może się pokazać) */
void pc_remote_tab();                                  /* treść zakładki */
void pc_remote_clear();
#endif
