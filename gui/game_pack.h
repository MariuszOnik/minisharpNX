/* MiniSharpNX - paczka gry .zip (PLAN-STUDIO krok 2): Studio PC ją pisze („Eksportuj grę”), odtwarzacz na konsoli
 * ją rozpakowuje (decyzja T2: do sdmc:/minisharpnx/gry/<Nazwa>/ przy pierwszym „Graj”).
 * W środku:  gra.json             {"Nazwa", "Wersja", "Data", "ScenaStartowa"}
 *            projekt/...          pliki projektu (Program.cs, skrypty, sceny, Zasoby projektu)
 *            lib/<X>/...          biblioteki spoza projektu z 'using X;' (projekt/../lib/X - tak szuka project_load)
 * Zwykły ZIP (deflate; PNG, WAV i inne już ściśnięte - bez kompresji), nazwy UTF-8. */
#ifndef MS_GAME_PACK_H
#define MS_GAME_PACK_H

#include <string>
#include <vector>

struct PackFile { std::string src, name; };   /* plik na dysku -> nazwa w paczce ("projekt/Program.cs") */

/* zapis paczki; progress (może być NULL) 0..1 z innego wątku; false = why */
bool pack_write(const std::string& zipPath, const std::vector<PackFile>& files, const std::string& graJson,
                std::string* why, volatile float* progress = nullptr);
/* jeden plik z paczki jako tekst (gra.json) */
bool pack_read_text(const std::string& zipPath, const std::string& name, std::string& out, std::string* why);
/* całość do folderu dest (zakładany); nfiles = ile plików */
bool pack_extract(const std::string& zipPath, const std::string& dest, std::string* why,
                  volatile float* progress = nullptr, int* nfiles = nullptr);
/* folder z całą zawartością (rozpakowana gra) */
bool pack_remove_dir(const std::string& dir);
/* pole tekstowe z prostego JSON-a ("Nazwa": "...") */
std::string pack_json_str(const std::string& json, const char* key);

#endif
