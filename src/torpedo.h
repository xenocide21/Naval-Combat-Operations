#ifndef NCO_TORPEDO_H
#define NCO_TORPEDO_H

/*
 * Torpedoes: launchers, speed settings, launching a spread, the run, hits,
 * reloads, and seeing a track coming. The figures (speed and range at each
 * setting, warhead, launchers, reloads) are the real ones; see SHIPS.md.
 */
#include "battle.h"

#define TORP_ARM_RUN   25.0f     /* units (250 m) run before the warhead arms */
#define TORP_SPREAD    DEG2RAD(1.5f)   /* between torpedoes of one spread */

void  torp_reset(ship_t *s);
/* Speed (units/s) and range (units) of the ship's torpedoes at setting k. */
float torp_speed(const shipclass_t *c, int k);
float torp_range(const shipclass_t *c, int k);
/* Does launcher m bear on rel (radians from the bow, + to port)? */
bool  torp_mount_bears(const ttmount_t *m, float rel);
/* The first loaded launcher bearing on rel, or -1. */
int   torp_ready_mount(const ship_t *s, float rel);
int   torp_loaded(const ship_t *s);              /* torpedoes in the tubes, all launchers */
/* Launch a spread at world bearing yaw from the first loaded launcher that
 * bears (host or local game). Returns the torpedoes launched. */
int   launch_torpedoes(int si, float yaw);
/* Put a torpedo in the water (and on a host, tell the guests). */
void  torp_spawn(int owner, float x, float z, float h, float v, float left, float dmg, bool wakeless);
/* Intercept: the world bearing to run a torpedo of speed v at target t, and
 * the distance it runs to get there. False if it can't catch her. */
bool  torp_intercept(const ship_t *s, const ship_t *t, float v, float *yaw, float *dist);
/* A torpedo track coming for ship s that she can see: true, with the heading
 * that combs it (parallel to the track) and seconds until it reaches her. */
bool  torp_threat(const ship_t *s, float *comb_h, float *eta);
void  update_torpedoes(float dt);
/* Reloads and track warnings, once a frame per ship. */
void  torp_ship_update(ship_t *s, float dt);

#endif
