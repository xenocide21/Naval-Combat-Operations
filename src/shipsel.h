#ifndef NCO_SHIPSEL_H
#define NCO_SHIPSEL_H

/*
 * Ship select: a window with a tab for each type of ship (battleships,
 * cruisers, destroyers, carriers, submarines), L and R to change tab, the
 * D-pad left and right to change ship, and the chosen ship close up in the
 * water with her particulars. It opens over a menu, which keeps running
 * underneath (online battle setup keeps talking to the other consoles).
 */
#include <stdbool.h>

/* Open for player `port` (controller port) choosing a ship of `side`
 * (0 Allies, 1 Axis), starting at *cls. A writes the choice to *cls. */
void shipsel_open(int port, int side, int *cls, int *hull);
bool shipsel_is_open(void);
void shipsel_close(void);
/* One frame: input from its player, then drawing. Returns true on the
 * frame a ship was chosen (A), so the menu can act on it. */
bool shipsel_update(void);
/* The controller port of the player choosing, or -1. */
int shipsel_port(void);

#endif
