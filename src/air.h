#ifndef NCO_AIR_H
#define NCO_AIR_H

/*
 * Aircraft: carriers' air groups in flights. A flight is one unit in the
 * simulation with a count of planes: it launches from its carrier one plane
 * at a time, flies out to the point it was ordered to, attacks, and comes
 * home to land, refuel and rearm. Anti-aircraft guns and fighters shoot its
 * planes down one at a time. The aircraft's real figures (speeds, weapons,
 * air groups) and the game figures (launch and landing intervals, rearming,
 * rounds per plane shot down) are in SHIPS.md.
 */
#include "battle.h"

#define MAX_FLIGHTS    32        /* a busy carrier battle (Midway: 7 carriers, CAP and scripted strikes) needs more than 24 */
#define FLIGHT_MAX     12        /* planes in one flight (a game figure) */

enum { MS_STRIKE, MS_CAP, MS_ESCORT };
enum { FS_LAUNCH, FS_OUT, FS_ATTACK, FS_HOME, FS_LAND };
/* the orders a carrier's air officer (the player, on the full map) gives */
enum { ORD_TORPEDO, ORD_DIVE, ORD_ESCORT, ORD_CAP, ORD_RECALL, NUM_ORDERS };
extern const char *const ORDER_NAME[NUM_ORDERS];

typedef struct {
    bool active;
    uint8_t owner;          /* her carrier (a ship index) */
    uint8_t team, sq;       /* side; the carrier's squadron the planes are from */
    uint8_t planes;         /* in the air */
    uint8_t mission, state;
    uint8_t dropped;        /* planes that have made their attack */
    int8_t target;          /* the ship to attack, -1 = none yet */
    int8_t escort;          /* fighters: the flight they escort, -1 = none */
    int8_t foe;             /* fighters: the enemy flight they are after, -1 = none */
    int8_t guard;           /* CAP: the ship it patrols over (sent to her), -1 = a fixed point */
    float x, y, z, h;       /* position (y = altitude, units) and heading */
    float v;                /* units/s */
    float tx, tz;           /* where it was sent */
    float t;                /* seconds in this state */
    float aloft;            /* seconds since it took off */
    float hurt;             /* damage toward the next plane shot down, 0..1 */
    float act_t;            /* seconds to its next drop, launch or landing */
    bool ghost;             /* campaign: a scripted strike from other carriers; it never lands here */
} flight_t;
extern flight_t flights[MAX_FLIGHTS];

static inline const aircraft_t *flight_ac(const flight_t *f) { return ships[f->owner].c->air[f->sq].ac; }

/* Per class: the anti-aircraft guns' reach and planes shot down per second
 * (ships_init calls this once). */
void air_class_init(shipclass_t *c);
void air_reset(void);                   /* a new battle: no flights */
void air_ship_reset(ship_t *s);         /* her air group, all ready on deck */
/* Order from carrier si: launch a strike, escort or CAP to (tx, tz), or
 * recall her flights. Says what happened in her damage report line. */
bool air_order(int si, int order, float tx, float tz);
int  air_spawn_strike(int ci, int role, int n, float x, float z, int ti);   /* campaign: a strike already flying */
/* Planes ready on deck, airborne, and rearming, in squadron q. */
void air_counts(const ship_t *s, int q, int *ready, int *aloft, int *rearm);
/* Flights, anti-aircraft fire, launches, landings and rearming; once a frame. */
void air_update(float dt);
/* The AI air officer of carrier si. */
void air_ai(int si, float dt);
/* Can team see flight f (its own, or one their lookouts or radar can see)? */
bool air_seen(int team, const flight_t *f);
/* Planes of a carrier lost on deck when she is hit (damage.c). */
void air_deck_hit(int si, bool bomb);

#endif
