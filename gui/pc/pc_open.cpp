/* MiniSharpNX Studio PC - plik w zewnętrznym programie (pc_open.h). */
#include "pc_open.h"
#include "pc_files.h"
#include <SDL.h>
#include <cstdlib>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

using namespace pcf;
namespace {
std::string win_path(std::string p) {
#ifdef _WIN32
    for (auto& c : p) if (c == '/') c = '\\';
#endif
    return p;
}
std::string find_vscode() {
    if (const char* e = getenv("MS_STUDIO_EDYTOR")) return e;        /* własny edytor (pełna ścieżka do .exe) */
    const char* la = getenv("LOCALAPPDATA");
    const char* pf = getenv("ProgramFiles");
    std::string c[] = { la ? std::string(la) + "/Programs/Microsoft VS Code/Code.exe" : "",
                        pf ? std::string(pf) + "/Microsoft VS Code/Code.exe" : "" };
    for (auto& p : c) if (!p.empty() && is_file(p)) return p;
    return "";
}
}

bool pc_open_code(const std::string& file, const std::string& folder, std::string* how, int line) {
#ifdef _WIN32
    std::string code = find_vscode();
    if (!code.empty()) {
        /* "Code.exe" "folder" -g "plik": okno z projektem, plik otwarty (drugi raz – to samo okno) */
        std::string cmd = "\"" + win_path(code) + "\" \"" + win_path(folder) + "\" -g \"" + win_path(file) + (line > 0 ? ":" + std::to_string(line) : "") + "\"";
        STARTUPINFOA si{}; si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            *how = "VS Code";
            return true;
        }
    }
    if ((INT_PTR)ShellExecuteA(nullptr, "open", win_path(file).c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32) { *how = "domyślnym programie Windows"; return true; }
    if ((INT_PTR)ShellExecuteA(nullptr, "open", "notepad.exe", ("\"" + win_path(file) + "\"").c_str(), nullptr, SW_SHOWNORMAL) > 32) { *how = "Notatniku"; return true; }
    return false;
#else
    (void)folder;
    *how = "domyślnym programie";
    return SDL_OpenURL(("file://" + file).c_str()) == 0;
#endif
}
