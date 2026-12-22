/*
 * Naval Combat Operations - saves (see save.h).
 *
 * SRAM layout (32 KB): a 16-byte header (magic, version, the last captain
 * used), then the three 2 KB profiles. Each profile carries a checksum; one
 * that fails it reads as empty. A profile is written when it changes (a DMA
 * of 2 KB, well under a millisecond).
 */
#include <libdragon.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <math.h>
#include "save.h"
#include "netplay.h"
#include "battle.h"
#include "campaign.h"

#define SAVE_MAGIC   0x4E43             /* "NC" */
#define SAVE_VERSION 2
#define HDR_BYTES    16
#define SRAM_BYTES   (HDR_BYTES + SAVE_PROFILES * (int)sizeof(profile_t))

_Static_assert(sizeof(profile_t) == 2048, "profile layout changed: bump SAVE_VERSION and the reserved bytes");
_Static_assert(SRAM_BYTES <= 32768, "profiles don't fit 32 KB of SRAM");

profile_t profiles[SAVE_PROFILES];
bool battle_pays;
payout_t last_pay;
int cur_profile = -1;

static bool chip;
static uint8_t hdr[HDR_BYTES] __attribute__((aligned(16)));
static profile_t image[SAVE_PROFILES];  /* what the SRAM holds */

bool save_chip(void) { return chip; }
bool save_busy(void) { return false; }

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

static void set_header(void)
{
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = SAVE_MAGIC >> 8; hdr[1] = SAVE_MAGIC & 0xFF;
    hdr[2] = SAVE_VERSION;
    hdr[3] = (uint8_t)(cur_profile < 0 ? 0xFF : cur_profile);
}

/* Write the header and whatever profiles changed. */
static void flush(void)
{
    if (!chip) return;
    static uint8_t last_hdr[HDR_BYTES];
    if (memcmp(hdr, last_hdr, HDR_BYTES)) { sram_write(hdr, 0, HDR_BYTES); memcpy(last_hdr, hdr, HDR_BYTES); }
    for (int i = 0; i < SAVE_PROFILES; i++) {
        if (profiles[i].used) profiles[i].sum = checksum(&profiles[i]);
        if (!memcmp(&profiles[i], &image[i], sizeof(profile_t))) continue;
        sram_write(&profiles[i], HDR_BYTES + i * sizeof(profile_t), sizeof(profile_t));
        image[i] = profiles[i];
    }
}

void save_init(void)
{
    memset(profiles, 0, sizeof(profiles));
    sram_init();
    chip = sram_detect() >= SRAM_BYTES;
    if (!chip) { debugf("NCO: no SRAM: nothing will be saved\n"); return; }
    sram_read(hdr, 0, HDR_BYTES);
    for (int i = 0; i < SAVE_PROFILES; i++) {
        sram_read(&image[i], HDR_BYTES + i * sizeof(profile_t), sizeof(profile_t));
        profiles[i] = image[i];
        if (!valid(&profiles[i])) {
            memset(&profiles[i], 0, sizeof(profile_t));
            memset(&image[i], 0xEE, sizeof(profile_t));      /* unknown: the first save writes it all */
        }
    }
    bool ours = ((hdr[0] << 8) | hdr[1]) == SAVE_MAGIC && hdr[2] == SAVE_VERSION;
    int last = hdr[3];
    if (!ours) set_header();
    if (ours && last < SAVE_PROFILES && profiles[last].used) save_select(last);
    else flush();
}

static void apply(const profile_t *p)
{
    set_map(p->map < NUM_MAPS && !map_get(p->map)->camp ? p->map : 0);
    int side = p->side & 1;
    p1_side = side;
    for (int k = 0; k < MAX_PLAYERS; k++) {
        int c = p->cls[k];
        if (c < NUM_CLASSES && SHIPS[c].playable && SIDE_OF_NATION(SHIPS[c].nation) == seat_side_of(k)
            && (k > 0 || save_owned(p, c, p->hull[k]) >= 0)) {
            player_class[k] = c;
            player_hull[k] = p->hull[k] < class_hulls(c) ? p->hull[k] : 0;
        }
        else if (SIDE_OF_NATION(SHIPS[player_class[k]].nation) != seat_side_of(k)) {
            player_class[k] = next_class(seat_side_of(k), player_class[k], 1);
            player_hull[k] = 0;
        }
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

/* A new captain's ships: one of each of the base classes. */
static void starter_fleet(profile_t *p)
{
    p->nowned = 0;
    for (int c = 0; c < NUM_BASE_CLASSES && p->nowned < SAVE_OWNED; c++)
        if (SHIPS[c].playable) p->owned[p->nowned++] = (owned_t){ .cls = (uint8_t)c };
}

int save_owned(const profile_t *p, int cls, int hull)
{
    for (int k = 0; k < p->nowned && k < SAVE_OWNED; k++)
        if (p->owned[k].cls == cls && (hull < 0 || p->owned[k].hull == hull)) return k;
    return -1;
}

bool save_can_sail(int cls)
{
    if (cls < 0 || cls >= NUM_CLASSES || !SHIPS[cls].playable) return false;
    if (cur_profile < 0) return cls < NUM_BASE_CLASSES;
    return save_owned(&profiles[cur_profile], cls, -1) >= 0;
}

int save_first_hull(int cls)
{
    if (cur_profile < 0) return 0;
    int k = save_owned(&profiles[cur_profile], cls, -1);
    return k >= 0 ? profiles[cur_profile].owned[k].hull : 0;
}

upg_t save_upg_of(int cls, int hull)
{
    if (cur_profile < 0) return 0;
    int k = save_owned(&profiles[cur_profile], cls, hull);
    return k >= 0 ? owned_upg(&profiles[cur_profile].owned[k]) : 0;
}

void save_load_upgrades(void)
{
    for (int k = 0; k < MAX_PLAYERS; k++) player_upg[k] = 0;
    stock_ships = false;
    if (cur_profile < 0) return;
    const profile_t *p = &profiles[cur_profile];
    stock_ships = p->stock != 0;
    player_upg[0] = save_upg_of(player_class[0], player_hull[0]);
}

uint32_t ship_price(int cls)
{
    static const uint32_t BY_TYPE[NUM_TYPES] = { 20000, 9000, 4000, 18000, 5000 };
    return BY_TYPE[SHIPS[cls].type];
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

/* For sale: the ships the captain's campaign wins have unlocked, each
 * battle's reward (campaign.h), not yet in the fleet. */
bool save_for_sale(const profile_t *p, int cls, int hull)
{
    if (cls < 0 || cls >= NUM_CLASSES || !SHIPS[cls].playable || hull < 0 || hull >= class_hulls(cls)) return false;
    if (save_owned(p, cls, hull) >= 0) return false;
    return camp_ship_unlocked(p, cls, hull);
}

const char *save_buy_ship(int cls, int hull)
{
    if (cur_profile < 0) return "NO CAPTAIN";
    profile_t *p = &profiles[cur_profile];
    if (cls < 0 || cls >= NUM_CLASSES || hull < 0 || hull >= class_hulls(cls)) return "NO SUCH SHIP";
    if (save_owned(p, cls, hull) >= 0) return "ALREADY IN YOUR FLEET";
    if (!save_for_sale(p, cls, hull)) return "WIN HER BATTLE IN THE CAMPAIGN FIRST";
    if (p->nowned >= SAVE_OWNED) return "YOUR FLEET IS FULL";
    const char *e = spend(p, ship_price(cls));
    if (e) return e;
    p->owned[p->nowned++] = (owned_t){ .cls = (uint8_t)cls, .hull = (uint8_t)hull };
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
    p->difficulty = DIFF_MEDIUM;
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

void save_set_difficulty(int d)
{
    if (cur_profile < 0 || d < 0 || d >= NUM_DIFF) return;
    profiles[cur_profile].difficulty = (uint8_t)d;
    flush();
}

void save_settings(void)
{
    if (cur_profile < 0) return;
    profile_t *p = &profiles[cur_profile];
    p->map = (uint8_t)g_map_index;
    p->side = (uint8_t)p1_side;
    for (int k = 0; k < MAX_PLAYERS; k++) { p->cls[k] = (uint8_t)player_class[k]; p->hull[k] = (uint8_t)player_hull[k]; }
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
    /* a campaign battle won: on record, and its bonus the first time on that side */
    bool first_win = campaign_active && winner == s->team && !camp_won(p, camp_battle, camp_side);
    if (campaign_active && winner == s->team) camp_record_win(p);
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

    /* credits, only for battles fought from the captain's Dashboard (the
     * campaign and NetCart): the result, damage done for her size, ships
     * sunk and hits */
    payout_t *q = &last_pay;
    memset(q, 0, sizeof(*q));
    q->result = res == RES_WIN ? 1000 : res == RES_DRAW ? 600 : 300;
    float rel = SHIPS[cls].hp > 0.0f ? st->dealt / SHIPS[cls].hp : 0.0f;       /* her own hull's worth of damage = 1 */
    q->damage = (uint32_t)(fminf(rel, 3.0f) * 1000.0f);
    q->sunk = 400u * st->kills;
    q->hits = 5u * hits;
    /* ships commanded by people pay double for damage and three times for sinking */
    float rel_h = SHIPS[cls].hp > 0.0f ? st->dealt_h / SHIPS[cls].hp : 0.0f;
    q->human = (uint32_t)(fminf(rel_h, 3.0f) * 1000.0f) + 800u * st->kills_h;
    uint32_t pay = q->result + q->damage + q->sunk + q->hits + q->human;
    if (net_role != NET_OFF) { q->online = pay / 2; pay += q->online; }       /* online battles: half as much again */
    if (first_win) { q->bonus = CAMP[camp_battle].bonus; pay += q->bonus; }
    q->pct = campaign_active ? camp_pay_pct(p) : 100;                         /* the campaign: by difficulty */
    pay = pay * q->pct / 100;
    q->unlocked = first_win;
    if (!battle_pays) { q->none = true; pay = 0; }
    q->total = pay;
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

/* A captain copied to a Pak by alpha 0.10 (EEPROM saves, 600 bytes): the
 * same fields, 20 classes, 24 owned ships of 4 bytes, no hulls. */
#define V1_BYTES 600
typedef struct __attribute__((packed)) {
    uint16_t magic; uint8_t version, used; char name[SAVE_NAME_LEN];
    uint8_t map, side, cls[MAX_PLAYERS], pad[2];
    class_rec_t rec[NUM_BASE_CLASSES]; best_t best[SAVE_BEST];
    uint32_t credits, earned; uint8_t nowned, stock;
    struct __attribute__((packed)) { uint8_t cls, upg[3]; } owned[24];
    uint8_t reserved[10]; uint16_t sum;
} profile_v1_t;
_Static_assert(sizeof(profile_v1_t) == V1_BYTES, "v1 layout");

static bool convert_v1(profile_t *p)
{
    profile_v1_t o;
    memcpy(&o, p, sizeof(o));
    const uint8_t *b = (const uint8_t *)&o;
    uint16_t sum = 0x5A5A;
    for (size_t i = 0; i < offsetof(profile_v1_t, sum); i++) sum = (uint16_t)((sum << 1 | sum >> 15) ^ b[i]);
    if (o.magic != SAVE_MAGIC || o.version != 1 || o.used != 1 || o.sum != sum) return false;
    memset(p, 0, sizeof(*p));
    p->magic = SAVE_MAGIC; p->version = SAVE_VERSION; p->used = 1;
    memcpy(p->name, o.name, SAVE_NAME_LEN);
    p->map = o.map; p->side = o.side; memcpy(p->cls, o.cls, MAX_PLAYERS);
    p->stock = o.stock; p->difficulty = DIFF_MEDIUM;
    memcpy(p->rec, o.rec, sizeof(o.rec)); memcpy(p->best, o.best, sizeof(o.best));
    p->credits = o.credits; p->earned = o.earned;
    for (int k = 0; k < o.nowned && k < 24; k++)
        p->owned[p->nowned++] = (owned_t){ .cls = o.owned[k].cls, .upg = { o.owned[k].upg[0], o.owned[k].upg[1], o.owned[k].upg[2], 0 } };
    if (!p->nowned) starter_fleet(p);
    p->sum = checksum(p);
    return true;
}

const char *save_cpak_import(int i, const char *name)
{
    if (i < 0 || i >= SAVE_PROFILES) return "NO SUCH SLOT";
    const char *err = pak_mount();
    if (err) return err;
    char path[64];
    note_path(path, sizeof(path), name);
    static profile_t p;
    FILE *f = fopen(path, "rb");
    size_t got = f ? fread(&p, 1, sizeof(p), f) : 0;
    if (f) fclose(f);
    pak_unmount();
    if (got == V1_BYTES && convert_v1(&p)) got = sizeof(p);
    if (got != sizeof(p) || !valid(&p)) return "THAT NOTE IS DAMAGED";
    profiles[i] = p;
    save_select(i);
    return NULL;
}
