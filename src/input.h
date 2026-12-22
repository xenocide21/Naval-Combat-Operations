#ifndef NCO_INPUT_H
#define NCO_INPUT_H

/*
 * Controller input for a player's ship, the AUTOTEST demo player, and the
 * Rumble Pak.
 */
#include <libdragon.h>
#include "battle.h"

void player_input(int si, joypad_port_t port, float dt);
#if defined(AUTOTEST) || defined(TRAILER)
void scripted_pad(int si, float t, float dt);
#endif
void update_rumble(ship_t *s, joypad_port_t port, float dt, bool active);

#endif
