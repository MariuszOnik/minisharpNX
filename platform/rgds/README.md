# MiniSharpNX Studio na Anbernic RG DS Plus (BananaOS)

Ten sam kod co na PC (`make studio`), skompilowany krzyżowo na Linuksa ARM64. Działa na **obu ekranach z GPU**, 60 FPS:
jedno okno 1024×1536 (`offscreen` + `SDL_BANANA_PANELS=stack` + `SDL_RENDER_DRIVER=opengles2`), które łatka SDL2
BananaOS 0002 wyświetla na panelach bez kopiowania. Kod na górze, przyciski i klawiatura na dole (dotyk).
Bez wymuszonego GLES jest czarny ekran, z rendererem programowym 3,5 FPS. Okno offscreen nie dostaje fokusu, więc
potrzebne jest `SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1` – inaczej SDL odrzuca zdarzenia pada.

| Plik | Do czego |
|---|---|
| `sysroot.sh` | raz, w WSL Ubuntu 24.04 jako root: nagłówki curl i zlib ARM64 w `/opt/rgds-sysroot` (po skrypcie SDL2 z RGBdsPlus) |
| `build.sh` | w WSL: `sh platform/rgds/build.sh studio` → `build/rgds/studio` (libcurl linkowane z konsoli: `CONSOLE_LIBCURL`) |
| `rgds.json`, `start.sh` | wgrywanie i start przez `rgds.py` (rgds-dev): `deploy`, `run`, `logs` |
| `tile.sh` | start z kafelka „MiniSharp Studio” w menu BananaOS (wpis `[minisharp]` w `/data/banana/systems.conf`), dwa ekrany |
| `tile-jeden-ekran.sh` | zapas: jeden, dolny ekran (`kmsdrm`), 1024×768 |

Zmienne środowiskowe Studia: `MS_STUDIO_SIZE=1024x768` (rozmiar okna), `MS_STUDIO_KONSOLA=1` (układ pod pad),
`MS_PAD_MAP` (mapowanie pada bez GUID – SDL2 widzi RetroGame Joypad pod innym GUID niż SDL3),
`MS_STUDIO_DEBUG=1` (zdarzenia pada i FPS w logu). Wysokie okno (np. 1024×1536) włącza układ na dwa ekrany
(`dual_ui`: kod na górze, przyciski i klawiatura na dole).
Programy na konsoli: `/data/dev/msnx-home`. Menu → Skala −/+ powiększa cały interfejs.
