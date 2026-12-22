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

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint8_t  version, used;
    char     name[SAVE_NAME_LEN];
    uint8_t  map, side, cls[MAX_PLAYERS];   /* the settings and picks last used */
    uint8_t  pad[2];
    class_rec_t rec[NUM_CLASSES];
    best_t   best[SAVE_BEST];
    uint8_t  reserved[116];                 /* kept for credits and upgrades */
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

/* Totals over every class. */
void save_totals(const profile_t *p, class_rec_t *out);

/* Controller Pak, in P1's controller. Returns 0 or an error text. */
const char *save_cpak_export(int i);
/* Lists the captains on the Pak: up to max names; returns how many, or -1. */
int  save_cpak_list(char names[][SAVE_NAME_LEN + 1], int max);
const char *save_cpak_import(int i, const char *name);

#endif
