#ifndef NCO_SIM_H
#define NCO_SIM_H

/*
 * Simulation: ballistics, hit detection, gunnery, ship movement, shells,
 * collision prediction and the bullet cam.
 */
#include <math.h>
#include <stdlib.h>
#include "battle.h"

static inline bool ship_alive(const ship_t *s) { return !s->sinking; }

static inline float frand(void) { return (float)rand() / (float)RAND_MAX; }
static inline float srand1(void) { return frand() * 2.0f - 1.0f; }

/* ---- ballistics ---- */
static inline float range_for_elev(float v, float e) { return v * v * sinf(2.0f * e) / GRAVITY; }
static inline float max_range(float v) { return v * v / GRAVITY; }
/* Low-arc elevation that lands a shell at distance d, or -1 if out of range. */
static inline float elev_for_range(float v, float d)
{
    float s = d * GRAVITY / (v * v);
    if (s > 1.0f) return -1.0f;
    return 0.5f * asinf(s);
}
/* Belt penetration (mm) of a shell at range d: falls from pen0 at point
 * blank to 60% at the gun's maximum range. */
static inline float pen_at(float pen0, float d, float maxr)
{
    return pen0 * (1.0f - 0.4f * clampf(d / fmaxf(maxr, 1.0f), 0.0f, 1.0f));
}
static inline float ship_speed_ups(const ship_t *s) { return s->speed_kn * KNOTS_TO_UPS; }
float solve_lead(const ship_t *from, const ship_t *to, float v, float *px, float *pz);

/* ---- targets and geometry ---- */
void ship_local(const ship_t *s, float wx, float wz, float *lx, float *lz);
/* Is a world point inside the ship's hull, deckhouse, bridge, funnels or turrets? */
bool ship_contains(const ship_t *s, float wx, float wy, float wz);
bool island_hit(float x, float y, float z, int *which);
int  spawn_bomb(int owner, float x, float y, float z, float vx, float vy, float vz, float dmg);
ship_t *target_of(ship_t *s);
int nearest_enemy(const ship_t *s, float x, float z);
void choose_targets(void);

/* ---- weapons ---- */
/* 1 if the shell gets through the target's belt where it is now, else 0.25 */
float armour_factor(const shell_t *sh, const ship_t *target);
void spawn_particle(int type, float x, float y, float z);
bool turret_on_target(const ship_t *s, int i);
void consider_bullet_cam(int si, int first_new, int last_new);
int next_gun_to_fire(const ship_t *s);
void fire_main(int si);
bool secondary_in_range(const ship_t *s, const ship_t *t);
void fire_secondary(int si);
#ifdef SIMCHECK
extern uint32_t sim_sec_shots;
#endif

/* ---- per-frame update ---- */
void predict_collision(ship_t *s);
void update_ship(ship_t *s, float dt);
void update_bullet_cams(void);
void update_shells(float dt);

#endif
