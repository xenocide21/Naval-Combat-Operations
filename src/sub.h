#ifndef NCO_SUB_H
#define NCO_SUB_H

/*
 * Submarines and anti-submarine warfare: diving and surfacing, the battery,
 * who can see a submarine, sonar contacts, and depth charges. The real
 * figures (speeds, diving times, test depths, battery endurance, depth
 * charge loads and settings) are in SHIPS.md with their sources.
 */
#include "battle.h"

#define PERISCOPE_M   15.0f     /* periscope depth, metres */
#define AWASH_M        4.0f     /* deeper than this, her conning tower is under */

typedef struct {
    bool active;
    uint8_t owner;
    float x, z;        /* where it entered the water */
    float y, set;      /* depth now, and the depth it is set to burst at, metres */
    float v;           /* sink rate, metres per game second */
    float kg, lethal;  /* charge, and lethal distance (metres) */
} dc_t;
#define MAX_DCS 48
extern dc_t dcs[MAX_DCS];

static inline bool is_sub(const ship_t *s) { return s->c->type == TYPE_SS; }
/* Under water: shells and torpedoes pass over her, ships over her. */
static inline bool ship_submerged(const ship_t *s) { return s->depth > AWASH_M; }

void  sub_reset(ship_t *s);
/* Order a depth (DEPTH_SURFACE / PERISCOPE / DEEP); refused when she can't. */
void  sub_order_depth(ship_t *s, int cmd);
/* Top speed now: surfaced or submerged, and none with a flat battery. */
float ship_top_knots(const ship_t *s);
/* Depth changes, battery, depth-charge patterns in progress; once a frame. */
void  sub_update(ship_t *s, float dt);

/* Can team see ship s (surfaced, or her periscope sighted)? */
bool  ship_visible(int team, const ship_t *s);
/* Can ship s be fired on with guns or torpedoes? (Surfaced and seen.) */
bool  ship_targetable(int team, const ship_t *s);
extern bool g_night;                 /* a battle fought in the dark (campaign.c) */
void  night_update(float dt);

/* Sonar: each side's contacts on the other side's submerged submarines.
 * A ship with sonar pings once a game second; a contact is the position
 * found at the last ping (with some error), its estimated motion, and its
 * age. Contacts more than 30 s old are dropped. */
void  sonar_reset(void);
void  sonar_update(float dt);
/* Team's contact on ship si: position, estimated velocity (units/s) and
 * seconds since the last ping found her. False if none. */
bool  sonar_contact(int team, int si, float *x, float *z, float *vx, float *vz, float *age);
/* Nearest contact for ship s's side, or -1; writes the distance (units). */
int   sonar_nearest(const ship_t *s, float *dist);

/* Depth charges. A pattern: every thrower fires one charge abeam, half each
 * side, and the racks roll their charges astern one after another. */
bool  dc_pattern(int si);
void  dc_spawn(int owner, float x, float z, float set_m);
void  update_depth_charges(float dt);
int   dc_count(void);

#endif
