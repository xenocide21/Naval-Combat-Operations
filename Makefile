ROMNAME := naval

BUILD_DIR = build

# OpenGL is a libdragon preview API
LIBDRAGON_PREVIEW = 2

ifeq ($(N64_INST),)
  $(error N64_INST is not set: point it at your libdragon install)
endif
include $(N64_INST)/include/n64.mk
# Without this fix the RDP can stop on a real console while sound plays (no emulator shows it)
ifeq ($(shell grep -c SYNC_FULL_GUARD $(N64_INST)/mips64-elf/include/rsp_queue.inc),0)
  $(error this libdragon lacks the SYNC_FULL fix: update the fork xenocide21/libdragon (branch preview) and install it again, or apply patches/libdragon-syncfull.patch)
endif

# `make AUTOTEST=1 BUILD_DIR=build_test ROMNAME=naval_autotest` builds a
# hands-free demo ROM for emulator screenshots (AI drives both ships).
ifeq ($(AUTOTEST),1)
  CFLAGS += -DAUTOTEST
endif
# SHOWCASE=1 or 2 (with AUTOTEST=1): the first or last ten playable ships parked in a row
# (SHOWMASK=bits picks classes by index instead), the camera orbiting each in turn;
# SHOWCLOSE=1 orbits closer
ifneq ($(SHOWCASE),)
  CFLAGS += -DSHOWCASE=$(SHOWCASE)
endif
ifeq ($(SHOWCLOSE),1)
  CFLAGS += -DSHOWCLOSE
endif
# SHOWFIRE=1 (with SHOWCASE): every ship on show is on fire amidships and damaged fore and aft,
# to check the flames and smoke
ifeq ($(SHOWFIRE),1)
  CFLAGS += -DSHOWFIRE
endif
ifneq ($(SHOWMASK),)
  CFLAGS += -DSHOWMASK=$(SHOWMASK)
endif
# MAP=n: start on map n (0 Open Atlantic, 1 Archipelago, 2 Coastal Strait)
# MAP=1 (with AUTOTEST=1): the demo player opens the full map, runs its cursor to the enemy,
# zooms in, closes it (the HUD minimap and radar) and opens it again
ifneq ($(MAP),)
  CFLAGS += -DSTART_MAP=$(MAP)
endif
# SEA=n: start on map n, without MAP's demo of the map screen
ifneq ($(SEA),)
  CFLAGS += -DSTART_MAP=$(SEA)
endif
# SCENE=1 (with AUTOTEST=1, and SEA=1 or 2): player 1's ship jumps between viewpoints
# every 4 s, stopped, to check how land looks from near and far
ifeq ($(SCENE),1)
  CFLAGS += -DAUTOTEST_SCENE
endif
# SAVETEST=1 (with AUTOTEST=1): a captain TEST is made in slot 1 if it is empty and chosen,
# so the demo battle's record is saved
ifeq ($(SAVETEST),1)
  CFLAGS += -DAUTOTEST_SAVE
endif
# CAMPTEST=n (with AUTOTEST=1): campaign battle n (1-6) instead of the demo battle,
# as the Allies (CAMPSIDE=1: the Axis), commanding her ship 0 (CAMPSHIP=k: ship k)
ifneq ($(CAMPTEST),)
  CFLAGS += -DCAMPTEST=$(CAMPTEST) -DCAMPSIDE=$(or $(CAMPSIDE),0) -DCAMPSHIP=$(or $(CAMPSHIP),0)
endif
# NETPLAYERS=n (with AUTOTEST=1): an online host starts the battle once n consoles are in
ifneq ($(NETPLAYERS),)
  CFLAGS += -DNET_AUTOSTART_PLAYERS=$(NETPLAYERS) -DNET_TEST
endif
# CLOSE=1 (with AUTOTEST=1): the flagships start 12 km apart, to test the secondary battery
ifeq ($(CLOSE),1)
  CFLAGS += -DAUTOTEST_CLOSE
endif
# PCLASS=n (with AUTOTEST=1): player 1's ship is class n (nation*5+type, e.g. 2 Fletcher), to test torpedoes
ifneq ($(PCLASS),)
  CFLAGS += -DAUTOTEST_PCLASS=$(PCLASS)
endif
# SUB=1 or 2 (with AUTOTEST=1): a submarine fight close in. 1: player 1's Gato at periscope depth,
# a Z1 crossing 3 km ahead; 2: player 1's Fletcher, U-47 at periscope depth 2 km ahead
ifneq ($(MAP),)
  CFLAGS += -DAUTOTEST_MAP=$(MAP)
endif
ifneq ($(SUB),)
  CFLAGS += -DAUTOTEST_SUB=$(SUB)
endif
# AIR=1 (with AUTOTEST=1 PCLASS=3): player 1's Essex and the enemy start 12 km apart; the demo
# player orders a torpedo strike on the map, then a dive bomber strike, and opens the map later
ifeq ($(AIR),1)
  CFLAGS += -DAUTOTEST_AIR
endif
# KILLCAM=1 (with AUTOTEST=1): Bismarck starts nearly sunk, to test the kill-shot bullet cam
ifeq ($(KILLCAM),1)
  CFLAGS += -DAUTOTEST_KILLCAM
endif
# COLLIDE=1 (with AUTOTEST=1): demo ship steams straight at the centre island, to test the collision warning
ifeq ($(COLLIDE),1)
  CFLAGS += -DAUTOTEST_COLLIDE
endif
# TRAILER=1 (with AUTOTEST=1): trailer capture hooks; the recorder frames the camera,
# hides the HUD, slows time and reads the demo player's controller input through RAM
ifeq ($(TRAILER),1)
  CFLAGS += -DTRAILER
endif
# HEAPTEST=1: the heap in use and its peak (heap_now, heap_peak), updated as each view is drawn
ifeq ($(HEAPTEST),1)
  CFLAGS += -DHEAPTEST
endif
# PERFTEST=1: benchmark ROM, 5 vs 5 AI battle cycling 1/2/4 views, frame counter on
ifeq ($(PERFTEST),1)
  CFLAGS += -DPERFTEST
endif
# SIMCHECK=1 (with AUTOTEST=1 or PERFTEST=1): fixed time step and random seed; logs a
# hash of the simulation each second, so a refactor can be checked against the old code.
# It uses strict float maths: with -ffast-math, results can change with how the
# compiler inlines code, so moving a function to another file could change them.
ifeq ($(SIMCHECK),1)
  CFLAGS += -DSIMCHECK
  N64_CFLAGS += -fno-fast-math
endif
# PROFILE=1 (with PERFTEST=1): per-section timings; waits for the RSP at each step, so FPS reads lower
ifeq ($(PROFILE),1)
  CFLAGS += -DPROFILE
endif

all: $(ROMNAME).z64
	python3 tools/netcart_tag.py $(ROMNAME).z64 "NAVAL COMBAT OPERATIONS"
.PHONY: all

# Sound: assets/audio/*.wav are made by tools/gen_audio.py (committed, so the
# build needs no Python packages) and converted to the N64's compressed wav64
# format in filesystem/, which is packed into the ROM.
AUDIO_COMPRESS ?= 1
AUDIO_LOOPS := engine_slow engine_fast sea theme
AUDIO_WAVS := $(wildcard assets/audio/*.wav)
AUDIO_CONV := $(patsubst assets/audio/%.wav,filesystem/audio/%.wav64,$(AUDIO_WAVS))

filesystem/audio/%.wav64: assets/audio/%.wav
	@mkdir -p $(dir $@)
	@echo "    [AUDIO] $@"
	@$(N64_AUDIOCONV) --wav-compress $(AUDIO_COMPRESS) $(if $(filter $*,$(AUDIO_LOOPS)),--wav-loop true) -o $(dir $@) $<

# Fonts: the HUD font (assets/fonts/nco_hud.ttf, made by tools/gen_fonts.py
# from Silkscreen) and the heading font (Saira Stencil One), both under the
# SIL Open Font License (assets/fonts/src/).
filesystem/fonts/hud.font64: assets/fonts/nco_hud.ttf
	@mkdir -p $(dir $@)
	@echo "    [FONT] $@"
	@$(N64_MKFONT) --monochrome --outline 1 -s 8 -o $(dir $@) $<
	@mv $(dir $@)nco_hud.font64 $@

filesystem/fonts/head.font64: assets/fonts/src/SairaStencilOne-Regular.ttf
	@mkdir -p $(dir $@)
	@echo "    [FONT] $@"
	@$(N64_MKFONT) --outline 1 -s 13 -o $(dir $@) $<
	@mv $(dir $@)SairaStencilOne-Regular.font64 $@

FONTS := filesystem/fonts/hud.font64 filesystem/fonts/head.font64

# 2D art: assets/gfx/*.png, drawn by tools/gen_art.py (committed). The two
# full-screen pictures are 256-colour (CI8); the icon sheet is RGBA16 (the HUD
# loads it as a plain texture); the logo picks its own format.
GFX_PNGS := $(wildcard assets/gfx/*.png)
GFX_CONV := $(patsubst assets/gfx/%.png,filesystem/gfx/%.sprite,$(GFX_PNGS))
GFX_CI8 := title menu_bg
GFX_RGBA16 := icons

filesystem/gfx/%.sprite: assets/gfx/%.png
	@mkdir -p $(dir $@)
	@echo "    [SPRITE] $@"
	@$(N64_MKSPRITE) $(if $(filter $*,$(GFX_CI8)),-f CI8,)$(if $(filter $*,$(GFX_RGBA16)),-f RGBA16,) -o $(dir $@) $<

$(BUILD_DIR)/$(ROMNAME).dfs: $(AUDIO_CONV) $(FONTS) $(GFX_CONV)
$(ROMNAME).z64: $(BUILD_DIR)/$(ROMNAME).dfs

C_FILES := $(shell find src -name '*.c')
OBJS := $(addprefix $(BUILD_DIR)/,$(C_FILES:.c=.o))

$(BUILD_DIR)/$(ROMNAME).elf: $(OBJS)

$(ROMNAME).z64: N64_ROM_TITLE = "NAVAL COMBAT OPS"
# saves: three captain profiles in 32 KB of SRAM (src/save.c)
$(ROMNAME).z64: N64_ROM_SAVETYPE = sram256k

clean:
	$(RM) -r $(BUILD_DIR) *.z64 filesystem
.PHONY: clean

ifneq ($(wildcard $(BUILD_DIR)),)
  -include $(shell find $(BUILD_DIR) -name '*.d')
endif
