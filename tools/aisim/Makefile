# AI battle simulator: the game's simulation and AI built for a PC.
SRC := aisim.c ai_old.c ../../src/sim.c ../../src/ai.c ../../src/battle.c ../../src/ships.c ../../src/maps.c
CFLAGS ?= -O2 -g -Wall -Wno-unused-function
aisim: $(SRC) $(wildcard ../../src/*.h) stub/libdragon.h stub/GL/gl.h
	$(CC) $(CFLAGS) -std=gnu11 -Istub -o $@ $(SRC) -lm
clean:
	rm -f aisim
