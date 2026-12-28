# Punitapi-chan for Nintendo 3DS
#   make                 build punitapi.3dsx (reads the game data from the SD card)
#   make ROM=dump.ic2    personal build with your own dump embedded (do not redistribute)
#   make send            build, then send it over Wi-Fi to a 3DS waiting in the Homebrew Launcher (press Y there)
#   make send IP=x.x.x.x the same, if the console is not found by itself
#   make host            desktop test harness
#   make test ROM=...    regression checks on the desktop
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CC      := $(DEVKITARM)/bin/arm-none-eabi-gcc
TOOLS   := $(DEVKITPRO)/tools/bin
CTRULIB := $(DEVKITPRO)/libctru
HOSTCC  ?= cc
NAME    := punitapi
B       := build

ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS  := -O3 -g -Wall -Wno-misleading-indentation -mword-relocations -ffunction-sections -fomit-frame-pointer $(ARCH) -D__3DS__ -I$(CTRULIB)/include
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections,-Map,$(B)/$(NAME).map -L$(CTRULIB)/lib
ifneq ($(PERF),)
CFLAGS  += -DPERF_ON=1   # performance display and SD log on from the start
endif
ifneq ($(SELFTEST),)
CFLAGS  += -DSELFTEST  # replays replay.bin from the SD folder and writes selftest.txt, see docs/PERFORMANCE.md
endif
CORE    := $(wildcard source/core/*.c)
SRC     := $(CORE) $(wildcard source/platform/*.c) source/main.c
OBJ     := $(SRC:source/%.c=$(B)/%.o)
HOSTOUT := build_host/host

.PHONY: all send host test clean
all: $(NAME).3dsx

ROMFS := --romfs=$(B)/romfs
$(B)/romfs/english.bin: data/english.bin
	@mkdir -p $(B)/romfs
	cp $< $@
UI      := sprites.t3x back.t3x front.t3x menu.t3x body.bcfnt title.bcfnt
CHERRY  := data/font/CherryBombOne-Regular.ttf
$(B)/romfs/sprites.t3x: data/ui/sprites.t3s $(wildcard data/ui/*.png)
	@mkdir -p $(B)/romfs
	$(TOOLS)/tex3ds -i $< -o $@
$(B)/romfs/%.t3x: data/ui/%.png
	@mkdir -p $(B)/romfs
	$(TOOLS)/tex3ds -f rgba8888 -z auto -o $@ $<
$(B)/romfs/body.bcfnt: PT := 12
$(B)/romfs/title.bcfnt: PT := 18
$(B)/romfs/%.bcfnt: $(CHERRY) data/font/chars.txt
	@mkdir -p $(B)/romfs
	$(TOOLS)/mkbcfnt -s $(PT) -w data/font/chars.txt -o $@ $< > /dev/null
art:                     # redraws data/ui (macOS)
	swift tools/ui/draw.swift data/ui
.PHONY: art
$(NAME).3dsx: $(B)/romfs/english.bin $(UI:%=$(B)/romfs/%)
ifneq ($(strip $(ROM)),)
$(B)/romfs/punitapi.ic2: FORCE
	@mkdir -p $(B)/romfs
	@cmp -s "$(ROM)" $@ || cp "$(ROM)" $@
$(NAME).3dsx: $(B)/romfs/punitapi.ic2
else
$(shell rm -f $(B)/romfs/punitapi.ic2) # a normal build never contains the dump of an earlier personal one
endif
# redraws data/english.bin from the translation in tools/english (macOS, in Cherry Bomb One)
FONT ?= $(CHERRY)
english:
	@[ -f "$(ROM)" ] || { echo "usage: make english ROM=DUMP.ic2 [FONT=CherryBombOne-Regular.ttf]"; exit 2; }
	@mkdir -p build_host data
	swift tools/english/glyphs.swift "$(FONT)" build_host/glyphs.bin
	python3 -I tools/english/english.py "$(ROM)" build_host/glyphs.bin data/english.bin build_host/english
.PHONY: english
.PHONY: FORCE
FORCE:

$(NAME).3dsx: $(B)/$(NAME).elf $(B)/$(NAME).smdh $(if $(ROM),,FORCE)
	$(TOOLS)/3dsxtool $< $@ --smdh=$(B)/$(NAME).smdh $(ROMFS)
$(B)/$(NAME).elf: $(OBJ)
	$(CC) $(LDFLAGS) $^ -lcitro2d -lcitro3d -lctru -lm -o $@
$(B)/$(NAME).smdh: icon.png
	@mkdir -p $(B)
	$(TOOLS)/smdhtool --create "Punitapi-chan" "Mazemaze Mix! Puni Tapi-chan, native runtime" "Shaky Rattle Team" $< $@
$(B)/%.o: source/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
-include $(OBJ:.o=.d)

send: all
	$(TOOLS)/3dslink $(if $(IP),-a $(IP)) -r 20 $(NAME).3dsx || { echo "Not sent. On the 3DS: open the Homebrew Launcher, press Y, and keep both on the same Wi-Fi. Or name it: make send IP=<address shown on the 3DS>"; exit 1; }

host: $(HOSTOUT)
$(HOSTOUT): $(CORE) source/core/gpl.h tools/host.c
	@mkdir -p build_host
	$(HOSTCC) -O2 -g -Wall -o $@ $(CORE) tools/host.c
build_host/navtest: $(CORE) source/core/gpl.h tools/navtest.c
	@mkdir -p build_host
	$(HOSTCC) -O2 -o $@ tools/navtest.c $(CORE) -lm
test: host build_host/navtest
	sh tools/test.sh "$(ROM)"
clean:
	rm -rf $(B) build_host $(NAME).3dsx
