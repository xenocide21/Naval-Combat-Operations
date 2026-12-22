/*
 * Naval Combat Operations - saves (see save.h).
 *
 * EEPROM layout (16 Kbit, 2048 bytes in 8-byte blocks): a header block
 * (magic, the last captain used), then the three profiles. Each profile
 * carries a checksum; one that fails it reads as empty. Writes go out in the
 * background, and only the blocks that changed are written.
 */
#include <libdragon.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <math.h>
#include <joybus.h>
#include "save.h"
#include "netplay.h"
#include "battle.h"

#define SAVE_MAGIC   0x4E43             /* "NC" */
#define SAVE_VERSION 1
#define HDR_BYTES    8
#define EEP_BYTES    (HDR_BYTES + SAVE_PROFILES * (int)sizeof(profile_t))

_Static_assert(sizeof(profile_t) == 600, "profile layout changed: bump SAVE_VERSION and the reserved bytes");
_Static_assert(EEP_BYTES <= 2048, "profiles don't fit a 16 Kbit EEPROM");

profile_t profiles[SAVE_PROFILES];
int cur_profile = -1;

static bool chip;
static uint8_t image[EEP_BYTES];        /* what the EEPROM holds */
static uint8_t hdr[HDR_BYTES];

bool save_chip(void) { return chip; }
bool save_busy(void) { return chip && eeprom_is_busy(); }

static void starter_fleet(profile_t *p);

static uint16_t checksum(const profile_t *p)
{
    const uint8_t *b = (const uint8_t *)p;
    uint16_t s = 0x5A5A;
    for (size_t i = 0; i < offsetof(profile_t, sum); i++) s = (uint16_t)((s << 1 | s >> 15) ^ b[i]);
    return s;
}

static bool valid(const profile_t *p)
{
    return p->magic == SAVE_MAGIC && p->version == SAVE_VERSION && p->used == 1 && p->sum == checksum(p);
}

/* Write whatever differs from what the EEPROM holds, block by block. */
static void flush(void)
{
    if (!chip) return;
    uint8_t want[EEP_BYTES];
    memcpy(want, hdr, HDR_BYTES);
    for (int i = 0; i < SAVE_PROFILES; i++) {
        if (profiles[i].used) profiles[i].sum = checksum(&profiles[i]);
        memcpy(want + HDR_BYTES + i * sizeof(profile_t), &profiles[i], sizeof(profile_t));
    }
    for (int b = 0; b < EEP_BYTES; b += 8) {
        if (memcmp(want + b, image + b, 8) == 0) continue;
        int e = b + 8;                               /* a run of changed blocks in one write */
        while (e < EEP_BYTES && memcmp(want + e, image + e, 8) != 0) e += 8;
        eeprom_write_bytes(want + b, b, e - b);
        memcpy(image + b, want + b, e - b);
        b = e - 8;
    }
}

/* One 8-byte block, read the standard way: command 4, 2 bytes out, 8 back.
 * (libdragon's own read asks for a ninth, status byte, which emulators such as
 * mupen64plus refuse, so every read came back as zeros.) */
static void read_block(int block, uint8_t *dest)
{
    uint8_t send[2] = { 0x04, (uint8_t)block };
    joybus_exec_cmd(4, sizeof(send), 8, send, dest);
}

static void set_header(void)
{
    hdr[0] = SAVE_MAGIC >> 8; hdr[1] = SAVE_MAGIC & 0xFF;
    hdr[2] = SAVE_VERSION;
    hdr[3] = (uint8_t)(cur_profile < 0 ? 0xFF : cur_profile);
}

void save_init(void)
{
    memset(profiles, 0, sizeof(profiles));
    eeprom_type_t t = eeprom_present();
    chip = t == EEPROM_16K;
    if (!chip) { debugf("NCO: no 16K EEPROM (%d): nothing will be saved\n", (int)t); return; }
    for (int b = 0; b < EEP_BYTES / 8; b++) read_block(b, image + b * 8);
    memcpy(hdr, image, HDR_BYTES);
    for (int i = 0; i < SAVE_PROFILES; i++) {
        memcpy(&profiles[i], image + HDR_BYTES + i * sizeof(profile_t), sizeof(profile_t));
        /* not a profile: what the chip holds there is unknown (a new chip can read back other
         * than it holds), so the first save writes all of it */
        if (valid(&profiles[i]) && profiles[i].nowned == 0) starter_fleet(&profiles[i]);   /* saved before ships were owned */
        if (!valid(&profiles[i])) {
            memset(&profiles[i], 0, sizeof(profile_t));
            memset(image + HDR_BYTES + i * sizeof(profile_t), 0xEE, sizeof(profile_t));
        }
    }
    bool ours = ((hdr[0] << 8) | hdr[1]) == SAVE_MAGIC && hdr[2] == SAVE_VERSION;
    if (!ours) memset(image, 0xEE, HDR_BYTES);
    if (ours && hdr[3] < SAVE_PROFILES && profiles[hdr[3]].used) save_select(hdr[3]);
}

static void apply(const profile_t *p)
{
    set_map(p->map < NUM_MAPS ? p->map : 0);
    int side = p->side & 1;
    p1_side = side;
    for (int k = 0; k < MAX_PLAYERS; k++) {
        int c = p->cls[k];
        if (c < NUM_CLASSES && SHIPS[c].playable && SIDE_OF_NATION(SHIPS[c].nation) == seat_side_of(k))
            player_class[k] = c;
        else if (SIDE_OF_NATION(SHIPS[player_class[k]].nation) != seat_side_of(k))
            player_class[k] = next_class(seat_side_of(k), player_class[k], 1);
    }
}

void save_select(int i)
{
    if (i < 0 || i >= SAVE_PROFILES || !profiles[i].used) return;
    cur_profile = i;
    apply(&profiles[i]);
    set_header();
    flush();
}

static void set_name(profile_t *p, const char *name)
{
    memset(p->name, 0, sizeof(p->name));
    strncpy(p->name, name, SAVE_NAME_LEN);
}

/* A new captain's ships: one of each class in the game. */
static void starter_fleet(profile_t *p)
{
    p->nowned = 0;
    for (int c = 0; c < NUM_CLASSES && p->nowned < SAVE_OWNED; c++)
        if (SHIPS[c].playable) p->owned[p->nowned++] = (owned_t){ .cls = (uint8_t)c };
}

int save_ship_of(const profile_t *p, int cls)
{
    for (int k = 0; k < p->nowned && k < SAVE_OWNED; k++) if (p->owned[k].cls == cls) return k;
    return -1;
}

upg_t save_upg_of(int cls)
{
    if (cur_profile < 0) return 0;
    int k = save_ship_of(&profiles[cur_profile], cls);
    return k >= 0 ? owned_upg(&profiles[cur_profile].owned[k]) : 0;
}

void save_load_upgrades(void)
{
    for (int k = 0; k < MAX_PLAYERS; k++) player_upg[k] = 0;
    stock_ships = false;
    if (cur_profile < 0) return;
    const profile_t *p = &profiles[cur_profile];
    stock_ships = p->stock != 0;
    int k = save_ship_of(p, player_class[0]);
    if (k >= 0) player_upg[0] = owned_upg(&p->owned[k]);
}

static const char *spend(profile_t *p, uint32_t cost)
{
    if (p->credits < cost) return "NOT ENOUGH CREDITS";
    p->credits -= cost;
    return NULL;
}

const char *save_buy_crew(int k, int track)
{
    if (cur_profile < 0) return "NO CAPTAIN";
    profile_t *p = &profiles[cur_profile];
    if (k < 0 || k >= p->nowned || track < 0 || track >= NUM_CREW) return "NO SUCH SHIP";
    int lv = upg_crew(owned_upg(&p->owned[k]), track);
    if (lv >= 3) return "FULLY TRAINED";
    const char *e = spend(p, COST_CREW(lv + 1));
    if (e) return e;
    owned_set_upg(&p->owned[k], upg_set_crew(owned_upg(&p->owned[k]), track, lv + 1));
    flush();
    return NULL;
}

const char *save_buy_refit(int k)
{
    if (cur_profile < 0) return "NO CAPTAIN";
    profile_t *p = &profiles[cur_profile];
    if (k < 0 || k >= p->nowned) return "NO SUCH SHIP";
    if (!has_refit[p->owned[k].cls]) return "SHE HAD NO LATER REFIT";
    if (owned_upg(&p->owned[k]) & UPG_REFIT) return "ALREADY REFITTED";
    const char *e = spend(p, COST_REFIT);
    if (e) return e;
    owned_set_upg(&p->owned[k], owned_upg(&p->owned[k]) | UPG_REFIT);
    flush();
    return NULL;
}

const char *save_buy_tier(int k, int tier, int choice)
{
    if (cur_profile < 0) return "NO CAPTAIN";
    profile_t *p = &profiles[cur_profile];
    if (k < 0 || k >= p->nowned || tier < 0 || tier >= NUM_TIERS) return "NO SUCH SHIP";
    if (choice < 1 || choice > MAX_TIER_CHOICES || !TIER_CHOICE[tier][choice - 1].name) return "NO SUCH FIT";
    upg_t u = owned_upg(&p->owned[k]);
    if (tier > 0 && !upg_tier(u, tier - 1)) return "FIT THE TIER BEFORE FIRST";
    if (upg_tier(u, tier) == choice) return "ALREADY FITTED";
    const char *e = spend(p, TIER_COST[tier]);
    if (e) return e;
    owned_set_upg(&p->owned[k], upg_set_tier(u, tier, choice));
    flush();
    return NULL;
}

int last_payout = -1;

void save_new(int i, const char *name)
{
    if (i < 0 || i >= SAVE_PROFILES) return;
    profile_t *p = &profiles[i];
    memset(p, 0, sizeof(*p));
    p->magic = SAVE_MAGIC; p->version = SAVE_VERSION; p->used = 1;
    set_name(p, name);
    starter_fleet(p);
    cur_profile = i;
    save_settings();                    /* starts from what's on the menus now */
    set_header();
    flush();
}

void save_rename(int i, const char *name)
{
    if (i < 0 || i >= SAVE_PROFILES || !profiles[i].used) return;
    set_name(&profiles[i], name);
    flush();
}

void save_delete(int i)
{
    if (i < 0 || i >= SAVE_PROFILES) return;
    memset(&profiles[i], 0, sizeof(profile_t));
    if (cur_profile == i) cur_profile = -1;
    set_header();
    flush();
}

void save_settings(void)
{
    if (cur_profile < 0) return;
    profile_t *p = &profiles[cur_profile];
    p->map = (uint8_t)g_map_index;
    p->side = (uint8_t)p1_side;
    for (int k = 0; k < MAX_PLAYERS; k++) p->cls[k] = (uint8_t)player_class[k];
    flush();
}

void save_totals(const profile_t *p, class_rec_t *t)
{
    memset(t, 0, sizeof(*t));
    for (int c = 0; c < NUM_CLASSES; c++) {
        const class_rec_t *r = &p->rec[c];
        t->battles += r->battles; t->wins += r->wins; t->losses += r->losses; t->sunk += r->sunk;
        t->dealt += r->dealt; t->shots += r->shots; t->hits += r->hits;
    }
}

static uint16_t add16(uint16_t a, unsigned b) { unsigned s = a + b; return s > 0xFFFF ? 0xFFFF : (uint16_t)s; }
static uint32_t add32(uint32_t a, uint32_t b) { uint32_t s = a + b; return s < a ? 0xFFFFFFFFu : s; }

void save_record_battle(void)
{
    last_payout = -1;
    if (cur_profile < 0 || num_players < 1) return;
    profile_t *p = &profiles[cur_profile];
    const ship_t *s = &ships[player_ship[0]];
    int cls = s->c->idx;
    if (cls < 0 || cls >= NUM_CLASSES) return;
    const battle_stats_t *st = &s->st;
    int res = winner == 2 ? RES_DRAW : winner == s->team ? RES_WIN : RES_LOSS;
    unsigned shots = st->shots + st->sec_shots + st->torps + st->bombs + st->dcs;
    unsigned hits = st->hits + st->sec_hits + st->torp_hits + st->bomb_hits + st->dc_hits;
    uint32_t dealt = st->dealt > 0.0f ? (uint32_t)(st->dealt * 10.0f + 0.5f) : 0;   /* as the battle summary shows it */

    class_rec_t *r = &p->rec[cls];
    r->battles = add16(r->battles, 1);
    if (res == RES_WIN) r->wins = add16(r->wins, 1);
    if (res == RES_LOSS) r->losses = add16(r->losses, 1);
    r->sunk = add16(r->sunk, st->kills);
    r->dealt = add32(r->dealt, dealt);
    r->shots = add32(r->shots, shots);
    r->hits = add32(r->hits, hits);

    /* credits: the result, damage done for her size, ships sunk and hits */
    uint32_t pay = res == RES_WIN ? 1000 : res == RES_DRAW ? 600 : 300;
    float rel = SHIPS[cls].hp > 0.0f ? st->dealt / SHIPS[cls].hp : 0.0f;       /* her own hull's worth of damage = 1 */
    pay += (uint32_t)(fminf(rel, 3.0f) * 1000.0f);
    pay += 400u * st->kills + 5u * hits;
    /* ships commanded by people pay double for damage and three times for sinking */
    float rel_h = SHIPS[cls].hp > 0.0f ? st->dealt_h / SHIPS[cls].hp : 0.0f;
    pay += (uint32_t)(fminf(rel_h, 3.0f) * 1000.0f) + 800u * st->kills_h;
    if (net_role != NET_OFF) pay += pay / 2;                   /* online battles: half as much again */
    p->credits = add32(p->credits, pay);
    p->earned = add32(p->earned, pay);
    last_payout = (int)pay;

    class_rec_t tot;
    save_totals(p, &tot);
    best_t b = { .cls = (uint8_t)cls, .map = (uint8_t)g_map_index, .result = (uint8_t)res, .sunk = st->kills,
                 .dealt = dealt > 0xFFFF ? 0xFFFF : (uint16_t)dealt, .number = tot.battles,
                 .shots = shots > 0xFFFF ? 0xFFFF : (uint16_t)shots, .hits = hits > 0xFFFF ? 0xFFFF : (uint16_t)hits };
    /* best: most damage done, then most sunk; empty slots have number 0 */
    for (int k = 0; k < SAVE_BEST; k++) {
        best_t *o = &p->best[k];
        bool better = o->number == 0 || b.dealt > o->dealt || (b.dealt == o->dealt && b.sunk > o->sunk);
        if (!better) continue;
        memmove(&p->best[k + 1], &p->best[k], (SAVE_BEST - 1 - k) * sizeof(best_t));
        p->best[k] = b;
        break;
    }
    save_settings();                    /* writes it all */
}

/* ---------------------------------------------------------------- Controller Pak
 * A captain is one note, "NNCE.XZ-NCO <NAME>": the profile as it is stored
 * on the cartridge. */
#define PAK_PREFIX "cpak1:/"
#define NOTE_GAME  "NNCE.XZ-NCO "

static const char *pak_mount(void)
{
    joypad_accessory_type_t a = joypad_get_accessory_type(JOYPAD_PORT_1);
    if (a != JOYPAD_ACCESSORY_TYPE_CONTROLLER_PAK) return "NO CONTROLLER PAK IN P1'S CONTROLLER";
    if (cpakfs_mount(JOYPAD_PORT_1, PAK_PREFIX) < 0) return errno == ENODEV ? "CONTROLLER PAK NOT FORMATTED" : "CONTROLLER PAK ERROR";
    return NULL;
}
static void pak_unmount(void) { cpakfs_unmount(JOYPAD_PORT_1); }

static void note_path(char *out, size_t n, const char *name)
{
    snprintf(out, n, PAK_PREFIX NOTE_GAME "%s", name);
}

const char *save_cpak_export(int i)
{
    if (i < 0 || i >= SAVE_PROFILES || !profiles[i].used) return "NO CAPTAIN IN THAT SLOT";
    const char *err = pak_mount();
    if (err) return err;
    profile_t p = profiles[i];
    p.sum = checksum(&p);
    char name[SAVE_NAME_LEN + 1] = { 0 };
    memcpy(name, p.name, SAVE_NAME_LEN);
    char path[64];
    note_path(path, sizeof(path), name);
    FILE *f = fopen(path, "wb");
    if (!f) { pak_unmount(); return errno == ENOSPC || errno == EMFILE ? "CONTROLLER PAK FULL" : "COULDN'T WRITE THE PAK"; }
    size_t w = fwrite(&p, 1, sizeof(p), f);
    int c = fclose(f);
    pak_unmount();
    if (w != sizeof(p) || c != 0) return errno == ENOSPC ? "CONTROLLER PAK FULL" : "COULDN'T WRITE THE PAK";
    return NULL;
}

int save_cpak_list(char names[][SAVE_NAME_LEN + 1], int max)
{
    if (pak_mount()) return -1;
    int n = 0;
    dir_t d;
    const size_t pre = strlen(NOTE_GAME);
    for (int r = dir_findfirst(PAK_PREFIX, &d); r == 0 && n < max; r = dir_findnext(PAK_PREFIX, &d)) {
        if (strncmp(d.d_name, NOTE_GAME, pre) != 0) continue;
        size_t len = strnlen(d.d_name + pre, SAVE_NAME_LEN);
        memcpy(names[n], d.d_name + pre, len);
        names[n][len] = 0;
        n++;
    }
    pak_unmount();
    return n;
}

const char *save_cpak_import(int i, const char *name)
{
    if (i < 0 || i >= SAVE_PROFILES) return "NO SUCH SLOT";
    const char *err = pak_mount();
    if (err) return err;
    char path[64];
    note_path(path, sizeof(path), name);
    profile_t p;
    FILE *f = fopen(path, "rb");
    size_t got = f ? fread(&p, 1, sizeof(p), f) : 0;
    if (f) fclose(f);
    pak_unmount();
    if (got != sizeof(p) || !valid(&p)) return "THAT NOTE IS DAMAGED";
    profiles[i] = p;
    save_select(i);
    return NULL;
}
