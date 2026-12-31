# MiniSharpNX Studio na Anbernic RG DS Plus (BananaOS)

Ten sam kod co na PC (`make studio`), skompilowany krzyżowo na Linuksa ARM64. Działa na dolnym, dotykowym ekranie
z GPU (SDL2 `kmsdrm`), 1024×768, 60 FPS.

| Plik | Do czego |
|---|---|
| `sysroot.sh` | raz, w WSL Ubuntu 24.04 jako root: nagłówki curl i zlib ARM64 w `/opt/rgds-sysroot` (po skrypcie SDL2 z RGBdsPlus) |
| `build.sh` | w WSL: `sh platform/rgds/build.sh studio` → `build/rgds/studio` (libcurl linkowane z konsoli: `CONSOLE_LIBCURL`) |
| `rgds.json`, `start.sh` | wgrywanie i start przez `rgds.py` (rgds-dev): `deploy`, `run`, `logs` |
| `tile.sh` | start z kafelka „MiniSharp Studio” w menu BananaOS (wpis `[minisharp]` w `/data/banana/systems.conf`) |

Zmienne środowiskowe Studia: `MS_STUDIO_SIZE=1024x768` (rozmiar okna), `MS_STUDIO_KONSOLA=1` (układ pod pad),
`MS_PAD_MAP` (mapowanie pada bez GUID – SDL2 widzi RetroGame Joypad pod innym GUID niż SDL3),
`MS_STUDIO_DEBUG=1` (zdarzenia pada i FPS w logu). Wysokie okno (np. 1024×1536) włącza układ na dwa ekrany
(`dual_ui`: kod na górze, przyciski i klawiatura na dole); na razie nieużywany, bo z GPU obraz idzie na jeden panel.
Programy na konsoli: `/data/dev/msnx-home`. Menu → Skala −/+ powiększa cały interfejs.
