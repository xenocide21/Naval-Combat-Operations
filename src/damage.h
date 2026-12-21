#ifndef NCO_DAMAGE_H
#define NCO_DAMAGE_H

/*
 * Damage: where a hit lands (bow, forward turrets, midships, after turrets,
 * stern) and what it does there: knocked-out or wrecked turrets, engine
 * damage, jammed steering, fires and flooding, with the crew repairing
 * what they can. Battle statistics and the damage reports shown on the HUD.
 *
 * The host (or a local game) decides all damage; a guest receives the
 * results in STATE (netplay.c) and calls damage_event() for the changes it
 * sees, so it shows the same reports.
 */
#include "battle.h"

/* Damage reports, for the ship hit and for the ship that hit her. */
enum { EV_TUR_OUT, EV_TUR_WRECKED, EV_TUR_BACK, EV_FIRE, EV_FIRE_OUT, EV_FLOOD, EV_FLOOD_OK,
       EV_ENGINE, EV_JAM, EV_JAM_OK, EV_TORP, EV_HOLED, EV_DC, EV_SUNK };

#define TURRET_FIX_S   40.0f     /* seconds (game time) to bring a knocked-out turret back, about */

extern float battle_time;           /* seconds of game time since the battle began */

void damage_reset(ship_t *s);
/* Hull section of a point lz units along the hull (+ toward the bow). */
int  hull_section(const ship_t *s, float lz);
/* A shell hit ship ti at lz along her hull: the HUD's hit marker and who hit
 * her last. Runs everywhere, guests included. Returns true if it got
 * through her belt. */
bool hit_feedback(int ti, const shell_t *sh);
/* The hit's damage and its effects (host or local game only). */
void damage_hit(int ti, const shell_t *sh, float lz);
/* A torpedo (warhead kg, launched by ship `by`) struck ship ti at lz along her
 * hull (host or local game only). */
void damage_torpedo(int ti, int by, float warhead_kg, float lz);
/* A depth charge burst dist_m (metres, all three ways) from submarine ti,
 * dropped by ship `by` (host or local game only). */
#define DC_REACH 5.0f    /* a charge does some damage out to this many times its lethal distance */
void damage_depthcharge(int ti, int by, float charge_kg, float lethal_m, float dist_m);
/* Fires, flooding and repairs, once a frame per ship. */
void damage_update(ship_t *s, float dt);
/* Show a damage report to whoever it concerns (param: turret index, or speed %). */
void damage_event(int si, int ev, int param);

#endif
