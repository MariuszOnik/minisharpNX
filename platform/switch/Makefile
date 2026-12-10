#---------------------------------------------------------------------------------
# MiniSharpNX for Nintendo Switch (devkitPro / devkitA64 + libnx). Called from the top Makefile: `make switch`
# -> build/MiniSharpNX.nro. Needs DEVKITPRO (Windows: see CLAUDE.md).
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

TOPDIR ?= $(abspath $(CURDIR)/../..)
include $(DEVKITPRO)/libnx/switch_rules

TARGET   := MiniSharpNX
# the core layers + this platform (file names must be unique across the folders: the objects go into one directory)
MODDIRS  := modules $(patsubst $(TOPDIR)/%/,%,$(wildcard $(TOPDIR)/modules/*/))
SOURCES  := lang lib graph app $(MODDIRS) platform/switch gui gui/third_party/imgui gui/third_party/imgui/backends gui/third_party/textedit
BUILD    := build/objnx

GIT_ID     ?= $(shell git -C $(TOPDIR) rev-parse --short HEAD 2>/dev/null)$(shell git -C $(TOPDIR) diff --quiet HEAD -- 2>/dev/null || echo +)
BUILD_TIME ?= $(shell date +"%Y-%m-%d %H:%M")
export GIT_ID BUILD_TIME
# BUILD_NUM: the number of the GitHub Actions run (make switch BUILD_NUM=57), empty for a local build
BUILD_ID   := $(if $(BUILD_NUM),build $(BUILD_NUM) / )$(GIT_ID), $(BUILD_TIME)
APP_TITLE  := MiniSharpNX$(if $(BUILD_NUM), nr $(BUILD_NUM))
APP_AUTHOR := MariuszOnik
APP_VERSION := $(if $(BUILD_NUM),$(BUILD_NUM)-)$(GIT_ID)

ARCH     := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS   := -g -Wall -O2 -ffunction-sections $(ARCH)
CFLAGS   += $(INCLUDE) -D__SWITCH__ -DBUILD_ID='"$(BUILD_ID)"'
# Studio (gui/, C++): Dear ImGui over SDL2; the font is built in with .incbin (path from the build folder)
CXXFLAGS := $(CFLAGS) -std=gnu++17 -DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS -Wno-sign-compare -Wno-parentheses -Wno-unused-variable -Wno-maybe-uninitialized -Wno-format-truncation -DEX_DIR=../../sdk/examples -DFONT_FILE=../../gui/fonts/JetBrainsMono-Regular.ttf
CFLAGS   += -std=gnu11 -DEX_DIR=../../sdk/examples
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS     := -lcurl -lz -lSDL2 -lEGL -lglapi -ldrm_nouveau -lstdc++ -lnx -lm
LIBDIRS  := $(PORTLIBS) $(LIBNX)

ifneq ($(notdir $(BUILD)),$(notdir $(CURDIR)))

export OUTPUT   := $(TOPDIR)/build/$(TARGET)
export VPATH    := $(foreach dir,$(SOURCES),$(TOPDIR)/$(dir))
export DEPSDIR  := $(TOPDIR)/$(BUILD)

CFILES          := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(TOPDIR)/$(dir)/*.c)))
CPPFILES        := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(TOPDIR)/$(dir)/*.cpp)))
export LD       := $(CXX)
export OFILES   := $(CFILES:.c=.o) $(CPPFILES:.cpp=.o)
export INCLUDE  := $(foreach dir,$(SOURCES),-I$(TOPDIR)/$(dir)) \
                   $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(PORTLIBS)/include/SDL2
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export APP_TITLE APP_AUTHOR APP_VERSION
export NROFLAGS += --nacp=$(OUTPUT).nacp --romfsdir=$(TOPDIR)/sdk/docs
ifneq ($(wildcard $(TOPDIR)/platform/switch/icon.jpg),)
export NROFLAGS += --icon=$(TOPDIR)/platform/switch/icon.jpg
else
export NROFLAGS += --icon=$(LIBNX)/default_icon.jpg
endif

.PHONY: all clean

all:
	@mkdir -p $(TOPDIR)/$(BUILD)
	@rm -f $(OUTPUT).nacp $(TOPDIR)/$(BUILD)/main_switch.o
	@$(MAKE) --no-print-directory -C $(TOPDIR)/$(BUILD) -f $(TOPDIR)/platform/switch/Makefile TOPDIR=$(TOPDIR)

clean:
	@rm -fr $(TOPDIR)/$(BUILD) $(OUTPUT).nro $(OUTPUT).nacp $(OUTPUT).elf

else

$(OUTPUT).nro : $(OUTPUT).elf $(OUTPUT).nacp
$(OUTPUT).elf : $(OFILES)

-include $(DEPSDIR)/*.d

endif
