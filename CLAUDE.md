# MiniSharpNX – instrukcja dla Claude

Użytkownik pisze po polsku; odpowiadaj po polsku.

## Na start każdej sesji
1. Przeczytaj [PLAN.md](PLAN.md) – jedyne źródło prawdy o stanie prac. Weź **jeden** punkt z „Następny krok”.
2. Na koniec: testy PC (`tools\test.ps1`) i build Switcha (`tools\nx_build.ps1`) przechodzą → odhacz punkt w PLAN.md,
   1–3 zdania do [docs/DEVLOG.md](docs/DEVLOG.md), commit kluczowych zmian i od razu `git push`
   na `origin` = https://github.com/MariuszOnik/minisharpNX.git. Actions przy każdym pushu robią testy PC; `.nro` i
   wydanie `build-<nr>` tylko z `[release]` w opisie commita (gdy użytkownik chce nowe `.nro`) albo „Run workflow”;
   w trakcie pracy testy wybiórczo: `tools\test.ps1 'paths|bajty'`, przed commitem pełny przebieg; po pushu sprawdź, czy przeszło (bez `gh`: `curl -s https://api.github.com/repos/MariuszOnik/minisharpNX/actions/runs?per_page=1`).

## Czym jest ten projekt
MiniSharp (język podobny do C#: kompilator + VM w C) przeniesiony na Nintendo Switch (devkitPro, libnx).
Baza: MiniSharp2 (`D:\Programowanie\minisharp2`, commit `50d20ec`) – rdzeń warstwowy (`lang/ lib/ app/ modules/`).
Kolejność: najpierw język, potem edytor; GUI edytora – Dear ImGui (decyzja 2026-12-07, PLAN.md).

## Gdzie co leży
| Co | Gdzie |
|---|---|
| MiniSharp2 (baza, tylko do odczytu) | `D:\Programowanie\minisharp2` |
| MiniSharp v1 (źródło Audio, File, grafu Bolt, przykładów) | `D:\Programowanie\minisharp` |
| Emulator | `D:\Programowanie\Yuzu Early\Windows-Yuzu-EA-4176\yuzu-windows-msvc-early-access\yuzu-cmd.exe`; karta SD: `%APPDATA%\yuzu\sdmc` |
| devkitPro | `C:\devkitPro` (devkitA64, libnx, `switch-sdl2` + mesa od 2026-12-08: `C:\devkitPro\msys2\usr\bin\pacman.exe -S switch-sdl2`) |

## Budowanie (Windows)
- **PC (testy):** `powershell -ExecutionPolicy Bypass -File tools\test.ps1` (gcc z `C:\msys64\mingw64\bin`, log `build\test.log`).
  Uruchamiaj z narzędzia PowerShell, nie z Git Bash (mieszanie msys z Git i z MSYS2 raz zawiesiło testy).
  Każdy program ma limit 30 s; `build\test_progress.txt` = co uruchamiano (ostatnia linia = gdzie utknęło);
  rzeczywisty wynik nieudanego testu w `build\fail\<nazwa>.txt`.
- **Porównanie z prawdziwym C#** (.NET 10 SDK zainstalowany 2026-12-08, `C:\Program Files\dotnet`):
  `tools\net_compare.ps1 <plik.cs | folder projektu>` – ten sam program w .NET i w MiniSharpie, kod 0 = identyczne
  (kultura niezmienna, UTF-8, bez ImplicitUsings; dokłada `global using System/Collections.Generic/Linq`, bo MiniSharp
  zna je bez `using`). `tools\net_survey.ps1` = wszystkie `tests/*.cs`, podsumowanie w `build\net\survey.txt`.
  Nowy test języka: najpierw sprawdź go w .NET, wtedy `expected/` to wynik z .NET, nie nasz.
- **Studio na PC** (edytor jak na Switchu: `gui/studio.cpp`, Dear ImGui + SDL2 z msys64 `mingw-w64-x86_64-SDL2`):
  `tools\studio.ps1` (buduje `build\studio.exe` przez `make studio` i uruchamia; folder programów `build\studio_home`),
  `-NoRun` = tylko build. Biblioteki w `gui/third_party/` (README.txt: wersje), czcionka `gui/fonts/` (`.incbin`).
  Wygląd sprawdzaj zrzutem okna: PowerShell `Drawing.Bitmap` + `CopyFromScreen` (FindWindow z `[NullString]::Value`,
  najpierw `SetProcessDPIAware`, inaczej zrzut jest ucięty). `studio.exe` potrzebuje `C:\msys64\mingw64\bin` w PATH (SDL2.dll).
  Zmienna `MS_STUDIO_SCREEN` = start od ekranu: `api`, `words`, `help`, `keys`, `menu`, `pad` (ekran przycisków); `apicheck` = bez okna wypisuje
  klasy Spisu API bez opisu (kod 2) – nowa klasa w bibliotece dostaje opis w `DESC` w `gui/studio_api.cpp`.
  `MS_STUDIO_TYPE` = tekst (`\n` = nowa linia) wpisany na starcie na końcu linii 6 otwartego `main.cs`, np. `\nConsole.Wr`
  do zrzutu listy podpowiedzi. Strzałki do testu wysyłaj przez `keybd_event` z flagą EXTENDED (SendKeys `{DOWN}` dochodzi jako numeryczne 2).
- **Switch:** `powershell -ExecutionPolicy Bypass -File tools\nx_build.ps1` → `build\MiniSharpNX.nro` (log `build\nx.log`).
- **Testy w emulatorze:** `sh tools/nx_tests.sh prepare <sd>` (sd = `C:/Users/.../AppData/Roaming/yuzu/sdmc`),
  `yuzu-cmd.exe build\MiniSharpNX.nro` (plik `auto` = testy od razu i wyjście, ok. 1 min), `sh tools/nx_tests.sh compare <sd>`.
- **Prawdziwa konsola – FTP:** ftpd na Switchu pod `192.168.1.22:5000` (listing podaje pełne ścieżki).
  `sh tools/nx_ftp.sh push` = `.nro` do `/switch/` + testy z plikiem `auto`; użytkownik zamyka ftpd i uruchamia
  MiniSharpNX (albo Homebrew Menu → Y i `tools\nx_link.ps1`); potem ftpd i `sh tools/nx_ftp.sh pull` = wyniki + log + porównanie.
- **Układ karty:** `sdmc:/minisharpnx/` = programy `*.cs` i projekty (foldery), `lib/<Nazwa>/` = wspólne biblioteki
  (`using Nazwa;`), `gry/` = paczki gier `<Nazwa>.zip` ze Studia PC i rozpakowane `gry/<Nazwa>/` (odtwarzacz
  `gui/player.cpp` – ekran startowy `.nro` od PLAN-STUDIO kroku 2; „−” = stare Studio), `tests/` (testy, plik `auto`), `log.txt`.
- **Konsola przez Wi-Fi:** `tools\nx_link.ps1 [adres]` (nxlink -s; na Switchu Homebrew Menu → Y) – wyjście na żywo na PC.
  Log hosta zawsze też w `sdmc:/minisharpnx/log.txt` (w yuzu: `%APPDATA%\yuzu\sdmc\minisharpnx\log.txt`).
  Bash: `C:\msys64\usr\bin\bash.exe -lc "cd /d/Programowanie/minisharpNx && ..."`.

## Pułapki (z MiniSharp2)
- Pliki `.cs` **bez BOM** (PowerShell `Set-Content -Encoding utf8` dodaje BOM).
- **Nie zmieniaj plików przez PowerShell `Get-Content`** – czyta UTF-8 bez BOM jako ANSI i psuje polskie znaki
  (tak raz zepsuł PLAN.md). Zmiany w tekście: narzędzie Edit albo Python z `encoding='utf-8', newline=''`.
- W PowerShellu `cmd` to skrypt z devkitPro (`c:\devkitPro\msys2\usr\bin\cmd`), nie Windows – pisz `cmd.exe`.
- Zmiany w C z `\n`, `\\` rób narzędziem Edit, nie Pythonem z heredoku w Bash (heredoc zjada `\\n`).
- `tests/run_tests.sh` ma w awk dosłowny znak CR – edytuj narzędziem Edit.
- Wyniki testów zapisuj do plików, w czacie tylko podsumowanie.
