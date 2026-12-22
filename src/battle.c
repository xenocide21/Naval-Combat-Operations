/*
 * Naval Combat Operations - battle state and battle setup.
 */
#include <libdragon.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "battle.h"
#include "save.h"
#include "sim.h"
#include "perf.h"
#include "damage.h"
#include "torpedo.h"
#include "sub.h"
#include "air.h"
#include <math.h>

/* ---------------------------------------------------------------- tables */

const char *const TELEGRAPH_NAME[NUM_TELEGRAPH] = {
    "FULL ASTERN", "HALF ASTERN", "ALL STOP", "SLOW AHEAD", "HALF AHEAD", "STANDARD", "FULL AHEAD"
};
const float TELEGRAPH_FRAC[NUM_TELEGRAPH] = { -0.45f, -0.25f, 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };

/* ---------------------------------------------------------------- state */

ship_t ships[MAX_SHIPS];
shell_t shells[MAX_SHELLS];
particle_t parts[MAX_PARTICLES];

int game_state = ST_TITLE;
int g_map_index = START_MAP;
void set_map(int i)
{
    g_map_index = ((i % NUM_MAPS) + NUM_MAPS) % NUM_MAPS;
    g_map = map_get(g_map_index);
}
int next_quick_map(int i, int dir)
{
    for (int k = 1; k <= NUM_MAPS; k++) {
        int m = ((i + dir * k) % NUM_MAPS + NUM_MAPS) % NUM_MAPS;
        if (!map_get(m)->camp) return m;
    }
    return 0;
}
int next_any_map(int i, int dir)               /* NetCart: the real-world seas too */
{
    return ((i + dir) % NUM_MAPS + NUM_MAPS) % NUM_MAPS;
}

/* On a real-world map the fleets' start may be ashore: move along the line,
 * then nearer the middle, to open water with room around the hull. */
static bool spot_clear(float x, float z)
{
    for (int a = 0; a < 8; a++) {
        float ang = a * (PI_F / 4.0f);
        if (island_hit(x + 200.0f * sinf(ang), 0.0f, z + 200.0f * cosf(ang), NULL)) return false;
    }
    return !island_hit(x, 0.0f, z, NULL);
}
static void clear_spawn(float *x, float *z)
{
    if (!g_map->camp || spot_clear(*x, *z)) return;
    for (int zs = 0; zs < 8; zs++) {
        float zz = *z * (1.0f - zs * 0.1f);
        for (int k = 1; k <= 60; k++) {
            float xx = *x + ((k & 1) ? 1.0f : -1.0f) * ((k + 1) / 2) * 80.0f;
            if (spot_clear(xx, zz)) { *x = xx; *z = zz; return; }
        }
    }
}
bool paused = false;

int num_ships = 2;
int num_players = 1;
int player_ship[MAX_PLAYERS];
bool joined[MAX_PLAYERS] = { true, false, false, false };
int winner = -1;

/* ---------------------------------------------------------------- setup */

/* ---------------------------------------------------------------- upgrades
 * Crew training, each level: gunnery tightens the fall of shot 8%, loading
 * cuts reloads 5%, damage control speeds repairs, fire fighting and pumping
 * 20%, engineering cuts the speed an engine hit costs 20%. The dockyard tiers
 * below. All are game figures, not history; untrained and stock, every
 * factor is exactly 1, so a stock ship fights as before. */
const char *const TIER_NAME[NUM_TIERS] = { "I PROPULSION", "II FIRE CONTROL", "III PROTECTION", "IV ARMAMENT" };
const uint32_t TIER_COST[NUM_TIERS] = { 2000, 4000, 7000, 10000 };
const tier_choice_t TIER_CHOICE[NUM_TIERS][MAX_TIER_CHOICES] = {
    [TIER_PROP] = { { "TURBINE OVERHAUL", "TOP SPEED +4%" },
                    { "STEERING GEAR",    "TURNING CIRCLE -15%" },
                    { "BALANCED REFIT",   "SPEED +2%, TURNING -7%" } },
    [TIER_FIRE] = { { "TURRET DRIVES",    "TURRET TRAINING +30%" },
                    { "RANGEFINDERS",     "MAIN DISPERSION -10%" },
                    { "SECONDARY DIRECTOR", "SECONDARY RELOAD -15%" } },
    [TIER_PROT] = { { "ADDED PLATING",    "DAMAGE TAKEN -8%" },
                    { "SUBDIVISION",      "FLOODING DAMAGE -35%" } },
    [TIER_ARM]  = { { "HEAVY SHELLS",     "MAIN DAMAGE +10%" },
                    { "CAPPED AP",        "PENETRATION +12%" },
                    { "READY RACKS",      "MAIN RELOAD -8%" } },
};

int upg_rating(int cls, upg_t u)
{
    int r = 100;
    if ((u & UPG_REFIT) && has_refit[cls]) r += 15;
    for (int t = 0; t < NUM_CREW; t++) r += 4 * upg_crew(u, t);
    for (int t = 0; t < NUM_TIERS; t++) if (upg_tier(u, t)) r += 8 + 4 * t;
    return r;
}

void ship_set_upg(ship_t *s, upg_t u)
{
    s->upg = u;
    s->k_disp   = 1.0f - 0.08f * upg_crew(u, CREW_GUN);
    s->k_reload = 1.0f - 0.05f * upg_crew(u, CREW_LOAD);
    s->k_repair = 1.0f + 0.20f * upg_crew(u, CREW_DC);
    s->k_engine = 1.0f - 0.20f * upg_crew(u, CREW_ENG);
    s->k_sec_reload = s->k_turret = s->k_speed = s->k_turn = s->k_dmg = s->k_pen = s->k_taken = s->k_flood = 1.0f;
    s->k_main_reload = s->k_rf = 1.0f;
    switch (upg_tier(u, TIER_PROP)) {
    case 1: s->k_speed = 1.04f; break;
    case 2: s->k_turn = 0.85f; break;
    case 3: s->k_speed = 1.02f; s->k_turn = 0.93f; break;
    }
    switch (upg_tier(u, TIER_FIRE)) {
    case 1: s->k_turret = 1.30f; break;
    case 2: s->k_rf = 0.90f; break;
    case 3: s->k_sec_reload = 0.85f; break;
    }
    switch (upg_tier(u, TIER_PROT)) {
    case 1: s->k_taken = 0.92f; break;
    case 2: s->k_flood = 0.65f; break;
    }
    switch (upg_tier(u, TIER_ARM)) {
    case 1: s->k_dmg = 1.10f; break;
    case 2: s->k_pen = 1.12f; break;
    case 3: s->k_main_reload = 0.92f; break;
    }
}

upg_t fleet_upg[MAX_SHIPS];
upg_t player_upg[MAX_PLAYERS];
bool stock_ships;

static void reset_ship(ship_t *s, const shipclass_t *c, int team, float x, float z, float h, bool ai)
{
    memset(s, 0, sizeof(*s));
    s->c = c; s->team = team;
    s->x = x; s->z = z; s->h = h;
    s->telegraph = 3;
    s->speed_kn = c->max_knots * TELEGRAPH_FRAC[3];
    s->hp = c->hp;
    s->aim_elev = DEG2RAD(10.0f);
    s->cur_elev = s->aim_elev;
    s->aim_range = range_for_elev(c->shell_speed, s->aim_elev);
    s->zoom = 1;
    s->ai = ai;
    s->cam_shell = -1;
    s->target = -1;
    s->cam_target = -1;
    for (int i = 0; i < WAKE_POINTS; i++) s->wake_age[i] = 99.0f;
    ship_set_upg(s, 0);
    ship_set_hull(s, 0);
    damage_reset(s);
    torp_reset(s);
    sub_reset(s);
    air_ship_reset(s);
    /* AI: no target yet, and ships take turns to think (not all on one frame) */
    int idx = (int)(s - ships);
    s->brain.last_target = -1;
    s->brain.think = 0.05f * (idx % 10);
    s->brain.sec_t = 0.025f * (idx % 10);
    s->brain.aim_t = 0.01f * (idx % 10);
    s->brain.tt_t = 1.0f + 0.1f * (idx % 10);
}

/* Spawn two teams facing each other. Royal Navy ships (King George V class)
 * start in the south heading north, Kriegsmarine (Bismarck class) in the
 * north heading south, in line abreast. */
/* ---- fleets ----
 * Teams: Allies (US and UK ships) vs Axis (German and Japanese). Players 1
 * and 3 sail for the side P1 chose, 2 and 4 for the other, each picking
 * their own ship. AI
 * ships fill each fleet: an AI ship facing a human gets that ship's
 * counterpart (same type, the opposing navy: US against Japan, UK against
 * Germany); others go battleship, carrier, destroyer, cruiser, submarine. */
#ifndef AUTOTEST_PCLASS
#define AUTOTEST_PCLASS (NAT_UK * NUM_TYPES + TYPE_BB)
#endif
int player_class[MAX_PLAYERS] = {
    AUTOTEST_PCLASS, NAT_DE * NUM_TYPES + TYPE_BB,                  /* KGV (unless a test build says otherwise), Bismarck */
    NAT_US * NUM_TYPES + TYPE_BB, NAT_JP * NUM_TYPES + TYPE_BB,     /* Iowa, Yamato  */
};
int player_hull[MAX_PLAYERS];
int fleet_class[MAX_SHIPS];
uint8_t fleet_hull[MAX_SHIPS];

/* The base class of the same type in the other side's matching navy (US for
 * Japan, UK for Germany). */
static int counterpart(int cls) { return (NAT_JP - SHIPS[cls].nation) * NUM_TYPES + SHIPS[cls].type; }

/* Give a ship (cls, hull) its own name. */
void ship_set_hull(ship_t *s, int hull)
{
    int cls = s->c->idx;
    if (hull < 0 || hull >= class_hulls(cls)) hull = 0;
    s->hull = (uint8_t)hull;
    s->name = hull_name(cls, hull); s->sname = hull_short(cls, hull); s->hid = hull_id(cls, hull);
}

int p1_side;
void set_p1_side(int side)
{
    side &= 1;
    if (side == p1_side) return;
    p1_side = side;
    for (int p = 0; p < MAX_PLAYERS; p++) {
        int c = counterpart(player_class[p]);
        if (!SHIPS[c].playable) c = next_class(seat_side_of(p), c, 1);
        player_class[p] = c;
        player_hull[p] = p == 0 ? save_first_hull(c) : 0;
    }
}

/* Next playable base class on a side after cls, stepping by dir (D-pad):
 * for the players with no captain, who sail the ships every captain starts with. */
int next_class(int side, int cls, int dir)
{
    if (cls >= NUM_BASE_CLASSES) cls = counterpart(counterpart(cls));
    for (int k = 0; k < NUM_BASE_CLASSES; k++) {
        cls = (cls + dir + NUM_BASE_CLASSES) % NUM_BASE_CLASSES;
        if (SHIPS[cls].playable && SIDE_OF_NATION(SHIPS[cls].nation) == side) return cls;
    }
    return cls;
}

/* Player p's next ship (D-pad): P1 with a captain goes through the ships
 * the captain owns on her side, others through the base classes. */
void next_ship(int p, int side, int dir)
{
    if (p != 0 || cur_profile < 0) { player_class[p] = next_class(side, player_class[p], dir); player_hull[p] = 0; return; }
    const profile_t *pr = &profiles[cur_profile];
    int list[SAVE_OWNED], n = 0, at = -1;
    for (int k = 0; k < pr->nowned; k++) {
        int c = pr->owned[k].cls;
        if (c >= NUM_CLASSES || !SHIPS[c].playable || SIDE_OF_NATION(SHIPS[c].nation) != side) continue;
        if (c == player_class[0] && pr->owned[k].hull == player_hull[0]) at = n;
        list[n++] = k;
    }
    if (!n) return;
    int k = list[at < 0 ? 0 : (at + dir + n) % n];
    player_class[0] = pr->owned[k].cls; player_hull[0] = pr->owned[k].hull;
}

/* human[slot] = class or -1; fills fleet_class for both teams */
void plan_fleets(int per_team, const int *human)
{
    static const int FILL[5] = { TYPE_BB, TYPE_CV, TYPE_DD, TYPE_CR, TYPE_SS };
    for (int team = 0; team < 2; team++) {
        const int nat[2] = { team ? NAT_DE : NAT_UK, team ? NAT_JP : NAT_US };
        int first = -1;                               /* the side's first human sets its lead navy */
        for (int k = 0; k < per_team && first < 0; k++) if (human[team * per_team + k] >= 0) first = SHIPS[human[team * per_team + k]].nation;
        for (int k = 0; k < per_team; k++) {
            int idx = team * per_team + k, opp = (1 - team) * per_team + k;
            if (human[idx] >= 0)      fleet_class[idx] = human[idx];
            else if (human[opp] >= 0) fleet_class[idx] = counterpart(human[opp]);
            else {
                int n = nat[k & 1];
                if (first >= 0) n = (k & 1) ? (first == nat[0] ? nat[1] : nat[0]) : first;
                fleet_class[idx] = n * NUM_TYPES + FILL[k % 5];
            }
        }
    }
}

/* Ship select: one ship alone, stopped, guns trained fore and aft, for the
 * close-up view (render.c's showroom camera). */
void showroom_setup(int cls, int hull, upg_t u)
{
    const shipclass_t *c = class_fit(cls, u);
    num_ships = 1;
    reset_ship(&ships[0], c, SIDE_OF_NATION(c->nation), 0.0f, 0.0f, 0.0f, false);
    ship_set_hull(&ships[0], hull);
    ships[0].telegraph = TELEGRAPH_STOP;
    ships[0].speed_kn = 0.0f;
    ships[0].player = -1;
    ships[0].aim_elev = ships[0].cur_elev = DEG2RAD(3.0f);
}

/* A clear sea: no shells, smoke, torpedoes, contacts or aircraft. */
blog_t blog[BLOG_N];
int blog_n;

void battle_log(const char *fmt, ...)
{
    if (blog_n >= BLOG_N) {                /* full: drop the oldest */
        memmove(&blog[0], &blog[1], sizeof(blog_t) * (BLOG_N - 1));
        blog_n = BLOG_N - 1;
    }
    blog_t *e = &blog[blog_n++];
    e->t = battle_time;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(e->text, sizeof(e->text), fmt, ap);
    va_end(ap);
}

void battle_clear(void)
{
    blog_n = 0;
    battle_time = 0.0f;
    memset(shells, 0, sizeof(shells));
    memset(parts, 0, sizeof(parts));
    memset(torps, 0, sizeof(torps));
    sonar_reset();
    air_reset();
    g_night = false;                 /* campaign.c sets it for a battle fought in the dark */
    num_players = 0;
    for (int t = 0; t < 2; t++) { ai_err[t] = 1.0f; dmg_taken[t] = 1.0f; }
}

/* One ship of a scenario: class, which ship of it, upgrades, side, where
 * (units), heading (radians, game) and speed. */
void battle_spawn(int idx, int cls, int hull, upg_t u, int team, float x, float z, float h, float kn, bool ai)
{
    ship_t *s = &ships[idx];
    reset_ship(s, class_fit(cls, u), team, x, z, h, ai);
    ship_set_upg(s, u);
    ship_set_hull(s, hull);
    s->player = -1;
    s->speed_kn = kn;
    int tg = 0;
    while (tg < 6 && TELEGRAPH_FRAC[tg] * s->c->max_knots < kn - 0.5f) tg++;
    s->telegraph = tg;                            /* the telegraph nearest her speed */
}

void battle_go(void)
{
    winner = -1;
    paused = false;
    game_state = ST_PLAY;
}

float ai_err[2] = { 1.0f, 1.0f }, dmg_taken[2] = { 1.0f, 1.0f };

/* Set up a battle from fleet_class. */
void start_battle(int per_team)
{
    battle_clear();
    num_ships = per_team * 2;
    for (int team = 0; team < 2; team++) {
        for (int k = 0; k < per_team; k++) {
            int idx = team * per_team + k;
            float x = (k - (per_team - 1) * 0.5f) * 120.0f + (team ? 60.0f : 0.0f);
            float z = g_map->spawn_z;
            /* a submarine starts on patrol ahead of her fleet, off to one
             * side of its line of advance, as fleet submarines were sent out */
            if (SHIPS[fleet_class[idx]].type == TYPE_SS) {
                z *= 0.45f;
                x += (k & 1) ? -350.0f : 350.0f;
                for (int tries = 0; tries < 20 && island_hit(x, 0.0f, team ? z : -z, NULL); tries++) x += 60.0f;
            }
            /* a carrier starts 4 km behind her fleet's line */
            if (SHIPS[fleet_class[idx]].type == TYPE_CV) {
                z += 400.0f;
                for (int tries = 0; tries < 20 && island_hit(x, 0.0f, team ? z : -z, NULL); tries++) x += 60.0f;
            }
            float wz = team ? z : -z;
            clear_spawn(&x, &wz);
            reset_ship(&ships[idx], class_fit(fleet_class[idx], fleet_upg[idx]), team,
                       x, wz, team ? PI_F : 0.0f, true);
            ship_set_upg(&ships[idx], fleet_upg[idx]);
            ship_set_hull(&ships[idx], fleet_hull[idx]);
            ships[idx].player = -1;
        }
    }
#ifdef TRAILER
    {   /* trailer build: the recorder can set the flagships' distance */
        extern volatile float trailer_dist_km;
        if (trailer_dist_km > 0.0f) {      /* each fleet keeps its formation round its flagship */
            for (int t = 0; t < 2; t++) {
                ship_t *f = &ships[t * per_team];
                float dx = -f->x, dz = (t ? 1.0f : -1.0f) * trailer_dist_km * 50.0f - f->z;
                for (int i = t * per_team; i < (t + 1) * per_team; i++) { ships[i].x += dx; ships[i].z += dz; }
            }
        }
    }
#endif
    winner = -1;
    paused = false;
    game_state = ST_PLAY;
}

void new_game(int per_team)
{
    int humans[2] = { 0, 0 };
    for (int p = 0; p < MAX_PLAYERS; p++) if (joined[p]) humans[seat_side_of(p)]++;
    if (per_team < humans[0]) per_team = humans[0];
    if (per_team < humans[1]) per_team = humans[1];
    if (per_team > MAX_SHIPS / 2) per_team = MAX_SHIPS / 2;
    int human[MAX_SHIPS];
    for (int i = 0; i < MAX_SHIPS; i++) human[i] = -1;
    for (int p = 0; p < MAX_PLAYERS; p++)
        if (joined[p]) human[seat_side_of(p) * per_team + (p >> 1)] = player_class[p];
    plan_fleets(per_team, human);
    /* the players' ships sail with their upgrades, unless P1 chose stock ships */
    memset(fleet_upg, 0, sizeof(fleet_upg));
    memset(fleet_hull, 0, sizeof(fleet_hull));
    for (int p = 0; p < MAX_PLAYERS; p++) {
        if (!joined[p]) continue;
        int idx = seat_side_of(p) * per_team + (p >> 1);
        if (!stock_ships) fleet_upg[idx] = player_upg[p];
        fleet_hull[idx] = (uint8_t)player_hull[p];
    }
    start_battle(per_team);
    /* hand ships to joined players: P1 -> ship 0 of P1's side, P2 -> ship 0 of the other, P3 -> 1 of P1's, P4 -> 1 of the other */
    for (int p = 0; p < MAX_PLAYERS; p++) {
        if (!joined[p]) continue;
        int idx = seat_side_of(p) * per_team + (p >> 1);
        ships[idx].ai = false;
        ships[idx].player = num_players;
        player_ship[num_players++] = idx;
    }
#ifdef PERFTEST
    for (int i = 0; i < num_ships; i++) { ships[i].ai = true; ships[i].player = -1; }
    int watch[4] = { 0, per_team, 1, per_team + 1 };
    for (int p = 0; p < 4; p++) player_ship[p] = watch[p];
    num_players = perf_views;
#endif
#ifdef AUTOTEST_CLOSE
    /* test build: the two flagships start 12 km apart, inside secondary range */
    ships[0].z = -60.0f; ships[per_team].z = 60.0f; ships[0].x = ships[per_team].x = 0.0f;
#endif
#ifdef AUTOTEST_SUB
    {   /* test build: a submarine fight close in (the Makefile's SUB=) */
        ship_t *p = &ships[0], *e = &ships[per_team];
        p->x = 0.0f; p->z = 0.0f; p->h = 0.0f;
        if (AUTOTEST_SUB == 1) {
            reset_ship(e, &SHIPS[NAT_DE * NUM_TYPES + TYPE_DD], 1, -150.0f, 260.0f, PI_F * 0.5f, true);
            if (is_sub(p)) { p->depth = PERISCOPE_M; p->depth_cmd = DEPTH_PERISCOPE; }
        } else {
            reset_ship(e, &SHIPS[NAT_DE * NUM_TYPES + TYPE_SS], 1, 60.0f, 200.0f, -PI_F * 0.5f, true);
            e->depth = PERISCOPE_M; e->depth_cmd = DEPTH_PERISCOPE;
        }
        e->player = -1;
    }
#endif
#ifdef AUTOTEST_AIR
    /* test build: the fleets' flagships (carriers) 12 km apart */
    ships[0].z = -500.0f; ships[per_team].z = 700.0f; ships[0].x = ships[per_team].x = 0.0f;
#endif
#ifdef AUTOTEST_KILLCAM
    ships[per_team].hp = 20.0f;   /* test build: Bismarck starts nearly sunk */
#endif
#ifdef AUTOTEST_SAVE
    /* test build (SAVETEST=1): P1's enemies start nearly sunk, so the battle ends soon
     * and its record is saved */
    for (int i = 0; i < num_ships; i++)
        if (ships[i].team != seat_side_of(0)) ships[i].hp = 20.0f;
#endif
#ifdef SHOWCASE
    /* test build: every playable ship parked in a row, for checking models */
    num_ships = 0;
    int skip = (SHOWCASE - 1) * 2;          /* SHOWCASE=2 shows the last ten */
    for (int c = 0; c < NUM_CLASSES && num_ships < MAX_SHIPS; c++) {
        if (!SHIPS[c].playable) continue;
#ifdef SHOWMASK
        if (!((SHOWMASK >> c) & 1)) continue;
#endif
        if (skip > 0) { skip--; continue; }
        int i = num_ships++;
        reset_ship(&ships[i], &SHIPS[c], SIDE_OF_NATION(SHIPS[c].nation), i * 45.0f - 250.0f, 0.0f, 0.3f, false);
        ships[i].telegraph = TELEGRAPH_STOP; ships[i].speed_kn = 0.0f; ships[i].player = -1;
    }
    ships[0].player = 0; player_ship[0] = 0; num_players = 1;
#ifdef SHOWFIRE
    for (int i = 0; i < num_ships; i++) {
        ships[i].fire_t = 1e9f; ships[i].fire_z = ships[i].c->length * 0.1f;
        ships[i].sect_dmg[HS_STERN] = ships[i].c->hp / NUM_SECTIONS * 0.8f;   /* and knocked about aft */
        ships[i].sect_dmg[HS_BOW] = ships[i].c->hp / NUM_SECTIONS * 0.4f;
    }
#endif
#endif
    winner = -1;
    paused = false;
    game_state = ST_PLAY;
}

/* A battle's credits for ship cls (battle_stats st), item by item into q:
 * the result, damage done for her size, ships sunk and hits; online battles
 * pay half as much again; then a first campaign win's bonus, and pct percent
 * of it all (the campaign's difficulty). Shared with tools/aisim. */
uint32_t pay_battle(payout_t *q, int cls, const battle_stats_t *st, int res, bool online, uint32_t bonus, int pct)
{
    memset(q, 0, sizeof(*q));
    unsigned hits = st->hits + st->sec_hits + st->torp_hits + st->bomb_hits + st->dc_hits;
    q->result = res == RES_WIN ? 1000 : res == RES_DRAW ? 600 : 300;
    float rel = SHIPS[cls].hp > 0.0f ? st->dealt / SHIPS[cls].hp : 0.0f;       /* her own hull's worth of damage = 1 */
    q->damage = (uint32_t)(fminf(rel, 3.0f) * 1000.0f);
    q->sunk = 400u * st->kills;
    q->hits = 5u * hits;
    /* ships commanded by people pay double for damage and three times for sinking */
    float rel_h = SHIPS[cls].hp > 0.0f ? st->dealt_h / SHIPS[cls].hp : 0.0f;
    q->human = (uint32_t)(fminf(rel_h, 3.0f) * 1000.0f) + 800u * st->kills_h;
    uint32_t pay = q->result + q->damage + q->sunk + q->hits + q->human;
    if (online) { q->online = pay / 2; pay += q->online; }                    /* online battles: half as much again */
    if (bonus) { q->bonus = bonus; pay += bonus; }
    q->pct = pct;
    return pay * (uint32_t)pct / 100u;
}
