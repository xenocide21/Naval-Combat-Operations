# AI battle simulator: the game's simulation and AI built for a PC.
SRC := aisim.c ai_old.c ../../src/sim.c ../../src/ai.c ../../src/battle.c ../../src/ships.c ../../src/maps.c ../../src/damage.c ../../src/torpedo.c ../../src/sub.c ../../src/air.c ../../src/campaign.c ../../src/campaign_data.c
CFLAGS ?= -O2 -g -Wall -Wno-unused-function
aisim: $(SRC) $(wildcard ../../src/*.h) stub/libdragon.h stub/GL/gl.h
	$(CC) $(CFLAGS) -std=gnu11 -DAISIM -Istub -o $@ $(SRC) -lm
clean:
	rm -f aisim
