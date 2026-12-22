#ifndef NCO_CAMPAIGN_H
#define NCO_CAMPAIGN_H

/*
 * The campaign: real battles of the war at sea, on maps of the real waters,
 * in two theaters (the Atlantic and the Pacific), each in date order. A
 * battle can be fought from either side, and each side has its own
 * objective: what it set out to do that day. The side that completes its
 * objective first wins, so the computer's side is racing the player. One
 * side's objective is what really happened; the other's is the way the
 * battle could have gone for them, and winning it tells that other story.
 * Scripted events (a torpedo hit that jams a rudder, ships arriving, the
 * alarm raised) set each battle up as it was. Winning a battle opens the
 * next in its theater and unlocks its reward: one named ship for each side,
 * to buy in BUY SHIPS. Difficulty (easy, medium, hard) sets the enemy's
 * gunnery and the damage the player's side takes, and the pay. Sources for
 * every battle are in CAMPAIGN.md.
 */
#include <stdbool.h>
#include <stdint.h>
#include "save.h"

enum { TH_ATLANTIC, TH_PACIFIC, NUM_THEATERS };

/* Objectives.
 *   OBJ_SINK     sink `need` of the enemy ships in `mask` (0: all of them)
 *   OBJ_SURVIVE  keep `need` of your ships in `mask` afloat until the time limit
 *   OBJ_ESCAPE   get ship `key` clear of every enemy by r_km (30 if 0), or to
 *                the place (gx, gz) she is running for
 *   OBJ_REACH    bring ship `key` within r_km (8 if 0) of the place (gx, gz)
 *   OBJ_CAPTURE  bring the enemy ship in `mask` (a submarine) to the surface,
 *                crippled, and close her to board: within 500 m with her
 *                hull under 40% and stopped or nearly
 * ESCAPE and REACH can wait on `pre` (enemy ships to sink first) and on
 * `after_min` (a rudder repaired, say). Ship numbers are each side's own
 * list in the battle (0 = her first ship). gx, gz: km east and north of the
 * map's centre. */
enum { OBJ_SINK, OBJ_SURVIVE, OBJ_ESCAPE, OBJ_REACH, OBJ_CAPTURE };

typedef struct {
    uint8_t  kind, need, key;
    uint16_t mask, pre;
    float    after_min;
    float    gx, gz, r_km;
    const char *text;                       /* the objective, as the briefing and HUD give it */
} cobj_t;

/* A ship in a battle: where she was (map km, z north), course and speed;
 * her orders if the computer sails her (0: from her side's objective;
 * else AO_* + 1); ox, oz: where AO_GOTO sends her (km), or for AO_ESCORT
 * ox = the ship she screens (her side's list). */
typedef struct {
    uint8_t cls, hull;
    float x_km, z_km, heading_deg, knots;
    uint8_t order;
    float ox, oz;
} cship_t;

/* Scripted events. Each fires once: at a time (minutes of play), or when
 * a ship is sunk or first hit (and then after t_min more minutes).
 *   CE_MSG     a line of the story (`side`: shown to that side's player; 2: both)
 *   CE_JAM     ship's rudder jammed at a (-1 port .. +1 starboard) for b minutes
 *   CE_SPEED   ship's engines held to a (fraction of full speed); b = 1: raised to a
 *   CE_TORP    a torpedo hits ship: warhead a kg, b = where (0 bow .. 1 stern)
 *   CE_STRIKE  carrier (side, ship) has a strike of b planes of role a
 *              (AC_*) already in the air, 6 km out, going for (tside, tship)
 *   CE_ORDER   ship's orders become a (AO_*), b = where (AO_GOTO: side's goal; -1: keep)
 *   CE_PRIO    side's computer ships go for (tside, tship) first; b = 1: only ship
 *              (side, ship), and only that target (her fire shifted)
 *   CE_TURRET  ship's turret a (0 = A, forward first) knocked out for b minutes
 *   CE_HOLE    (side, ship), a submarine: her pressure hull holed, she must surface
 *              (a > 0: only if she is shallower than a metres; the pattern missed her deep)
 *   CE_BLIND   every ship of side: her radar sees nothing for a minutes (night battles) */
enum { W_TIME, W_SUNK, W_HIT };
enum { CE_MSG, CE_JAM, CE_SPEED, CE_TORP, CE_STRIKE, CE_ORDER, CE_PRIO, CE_HOLE, CE_BLIND, CE_TURRET };
typedef struct {
    float t_min;
    uint8_t when, wside, wship;             /* W_SUNK / W_HIT: which ship (side, number) */
    uint8_t kind, side, ship, tside, tship;
    float a, b;
    const char *text;
} cevent_t;

#define CAMP_MAX_SIDE 9
typedef struct {
    uint8_t id;                             /* bit in the save's record of wins: never reused */
    const char *name, *date, *place;
    uint8_t theater, map;
    bool night;
    const char *brief[2][3];                /* each side's briefing, 3 lines */
    cobj_t obj[2];                          /* each side's objective */
    float limit_min;                        /* minutes of play before the time-out */
    uint8_t tout;                           /* who wins at the time-out (2: a draw) */
    uint8_t hist;                           /* the side that won in history (2: neither) */
    const char *epi[2][2];                  /* the ending, 2 lines, when each side wins */
    uint8_t n[2];
    cship_t ships[2][CAMP_MAX_SIDE];        /* [0] Allies, [1] Axis */
    const cevent_t *ev;
    uint8_t nev;
    cship_t reward[2];                      /* the ship (cls, hull) a win for each side unlocks */
    uint16_t bonus;                         /* credits for the first win on each side, paid on top */
} cbattle_t;

extern const cbattle_t CAMP[];
extern const int CAMP_N;

extern bool campaign_active;                /* the battle being fought is a campaign battle */
extern int camp_battle, camp_side;          /* which, and the player's side */
extern int camp_ship;                       /* the player's ship in it (index in ships[camp_side]) */
extern bool camp_timeout;                   /* it ended at the time limit */
extern float camp_status[2];                /* each side's progress toward its objective, 0..1 */
/* story lines for the HUD: the latest, and seconds it still shows */
extern char camp_msg[2][48];
extern float camp_msg_t;

/* Battles of a theater in order: the k-th (or -1). */
int  camp_index(int theater, int k);
int  camp_count(int theater);
/* Whether battle b is open to the captain: the first of its theater, or the one before it won. */
bool camp_open(const profile_t *p, int b);
bool camp_won(const profile_t *p, int b, int side);
/* Ship (cls, hull) unlocked by a battle the captain has won: its reward. */
bool camp_ship_unlocked(const profile_t *p, int cls, int hull);
/* The battle a ship is the reward of, and for which side (-1: none). */
int  camp_reward_of(int cls, int hull, int *side);
void camp_record_win(profile_t *p);
int  camp_pay_pct(const profile_t *p);
/* Start battle b as side `side`, commanding her ship k. */
void camp_start(int b, int side, int k);
/* Each frame of a campaign battle: events and objectives. */
void camp_update(float dt);
/* A side's objective, in a line for the briefing and the HUD. */
void camp_objective_text(int b, int side, char *buf, int n);
/* The objective's state now, in a short line ("2 OF 3 SUNK", "REPAIRS 4:10"). */
void camp_progress_text(int side, char *buf, int n);
extern const char *const DIFF_NAME[NUM_DIFF];

#endif
