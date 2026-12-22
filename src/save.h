#ifndef NCO_SAVE_H
#define NCO_SAVE_H

/*
 * Saves: three captain profiles on the cartridge's 16 Kbit EEPROM, each with
 * the settings and picks it last used, a service record for every ship class
 * sailed, and its five best battles. A profile can be copied to a Controller
 * Pak and loaded from one. Room is kept in each profile for credits and
 * upgrades.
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

/* One ship the captain owns: her class and her own upgrades (game.h). More
 * than one of a class can be owned; each keeps her own. */
#define SAVE_OWNED 24
typedef struct __attribute__((packed)) {
    uint8_t  cls;
    uint8_t  upg[3];                        /* her upgrades (game.h upg_t), low byte first */
} owned_t;
static inline upg_t owned_upg(const owned_t *o) { return o->upg[0] | (o->upg[1] << 8) | ((upg_t)o->upg[2] << 16); }
static inline void owned_set_upg(owned_t *o, upg_t u) { o->upg[0] = u & 0xFF; o->upg[1] = (u >> 8) & 0xFF; o->upg[2] = (u >> 16) & 0xFF; }

/* Prices, in credits */
#define COST_CREW(lv) ((lv) == 1 ? 1500u : (lv) == 2 ? 3000u : 6000u)   /* to reach level lv */
#define COST_REFIT    5000u
/* the dockyard tiers: TIER_COST in battle.c */

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint8_t  version, used;
    char     name[SAVE_NAME_LEN];
    uint8_t  map, side, cls[MAX_PLAYERS];   /* the settings and picks last used */
    uint8_t  pad[2];
    class_rec_t rec[NUM_CLASSES];
    best_t   best[SAVE_BEST];
    uint32_t credits, earned;               /* to spend, and earned in all */
    uint8_t  nowned, stock;                 /* ships owned; stock: everyone sails stock ships */
    owned_t  owned[SAVE_OWNED];             /* the captain's ships, each with her own upgrades */
    uint8_t  reserved[10];
    uint16_t sum;
} profile_t;

extern profile_t profiles[SAVE_PROFILES];
extern int cur_profile;                     /* -1: none chosen (nothing is recorded) */

void save_init(void);
bool save_chip(void);                       /* a save chip is present */
bool save_busy(void);                       /* the EEPROM is still being written */

/* Use profile i: its settings and picks come back. */
void save_select(int i);
void save_new(int i, const char *name);
void save_rename(int i, const char *name);
void save_delete(int i);
/* The current settings and picks into the current profile. */
void save_settings(void);
/* After a battle: the local player's ship into the current profile. */
void save_record_battle(void);

/* The owned ship a player sails as class cls (the first of that class), or -1. */
int  save_ship_of(const profile_t *p, int cls);
/* Before a battle: the players' upgrades from the current captain. */
void save_load_upgrades(void);
/* The current captain's upgrades for her ship of class cls (0 = stock, or no captain). */
upg_t save_upg_of(int cls);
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
