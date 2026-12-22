/*
 * Naval Combat Operations - battle state and battle setup.
 */
#include <libdragon.h>
#include <string.h>
#include "battle.h"
#include "sim.h"
#include "perf.h"
#include "damage.h"
#include "torpedo.h"
#include "sub.h"
#include "air.h"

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
bool paused = false;

int num_ships = 2;
int num_players = 1;
int player_ship[MAX_PLAYERS];
bool joined[MAX_PLAYERS] = { true, false, false, false };
int winner = -1;

/* ---------------------------------------------------------------- setup */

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
int fleet_class[MAX_SHIPS];

static int counterpart(int cls) { return (NAT_JP - cls / NUM_TYPES) * NUM_TYPES + cls % NUM_TYPES; }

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
    }
}

/* Next playable class on a side after cls, stepping by dir (D-pad). */
int next_class(int side, int cls, int dir)
{
    for (int k = 0; k < NUM_CLASSES; k++) {
        cls = (cls + dir + NUM_CLASSES) % NUM_CLASSES;
        if (SHIPS[cls].playable && SIDE_OF_NATION(SHIPS[cls].nation) == side) return cls;
    }
    return cls;
}

/* human[slot] = class or -1; fills fleet_class for both teams */
void plan_fleets(int per_team, const int *human)
{
    static const int FILL[5] = { TYPE_BB, TYPE_CV, TYPE_DD, TYPE_CR, TYPE_SS };
    for (int team = 0; team < 2; team++) {
        const int nat[2] = { team ? NAT_DE : NAT_UK, team ? NAT_JP : NAT_US };
        int first = -1;                               /* the side's first human sets its lead navy */
        for (int k = 0; k < per_team && first < 0; k++) if (human[team * per_team + k] >= 0) first = human[team * per_team + k] / NUM_TYPES;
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
void showroom_setup(int cls)
{
    const shipclass_t *c = &SHIPS[cls];
    num_ships = 1;
    reset_ship(&ships[0], c, SIDE_OF_NATION(c->nation), 0.0f, 0.0f, 0.0f, false);
    ships[0].telegraph = TELEGRAPH_STOP;
    ships[0].speed_kn = 0.0f;
    ships[0].player = -1;
    ships[0].aim_elev = ships[0].cur_elev = DEG2RAD(3.0f);
}

/* Set up a battle from fleet_class. */
void start_battle(int per_team)
{
    battle_time = 0.0f;
    memset(shells, 0, sizeof(shells));
    memset(parts, 0, sizeof(parts));
    memset(torps, 0, sizeof(torps));
    sonar_reset();
    air_reset();
    num_players = 0;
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
            reset_ship(&ships[idx], &SHIPS[fleet_class[idx]], team,
                       x, team ? z : -z, team ? PI_F : 0.0f, true);
            ships[idx].player = -1;
        }
    }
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
