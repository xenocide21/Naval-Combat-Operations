#ifndef NCO_SAVE_H
#define NCO_SAVE_H

/*
 * Saves: three captain profiles in the cartridge's 32 KB SRAM, each with the
 * settings and picks it last used, a service record for every ship class
 * sailed, its five best battles, its credits and owned ships (each with her
 * own upgrades), and its campaign progress and difficulty. A profile can be
 * copied to a Controller Pak and loaded from one (older 600-byte copies, from
 * the EEPROM saves of alpha 0.10, are converted).
 */
#include <stdint.h>
#include <stdbool.h>
#include "game.h"

#define SAVE_PROFILES 3
#define SAVE_NAME_LEN 10
#define SAVE_BEST     5

/* One ship class's record. */
typedef struct __attribute__((packed)) {
    uint16_t battles, wins, losses, sunk;   /* sunk: enemy ships she sank */
    uint32_t dealt;                         /* damage done, as the battle summary counts it */
    uint32_t shots, hits;                   /* every gun, torpedo, bomb and depth charge */
} class_rec_t;

/* One of the best battles, best (most damage done) first. */
typedef struct __attribute__((packed)) {
    uint8_t  cls, map, result, sunk;        /* result: RES_* */
    uint16_t dealt, number;                 /* number: which of the captain's battles */
    uint16_t shots, hits;
} best_t;

enum { RES_LOSS, RES_WIN, RES_DRAW };

/* One ship the captain owns: her class, which ship of the class (hull, see
 * ships.c), and her own upgrades (game.h). More than one of a class can be
 * owned, each a different ship of it, each with her own upgrades. */
#define SAVE_OWNED 64
typedef struct __attribute__((packed)) {
    uint8_t  cls, hull;
    uint8_t  upg[4];                        /* her upgrades (game.h upg_t), low byte first */
} owned_t;
static inline upg_t owned_upg(const owned_t *o) { return o->upg[0] | (o->upg[1] << 8) | ((upg_t)o->upg[2] << 16) | ((upg_t)o->upg[3] << 24); }
static inline void owned_set_upg(owned_t *o, upg_t u) { o->upg[0] = u & 0xFF; o->upg[1] = (u >> 8) & 0xFF; o->upg[2] = (u >> 16) & 0xFF; o->upg[3] = u >> 24; }

/* Prices, in credits */
#define COST_CREW(lv) ((lv) == 1 ? 1500u : (lv) == 2 ? 3000u : 6000u)   /* to reach level lv */
#define COST_REFIT    5000u
/* the dockyard tiers: TIER_COST in battle.c */

enum { DIFF_EASY, DIFF_MEDIUM, DIFF_HARD, NUM_DIFF };

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint8_t  version, used;
    char     name[SAVE_NAME_LEN];
    uint8_t  map, side, cls[MAX_PLAYERS];   /* the settings and picks last used */
    uint8_t  hull[MAX_PLAYERS];             /* which ship of the class each seat last picked */
    uint8_t  stock, difficulty;             /* stock: everyone sails stock ships; campaign difficulty DIFF_* */
    uint8_t  pad[2];
    class_rec_t rec[MAX_CLASSES];
    best_t   best[SAVE_BEST];
    uint32_t credits, earned;               /* to spend, and earned in all */
    uint8_t  nowned, pad2;
    owned_t  owned[SAVE_OWNED];             /* the captain's ships, each with her own upgrades */
    uint32_t camp_won[2];                   /* campaign battles won, a bit per battle, as Allies / as Axis */
    uint8_t  reserved[276];
    uint16_t sum;
} profile_t;

extern profile_t profiles[SAVE_PROFILES];
extern int cur_profile;                     /* -1: none chosen (nothing is recorded) */
/* Whether the battle being fought pays credits: only those started from
 * the captain's Dashboard (the campaign and NetCart battles) do. */
extern bool battle_pays;
/* The last battle's credits, item by item, for the battle report. */
typedef struct {
    uint32_t result, damage, sunk, hits, human, online, bonus, total;
    int pct;                                /* the campaign's difficulty, percent */
    bool none;                              /* not a Dashboard battle: nothing paid */
    bool unlocked;                          /* a first campaign win: its reward ship unlocked */
} payout_t;
extern payout_t last_pay;
/* battle.c: a battle's credits, item by item (see there) */
uint32_t pay_battle(payout_t *q, int cls, const battle_stats_t *st, int res, bool online, uint32_t bonus, int pct);

void save_init(void);
bool save_chip(void);                       /* a save chip is present */
bool save_busy(void);                       /* still being written (never, with SRAM) */

/* Use profile i: its settings and picks come back. */
void save_select(int i);
void save_new(int i, const char *name);
void save_rename(int i, const char *name);
void save_delete(int i);
/* The current settings and picks into the current profile. */
void save_settings(void);
void save_set_difficulty(int d);           /* the captain's campaign difficulty */
/* After a battle: the local player's ship into the current profile. */
void save_record_battle(void);

/* The owned ship (cls, hull), or -1; with hull < 0, the first of the class. */
int  save_owned(const profile_t *p, int cls, int hull);
/* Whether player 1 can sail class cls: with a captain, one she owns; with
 * none, the ships every new captain starts with. */
bool save_can_sail(int cls);
/* The first ship of class cls the captain can sail (hull), 0 with no captain. */
int  save_first_hull(int cls);
/* Before a battle: the players' upgrades from the current captain. */
void save_load_upgrades(void);
/* The current captain's upgrades for her ship (cls, hull) (0 = stock, or no captain). */
upg_t save_upg_of(int cls, int hull);
/* Buy ship (cls, hull) (unlocked in the campaign). Returns 0 or an error. */
const char *save_buy_ship(int cls, int hull);
bool save_for_sale(const profile_t *p, int cls, int hull);
uint32_t ship_price(int cls);
/* Buy a crew level (track 0-3) or the refit for owned ship k. Returns 0 or an error. */
const char *save_buy_crew(int k, int track);
const char *save_buy_refit(int k);
const char *save_buy_tier(int k, int tier, int choice);   /* choice 1-3; changing a tier's choice costs it again */
extern int last_payout;                     /* credits paid for the last battle, -1 = none */

/* Totals over every class. */
void save_totals(const profile_t *p, class_rec_t *out);

/* Controller Pak, in P1's controller. Returns 0 or an error text. */
const char *save_cpak_export(int i);
/* Lists the captains on the Pak: up to max names; returns how many, or -1. */
int  save_cpak_list(char names[][SAVE_NAME_LEN + 1], int max);
const char *save_cpak_import(int i, const char *name);

#endif
