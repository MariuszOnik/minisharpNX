/* MiniSharpNX Studio PC - plik w zewnętrznym programie (do kroku 6 – edytora kodu w Studiu – skrypty jak w Unity:
 * w VS Code, jeśli jest, inaczej w programie, który Windows ma dla tego typu pliku). */
#ifndef MS_PC_OPEN_H
#define MS_PC_OPEN_H
#include <string>
/* skrypt w edytorze kodu; folder = projekt (VS Code otwiera go obok, z podpowiedziami plików); how = czym otwarto */
bool pc_open_code(const std::string& file, const std::string& folder, std::string* how, int line = 0);
#endif
