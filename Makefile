# Punitapi-chan for Nintendo 3DS
#   make                 build punitapi.3dsx (reads the game data from the SD card)
#   make ROM=dump.ic2    personal build with your own dump embedded (do not redistribute)
#   make send            build, then send it over Wi-Fi to a 3DS waiting in the Homebrew Launcher (press Y there)
#   make send IP=x.x.x.x the same, if the console is not found by itself
#   make cia             the version for the HOME Menu, needs makerom and bannertool (MAKEROM=, BANNERTOOL= name them)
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
ifneq ($(SELFTEST),)
CFLAGS  += -DSELFTEST  # replays replay.bin from the SD folder and writes selftest.txt, see docs/PERFORMANCE.md
endif
CORE    := $(wildcard source/core/*.c)
SRC     := $(CORE) $(wildcard source/platform/*.c) source/main.c
OBJ     := $(SRC:source/%.c=$(B)/%.o)
HOSTOUT := build_host/host

.PHONY: all cia send host test clean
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
banner:                  # rebuilds the HOME Menu banner's scene from the pictures in data/cia, needs PYCGFX=folder and Python 3.12
	$(PYTHON) -I tools/ui/banner3d.py $(PYCGFX) data/cia data/cia/banner.cgfx
PYTHON ?= python3
.PHONY: art banner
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
$(B)/$(NAME).smdh: icon.png Makefile
	@mkdir -p $(B)
	$(TOOLS)/smdhtool --create "Punitapi 3DS" "Punitapi 3DS" "Shaky Rattle Team" $< $@
$(B)/%.o: source/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
-include $(OBJ:.o=.d)

# The version for the HOME Menu. It never contains a dump: a personal build stays a .3dsx.
MAKEROM    ?= makerom
BANNERTOOL ?= bannertool
CIA_VERSION := 1024 # 1.0.0, as major * 1024 + minor * 16 + micro
cia: $(NAME).cia
$(NAME).cia: $(NAME).3dsx data/cia/app.rsf data/cia/banner.cgfx data/cia/banner.wav icon.png
	@[ -z "$(ROM)" ] || { echo "make cia does not take ROM="; exit 2; }
	$(BANNERTOOL) makebanner -ci data/cia/banner.cgfx -a data/cia/banner.wav -o $(B)/banner.bnr
	$(BANNERTOOL) makesmdh -s "Punitapi 3DS" -l "Punitapi 3DS" -p "Shaky Rattle Team" -f visible,allow3d,recordusage,extendedbanner -i icon.png -o $(B)/cia.smdh
	cp $(B)/$(NAME).elf $(B)/cia.elf && $(DEVKITARM)/bin/arm-none-eabi-strip $(B)/cia.elf
	$(MAKEROM) -f cia -target t -exefslogo -o $@ -elf $(B)/cia.elf -rsf data/cia/app.rsf -icon $(B)/cia.smdh -banner $(B)/banner.bnr -ver $(CIA_VERSION)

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
	rm -rf $(B) build_host $(NAME).3dsx $(NAME).cia
