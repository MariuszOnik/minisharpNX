# MiniSharpNX – budowanie na PC (testy) i na Switcha.
#   make test    buduje build/minisharp i testy jednostkowe (tests/unit/*.c), uruchamia tests/run_tests.sh
#   make         samo budowanie (bez hosta platform/pc: tylko kompilacja warstw do build/obj)
#   make clean   usuwa build/
# Na Windows uruchamiaj przez tools/test.ps1 (ustawia PATH do msys64).
#   make switch  build/MiniSharpNX.nro (devkitPro: devkitA64 + libnx, platform/switch/Makefile); Windows: tools/nx_build.ps1

ifeq ($(origin CC),default)
CC := gcc
endif
CFLAGS ?= -O2 -g -Wall -Wextra -std=c99 -D_DEFAULT_SOURCE
BUILD  := build

# Katalog tymczasowy w build/: gcc z msys64 uruchomiony spoza MSYS nie widzi domyślnego TMP i pada na C:\windows\.
TMPDIR := $(CURDIR)/$(BUILD)/tmp
export TMP := $(TMPDIR)
export TEMP := $(TMPDIR)
export TMPDIR

ifeq ($(OS),Windows_NT)
EXE := .exe
NET_LIBS := -lws2_32       # gui/player_net.cpp (paczki przez Wi-Fi)
endif
BIN := $(BUILD)/minisharp$(EXE)

# Warstwy, które wchodzą do binarki testowej (kolejne dochodzą w etapach 1–3).
# moduły: modules/ (lista) i każdy modules/<nazwa>/ – nowy folder wchodzi do buildu sam
MODDIRS := modules $(patsubst %/,%,$(wildcard modules/*/))
SRCDIRS := lang lib graph app $(MODDIRS) platform/pc
SRC     := $(strip $(foreach d,$(SRCDIRS),$(wildcard $(d)/*.c)))
HDR     := $(strip $(foreach d,$(SRCDIRS),$(wildcard $(d)/*.h)))
INC     := $(foreach d,$(SRCDIRS),-I$(d))

OBJ     := $(SRC:%.c=$(BUILD)/obj/%.o)
# Binarkę testową linkujemy, gdy jest host PC z main() (etap 3); wcześniej tylko kompilujemy warstwy.
HOST    := $(wildcard platform/pc/*.c)

# Testy jednostkowe w C: każdy tests/unit/X.c to osobny program linkowany z warstwami bez hosta (bez main z platform/pc).
CORE_OBJ := $(filter-out $(BUILD)/obj/platform/%,$(OBJ))
UNIT_SRC := $(wildcard tests/unit/*.c)
UNIT_BIN := $(UNIT_SRC:tests/unit/%.c=$(BUILD)/unit/%$(EXE))

.PHONY: all test clean switch studio studio_pc player

# Nintendo Switch (devkitPro): build/MiniSharpNX.nro; Makefile of the platform in platform/switch.
switch: | $(TMPDIR)
	@$(MAKE) --no-print-directory -C platform/switch TOPDIR=$(CURDIR)

all: $(if $(HOST),$(BIN),$(if $(SRC),$(OBJ),nothing))

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) -lm

$(BUILD)/obj/%.o: %.c $(HDR) | $(TMPDIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -c -o $@ $<

$(BUILD)/unit/%$(EXE): tests/unit/%.c $(CORE_OBJ) $(HDR) | $(TMPDIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -o $@ $< $(CORE_OBJ) -lm

$(TMPDIR):
	@mkdir -p $@

# MiniSharpNX Studio na PC (edytor jak na Switchu: Dear ImGui + SDL2): make studio -> build/studio(.exe)
# SDL2 z msys64 (pacman -S mingw-w64-x86_64-SDL2) albo z systemu (Linux: libsdl2-dev).
CXX      := g++
SDL_CFLAGS ?= $(shell sdl2-config --cflags)
SDL_LIBS   ?= -lSDL2
GUI_INC  := -Igui -Igui/third_party/imgui -Igui/third_party/imgui/backends -Igui/third_party/textedit
GUI_CPP  := $(wildcard gui/*.cpp) $(wildcard gui/third_party/imgui/*.cpp) gui/third_party/imgui/backends/imgui_impl_sdl2.cpp \
            gui/third_party/imgui/backends/imgui_impl_sdlrenderer2.cpp $(wildcard gui/third_party/textedit/*.cpp)
GUI_OBJ  := $(GUI_CPP:%.cpp=$(BUILD)/obj/%.o) $(BUILD)/obj/platform/pc_studio/main_studio.o
CXXFLAGS ?= -O2 -g -std=c++17
STUDIO   := $(BUILD)/studio$(EXE)

studio: $(STUDIO)

$(STUDIO): $(GUI_OBJ) $(CORE_OBJ)
	$(CXX) -o $@ $(GUI_OBJ) $(CORE_OBJ) $(SDL_LIBS) -lcurl -lz -lm $(NET_LIBS)

$(BUILD)/obj/gui/%.o: gui/%.cpp $(wildcard gui/*.h) gui/third_party/textedit/TextEditor.h | $(TMPDIR)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(GUI_INC) $(INC) $(SDL_CFLAGS) -DEX_DIR=sdk/examples -DFONT_FILE=gui/fonts/JetBrainsMono-Regular.ttf -c -o $@ $<

# the game "Graj" is built into the map editor (.incbin): rebuild it when the game's code changes
$(BUILD)/obj/gui/studio_map.o: $(wildcard sdk/examples/GrajMapa/*.cs) sdk/examples/SprajtyFT/czytnik/FtSprite.cs

# Nowe Studio PC (PLAN-STUDIO.md): make studio_pc -> build/studio_pc(.exe); te same moduly gui/ co stare Studio,
# bez gui/studio.cpp i jego main (wlasny main w gui/pc/studio_pc.cpp)
STUDIO_PC := $(BUILD)/studio_pc$(EXE)
PC_OBJ    := $(filter-out $(BUILD)/obj/gui/studio.o $(BUILD)/obj/platform/pc_studio/main_studio.o,$(GUI_OBJ)) \
             $(patsubst %.cpp,$(BUILD)/obj/%.o,$(wildcard gui/pc/*.cpp))

studio_pc: $(STUDIO_PC)

$(STUDIO_PC): $(PC_OBJ) $(CORE_OBJ)
	$(CXX) -o $@ $(PC_OBJ) $(CORE_OBJ) $(SDL_LIBS) -lcurl -lz -lm $(NET_LIBS)

$(BUILD)/obj/gui/pc/%.o: gui/pc/%.cpp $(wildcard gui/*.h) $(wildcard gui/pc/*.h) | $(TMPDIR)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(GUI_INC) $(INC) $(SDL_CFLAGS) -DFONT_FILE=gui/fonts/JetBrainsMono-Regular.ttf -c -o $@ $<

$(BUILD)/obj/platform/pc_studio/main_studio.o: platform/pc_studio/main_studio.c gui/studio.h $(HDR) | $(TMPDIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -Igui -c -o $@ $<

# Odtwarzacz gier (PLAN-STUDIO.md krok 2, na konsoli zamiast Studia): make player -> build/player(.exe), ten sam
# gui/player.cpp co w .nro; do zrzutów i testów paczek na PC (folder build/player_home jak sdmc:/minisharpnx)
PLAYER    := $(BUILD)/player$(EXE)
PLAYER_OBJ := $(filter-out $(BUILD)/obj/gui/studio.o $(BUILD)/obj/platform/pc_studio/main_studio.o,$(GUI_OBJ)) \
             $(BUILD)/obj/platform/pc_player/main_player.o

player: $(PLAYER)
studio_pc: $(PLAYER)      # Studio PC uruchamia go („Testuj paczkę na PC”)

$(PLAYER): $(PLAYER_OBJ) $(CORE_OBJ)
	$(CXX) -o $@ $(PLAYER_OBJ) $(CORE_OBJ) $(SDL_LIBS) -lcurl -lz -lm $(NET_LIBS)

$(BUILD)/obj/platform/pc_player/main_player.o: platform/pc_player/main_player.c gui/player.h gui/studio.h $(HDR) | $(TMPDIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -Igui -c -o $@ $<

nothing:
	@echo "Brak plikow .c w $(SRCDIRS) - nie ma czego budowac."

test: all $(UNIT_BIN)
	@BIN="$(BIN)" UNIT="$(UNIT_BIN)" sh tests/run_tests.sh

clean:
	rm -rf $(BUILD)
