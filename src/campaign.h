#ifndef NCO_CAMPAIGN_H
#define NCO_CAMPAIGN_H

/*
 * The campaign: real battles of the war at sea, on maps of the real waters,
 * in two theaters (the Atlantic and the Pacific), each in date order. A
 * battle can be fought from either side; winning it opens the next battle of
 * its theater and makes the ships that fought in it (both sides') available
 * to buy in the Shipyard. Difficulty (easy, medium, hard) sets the enemy's
 * gunnery and reactions and the damage the player's side takes, and pays
 * more for harder battles. Sources for every battle are in CAMPAIGN.md.
 */
#include <stdbool.h>
#include <stdint.h>
#include "save.h"

enum { TH_ATLANTIC, TH_PACIFIC, NUM_THEATERS };

/* Objectives: sink every enemy ship; sink the enemy's first ship (the one
 * the battle turned on); sink the enemy's carriers; keep your carriers (or
 * first ship) afloat until the time is up; get your first ship 30 km clear
 * of every enemy; or bring your first ship within 8 km of a place. */
enum { OBJ_SINK_ALL, OBJ_SINK_FLAG, OBJ_SINK_CV, OBJ_SURVIVE, OBJ_ESCAPE, OBJ_REACH };

typedef struct {
    uint8_t cls, hull;
    float x_km, z_km, heading_deg, knots;   /* where she was (map km, z north), course and speed */
} cship_t;

#define CAMP_MAX_SIDE 9
typedef struct {
    const char *name, *date, *place;
    uint8_t theater, map;
    const char *brief[2][3];                /* each side's briefing, 3 lines */
    uint8_t obj[2];                         /* each side's objective */
    float time_min;                         /* minutes of play (game time runs 4x), for OBJ_SURVIVE */
    float reach_e, reach_n;                 /* OBJ_REACH: the place, km east and north of the map's centre */
    const char *reach_name;
    uint8_t n[2];
    cship_t ships[2][CAMP_MAX_SIDE];        /* [0] Allies, [1] Axis; ships[s][0] is the flagship */
    uint16_t bonus;                         /* credits for winning, paid on top */
} cbattle_t;

extern const cbattle_t CAMP[];
extern const int CAMP_N;

extern bool campaign_active;                /* the battle being fought is a campaign battle */
extern int camp_battle, camp_side;          /* which, and the player's side */
extern int camp_ship;                       /* the player's ship in it (index in ships[camp_side]) */

/* Battles of a theater in order: the k-th (or -1). */
int  camp_index(int theater, int k);
int  camp_count(int theater);
/* Whether battle b is open to the captain: the first of its theater, or the one before it won. */
bool camp_open(const profile_t *p, int b);
bool camp_won(const profile_t *p, int b, int side);
/* Ship (cls, hull) unlocked by a battle the captain has won. */
bool camp_ship_unlocked(const profile_t *p, int cls, int hull);
void camp_record_win(profile_t *p);
int  camp_pay_pct(const profile_t *p);
/* Start battle b as side `side`, commanding her ship k. */
void camp_start(int b, int side, int k);
/* Each frame of a campaign battle: the objectives. */
void camp_update(void);
/* A side's objective, in a line for the briefing and the HUD. */
void camp_objective_text(int b, int side, char *buf, int n);
extern const char *const DIFF_NAME[NUM_DIFF];

#endif
