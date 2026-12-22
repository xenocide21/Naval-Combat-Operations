#ifndef NCO_BATTLE_H
#define NCO_BATTLE_H

/*
 * Battle state: the ships, shells and particles of the battle in progress,
 * who commands which ship, and setting up a new battle.
 */
#include "game.h"

#define ISLANDS     (g_map->isl)
#define NUM_ISLANDS (g_map->n)

/* Engine telegraph orders, Full Astern to Full Ahead. */
extern const char *const TELEGRAPH_NAME[NUM_TELEGRAPH];
extern const float TELEGRAPH_FRAC[NUM_TELEGRAPH];
#define TELEGRAPH_STOP 2

typedef struct {
    bool active;
    float x, y, z, vx, vy, vz;
    int owner;
    float dmg;
    bool big;
    bool will_hit;     /* predicted at launch to hit the enemy (player shells) */
    float ox, oz;      /* where it was fired from, for penetration by range */
    float pen0, maxr;  /* belt penetration at point blank (mm), gun's maximum range */
    bool heard;        /* its incoming whistle has played (sound only) */
    bool bomb;         /* a bomb, dropped by the owner's aircraft */
} shell_t;

typedef struct {
    bool active;
    uint8_t owner;
    bool wakeless;
    float x, z, h;     /* position and heading */
    float v;           /* units/s */
    float run, left;   /* distance run, and still to run, units */
    float dmg;         /* warhead, kg */
} torp_t;
#define MAX_TORPS 48

enum { P_SPLASH_BIG, P_SPLASH_SMALL, P_EXPLOSION, P_FLASH, P_DUST, P_FLAK };
typedef struct {
    bool active;
    int type;
    float x, y, z, t, life;
} particle_t;

#define MAX_SHELLS    192       /* main and secondary shells in flight */
#define MAX_PARTICLES 128

extern ship_t ships[MAX_SHIPS];
extern shell_t shells[MAX_SHELLS];
extern particle_t parts[MAX_PARTICLES];
extern torp_t torps[MAX_TORPS];
extern int num_ships;

enum { ST_TITLE, ST_PLAY, ST_OVER };
extern int game_state;
extern bool paused;
extern int winner;                      /* winning team, 2 = draw */

#ifndef START_MAP
#define START_MAP 0
#endif
extern int g_map_index;
void set_map(int i);

extern int num_players;                 /* human players = split-screen views */
extern int player_ship[MAX_PLAYERS];    /* ship each player commands */
extern bool joined[MAX_PLAYERS];
extern int player_class[MAX_PLAYERS];   /* each player's ship pick */
extern int player_hull[MAX_PLAYERS];    /* which ship of the class (hull, game.h) */
extern int fleet_class[MAX_SHIPS];
extern uint8_t fleet_hull[MAX_SHIPS];
extern upg_t fleet_upg[MAX_SHIPS];      /* each ship's upgrades (game.h), 0 = stock */
extern upg_t player_upg[MAX_PLAYERS];   /* the upgrades of the ship each player sails */
extern bool stock_ships;                   /* P1 (or the online host) chose stock ships for everyone */
void ship_set_upg(ship_t *s, upg_t u);

int next_class(int side, int cls, int dir);
void next_ship(int p, int side, int dir);   /* side: seat_side_of(p), or the online seat's */
void ship_set_hull(ship_t *s, int hull);
/* Which side player 1 sails for (0 Allies, 1 Axis), in single player and
 * split screen. Seats follow: P1 and P3 on P1's side, P2 and P4 on the
 * other. Online, seats keep their fixed sides (odd seats Axis). */
extern int p1_side;
static inline int seat_side_of(int p) { return (p & 1) ^ p1_side; }
/* Change P1's side; every player's ship becomes her counterpart in the
 * other navy (same type: US for Japan, UK for Germany). */
void set_p1_side(int side);
void plan_fleets(int per_team, const int *human);
void start_battle(int per_team);
void battle_clear(void);
/* The battle's log for the report's timeline: ships sunk, the campaign's
 * story. Times are battle seconds. */
#define BLOG_N 16
typedef struct { float t; char text[46]; } blog_t;
extern blog_t blog[BLOG_N];
extern int blog_n;
void battle_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void battle_spawn(int idx, int cls, int hull, upg_t u, int team, float x, float z, float h, float kn, bool ai);
void battle_go(void);
/* difficulty, by team: the AI's gunnery error (1 = as it is), and the damage her ships take */
extern float ai_err[2], dmg_taken[2];
void new_game(int per_team);
void showroom_setup(int cls, int hull, upg_t u);

#endif
