#ifndef NCO_TACMAP_H
#define NCO_TACMAP_H

/*
 * The full map (a live view from overhead, on L), the HUD minimap and the
 * HUD radar scope. The full map shows every surface ship as she moves;
 * submerged enemy submarines only as sonar contacts. The radar shows what
 * the ship's own radar set (or, with none, her lookouts) can see.
 */
#include <libdragon.h>
#include "battle.h"

#define LOOKOUT_KM 15.0f        /* lookouts: a game figure (see SHIPS.md) */

/* L opens and closes the map; while it is open the stick moves its cursor
 * and A / B zoom. Clears the inputs it used. */
void tacmap_input(ship_t *s, joypad_buttons_t *pr, joypad_inputs_t *in, float dt);

/* Range (units) at which ship s's radar picks up ship t; 0 if it can't. */
float radar_range_on(const ship_t *s, const ship_t *t);

/* HUD sizes: the minimap's side and the radar's radius, in full-screen,
 * half-screen and quarter-screen views */
#define MM_FULL 54
#define MM_HALF 40
#define MM_QUARTER 30
#define RD_FULL 24
#define RD_HALF 19
#define RD_QUARTER 13
/* Draw the parts that don't change for this map, once (before a frame). */
void tacmap_prepare(void);

/* The HUD's minimap (top-left corner, side msize) and radar scope (centre,
 * radius r; label: the set and range under it). */
void draw_hud_maps(int viewer, int mx, int my, int msize, int rcx, int rcy, int r, bool label);
void draw_full_map(int viewer, int left, int top, int w, int h);

#endif
