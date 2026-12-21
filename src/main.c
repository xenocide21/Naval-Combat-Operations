/*
 * Naval Combat Operations - alpha 0.5
 * Nintendo 64, libdragon (preview branch, OpenGL).
 *
 * HMS King George V vs Bismarck on 40 km seas with islands.
 * Player 1 commands King George V. Player 2 (controller 2) commands Bismarck
 * in split screen; with no second controller, Bismarck is computer-controlled.
 */
#include <libdragon.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/gl_integration.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "game.h"
#include "netcart.h"

#define FONT_HUD 1

/* ---------------------------------------------------------------- tables */

static const char *TELEGRAPH_NAME[NUM_TELEGRAPH] = {
    "FULL ASTERN", "HALF ASTERN", "ALL STOP", "SLOW AHEAD", "HALF AHEAD", "STANDARD", "FULL AHEAD"
};
static const float TELEGRAPH_FRAC[NUM_TELEGRAPH] = { -0.45f, -0.25f, 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
#define TELEGRAPH_STOP 2

/* Third-person zoom levels 1-3: camera distance back and height. */
static const float TP_BACK[3]   = { 60.0f, 42.0f, 30.0f };
static const float TP_UP[3]     = { 24.0f, 17.0f, 12.0f };
static const float TP_FOGEND[3] = { 480.0f, 520.0f, 560.0f };
/* Scope zoom levels 4-10: field of view in degrees. */
static const float SCOPE_FOV[7] = { 32.0f, 22.0f, 15.0f, 10.0f, 7.0f, 4.8f, 3.2f };

#define ISLANDS     (g_map->isl)
#define NUM_ISLANDS (g_map->n)

/* render transform (see game.h) */
float g_ro_x, g_ro_z, g_irs = 1.0f;
/* A world-space vertex in render space. */
static inline void wv(float x, float y, float z)
{
    glVertex3f((x - g_ro_x) * g_irs, y * g_irs, (z - g_ro_z) * g_irs);
}
/* Place a display list drawn in local units at a world position. */
static void push_at(float x, float y, float z)
{
    glPushMatrix();
    glTranslatef((x - g_ro_x) * g_irs, y * g_irs, (z - g_ro_z) * g_irs);
    if (g_irs != 1.0f) glScalef(g_irs, g_irs, g_irs);
}
/* Markers and reticles are drawn without depth or fog at any range. One
 * beyond the view's far distance is moved in along the line of sight and
 * shrunk by the same factor, which looks identical on screen. Returns the
 * factor. */
static float g_pull_lim = 1000.0f;
/* Marker sizes are set for the 60-degree chase view; narrower views (the
 * scope) shrink them by this so they keep the same size on screen. */
static float g_mark_k = 1.0f;
static float pull_in(const float eye[3], float *x, float *y, float *z)
{
    float dx = *x - eye[0], dy = *y - eye[1], dz = *z - eye[2];
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d <= g_pull_lim) return 1.0f;
    float k = g_pull_lim / d;
    *x = eye[0] + dx * k; *y = eye[1] + dy * k; *z = eye[2] + dz * k;
    return k;
}

/* ---------------------------------------------------------------- state */

typedef struct {
    bool active;
    float x, y, z, vx, vy, vz;
    int owner;
    float dmg;
    bool big;
    bool will_hit;     /* predicted at launch to hit the enemy (player shells) */
    float ox, oz;      /* where it was fired from, for penetration by range */
    float pen0, maxr;  /* belt penetration at point blank (mm), gun's maximum range */
} shell_t;

enum { P_SPLASH_BIG, P_SPLASH_SMALL, P_EXPLOSION, P_FLASH, P_DUST };
typedef struct {
    bool active;
    int type;
    float x, y, z, t, life;
} particle_t;

#define MAX_SHELLS    96
#define MAX_PARTICLES 64

static ship_t ships[MAX_SHIPS];
static shell_t shells[MAX_SHELLS];
static particle_t parts[MAX_PARTICLES];

enum { ST_TITLE, ST_PLAY, ST_OVER };
static int game_state = ST_TITLE;
#ifndef START_MAP
#define START_MAP 0
#endif
static int g_map_index = START_MAP;
static void set_map(int i)
{
    g_map_index = ((i % NUM_MAPS) + NUM_MAPS) % NUM_MAPS;
    g_map = map_get(g_map_index);
}
static bool paused = false;
/* Network play (Orion NetCart): the host runs the battle; clients send
 * commands and show the host's state. NET_OFF = local play. */
enum { NET_OFF, NET_HOST, NET_CLIENT };
static int net_role = NET_OFF;
static void net_queue_shot(int idx);
static void net_draw_message(void);

static int num_ships = 2;
static int num_players = 1;                 /* human players = split-screen views */
static int player_ship[MAX_PLAYERS];        /* ship each player commands */
static bool joined[MAX_PLAYERS] = { true, false, false, false };
static int winner = -1;                     /* winning team, 2 = draw */
static bool show_perf = false;              /* L toggles the frame counter */
#ifdef PERFTEST
static int perf_views = 1;
#endif

/* Profiler (benchmark build only): waits for the RSP/RDP to finish at each
 * mark so each section's time includes the graphics work it queued. */
enum { PF_SEA, PF_ISL, PF_BND, PF_SHIP, PF_FX, PF_HUD, PF_TGT, PF_AI, PF_UPD, PF_COL, PF_SHL, PF_N };
static float prof_ms[PF_N];
#ifdef PROFILE
static uint64_t prof_last;
static inline void prof_begin(void) { rspq_wait(); prof_last = get_ticks_us(); }
static inline void prof_mark(int k)
{
    rspq_wait();
    uint64_t t = get_ticks_us();
    prof_ms[k] = prof_ms[k] * 0.9f + (t - prof_last) / 1000.0f * 0.1f;
    prof_last = t;
}
#else
static inline void prof_begin(void) {}
static inline void prof_mark(int k) { (void)k; }
#endif

/* frame timing, measured on the N64's own clock */
static float perf_fps, perf_sim_ms, perf_gfx_ms;
#ifdef PERFTEST
static float bench_res[2][3][3];   /* [chase/scope][1/2/4 views][fps, sim, gfx] */
#endif

static bool ship_alive(const ship_t *s) { return !s->sinking; }

static ship_t *target_of(ship_t *s)
{
    if (s->target < 0 || s->target >= num_ships) return NULL;
    ship_t *t = &ships[s->target];
    return ship_alive(t) ? t : NULL;
}

/* Nearest enemy that is still afloat, or -1. */
static int nearest_enemy(const ship_t *s, float x, float z)
{
    int best = -1; float bd = 1e30f;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *o = &ships[i];
        if (o->team == s->team || !ship_alive(o)) continue;
        float dx = o->x - x, dz = o->z - z, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static float frand(void) { return (float)rand() / (float)RAND_MAX; }
static float srand1(void) { return frand() * 2.0f - 1.0f; }

/* ---------------------------------------------------------------- ballistics */

static float range_for_elev(float v, float e) { return v * v * sinf(2.0f * e) / GRAVITY; }
static float max_range(float v) { return v * v / GRAVITY; }

/* Low-arc elevation that lands a shell at distance d, or -1 if out of range. */
static float elev_for_range(float v, float d)
{
    float s = d * GRAVITY / (v * v);
    if (s > 1.0f) return -1.0f;
    return 0.5f * asinf(s);
}

static float ship_speed_ups(const ship_t *s) { return s->speed_kn * KNOTS_TO_UPS; }

/* Solve for where to aim at a moving target: returns elevation (or -1) and
 * writes the predicted impact point. */
static float solve_lead(const ship_t *from, const ship_t *to, float v, float *px, float *pz)
{
    float tx = to->x, tz = to->z;
    float tv = ship_speed_ups(to);
    float e = -1.0f;
    for (int i = 0; i < 4; i++) {
        float dx = tx - from->x, dz = tz - from->z;
        float d = sqrtf(dx * dx + dz * dz);
        e = elev_for_range(v, d);
        if (e < 0.0f) break;
        float tf = d / (v * cosf(e));
        tx = to->x + sinf(to->h) * tv * tf;
        tz = to->z + cosf(to->h) * tv * tf;
    }
    *px = tx; *pz = tz;
    return e;
}

/* ---------------------------------------------------------------- geometry */

static void ship_local(const ship_t *s, float wx, float wz, float *lx, float *lz)
{
    float dx = wx - s->x, dz = wz - s->z;
    float c = cosf(s->h), sn = sinf(s->h);
    *lx = dx * c - dz * sn;
    *lz = dx * sn + dz * c;
}

/* Is a world point inside a ship's hull/superstructure volume? */
static bool ship_contains(const ship_t *s, float wx, float wy, float wz)
{
    if (s->sinking && s->sink_t > 4.0f) return false;
    if (wy > 6.0f || wy < -0.8f) return false;
    float qx = wx - s->x, qz = wz - s->z, hl0 = s->c->length * 0.5f;
    if (qx * qx + qz * qz > hl0 * hl0) return false;      /* quick reject */
    float lx, lz;
    ship_local(s, wx, wz, &lx, &lz);
    float hl = s->c->length * 0.5f;
    if (lz < -hl || lz > hl) return false;
    float taper = lz > hl * 0.4f ? (hl - lz) / (hl * 0.6f) : 1.0f;
    if (fabsf(lx) > s->c->beam * 0.5f * taper + 0.2f) return false;
    return wy > -0.8f && wy < 6.0f;
}

static bool island_hit(float x, float y, float z, int *which)
{
    for (int i = 0; i < NUM_ISLANDS; i++) {
        const island_t *is = &ISLANDS[i];
        if (y > is->h) continue;
        float dx = x - is->x, dz = z - is->z;
        float rr = is->r * (1.0f - 0.55f * (y > 0.0f ? y : 0.0f) / is->h);
        if (dx * dx + dz * dz < rr * rr) { if (which) *which = i; return true; }
    }
    return false;
}

/* ---------------------------------------------------------------- spawning */

static void spawn_particle(int type, float x, float y, float z)
{
    static const float LIFE[] = { 1.6f, 0.9f, 1.0f, 0.25f, 0.8f };
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!parts[i].active) {
            parts[i] = (particle_t){ .active = true, .type = type, .x = x, .y = y, .z = z, .t = 0.0f, .life = LIFE[type] };
            return;
        }
    }
}

static int spawn_shell(int owner, float x, float y, float z, float yaw, float elev, float v, float dmg, bool big)
{
    for (int i = 0; i < MAX_SHELLS; i++) {
        if (!shells[i].active) {
            float ce = cosf(elev);
            shells[i] = (shell_t){
                .active = true, .x = x, .y = y, .z = z,
                .vx = v * ce * sinf(yaw), .vy = v * sinf(elev), .vz = v * ce * cosf(yaw),
                .owner = owner, .dmg = dmg, .big = big,
                .ox = x, .oz = z,
                .pen0 = big ? ships[owner].c->pen0 : 120.0f,
                .maxr = big ? ships[owner].c->maxr : 233.0f,
            };
            if (net_role == NET_HOST) net_queue_shot(i);
            return i;
        }
    }
    return -1;
}

/* Armour: penetration falls from its point-blank value to 60% at the gun's
 * maximum range. A shell that can't get through the target's belt still
 * wrecks superstructure and does a quarter of its damage. */
static float armour_factor(const shell_t *sh, const ship_t *target)
{
    float dx = sh->x - sh->ox, dz = sh->z - sh->oz;
    float f = sqrtf(dx * dx + dz * dz) / fmaxf(sh->maxr, 1.0f);
    float pen = sh->pen0 * (1.0f - 0.4f * clampf(f, 0.0f, 1.0f));
    return pen >= target->c->belt_mm ? 1.0f : 0.25f;
}

/* Fly a copy of the shell forward against the target's current course and
 * speed. Used to decide whether bullet cam should follow it. */
static bool predict_hit(const shell_t *sh, const ship_t *target)
{
    shell_t s = *sh;
    ship_t t = *target;
    float tv = ship_speed_ups(&t);
    float t_left = 25.0f;
    while (t_left > 0.0f) {
        float dt = s.y > 12.0f ? 1.0f / 30.0f : 1.0f / 300.0f;   /* fine steps near the water */
        t_left -= dt;
        s.vy -= GRAVITY * dt;
        s.x += s.vx * dt; s.y += s.vy * dt; s.z += s.vz * dt;
        t.x += sinf(t.h) * tv * dt;
        t.z += cosf(t.h) * tv * dt;
        if (ship_contains(&t, s.x, s.y, s.z)) return true;
        if (s.y < 0.0f) return false;
        if (island_hit(s.x, s.y, s.z, NULL)) return false;
    }
    return false;
}

/* Targets: AI ships engage the nearest enemy. A player's target is the enemy
 * nearest to where their reticle lands, so aiming at a ship selects it. */
static float range_for_elev(float v, float e);
static void choose_targets(void)
{
    for (int i = 0; i < num_ships; i++) {
        ship_t *s = &ships[i];
        if (s->player < 0) { s->target = nearest_enemy(s, s->x, s->z); continue; }
        float yaw = s->h + s->aim_rel;
        float D = range_for_elev(s->c->shell_speed, s->aim_elev);
        s->target = nearest_enemy(s, s->x + sinf(yaw) * D, s->z + cosf(yaw) * D);
    }
}

/* ---------------------------------------------------------------- weapons */

static bool turret_on_target(const ship_t *s, int i)
{
    const turret_def_t *td = &s->c->tur[i];
    float want = wrap_angle(s->aim_rel - td->facing);
    if (fabsf(want) > 2.6f) return false;          /* blocked by own superstructure */
    if (fabsf(want - s->tur[i].rel) > 0.02f) return false;
    return fabsf(s->cur_elev - s->aim_elev) < 0.01f;
}

/* Bullet cam, killing shot only: predict which of a new salvo's shells
 * will hit, add up damage from every one of our shells still in the air
 * that is going to hit, and follow this salvo only if that sinks her. */
static void consider_bullet_cam(int si, int first_new, int last_new)
{
    ship_t *s = &ships[si];
    ship_t *enemy = target_of(s);
    if (!enemy) return;
    int follow = -1;
    for (int i = first_new; i <= last_new; i++) {
        if (shells[i].active && shells[i].owner == si && shells[i].big) {
            shells[i].will_hit = predict_hit(&shells[i], enemy);
            if (shells[i].will_hit) follow = i;
        }
    }
    float pending = 0.0f;
    for (int i = 0; i < MAX_SHELLS; i++)
        if (shells[i].active && shells[i].owner == si && shells[i].will_hit) pending += shells[i].dmg;
    if (follow >= 0 && s->cam_shell < 0 && s->cam_hold <= 0.0f && enemy->hp - pending <= 0.0f) {
        s->cam_shell = follow;
        s->cam_target = (int)(enemy - ships);
        s->cam_hold = 0.0f;
    }
}

static void fire_main(int si)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;
    int first_new = -1, last_new = -1;
    bool fired = false;

    /* One salvo per press: the next loaded turret in the rotation that is
     * trained on the reticle fires; the others keep their loads. */
    for (int k = 0; k < c->nturrets && !fired; k++) {
        int i = (s->next_gun + k) % c->nturrets;
        if (s->tur[i].reload > 0.0f || !turret_on_target(s, i)) continue;
        s->next_gun = (i + 1) % c->nturrets;
        const turret_def_t *td = &c->tur[i];
        float tyaw = s->h + td->facing + s->tur[i].rel;
        float tx = s->x + sinf(s->h) * td->z;
        float tz = s->z + cosf(s->h) * td->z;
        float ty = 1.1f + td->y + 0.4f;
        float bx = tx + sinf(tyaw) * c->barrel_len;
        float bz = tz + cosf(tyaw) * c->barrel_len;
        for (int b = 0; b < td->barrels; b++) {
            /* dispersion: drawn one at a time, so the order is fixed (the
             * order of evaluating function arguments is not) */
            float d_yaw = srand1() * 0.006f;
            float d_elev = srand1() * 0.004f;
            float d_speed = srand1() * 0.008f;
            int idx = spawn_shell(si, bx, ty + sinf(s->cur_elev) * c->barrel_len, bz,
                                  tyaw + d_yaw, s->cur_elev + d_elev, c->shell_speed * (1.0f + d_speed),
                                  c->main_damage, true);
            if (idx >= 0) { if (first_new < 0) first_new = idx; last_new = idx; }
        }
        spawn_particle(P_FLASH, bx, ty + 0.5f, bz);
        s->tur[i].reload = c->main_reload;
        fired = true;
    }

    if (fired && s->player >= 0 && first_new >= 0) consider_bullet_cam(si, first_new, last_new);
    if (fired && s->ai) s->ai_err = srand1() * 0.035f;
}

static bool secondary_in_range(const ship_t *s, const ship_t *t)
{
    float dx = t->x - s->x, dz = t->z - s->z;
    return sqrtf(dx * dx + dz * dz) < max_range(s->c->sec_speed) * 0.95f;
}

static void fire_secondary(int si)
{
    ship_t *s = &ships[si];
    int ti = nearest_enemy(s, s->x, s->z);
    if (ti < 0) return;
    ship_t *t = &ships[ti];
    if (s->c->sec_shells <= 0 || s->sec_reload > 0.0f || !secondary_in_range(s, t)) return;
    float px, pz;
    float e = solve_lead(s, t, s->c->sec_speed, &px, &pz);
    if (e < 0.0f) return;
    float yaw = atan2f(px - s->x, pz - s->z);
    /* fire from whichever side faces the target */
    float rel = wrap_angle(yaw - s->h);
    float side = rel > 0.0f ? 1.0f : -1.0f;      /* +1 = port (+X local) */
    float ox = cosf(s->h) * side * s->c->beam * 0.5f;
    float oz = -sinf(s->h) * side * s->c->beam * 0.5f;
    for (int i = 0; i < s->c->sec_shells; i++) {
        float along = (i - s->c->sec_shells * 0.5f) * 1.6f;
        float d_yaw = srand1() * 0.012f;
        float d_elev = srand1() * 0.006f;
        spawn_shell(si, s->x + ox + sinf(s->h) * along, 1.6f, s->z + oz + cosf(s->h) * along,
                    yaw + d_yaw, e + d_elev, s->c->sec_speed, s->c->sec_damage, false);
    }
    s->sec_reload = s->c->sec_reload;
}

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
}

/* Spawn two teams facing each other. Royal Navy ships (King George V class)
 * start in the south heading north, Kriegsmarine (Bismarck class) in the
 * north heading south, in line abreast. Players take ships in join order:
 * P1 and P3 Royal Navy, P2 and P4 Kriegsmarine. AI fills the rest. */
/* ---- fleets ----
 * Teams: Allies (US and UK ships) vs Axis (German and Japanese). Players 1
 * and 3 sail Allied ships, 2 and 4 Axis ships, each picking their own. AI
 * ships fill each fleet: an AI ship facing a human gets that ship's
 * counterpart (same type, the opposing navy: US against Japan, UK against
 * Germany); others go battleship, cruiser, destroyer, cruiser, destroyer. */
static int player_class[MAX_PLAYERS] = {
    NAT_UK * NUM_TYPES + TYPE_BB, NAT_DE * NUM_TYPES + TYPE_BB,     /* KGV, Bismarck */
    NAT_US * NUM_TYPES + TYPE_BB, NAT_JP * NUM_TYPES + TYPE_BB,     /* Iowa, Yamato  */
};
static int fleet_class[MAX_SHIPS];

static int counterpart(int cls) { return (NAT_JP - cls / NUM_TYPES) * NUM_TYPES + cls % NUM_TYPES; }

/* Next playable class on a side after cls, stepping by dir (D-pad). */
static int next_class(int side, int cls, int dir)
{
    for (int k = 0; k < NUM_CLASSES; k++) {
        cls = (cls + dir + NUM_CLASSES) % NUM_CLASSES;
        if (SHIPS[cls].playable && SIDE_OF_NATION(SHIPS[cls].nation) == side) return cls;
    }
    return cls;
}

/* human[slot] = class or -1; fills fleet_class for both teams */
static void plan_fleets(int per_team, const int *human)
{
    static const int FILL[5] = { TYPE_BB, TYPE_CR, TYPE_DD, TYPE_CR, TYPE_DD };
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

/* Set up a battle from fleet_class. */
static void start_battle(int per_team)
{
    memset(shells, 0, sizeof(shells));
    memset(parts, 0, sizeof(parts));
    num_players = 0;
    num_ships = per_team * 2;
    for (int team = 0; team < 2; team++) {
        for (int k = 0; k < per_team; k++) {
            int idx = team * per_team + k;
            float x = (k - (per_team - 1) * 0.5f) * 120.0f + (team ? 60.0f : 0.0f);
            float z = g_map->spawn_z;
            reset_ship(&ships[idx], &SHIPS[fleet_class[idx]], team,
                       x, team ? z : -z, team ? PI_F : 0.0f, true);
            ships[idx].player = -1;
        }
    }
    winner = -1;
    paused = false;
    game_state = ST_PLAY;
}

static void new_game(int per_team)
{
    int humans[2] = { 0, 0 };
    for (int p = 0; p < MAX_PLAYERS; p++) if (joined[p]) humans[p & 1]++;
    if (per_team < humans[0]) per_team = humans[0];
    if (per_team < humans[1]) per_team = humans[1];
    if (per_team > MAX_SHIPS / 2) per_team = MAX_SHIPS / 2;
    int human[MAX_SHIPS];
    for (int i = 0; i < MAX_SHIPS; i++) human[i] = -1;
    for (int p = 0; p < MAX_PLAYERS; p++)
        if (joined[p]) human[(p & 1) * per_team + (p >> 1)] = player_class[p];
    plan_fleets(per_team, human);
    start_battle(per_team);
    /* hand ships to joined players: P1 -> Allied ship 0, P2 -> Axis ship 0, P3 -> Allied 1, P4 -> Axis 1 */
    for (int p = 0; p < MAX_PLAYERS; p++) {
        if (!joined[p]) continue;
        int idx = (p & 1) * per_team + (p >> 1);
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
#ifdef AUTOTEST_KILLCAM
    ships[per_team].hp = 20.0f;   /* test build: Bismarck starts nearly sunk */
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
#endif
    winner = -1;
    paused = false;
    game_state = ST_PLAY;
}

/* ---------------------------------------------------------------- input / AI */

static uint8_t net_fire_count, net_sec_count;    /* client: fire commands sent */

static void cancel_bullet_cam(ship_t *s) { s->cam_shell = -1; s->cam_hold = 0.0f; }

static void apply_pad(int si, joypad_buttons_t pr, joypad_buttons_t hd, joypad_inputs_t in, float dt)
{
    ship_t *s = &ships[si];

    if (s->sinking) return;

    /* Engine telegraph: C-up / C-down */
    if (pr.c_up && s->telegraph < NUM_TELEGRAPH - 1) s->telegraph++;
    if (pr.c_down && s->telegraph > 0) s->telegraph--;

    /* Rudder: hold C-left / C-right; it eases back amidships when released.
     * Rudder +1 is starboard (right). */
    float want_rudder = hd.c_right ? 1.0f : (hd.c_left ? -1.0f : 0.0f);
    float rstep = (want_rudder == 0.0f ? 1.5f : 1.0f) * dt;
    s->rudder += clampf(want_rudder - s->rudder, -rstep, rstep);

    /* Reticle: analog stick, with a curve so small movements are fine aim.
     * Left/right trains the guns, up/down sets elevation (range). */
    float sx = in.stick_x, sy = in.stick_y;
    if (fabsf(sx) < 6.0f) sx = 0.0f;
    if (fabsf(sy) < 6.0f) sy = 0.0f;
    float ax = clampf(sx / 80.0f, -1.0f, 1.0f), ay = clampf(sy / 80.0f, -1.0f, 1.0f);
    /* response curve: gentle near centre for fine aim, quick at full tilt */
    ax *= 0.3f + 0.7f * fabsf(ax);
    ay *= 0.3f + 0.7f * fabsf(ay);

    /* The reticle moves at a steady speed on screen at every zoom level:
     * its turn rate scales with the field of view. Up/down moves the aim
     * point out and in by range; the gun elevation follows from that. The
     * turrets themselves still train at their own, slower, realistic rate. */
    float fov = DEG2RAD(s->zoom <= 3 ? 60.0f : SCOPE_FOV[s->zoom - 4]);
    float maxr = max_range(s->c->shell_speed) * 0.995f;
    float tvx = ax * fov * 0.9f;
    float tvy = s->zoom <= 3 ? ay * maxr * 0.12f : ay * fmaxf(40.0f, s->aim_range * fov * 1.5f);
    float k = clampf(dt * 12.0f, 0.0f, 1.0f);          /* ease in and out */
    s->aim_vx += (tvx - s->aim_vx) * k;
    s->aim_vy += (tvy - s->aim_vy) * k;
    s->aim_rel = wrap_angle(s->aim_rel - s->aim_vx * dt);
    s->aim_range = clampf(s->aim_range + s->aim_vy * dt, 25.0f, maxr);
    s->aim_elev = elev_for_range(s->c->shell_speed, s->aim_range);

    /* Zoom: A in, B out */
    if (pr.a && s->zoom < ZOOM_LEVELS) { s->zoom++; cancel_bullet_cam(s); }
    if (pr.b && s->zoom > 1)           { s->zoom--; cancel_bullet_cam(s); }

    if (net_role == NET_CLIENT) {           /* the host fires for us */
        if (pr.z) net_fire_count++;
        if (pr.r) net_sec_count++;
    } else {
        if (pr.z) fire_main(si);
        if (pr.r) fire_secondary(si);
    }
}

static void player_input(int si, joypad_port_t port, float dt)
{
    apply_pad(si, joypad_get_buttons_pressed(port), joypad_get_buttons_held(port),
              joypad_get_inputs(port), dt);
}

#ifdef AUTOTEST
/* Demo "player": builds controller input like a person would and feeds it
 * through the same code as a real pad, so the demo exercises the controls. */
static void scripted_pad(int si, float t, float dt)
{
    ship_t *s = &ships[si];
    ship_t *e = target_of(s);
    joypad_buttons_t pr = {0}, hd = {0};
    if (!e) { joypad_inputs_t none = {0}; apply_pad(si, pr, hd, none, dt); return; }
    joypad_inputs_t in = {0};
    static float last_z = 0.0f, last_zoom = 0.0f;
    static int tele_presses = 0;

    /* engine: two C-up presses to Standard */
#ifdef AUTOTEST_COLLIDE
    if (tele_presses < 3 && t > 1.0f + tele_presses) { pr.c_up = 1; tele_presses++; }
#else
    if (tele_presses < 2 && t > 1.0f + tele_presses) { pr.c_up = 1; tele_presses++; }
#endif

    /* rudder: steer to keep the enemy about 70 degrees off the bow */
    float brg = atan2f(e->x - s->x, e->z - s->z);
    float side = wrap_angle(s->h - brg) >= 0.0f ? 1.0f : -1.0f;
    float want = wrap_angle(brg + side * 1.2f - s->h);
    {
        float edx = e->x - s->x, edz = e->z - s->z;
        if (edx * edx + edz * edz > powf(max_range(s->c->shell_speed) * 0.85f, 2.0f))
            want = wrap_angle(brg - s->h);      /* out of range: close in */
    }
#ifndef AUTOTEST_COLLIDE
    if (want > 0.08f) hd.c_left = 1; else if (want < -0.08f) hd.c_right = 1;
#else
    (void)want;
#endif

    /* stick: push the reticle toward the lead point, proportionally */
    float px, pz;
    float el = solve_lead(s, e, s->c->shell_speed, &px, &pz);
    float rel = wrap_angle(atan2f(px - s->x, pz - s->z) - s->h);
    float want_r = sqrtf((px - s->x) * (px - s->x) + (pz - s->z) * (pz - s->z));
    float dx = wrap_angle(rel - s->aim_rel), dy = want_r - s->aim_range;
    in.stick_x = (int8_t)clampf(-dx * 300.0f, -80.0f, 80.0f);
    in.stick_y = (int8_t)clampf(dy * 0.6f, -80.0f, 80.0f);

    /* fire: Z every 1.5 s once roughly on target */
    if (el >= 0.0f && fabsf(dx) < 0.03f && t - last_z > 1.5f) { pr.z = 1; last_z = t; }
    if (fmodf(t, 9.0f) < dt) pr.r = 1;

    /* zoom: A steps in to level 7, then B steps back out, repeating */
    if (s->cam_shell < 0 && s->cam_hold <= 0.0f && t - last_zoom > 1.2f) {
        float cyc = fmodf(t, 40.0f);
        if (cyc > 8.0f && cyc < 25.0f && s->zoom < 7) { pr.a = 1; last_zoom = t; }
        else if (cyc > 32.0f && s->zoom > 1)         { pr.b = 1; last_zoom = t; }
    }
    apply_pad(si, pr, hd, in, dt);
}
#endif

static void ai_update(int si, float dt)
{
    ship_t *s = &ships[si];
    ship_t *t = target_of(s);
    if (s->sinking) return;
    if (!t) { s->rudder = 0.0f; return; }

    float dx = t->x - s->x, dz = t->z - s->z;
    float dist = sqrtf(dx * dx + dz * dz);
    float bearing = atan2f(dx, dz);

    /* Manoeuvre: close to about 55-70% of maximum gun range, then run
     * broadside; open the range again if the enemy gets within 35%. */
    float side = wrap_angle(s->h - bearing) >= 0.0f ? 1.0f : -1.0f;
    float desired, maxr = max_range(s->c->shell_speed);
    if (dist > maxr * 0.7f)       desired = bearing + 0.6f * side;
    else if (dist < maxr * 0.35f) desired = bearing + 2.3f * side;
    else                    desired = bearing + (PI_F * 0.5f) * side;

    /* Avoid islands ahead */
    float ax = s->x + sinf(s->h) * 70.0f, az = s->z + cosf(s->h) * 70.0f;
    for (int i = 0; i < NUM_ISLANDS; i++) {
        float ix = ax - ISLANDS[i].x, iz = az - ISLANDS[i].z;
        if (ix * ix + iz * iz < (ISLANDS[i].r + 30.0f) * (ISLANDS[i].r + 30.0f)) {
            float to_island = atan2f(ISLANDS[i].x - s->x, ISLANDS[i].z - s->z);
            desired = s->h + (wrap_angle(s->h - to_island) >= 0.0f ? 1.2f : -1.2f);
        }
    }
    /* Stay off the map edge */
    if (fabsf(s->x) > MAP_HALF - 200.0f || fabsf(s->z) > MAP_HALF - 200.0f)
        desired = atan2f(-s->x, -s->z);

    s->rudder = clampf(-wrap_angle(desired - s->h) * 2.5f, -1.0f, 1.0f);
    s->telegraph = 5;

    /* Gunnery */
    float px, pz;
    float e = solve_lead(s, t, s->c->shell_speed, &px, &pz);
    s->aim_rel = wrap_angle(atan2f(px - s->x, pz - s->z) - s->h);
    if (e >= 0.0f && !t->sinking) {
        s->aim_elev = clampf(e * (1.0f + s->ai_err), 0.0f, DEG2RAD(45.0f));
        s->ai_think -= dt;
        if (s->ai_think <= 0.0f) {
            fire_main(si);
            s->ai_think = s->c->main_reload / s->c->nturrets * 0.9f;
        }
        if (frand() < dt * 0.8f) fire_secondary(si);
    } else {
        s->aim_elev = DEG2RAD(20.0f);
    }
}

/* ---------------------------------------------------------------- simulation */

/* Collision warning: run our ship forward up to 8 s on its current speed
 * and rudder (the other ship on its current course) and report the first
 * predicted contact with an island or the other ship. */
static void predict_collision(ship_t *s)
{
    s->warn = false;
    float v = ship_speed_ups(s);
    if (s->sinking || fabsf(v) < 0.3f) return;
    const float STEP = 0.4f;
    /* own path: rotate the heading vector by a fixed step each iteration
     * instead of calling sin/cos inside the loop */
    float fx = sinf(s->h), fz = cosf(s->h);
    float dh = -s->rudder * v / s->c->turn_radius * STEP;
    float cr = cosf(dh), sr = sinf(dh);
    float x = s->x, z = s->z;
    float hl = s->c->length * 0.5f * 0.95f;

    /* other ships: heading and velocity once */
    float osh[MAX_SHIPS], och[MAX_SHIPS], ovx[MAX_SHIPS], ovz[MAX_SHIPS];
    bool oact[MAX_SHIPS];
    for (int oi = 0; oi < num_ships; oi++) {
        const ship_t *o = &ships[oi];
        oact[oi] = o != s && !(o->sinking && o->sink_t > 4.0f);
        if (!oact[oi]) continue;
        osh[oi] = sinf(o->h); och[oi] = cosf(o->h);
        float ov = ship_speed_ups(o);
        ovx[oi] = osh[oi] * ov; ovz[oi] = och[oi] * ov;
    }

    for (float t = STEP; t <= 8.0f; t += STEP) {
        float nfx = fx * cr + fz * sr, nfz = fz * cr - fx * sr;   /* heading += dh */
        fx = nfx; fz = nfz;
        x += fx * v * STEP;
        z += fz * v * STEP;
        for (int p = -1; p <= 1; p++) {
            float px = x + fx * p * hl, pz = z + fz * p * hl;
            for (int i = 0; i < NUM_ISLANDS; i++) {
                float dx = px - ISLANDS[i].x, dz = pz - ISLANDS[i].z;
                float r = ISLANDS[i].r + 2.0f;
                if (dx * dx + dz * dz < r * r) {
                    s->warn = true; s->warn_t = t;
                    s->warn_x = ISLANDS[i].x; s->warn_z = ISLANDS[i].z;
                    return;
                }
            }
            for (int oi = 0; oi < num_ships; oi++) {
                if (!oact[oi]) continue;
                const ship_t *other = &ships[oi];
                float ox = other->x + ovx[oi] * t, oz = other->z + ovz[oi] * t;
                float ddx = px - ox, ddz = pz - oz;
                float half = other->c->length * 0.5f + 1.0f;
                if (ddx * ddx + ddz * ddz > half * half) continue;   /* quick reject */
                float lx = ddx * och[oi] - ddz * osh[oi], lz = ddx * osh[oi] + ddz * och[oi];
                if (fabsf(lz) < half && fabsf(lx) < other->c->beam * 0.5f + 2.5f) {
                    s->warn = true; s->warn_t = t;
                    s->warn_x = ox; s->warn_z = oz;
                    return;
                }
            }
        }
    }
}

/* Rumble pak: heavy (solid) on hits taken, grounding or ramming; light
 * (short pulses) while a collision is predicted within 3 s, denser as it
 * gets closer. The pak only has on/off, so "light" is a duty cycle. */
static void update_rumble(ship_t *s, joypad_port_t port, float dt, bool active)
{
    if (s->rumble_heavy > 0.0f) s->rumble_heavy -= dt;
    bool want = false;
    if (active && !s->sinking) {
        if (s->rumble_heavy > 0.0f) want = true;
        else if (s->warn && s->warn_t < 3.0f) {
            float period = 0.2f, duty = s->warn_t < 1.5f ? 0.4f : 0.22f;
            float ph = fmodf((float)(get_ticks_us() % 10000000ULL) / 1e6f, period);
            want = ph < period * duty;
        }
    }
    if (want != s->rumble_on) {
        s->rumble_on = want;
        if (joypad_get_rumble_supported(port)) joypad_set_rumble_active(port, want);
    }
}

static void update_ship(ship_t *s, float dt)
{
    const shipclass_t *c = s->c;

    if (s->sinking) {
        s->sink_t += dt;
        s->speed_kn *= (1.0f - clampf(dt * 0.5f, 0.0f, 1.0f));
    } else {
        float target = c->max_knots * TELEGRAPH_FRAC[s->telegraph];
        float acc = 1.3f * dt;
        if (s->speed_kn < target) s->speed_kn = fminf(s->speed_kn + acc, target);
        else                      s->speed_kn = fmaxf(s->speed_kn - acc * 1.4f, target);
    }

    float v = ship_speed_ups(s);
    float ox = s->x, oz = s->z;
    s->h = wrap_angle(s->h - s->rudder * v / c->turn_radius * dt);
    s->x += sinf(s->h) * v * dt;
    s->z += cosf(s->h) * v * dt;

    /* Grounding on islands: check bow, centre and stern. */
    for (int p = -1; p <= 1; p++) {
        float px = s->x + sinf(s->h) * p * c->length * 0.45f;
        float pz = s->z + cosf(s->h) * p * c->length * 0.45f;
        if (island_hit(px, 0.0f, pz, NULL)) {
            if (fabsf(s->speed_kn) > 0.5f) s->rumble_heavy = 0.5f;
            s->x = ox; s->z = oz; s->speed_kn = 0.0f; break;
        }
    }
    for (int oi = 0; oi < num_ships; oi++) {
        const ship_t *o = &ships[oi];
        if (o == s) continue;
        if (!(o->sinking && o->sink_t > 4.0f)) {
            for (int p = -1; p <= 1; p++) {
                float px = s->x + sinf(s->h) * p * c->length * 0.45f;
                float pz = s->z + cosf(s->h) * p * c->length * 0.45f;
                float lx, lz;
                ship_local(o, px, pz, &lx, &lz);
                if (fabsf(lz) < o->c->length * 0.5f && fabsf(lx) < o->c->beam * 0.5f + 0.5f) {
                    if (fabsf(s->speed_kn) > 0.5f) s->rumble_heavy = 0.5f;
                    s->x = ox; s->z = oz; s->speed_kn = 0.0f; break;
                }
            }
        }
    }
    float lim = MAP_HALF - 12.0f;
    if (fabsf(s->x) > lim || fabsf(s->z) > lim) {
        s->x = clampf(s->x, -lim, lim); s->z = clampf(s->z, -lim, lim);
        s->speed_kn = 0.0f;
    }

    /* Turrets traverse toward the commanded bearing within their arcs. */
    for (int i = 0; i < c->nturrets; i++) {
        float want = clampf(wrap_angle(s->aim_rel - c->tur[i].facing), -2.6f, 2.6f);
        float step = c->turret_rate * dt;
        float d = want - s->tur[i].rel;
        s->tur[i].rel += clampf(d, -step, step);
        if (s->tur[i].reload > 0.0f) s->tur[i].reload -= dt;
    }
    float es = DEG2RAD(8.0f) * dt;
    s->cur_elev += clampf(s->aim_elev - s->cur_elev, -es, es);
    if (s->sec_reload > 0.0f) s->sec_reload -= dt;

    /* Wake */
    for (int i = 0; i < WAKE_POINTS; i++) s->wake_age[i] += dt;
    s->wake_timer += dt;
    if (s->wake_timer > 0.35f && fabsf(v) > 0.6f && !s->sinking) {
        s->wake_timer = 0.0f;
        s->wake_x[s->wake_head] = s->x - sinf(s->h) * c->length * 0.5f;
        s->wake_z[s->wake_head] = s->z - cosf(s->h) * c->length * 0.5f;
        s->wake_age[s->wake_head] = 0.0f;
        s->wake_head = (s->wake_head + 1) % WAKE_POINTS;
    }

    if (s->cam_hold > 0.0f) s->cam_hold -= dt;
}

static void shell_ended(int idx, bool hit, float x, float y, float z, const shell_t *sh)
{
    for (int i = 0; i < num_ships; i++) {
        ship_t *s = &ships[i];
        if (s->cam_shell != idx) continue;
        s->cam_shell = -1;
        s->cam_hold = hit ? 2.0f : 1.2f;
        /* Hold a short distance back along the shell's path, a little above. */
        float hv = sqrtf(sh->vx * sh->vx + sh->vz * sh->vz);
        float nx = hv > 0.01f ? sh->vx / hv : 0.0f, nz = hv > 0.01f ? sh->vz / hv : 1.0f;
        s->hold_eye[0] = x - nx * 15.0f + nz * 4.0f;
        s->hold_eye[1] = 5.0f;
        s->hold_eye[2] = z - nz * 15.0f - nx * 4.0f;
        s->hold_at[0] = x; s->hold_at[1] = y > 1.0f ? y : 1.0f; s->hold_at[2] = z;
    }
}

/* Bullet cam: once the followed shell is ~30 units (300 m) from its target,
 * stop following and hold the frame there so the hit plays out in view. */
static void update_bullet_cams(void)
{
    for (int i = 0; i < num_ships; i++) {
        ship_t *s = &ships[i];
        if (s->cam_shell < 0) continue;
        const shell_t *sh = &shells[s->cam_shell];
        if (!sh->active) continue;
        if (s->cam_target < 0) continue;
        const ship_t *t = &ships[s->cam_target];
        float dx = t->x - sh->x, dz = t->z - sh->z;
        if (dx * dx + dz * dz > 30.0f * 30.0f) continue;
        float sp = sqrtf(sh->vx * sh->vx + sh->vy * sh->vy + sh->vz * sh->vz);
        s->hold_eye[0] = sh->x - sh->vx / sp * 6.0f;
        s->hold_eye[1] = fmaxf(sh->y - sh->vy / sp * 6.0f + 1.5f, 3.0f);
        s->hold_eye[2] = sh->z - sh->vz / sp * 6.0f;
        s->hold_at[0] = t->x; s->hold_at[1] = 2.0f; s->hold_at[2] = t->z;
        s->cam_hold = 2.6f;     /* remaining flight plus two seconds on the hit */
        s->cam_shell = -1;
    }
}

static void update_shells(float dt)
{
    for (int i = 0; i < MAX_SHELLS; i++) {
        shell_t *sh = &shells[i];
        if (!sh->active) continue;
        /* Shells cover up to ~6 units a frame. High in the air a few steps do;
         * near the water (ship height) step at most ~1 unit so none can pass
         * through a hull between steps. */
        int SUB = 3;
        if (sh->y + sh->vy * dt < 12.0f) {
            float sp = sqrtf(sh->vx * sh->vx + sh->vy * sh->vy + sh->vz * sh->vz);
            SUB = (int)(sp * dt) + 1;
            if (SUB < 3) SUB = 3;
            if (SUB > 32) SUB = 32;
        }
        float sdt = dt / SUB;
        for (int k = 0; k < SUB && sh->active; k++) {
            sh->vy -= GRAVITY * sdt;
            sh->x += sh->vx * sdt; sh->y += sh->vy * sdt; sh->z += sh->vz * sdt;

            for (int t = 0; t < num_ships; t++) {
                if (t == sh->owner || ships[t].team == ships[sh->owner].team) continue;
                ship_t *target = &ships[t];
                if (ship_contains(target, sh->x, sh->y, sh->z)) {
                    if (!target->sinking && net_role != NET_CLIENT) {
                        target->rumble_heavy = fmaxf(target->rumble_heavy, sh->big ? 0.45f : 0.2f);
                        target->hp -= sh->dmg * armour_factor(sh, target);
                        if (target->hp <= 0.0f) { target->hp = 0.0f; target->sinking = true; target->sink_t = 0.0f; }
                    }
                    spawn_particle(P_EXPLOSION, sh->x, sh->y, sh->z);
                    sh->active = false;
                    shell_ended(i, true, sh->x, sh->y, sh->z, sh);
                    break;
                }
            }
            if (!sh->active) break;
            if (island_hit(sh->x, sh->y, sh->z, NULL)) {
                spawn_particle(P_DUST, sh->x, sh->y, sh->z);
                sh->active = false;
                shell_ended(i, false, sh->x, sh->y, sh->z, sh);
            } else if (sh->y < 0.0f) {
                spawn_particle(sh->big ? P_SPLASH_BIG : P_SPLASH_SMALL, sh->x, 0.0f, sh->z);
                sh->active = false;
                shell_ended(i, false, sh->x, 0.0f, sh->z, sh);
            } else if (fabsf(sh->x) > MAP_HALF + 500.0f || fabsf(sh->z) > MAP_HALF + 500.0f) {
                sh->active = false;
                shell_ended(i, false, sh->x, sh->y, sh->z, sh);
            }
        }
    }
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!parts[i].active) continue;
        parts[i].t += dt;
        if (parts[i].t >= parts[i].life) parts[i].active = false;
    }
}

/* ---------------------------------------------------------------- drawing */

static void quad_y(float x0, float z0, float x1, float z1, float y)
{
    glVertex3f(x0, y, z0); glVertex3f(x1, y, z0); glVertex3f(x1, y, z1); glVertex3f(x0, y, z1);
}

static void cube(float x, float y, float z, float hw, float h, float r, float g, float b)
{
    glBegin(GL_QUADS);
    glColor3f(r, g, b);
    quad_y(x - hw, z - hw, x + hw, z + hw, y + h);
    glColor3f(r * 0.8f, g * 0.8f, b * 0.8f);
    glVertex3f(x - hw, y, z - hw); glVertex3f(x - hw, y + h, z - hw); glVertex3f(x - hw, y + h, z + hw); glVertex3f(x - hw, y, z + hw);
    glVertex3f(x + hw, y, z - hw); glVertex3f(x + hw, y, z + hw); glVertex3f(x + hw, y + h, z + hw); glVertex3f(x + hw, y + h, z - hw);
    glColor3f(r * 0.65f, g * 0.65f, b * 0.65f);
    glVertex3f(x - hw, y, z + hw); glVertex3f(x - hw, y + h, z + hw); glVertex3f(x + hw, y + h, z + hw); glVertex3f(x + hw, y, z + hw);
    glVertex3f(x - hw, y, z - hw); glVertex3f(x + hw, y, z - hw); glVertex3f(x + hw, y + h, z - hw); glVertex3f(x - hw, y + h, z - hw);
    glEnd();
}

/* World geometry recorded once into display lists (see ships.c). */
#define SEA_SEG_MAX 12
#define MAX_MAPS 8
static GLuint dl_sea[SEA_SEG_MAX], dl_island[MAX_MAPS][MAX_ISLANDS], dl_island_far[MAX_MAPS][MAX_ISLANDS], dl_post;
static void emit_island(const island_t *is, int seg);

/* Sea: rings of quads around the camera. Fog is computed per vertex, so
 * rings that get wider with distance give a smooth fog gradient with few
 * vertices. All vertices stay within the RSP's +/-1024 range. */
#define SEA_SEG 12
static const float SEA_RING[] = { 0.0f, 40.0f, 110.0f, 220.0f, 380.0f, 600.0f, 990.0f };
#define SEA_RINGS (int)(sizeof(SEA_RING) / sizeof(SEA_RING[0]))
static void emit_sea(int k)
{
    glBegin(GL_QUADS);
    glColor3f(0.13f, 0.29f, 0.45f);
    for (int r = 0; r < SEA_RINGS - 1; r++) {
        float r0 = SEA_RING[r], r1 = SEA_RING[r + 1];
        {
            float a0 = TWO_PI_F * k / SEA_SEG, a1 = TWO_PI_F * (k + 1) / SEA_SEG;
            glVertex3f(sinf(a0) * r0, 0.0f, cosf(a0) * r0);
            glVertex3f(sinf(a1) * r0, 0.0f, cosf(a1) * r0);
            glVertex3f(sinf(a1) * r1, 0.0f, cosf(a1) * r1);
            glVertex3f(sinf(a0) * r1, 0.0f, cosf(a0) * r1);
        }
    }
    glEnd();
}

static void world_build_lists(void)
{
    for (int k = 0; k < SEA_SEG; k++) {
        dl_sea[k] = glGenLists(1);
        glNewList(dl_sea[k], GL_COMPILE); emit_sea(k); glEndList();
    }
    /* islands of every map, in island-local units (placed with push_at);
     * big islands get more sides */
    for (int m = 0; m < NUM_MAPS && m < MAX_MAPS; m++) {
        const map_t *mp = map_get(m);
        for (int k = 0; k < mp->n; k++) {
            const island_t *is = &mp->isl[k];
            int seg = is->r > 120.0f ? 14 : (is->r > 60.0f ? 10 : 8);
            dl_island[m][k] = glGenLists(1);
            glNewList(dl_island[m][k], GL_COMPILE); emit_island(is, seg); glEndList();
            dl_island_far[m][k] = glGenLists(1);
            glNewList(dl_island_far[m][k], GL_COMPILE); emit_island(is, seg > 8 ? 7 : 5); glEndList();
        }
    }
    dl_post = glGenLists(1);
    glNewList(dl_post, GL_COMPILE); cube(0.0f, 0.0f, 0.0f, 0.6f, 8.0f, 0.8f, 0.15f, 0.12f); glEndList();
}

/* View culling: is a circle (x, z, radius) inside the camera's horizontal
 * field of view and within its far distance? */
typedef struct { float ex, ez, fx, fz, cos_half, far, tan_half; } cull_t;
static cull_t cull_setup(const float eye[3], const float at[3], float fov_v_deg, float aspect, float zfar)
{
    cull_t c;
    c.ex = eye[0]; c.ez = eye[2];
    float dx = at[0] - eye[0], dz = at[2] - eye[2];
    float l = sqrtf(dx * dx + dz * dz) + 1e-6f;
    c.fx = dx / l; c.fz = dz / l;
    float half_h = atanf(tanf(DEG2RAD(fov_v_deg) * 0.5f) * aspect);
    c.cos_half = cosf(fminf(half_h + 0.05f, PI_F * 0.5f));
    c.far = zfar;
    c.tan_half = tanf(DEG2RAD(fov_v_deg) * 0.5f);
    return c;
}
static bool cull_visible(const cull_t *c, float x, float z, float r)
{
    float dx = x - c->ex, dz = z - c->ez;
    float d2 = dx * dx + dz * dz;
    if (d2 < r * r) return true;
    float d = sqrtf(d2);
    if (d - r > c->far) return false;
    float along = dx * c->fx + dz * c->fz;
    /* angle test, widened by the object's angular radius */
    float sin_r = r / d;
    return along / d >= c->cos_half - sin_r;
}

static void draw_sea(float far, const cull_t *cull)
{
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);      /* the sea is drawn first: nothing to test against */
    /* libdragon's RSP vertex format is 16-bit fixed point (about +/-1024
     * units), so the sea is drawn relative to the snapped focus point with
     * every vertex kept well inside that range. Fog is per vertex, so the near
     * sea is small tiles; checker tiles also give a sense of motion. */
    /* only the sectors facing the camera's view direction */
    glPushMatrix();                /* the render origin is the camera */
    float sea_scale = fmaxf(1.0f, far / 980.0f) * g_irs;
    if (sea_scale != 1.0f) glScalef(sea_scale, 1.0f, sea_scale);
    float view_yaw = atan2f(cull->fx, cull->fz);
    float limit = acosf(clampf(cull->cos_half, -1.0f, 1.0f)) + PI_F / SEA_SEG + 0.35f;
    for (int k = 0; k < SEA_SEG; k++) {
        float mid = TWO_PI_F * (k + 0.5f) / SEA_SEG;
        if (fabsf(wrap_angle(mid - view_yaw)) <= limit) glCallList(dl_sea[k]);
    }
    glPopMatrix();

    /* Wakes: one tapering ribbon per ship from the stern back through
     * every other recorded point, only for ships whose trail can be seen. */
    glColor3f(0.85f, 0.90f, 0.95f);
    for (int si = 0; si < num_ships; si++) {
        const ship_t *sp = &ships[si];
        if (!cull_visible(cull, sp->x, sp->z, 70.0f)) continue;
        float px = sp->x - sinf(sp->h) * sp->c->length * 0.5f;
        float pz = sp->z - cosf(sp->h) * sp->c->length * 0.5f;
        float dirx = sinf(sp->h), dirz = cosf(sp->h);
        int n = 0;
        glBegin(GL_TRIANGLE_STRIP);
        wv(px - dirz * 0.8f, 0.0f, pz + dirx * 0.8f);
        wv(px + dirz * 0.8f, 0.0f, pz - dirx * 0.8f);
        for (int k = 1; k <= WAKE_POINTS; k += 2) {
            int idx = (sp->wake_head - k + WAKE_POINTS * 2) % WAKE_POINTS;
            float a = sp->wake_age[idx];
            if (a > 7.0f) break;
            float wx = sp->wake_x[idx], wz = sp->wake_z[idx];
            float dx = px - wx, dz = pz - wz, l = sqrtf(dx * dx + dz * dz);
            if (l > 0.01f) { dirx = dx / l; dirz = dz / l; }
            float w = 0.8f + a * 0.6f;
            wv(wx - dirz * w, 0.0f, wz + dirx * w);
            wv(wx + dirz * w, 0.0f, wz - dirx * w);
            px = wx; pz = wz; n++;
        }
        glEnd();
        (void)n;
    }
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
}

static void emit_island(const island_t *is, int SEG)
{
    {
        float rr[3] = { is->r, is->r * 0.85f, is->r * 0.45f };
        float yy[3] = { -0.5f, 1.2f, is->h * 0.7f };
        glBegin(GL_QUADS);
        for (int ring = 0; ring < 2; ring++) {
            if (ring == 0) glColor3f(0.70f, 0.64f, 0.45f);
            else           glColor3f(0.28f, 0.45f, 0.22f);
            for (int i = 0; i < SEG; i++) {
                float a0 = TWO_PI_F * i / SEG, a1 = TWO_PI_F * (i + 1) / SEG;
                glVertex3f(sinf(a0) * rr[ring], yy[ring], cosf(a0) * rr[ring]);
                glVertex3f(sinf(a1) * rr[ring], yy[ring], cosf(a1) * rr[ring]);
                glVertex3f(sinf(a1) * rr[ring + 1], yy[ring + 1], cosf(a1) * rr[ring + 1]);
                glVertex3f(sinf(a0) * rr[ring + 1], yy[ring + 1], cosf(a0) * rr[ring + 1]);
            }
        }
        glEnd();
        glBegin(GL_TRIANGLES);
        glColor3f(0.22f, 0.36f, 0.18f);
        for (int i = 0; i < SEG; i++) {
            float a0 = TWO_PI_F * i / SEG, a1 = TWO_PI_F * (i + 1) / SEG;
            glVertex3f(sinf(a0) * rr[2], yy[2], cosf(a0) * rr[2]);
            glVertex3f(sinf(a1) * rr[2], yy[2], cosf(a1) * rr[2]);
            glVertex3f(0.0f, is->h, 0.0f);
        }
        glEnd();
    }
}


static void bb_quad(float cx, float cy, float cz, float rx, float rz, float x0, float x1, float y0, float y1);

/* Shells and particles are camera-facing quads, culled to the view. Shells
 * are only drawn where they'd be at least a pixel or so on screen. */
static void draw_effects(const float eye[3], const cull_t *cull)
{
    float rx = cull->fz, rz = -cull->fx;              /* camera right, in x/z */
    float shell_max = 60.0f / cull->tan_half;
    glBegin(GL_QUADS);
    glColor3f(1.0f, 0.85f, 0.4f);
    for (int i = 0; i < MAX_SHELLS; i++) {
        const shell_t *sh = &shells[i];
        if (!sh->active) continue;
        float ex = sh->x - eye[0], ey = sh->y - eye[1], ez = sh->z - eye[2];
        float d2 = ex * ex + ey * ey + ez * ez;
        /* shells right next to the camera (bullet cam) would fill the screen */
        if (d2 < 14.0f * 14.0f || d2 > shell_max * shell_max) continue;
        if (!cull_visible(cull, sh->x, sh->z, 1.0f)) continue;
        float sz = sh->big ? 0.25f : 0.15f;
        bb_quad(sh->x, sh->y, sh->z, rx, rz, -sz, sz, -sz, sz);
    }
    for (int i = 0; i < MAX_PARTICLES; i++) {
        particle_t *p = &parts[i];
        if (!p->active || !cull_visible(cull, p->x, p->z, 4.0f)) continue;
        float f = p->t / p->life;
        switch (p->type) {
        case P_SPLASH_BIG:
            glColor3f(0.92f, 0.95f, 1.0f);
            bb_quad(p->x, 0.0f, p->z, rx, rz, -1.3f, 1.3f, 0.0f, 12.0f * sinf(f * PI_F));
            break;
        case P_SPLASH_SMALL:
            glColor3f(0.92f, 0.95f, 1.0f);
            bb_quad(p->x, 0.0f, p->z, rx, rz, -0.5f, 0.5f, 0.0f, 4.0f * sinf(f * PI_F));
            break;
        case P_EXPLOSION: {
            float s = 0.8f + f * 1.6f;
            glColor3f(1.0f, 0.55f - f * 0.4f, 0.1f);
            bb_quad(p->x, p->y, p->z, rx, rz, -s, s, -s * 0.5f, s);
            break; }
        case P_FLASH:
            glColor3f(1.0f, 0.9f, 0.5f);
            bb_quad(p->x, p->y, p->z, rx, rz, -1.5f, 1.5f, -1.0f, 1.0f);
            break;
        case P_DUST: {
            float s = 0.6f + f * 1.0f;
            glColor3f(0.55f, 0.48f, 0.35f);
            bb_quad(p->x, p->y, p->z, rx, rz, -s, s, -0.5f, 1.5f);
            break; }
        }
    }
    glEnd();
}

/* Enemy marker: a coloured triangle over each other ship, scaled with
 * distance so it stays readable across the map. Drawn without fog. */
/* A camera-facing bar: corners at (x0..x1, y0..y1) in the plane spanned by
 * the camera's right vector (rx, rz) and world up, around (cx, cy, cz). */
static void bb_quad(float cx, float cy, float cz, float rx, float rz, float x0, float x1, float y0, float y1)
{
    wv(cx + rx * x0, cy + y0, cz + rz * x0);
    wv(cx + rx * x1, cy + y0, cz + rz * x1);
    wv(cx + rx * x1, cy + y1, cz + rz * x1);
    wv(cx + rx * x0, cy + y1, cz + rz * x0);
}

/* The next turret to fire, for the "where the guns point" marker. */
static int next_ready_turret(const ship_t *s)
{
    for (int k = 0; k < s->c->nturrets; k++) {
        int i = (s->next_gun + k) % s->c->nturrets;
        if (s->tur[i].reload <= 0.0f) return i;
    }
    return s->next_gun;
}

/* Aim reticle (white, where shells will land) and gun marker (where the next
 * turret actually points right now: green when it's on the reticle, yellow
 * while training or blocked, orange while every turret is reloading). Drawn
 * without fog or depth so they show at any range. In the scope the centre
 * crosshair is the reticle, so only the gun marker is drawn there. */
static void draw_reticles(int viewer, const float eye[3], bool scope)
{
    const ship_t *s = &ships[viewer];
    if (s->sinking) return;
    float v = s->c->shell_speed;

    float ayaw = s->h + s->aim_rel;
    float D = range_for_elev(v, s->aim_elev);
    float ax = s->x + sinf(ayaw) * D, az = s->z + cosf(ayaw) * D;

    int g = next_ready_turret(s);
    const turret_def_t *td = &s->c->tur[g];
    float gyaw = s->h + td->facing + s->tur[g].rel;
    float gD = range_for_elev(v, s->cur_elev);
    float gx = s->x + sinf(s->h) * td->z + sinf(gyaw) * gD;
    float gz = s->z + cosf(s->h) * td->z + cosf(gyaw) * gD;

    glDisable(GL_FOG);
    glDisable(GL_DEPTH_TEST);
    glBegin(GL_QUADS);

    if (!scope) {
        float dx = ax - eye[0], dz = az - eye[2];
        float d = sqrtf(dx * dx + dz * dz);
        float sz = fmaxf(1.0f, d * 0.022f);
        float yaw = atan2f(dx, dz);
        float rx = cosf(yaw), rz = -sinf(yaw);
        float cy = sz * 0.6f;
        float k = pull_in(eye, &ax, &cy, &az);
        sz *= k;
        float t = sz * 0.12f, gap = sz * 0.3f;
        glColor3f(1.0f, 1.0f, 1.0f);
        bb_quad(ax, cy, az, rx, rz, -sz, -gap, -t, t);       /* left  */
        bb_quad(ax, cy, az, rx, rz, gap, sz, -t, t);         /* right */
        bb_quad(ax, cy, az, rx, rz, -t, t, gap, sz);         /* top   */
        bb_quad(ax, cy, az, rx, rz, -t, t, -sz, -gap);       /* bottom */
    }

    {
        float dx = gx - eye[0], dz = gz - eye[2];
        float d = sqrtf(dx * dx + dz * dz);
        float sz = fmaxf(0.5f, d * 0.008f);
        float yaw = atan2f(dx, dz);
        float rx = cosf(yaw), rz = -sinf(yaw);
        float cy = scope ? sz * 0.6f : fmaxf(1.0f, d * 0.022f) * 0.6f;
        sz *= pull_in(eye, &gx, &cy, &gz);
        bool loaded = s->tur[g].reload <= 0.0f;
        if (!loaded)                       glColor3f(0.90f, 0.51f, 0.16f);
        else if (turret_on_target(s, g))   glColor3f(0.31f, 0.86f, 0.35f);
        else                               glColor3f(0.92f, 0.82f, 0.24f);
        bb_quad(gx, cy, gz, rx, rz, -sz * 0.5f, sz * 0.5f, -sz * 0.5f, sz * 0.5f);
    }
    glEnd();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
}

static void draw_markers(int viewer, const float eye[3])
{
    glDisable(GL_FOG);
    glDisable(GL_DEPTH_TEST);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < num_ships; i++) {
        if (i == viewer || (ships[i].sinking && ships[i].sink_t > 4.0f)) continue;
        float dx = ships[i].x - eye[0], dz = ships[i].z - eye[2];
        float d = sqrtf(dx * dx + dz * dz);
        float s = fmaxf(1.5f, d * 0.018f) * g_mark_k;
        float yaw = atan2f(dx, dz);
        float rx = cosf(yaw) * s, rz = -sinf(yaw) * s;
        float y = 10.0f + s;
        bool enemy = ships[i].team != ships[viewer].team;
        if (!enemy) { s *= 0.6f; rx *= 0.6f; rz *= 0.6f; glColor3f(0.3f, 0.6f, 1.0f); }
        else if (i == ships[viewer].target) glColor3f(1.0f, 0.85f, 0.2f);   /* your target */
        else glColor3f(1.0f, 0.3f, 0.25f);
        float bx = ships[i].x, bz = ships[i].z;
        float k = pull_in(eye, &bx, &y, &bz);
        s *= k; rx *= k; rz *= k;
        wv(bx - rx, y + s * 1.4f, bz - rz);
        wv(bx + rx, y + s * 1.4f, bz + rz);
        wv(bx, y, bz);
    }
    glEnd();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
}

typedef struct {
    float eye[3], at[3];
    float fov, znear, zfar, fog_start, fog_end;
    bool scope;
    bool bullet;
} view_t;

static view_t compute_view(const ship_t *s)
{
    view_t v = { .fov = 60.0f, .znear = 1.5f, .zfar = 1500.0f };
#ifdef SHOWCASE
    {   /* orbit each ship in turn, 6 seconds each */
        static float st; st += 1.0f / 30.0f;
        const ship_t *f = &ships[(int)(st / 6.0f) % num_ships];
        float a = st * 0.5f, r = f->c->length * 1.1f;
        v.eye[0] = f->x + sinf(a) * r; v.eye[1] = f->c->length * 0.3f; v.eye[2] = f->z + cosf(a) * r;
        v.at[0] = f->x; v.at[1] = 1.5f; v.at[2] = f->z;
        v.fog_end = 900.0f; v.fog_start = 600.0f; v.zfar = 920.0f;
        return v;
    }
#endif
    float yaw = s->h + s->aim_rel;
    float dx = sinf(yaw), dz = cosf(yaw);

    if (s->cam_hold > 0.0f) {
        memcpy(v.eye, s->hold_eye, sizeof(v.eye));
        memcpy(v.at, s->hold_at, sizeof(v.at));
        v.fov = 45.0f; v.fog_start = 450.0f; v.fog_end = 1000.0f; v.zfar = 1020.0f; v.bullet = true;
        return v;
    }
    if (s->cam_shell >= 0 && shells[s->cam_shell].active) {
        const shell_t *sh = &shells[s->cam_shell];
        float sp = sqrtf(sh->vx * sh->vx + sh->vy * sh->vy + sh->vz * sh->vz);
        float nx = sh->vx / sp, ny = sh->vy / sp, nz = sh->vz / sp;
        v.eye[0] = sh->x - nx * 6.0f; v.eye[1] = sh->y - ny * 6.0f + 1.5f; v.eye[2] = sh->z - nz * 6.0f;
        v.at[0] = sh->x + nx * 10.0f; v.at[1] = sh->y + ny * 10.0f; v.at[2] = sh->z + nz * 10.0f;
        v.fov = 50.0f; v.fog_start = 450.0f; v.fog_end = 1000.0f; v.zfar = 1020.0f; v.bullet = true;
        return v;
    }
    if (s->zoom <= 3) {
        int k = s->zoom - 1;
        v.eye[0] = s->x - dx * TP_BACK[k]; v.eye[1] = TP_UP[k]; v.eye[2] = s->z - dz * TP_BACK[k];
        v.at[0] = s->x + dx * 40.0f;       v.at[1] = 2.0f;      v.at[2] = s->z + dz * 40.0f;
        v.fog_end = TP_FOGEND[k];
        v.fog_start = v.fog_end * 0.35f;
        v.zfar = v.fog_end + 20.0f;
        return v;
    }
    /* Scope: look from the bridge toward where the guns will land. */
    float D = fmaxf(range_for_elev(s->c->shell_speed, s->aim_elev), 40.0f);
    v.eye[0] = s->x + sinf(s->h) * 2.0f; v.eye[1] = 9.0f; v.eye[2] = s->z + cosf(s->h) * 2.0f;
    v.at[0] = s->x + dx * D;             v.at[1] = 0.0f; v.at[2] = s->z + dz * D;
    v.fov = SCOPE_FOV[s->zoom - 4];
    v.znear = 4.0f;
    /* see past the fall of shot; the render scale keeps fog in the RSP's range */
    v.fog_end = clampf(D + 800.0f, 650.0f, 3900.0f);
    v.fog_start = v.fog_end * 0.8f;          /* clear out to the fall of shot */
    v.zfar = v.fog_end + 20.0f;
    v.scope = true;
    return v;
}

static const GLfloat SKY[4] = { 0.67f, 0.75f, 0.83f, 1.0f };

static void render_world_view(int viewer, int vx, int vy, int vw, int vh, view_t *out)
{
    ship_t *s = &ships[viewer];
    view_t v = compute_view(s);
    /* Wide split-screen strips: narrow the vertical field of view so the
     * horizontal one stays near 100 degrees instead of ~115. */
    if (!v.scope && (float)vw / (float)vh > 1.6f) v.fov *= 0.75f;
    /* quarter-screen views (3-4 players): about 20% shorter draw distance */
    if (vw <= 160 && !v.bullet) {
        v.fog_start *= 0.8f; v.fog_end *= 0.8f;
        v.zfar = fminf(v.zfar, v.fog_end + 20.0f);
    }
    *out = v;

    glViewport(vx, vy, vw, vh);
    glScissor(vx, vy, vw, vh);

    /* Render space: origin at the camera, scaled so the far distance stays
     * under ~950 units (16-bit RSP vertices and fog). */
    g_ro_x = v.eye[0]; g_ro_z = v.eye[2];
    g_irs = v.zfar > 950.0f ? 950.0f / v.zfar : 1.0f;
    g_pull_lim = v.zfar * 0.8f;
    g_mark_k = v.scope ? tanf(DEG2RAD(v.fov) * 0.5f) / tanf(DEG2RAD(30.0f)) : 1.0f;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(v.fov, (float)vw / (float)vh, v.znear * g_irs, v.zfar * g_irs);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0.0f, v.eye[1] * g_irs, 0.0f,
              (v.at[0] - g_ro_x) * g_irs, v.at[1] * g_irs, (v.at[2] - g_ro_z) * g_irs, 0.0f, 1.0f, 0.0f);

    glFogf(GL_FOG_START, v.fog_start * g_irs);
    glFogf(GL_FOG_END, v.fog_end * g_irs);
    glFogfv(GL_FOG_COLOR, SKY);

    float fx = v.scope ? v.at[0] : (v.bullet ? v.at[0] : s->x);
    float fz = v.scope ? v.at[2] : (v.bullet ? v.at[2] : s->z);
    cull_t cull = cull_setup(v.eye, v.at, v.fov, (float)vw / (float)vh, v.fog_end);
    prof_begin();
    draw_sea(v.zfar, &cull);
    (void)fx; (void)fz;
    prof_mark(PF_SEA);
    for (int k = 0; k < NUM_ISLANDS; k++) {
        if (!cull_visible(&cull, ISLANDS[k].x, ISLANDS[k].z, ISLANDS[k].r)) continue;
        float dx = ISLANDS[k].x - v.eye[0], dz = ISLANDS[k].z - v.eye[2];
        float px = ISLANDS[k].r * 2.0f / ((sqrtf(dx * dx + dz * dz) + 1.0f) * 2.0f * cull.tan_half) * vh;
        push_at(ISLANDS[k].x, 0.0f, ISLANDS[k].z);
        glCallList(px < 50.0f ? dl_island_far[g_map_index][k] : dl_island[g_map_index][k]);
        glPopMatrix();
    }
    prof_mark(PF_ISL);
    int nposts = (int)(MAP_HALF / 400.0f);
    for (int i = -nposts; i <= nposts; i++) {   /* map-edge posts every 4 km */
        float pp = i * 400.0f;
        const float px[4] = { pp, pp, -MAP_HALF, MAP_HALF }, pz[4] = { -MAP_HALF, MAP_HALF, pp, pp };
        for (int k = 0; k < 4; k++) {
            if (!cull_visible(&cull, px[k], pz[k], 2.0f)) continue;
            push_at(px[k], 0.0f, pz[k]); glCallList(dl_post); glPopMatrix();
        }
    }
    prof_mark(PF_BND);
    for (int i = 0; i < num_ships; i++) {
        if (!cull_visible(&cull, ships[i].x, ships[i].z, ships[i].c->length * 0.5f + 4.0f)) continue;
        if (i == viewer && v.scope) continue;   /* don't look through our own mast */
        float dx = ships[i].x - v.eye[0], dz = ships[i].z - v.eye[2];
        float dist = sqrtf(dx * dx + dz * dz) + 1.0f;
        /* fraction of the view width the ship spans; small ones get the low-detail model */
        float px = ships[i].c->length / (dist * 2.0f * cull.tan_half) * vh;
        draw_ship(&ships[i], px < 25.0f ? 2 : (px < 70.0f ? 1 : 0));   /* 0 full, 1 low, 2 far */
    }
    prof_mark(PF_SHIP);
    draw_effects(v.eye, &cull);
    draw_markers(viewer, v.eye);
    if (!v.bullet) draw_reticles(viewer, v.eye, v.scope);
    prof_mark(PF_FX);
}

/* ---------------------------------------------------------------- 2D overlay */

static void fill_rect(int x0, int y0, int x1, int y1)
{
    if (x1 > x0 && y1 > y0) rdpq_fill_rectangle(x0, y0, x1, y1);
}

/* Large round scope: black outside a circle filling most of the view. */
static void draw_scope_mask(int left, int top, int w, int h)
{
    float cx = w * 0.5f, cy = h * 0.5f, R = h * 0.48f;
    rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
    for (int y = 0; y < h; y++) {
        float dy = y + 0.5f - cy;
        if (fabsf(dy) >= R) { fill_rect(left, top + y, left + w, top + y + 1); continue; }
        float half = sqrtf(R * R - dy * dy);
        fill_rect(left, top + y, left + (int)(cx - half), top + y + 1);
        fill_rect(left + (int)(cx + half), top + y, left + w, top + y + 1);
    }
    /* crosshair with range ticks */
    rdpq_set_mode_fill(RGBA32(20, 20, 20, 255));
    int icx = left + (int)cx, icy = top + (int)cy, r = (int)R;
    fill_rect(icx - r, icy, icx - 4, icy + 1);
    fill_rect(icx + 4, icy, icx + r, icy + 1);
    fill_rect(icx, icy - r, icx + 1, icy - 4);
    fill_rect(icx, icy + 4, icx + 1, icy + r);
    for (int t = 1; t <= 4; t++) {
        int o = t * r / 5;
        fill_rect(icx - 2, icy + o, icx + 3, icy + o + 1);
        fill_rect(icx - o, icy - 2, icx - o + 1, icy + 3);
        fill_rect(icx + o, icy - 2, icx + o + 1, icy + 3);
    }
}

/* Red arrow pointing toward a predicted collision. In the scope it sits in
 * the black area outside the circle; otherwise at the screen edge. It is
 * steady when contact is more than 3 s away, then blinks faster. */
static void draw_collision_warning(const ship_t *s, int left, int top, int w, int h, const view_t *v)
{
    if (!s->warn || v->bullet) return;
    if (s->warn_t < 3.0f) {
        uint32_t ms = (uint32_t)(get_ticks_us() / 1000);
        uint32_t period = s->warn_t < 1.5f ? 120 : 220;
        if ((ms / period) & 1) return;
    }
    float cam_yaw = atan2f(v->at[0] - v->eye[0], v->at[2] - v->eye[2]);
    float obs_yaw = atan2f(s->warn_x - v->eye[0], s->warn_z - v->eye[2]);
    float th = wrap_angle(obs_yaw - cam_yaw);
    float dx = -sinf(th), dy = -cosf(th);         /* screen: up = ahead, left = port */
    float cx = left + w * 0.5f, cy = top + h * 0.5f;
    float px, py;
    if (v->scope) {
        float R = h * 0.48f + 14.0f;
        px = cx + dx * R; py = cy + dy * R;
    } else {
        px = cx + dx * (w * 0.5f - 18.0f); py = cy + dy * (h * 0.5f - 18.0f);
    }
    px = clampf(px, left + 12.0f, left + w - 12.0f);
    py = clampf(py, top + 12.0f, top + h - 12.0f);

    float tip[2]  = { px + dx * 10.0f, py + dy * 10.0f };
    float b1[2]   = { px - dx * 6.0f - dy * 8.0f, py - dy * 6.0f + dx * 8.0f };
    float b2[2]   = { px - dx * 6.0f + dy * 8.0f, py - dy * 6.0f - dx * 8.0f };
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    rdpq_set_prim_color(RGBA32(255, 40, 30, 255));
    rdpq_triangle(&TRIFMT_FILL, tip, b1, b2);
    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - (w <= 160 ? 36 : 52), top + 52, w <= 160 ? "^02COLL %.1fs" : "^02COLLISION %.1fs", s->warn_t);
}

static void fill_circle(int cx, int cy, int r)
{
    for (int y = -r; y <= r; y++) {
        int half = (int)sqrtf((float)(r * r - y * y) + 0.5f);
        rdpq_fill_rectangle(cx - half, cy + y, cx + half + 1, cy + y + 1);
    }
}

/* Stylised N64 controller with the game's button layout labelled below it.
 * The diagram is 150 x 100 px with its top-left at (ox, oy). */
static void draw_controls_panel(int ox, int oy)
{
    #define R(x0, y0, x1, y1) rdpq_fill_rectangle(ox + (x0), oy + (y0), ox + (x1), oy + (y1))
    rdpq_set_mode_fill(RGBA32(95, 95, 102, 255));         /* L / R shoulders */
    R(8, 0, 42, 6); R(108, 0, 142, 6);
    rdpq_set_mode_fill(RGBA32(178, 178, 184, 255));       /* body and prongs */
    R(8, 4, 142, 44); R(4, 9, 146, 40);
    R(10, 40, 40, 78); R(13, 78, 37, 84);
    R(60, 40, 90, 94); R(63, 94, 87, 100);
    R(110, 40, 140, 78); R(113, 78, 137, 84);
    rdpq_set_mode_fill(RGBA32(70, 70, 76, 255));          /* D-pad */
    R(16, 19, 34, 25); R(22, 13, 28, 31);
    rdpq_set_mode_fill(RGBA32(55, 55, 60, 255));          /* stick well, Z trigger */
    fill_circle(ox + 75, oy + 54, 10);
    R(69, 78, 81, 88);
    rdpq_set_mode_fill(RGBA32(225, 225, 228, 255));       /* stick cap */
    fill_circle(ox + 75, oy + 54, 5);
    rdpq_set_mode_fill(RGBA32(205, 40, 40, 255));         /* Start */
    fill_circle(ox + 75, oy + 22, 3);
    rdpq_set_mode_fill(RGBA32(40, 150, 70, 255));         /* B */
    fill_circle(ox + 102, oy + 20, 4);
    rdpq_set_mode_fill(RGBA32(40, 70, 200, 255));         /* A */
    fill_circle(ox + 109, oy + 31, 4);
    rdpq_set_mode_fill(RGBA32(240, 200, 40, 255));        /* C buttons */
    fill_circle(ox + 128, oy + 12, 3); fill_circle(ox + 128, oy + 30, 3);
    fill_circle(ox + 119, oy + 21, 3); fill_circle(ox + 137, oy + 21, 3);
    #undef R

    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, ox + 71, oy + 87, "Z");
    int ly = oy + 106;
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly,      "STICK AIM GUNS");
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly + 10, "Z     FIRE SALVO");
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly + 20, "R     SECONDARY");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly,      "C UP/DN ENGINE");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly + 10, "C LT/RT RUDDER");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly + 20, "A/B ZOOM IN/OUT");
}

static const char *TELEGRAPH_SHORT[NUM_TELEGRAPH] = {
    "FULL AST", "HALF AST", "STOP", "SLOW", "HALF", "STD", "FULL"
};

/* Per-player HUD inside its viewport (left, top, w, h). Quarter-screen views
 * (4 players) use a compact layout. */
static void draw_hud(int viewer, int left, int top, int w, int h, const view_t *v)
{
    ship_t *s = &ships[viewer];
    ship_t *t = target_of(s);
    int ni = nearest_enemy(s, s->x, s->z);
    const shipclass_t *c = s->c;
    bool compact = w <= 160;
    int L = left + (compact ? 8 : 14);

    if (v->scope) draw_scope_mask(left, top, w, h);
    rdpq_set_mode_standard();

    int hull_pct = (int)(100.0f * s->hp / c->hp + 0.5f);
    int rud = (int)(fabsf(s->rudder) * 35.0f + 0.5f);
    const char *rs = rud == 0 ? "" : (s->rudder > 0.0f ? "S" : "P");
    float rng_km = range_for_elev(c->shell_speed, s->aim_elev) * 0.01f;
    float tgt_km = -1.0f;
    if (t) { float dx = t->x - s->x, dz = t->z - s->z; tgt_km = sqrtf(dx * dx + dz * dz) * 0.01f; }

    if (compact) {
        rdpq_text_printf(NULL, FONT_HUD, L, top + 12, "%s %d%%", c->short_name, hull_pct);
        rdpq_text_printf(NULL, FONT_HUD, L, top + 22, "%s %2.0fkn R%d%s", TELEGRAPH_SHORT[s->telegraph], s->speed_kn, rud, rs);
        if (t) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 20, "RNG%4.1f TGT%4.1f", rng_km, tgt_km);
        else   rdpq_text_printf(NULL, FONT_HUD, L, top + h - 20, "RNG%4.1f TGT --", rng_km);
    } else {
        if (c->hull_id[0]) rdpq_text_printf(NULL, FONT_HUD, L, top + 16, "%s (%s)  HULL %d%%", c->name, c->hull_id, hull_pct);
        else               rdpq_text_printf(NULL, FONT_HUD, L, top + 16, "%s  HULL %d%%", c->name, hull_pct);
        rdpq_text_printf(NULL, FONT_HUD, L, top + 26, "%s %4.1fkn  RUD %2d%s",
                         TELEGRAPH_NAME[s->telegraph], s->speed_kn, rud, rs);
        int brg = (int)(RAD2DEG(-s->aim_rel) + 360.5f) % 360;
        if (t) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 22, "BRG %03d EL %4.1f RNG %3.1fkm TGT %3.1fkm",
                                brg, RAD2DEG(s->aim_elev), rng_km, tgt_km);
        else   rdpq_text_printf(NULL, FONT_HUD, L, top + h - 22, "BRG %03d EL %4.1f RNG %3.1fkm TGT --",
                                brg, RAD2DEG(s->aim_elev), rng_km);
    }

    /* Gun bars: one per main turret. Each empties when that turret fires and
     * refills over its reload. Green = loaded and on the reticle, yellow =
     * loaded but still training (or blocked), orange = reloading. A white
     * tick marks the turret that fires next. */
    const int BAR_W = compact ? 14 : 26, BAR_H = compact ? 4 : 6, CELL = compact ? 24 : 38;
    const int BX0 = compact ? L : left + 38;
    int by0 = top + h - (compact ? 13 : 19);
    for (int i = 0; i < c->nturrets; i++) {
        int bx = BX0 + i * CELL + 9;
        rdpq_set_mode_fill(RGBA32(40, 40, 48, 255));
        rdpq_fill_rectangle(bx, by0, bx + BAR_W, by0 + BAR_H);
        float frac = 1.0f - clampf(s->tur[i].reload / c->main_reload, 0.0f, 1.0f);
        color_t col = s->tur[i].reload > 0.0f ? RGBA32(230, 130, 40, 255)
                    : turret_on_target(s, i) ? RGBA32(80, 220, 90, 255)
                                             : RGBA32(235, 210, 60, 255);
        int fw = (int)(frac * BAR_W + 0.5f);
        if (fw > 0) {
            rdpq_set_mode_fill(col);
            rdpq_fill_rectangle(bx, by0, bx + fw, by0 + BAR_H);
        }
        if (i == s->next_gun) {
            rdpq_set_mode_fill(RGBA32(255, 255, 255, 255));
            rdpq_fill_rectangle(bx, by0 + BAR_H + 1, bx + BAR_W, by0 + BAR_H + 2);
        }
    }
    rdpq_set_mode_standard();
    int ty = top + h - (compact ? 8 : 12);
    if (!compact) rdpq_text_printf(NULL, FONT_HUD, L, ty, "Z%d", s->zoom);
    for (int i = 0; i < c->nturrets; i++)
        rdpq_text_printf(NULL, FONT_HUD, BX0 + i * CELL, ty, "%c", c->turret_letters[i]);
    if (!compact && c->sec_shells > 0) {
        int sx0 = BX0 + c->nturrets * CELL + 4;
        bool in_range = ni >= 0 && secondary_in_range(s, &ships[ni]);
        if (s->sec_reload > 0.0f)
            rdpq_text_printf(NULL, FONT_HUD, sx0, ty, "SEC %d", (int)(s->sec_reload + 0.99f));
        else
            rdpq_text_printf(NULL, FONT_HUD, sx0, ty, "SEC %s", in_range ? "RDY" : "OOR");
    }

    draw_collision_warning(s, left, top, w, h, v);
    rdpq_set_mode_standard();
    if (v->bullet)
        rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - 40, top + 40, "^01BULLET CAM");
    if (s->sinking)
        rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - 60, top + h / 2 + 24, "^02%s SINKING", c->short_name);
}

static void draw_center_text(void)
{
    net_draw_message();
    if (game_state == ST_OVER) {
        const char *msg = winner == 0 ? "VICTORY: ALLIES"
                        : winner == 1 ? "VICTORY: AXIS" : "BOTH FLEETS LOST: DRAW";
        rdpq_text_printf(NULL, FONT_HUD, 160 - 80, 108, "^01%s", msg);
        const char *next = net_role == NET_CLIENT ? "WAITING FOR THE HOST" :
                           net_role == NET_HOST ? "PRESS START: BATTLE SETUP" : "PRESS START: MENU";
        rdpq_text_printf(NULL, FONT_HUD, 160 - (int)strlen(next) * 4, 124, "%s", next);
    } else if (paused) {
        rdpq_set_mode_fill(RGBA32(10, 18, 32, 255));
        rdpq_fill_rectangle(0, 20, 320, 220);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 160 - 24, 40, "^01PAUSED");
        rdpq_text_printf(NULL, FONT_HUD, 160 - 84, 212, "START RESUME   B QUIT");
        draw_controls_panel(85, 54);
        rdpq_set_mode_standard();
    }
}

static void render_game(void)
{
    surface_t *disp = display_get();
    surface_t *zbuf = display_get_zbuf();
    rdpq_attach(disp, zbuf);

    gl_context_begin();
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, 320, 240);
    glClearColor(SKY[0], SKY[1], SKY[2], SKY[3]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glEnable(GL_FOG);
    glShadeModel(GL_FLAT);

    /* Viewports: 1 player full screen, 2 stacked, 3-4 in quarters.
     * GL viewports count y from the bottom; the 2D overlay from the top. */
    static view_t views[MAX_PLAYERS];
    int vl[MAX_PLAYERS], vt[MAX_PLAYERS], vw[MAX_PLAYERS], vh[MAX_PLAYERS];
    for (int p = 0; p < num_players; p++) {
        if (num_players == 1)      { vl[p] = 0; vt[p] = 0; vw[p] = 320; vh[p] = 240; }
        else if (num_players == 2) { vl[p] = 0; vt[p] = p * 120; vw[p] = 320; vh[p] = 120; }
        else                       { vl[p] = (p & 1) * 160; vt[p] = (p >> 1) * 120; vw[p] = 160; vh[p] = 120; }
        render_world_view(player_ship[p], vl[p], 240 - vt[p] - vh[p], vw[p], vh[p], &views[p]);
    }
    glDisable(GL_SCISSOR_TEST);
    gl_context_end();

    prof_begin();
    for (int p = 0; p < num_players; p++)
        draw_hud(player_ship[p], vl[p], vt[p], vw[p], vh[p], &views[p]);
    prof_mark(PF_HUD);
    if (num_players >= 2) {
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(0, 119, 320, 121);
        if (num_players >= 3) {
            rdpq_fill_rectangle(159, 0, 161, 240);
            if (num_players == 3) rdpq_fill_rectangle(161, 121, 320, 240);   /* unused quarter */
        }
        rdpq_set_mode_standard();
    }
    if (show_perf) {
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(104, 2, 216, 12);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 106, 10, "^01%4.1f FPS %2d SHIPS", perf_fps, num_ships);
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(104, 12, 216, 22);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 106, 20, "^01SIM%4.1f GFX%5.1fms", perf_sim_ms, perf_gfx_ms);
#ifdef PERFTEST
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(40, 196, 280, 238);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 44, 206, "^01VIEWS  CHASE FPS  SCOPE FPS");
#ifdef PROFILE
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(4, 150, 316, 194);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 8, 160, "^01GFX/VIEW SEA%4.1f ISL%4.1f BND%4.1f", prof_ms[PF_SEA], prof_ms[PF_ISL], prof_ms[PF_BND]);
        rdpq_text_printf(NULL, FONT_HUD, 8, 170, "^01  SHIPS%5.1f FX%4.1f  HUD(ALL)%5.1f", prof_ms[PF_SHIP], prof_ms[PF_FX], prof_ms[PF_HUD]);
        rdpq_text_printf(NULL, FONT_HUD, 8, 180, "^01SIM TGT%4.1f AI%4.1f UPD%4.1f", prof_ms[PF_TGT], prof_ms[PF_AI], prof_ms[PF_UPD]);
        rdpq_text_printf(NULL, FONT_HUD, 8, 190, "^01    COL%4.1f SHELLS%4.1f", prof_ms[PF_COL], prof_ms[PF_SHL]);
#endif
        static const int VV[3] = { 1, 2, 4 };
        for (int k = 0; k < 3; k++)
            rdpq_text_printf(NULL, FONT_HUD, 44, 216 + k * 9, "^01  %d     %5.1f      %5.1f", VV[k],
                             bench_res[0][k][0], bench_res[1][k][0]);
#endif
    }
    draw_center_text();
    rdpq_detach_show();
}

/* ---------------------------------------------------------------- network play
 * Orion NetCart sessions: up to 4 consoles, one player each, one screen each.
 * The host (the console that created the invite) runs the battle: AI, physics,
 * gunnery and damage. Clients send their commands (engine, rudder, aim and
 * fire presses) every frame, and receive the host's ship states 15 times a
 * second plus every shot fired. Between states a client moves the ships on
 * itself and eases them toward the host's figures, so motion stays smooth
 * with internet latency. Packet layouts: NETPLAY.md. */
#define NET_VERSION 4
#define NET_GAME_ID 0x4E434F31u     /* "NCO1": NetCart lists only lobbies of this game */
enum { PK_START = 'G', PK_CMD = 'C', PK_PICK = 'P', PK_SETUP = 'U',
       PK_STATE = 'S', PK_SHOTS = 'F', PK_LOBBY = 'L' };

/* menus (drawn and run further down) */
enum { M_MAIN, M_SINGLE, M_SPLIT, M_NC, M_NC_SCAN, M_NC_LOBBY, M_NC_SETUP };
static int menu = M_MAIN;
static int pending_cmd;                     /* a NetCart command in flight */
/* battle setup, after a NetCart lobby starts: each seat's ship and whether
 * it has confirmed; a new map (round) makes everyone confirm again */
static int setup_class[NET_MAX_NODES];
static unsigned setup_conf;
static bool setup_mine_conf;
static uint8_t setup_round;

static int my_node = -1, host_node = -1;
static int node_ship[NET_MAX_NODES] = { -1, -1, -1, -1 };
static unsigned net_session_peers;          /* nodes in the running battle */
static float net_state_timer, net_msg_timer;
static uint16_t net_state_seq, net_last_seq;
static bool net_have_seq;
static uint8_t host_last_fire[NET_MAX_NODES], host_last_sec[NET_MAX_NODES];
static char net_msg[40];

typedef struct { uint8_t b[NET_MTU]; int n; } pk_t;
static void pk_u8(pk_t *p, unsigned v) { if (p->n < NET_MTU) p->b[p->n++] = (uint8_t)v; }
static void pk_u16(pk_t *p, unsigned v) { pk_u8(p, v >> 8); pk_u8(p, v); }
static void pk_f32(pk_t *p, float f) { uint32_t u; memcpy(&u, &f, 4); pk_u16(p, u >> 16); pk_u16(p, u & 0xFFFF); }

typedef struct { const uint8_t *b; int n, i; } rd_t;
static unsigned rd_u8(rd_t *r) { return r->i < r->n ? r->b[r->i++] : 0; }
static unsigned rd_u16(rd_t *r) { unsigned h = rd_u8(r); return (h << 8) | rd_u8(r); }
static float rd_f32(rd_t *r) { uint32_t u = (uint32_t)rd_u16(r) << 16; u |= rd_u16(r); float f; memcpy(&f, &u, 4); return f; }

static void net_message(const char *m) { snprintf(net_msg, sizeof(net_msg), "%s", m); net_msg_timer = 4.0f; }
static int bit_count(unsigned m) { int c = 0; while (m) { c += m & 1; m >>= 1; } return c; }

/* ---- shots fired on the host, forwarded to clients ---- */
typedef struct { uint8_t owner, big; float dmg, x, y, z, vx, vy, vz; } shot_ev_t;
static shot_ev_t shot_q[40];
static int shot_qn;

static void net_queue_shot(int idx)
{
    if (shot_qn >= 40) return;
    const shell_t *sh = &shells[idx];
    shot_q[shot_qn++] = (shot_ev_t){ (uint8_t)sh->owner, sh->big, sh->dmg, sh->x, sh->y, sh->z, sh->vx, sh->vy, sh->vz };
}

static void net_flush_shots(void)
{
    if (!shot_qn) return;
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_SHOTS); pk_u8(&p, shot_qn);
    for (int i = 0; i < shot_qn; i++) {
        const shot_ev_t *e = &shot_q[i];
        pk_u8(&p, e->owner); pk_u8(&p, e->big); pk_f32(&p, e->dmg);
        pk_f32(&p, e->x); pk_f32(&p, e->y); pk_f32(&p, e->z);
        pk_f32(&p, e->vx); pk_f32(&p, e->vy); pk_f32(&p, e->vz);
    }
    net_send(NET_BROADCAST, p.b, p.n);
    shot_qn = 0;
}

static void net_client_spawn_shots(rd_t *r)
{
    int n = rd_u8(r), first = -1, last = -1;
    int mine = player_ship[0];
    for (int k = 0; k < n; k++) {
        shot_ev_t e;
        e.owner = rd_u8(r); e.big = rd_u8(r); e.dmg = rd_f32(r);
        e.x = rd_f32(r); e.y = rd_f32(r); e.z = rd_f32(r);
        e.vx = rd_f32(r); e.vy = rd_f32(r); e.vz = rd_f32(r);
        if (e.owner >= num_ships) continue;
        for (int i = 0; i < MAX_SHELLS; i++) {
            if (shells[i].active) continue;
            shells[i] = (shell_t){ .active = true, .x = e.x, .y = e.y, .z = e.z, .vx = e.vx, .vy = e.vy, .vz = e.vz,
                                   .owner = e.owner, .dmg = e.dmg, .big = e.big };
            if (e.big) spawn_particle(P_FLASH, e.x, e.y + 0.5f, e.z);
            if (e.owner == mine && e.big) { if (first < 0) first = i; last = i; }
            break;
        }
    }
    if (first >= 0) consider_bullet_cam(mine, first, last);
}

/* ---- starting a session battle ---- */
static int node_class[NET_MAX_NODES] = { -1, -1, -1, -1 };   /* host: each console's ship pick */

/* Start a session battle from fleet_class (filled by the host's plan, or by
 * the START packet on a client). */
static void new_game_net(int per_team, unsigned peers)
{
    start_battle(per_team);                 /* all ships AI to begin with */
    per_team = num_ships / 2;
    for (int n = 0; n < NET_MAX_NODES; n++) {
        node_ship[n] = -1;
        if (!(peers & (1u << n))) continue;
        int idx = (n & 1) * per_team + (n >> 1);   /* same layout as split screen */
        node_ship[n] = idx;
        ships[idx].ai = false;                     /* a person commands it */
        ships[idx].player = -1;
        host_last_fire[n] = host_last_sec[n] = 0;
    }
    num_players = 1;
    player_ship[0] = node_ship[my_node] >= 0 ? node_ship[my_node] : 0;
    ships[player_ship[0]].player = 0;
    net_session_peers = peers;
    net_fire_count = net_sec_count = 0;
    net_state_timer = 0.0f;
    net_have_seq = false;
    shot_qn = 0;
}

static void net_host_start(void)
{
    unsigned peers = net_peers();
    int team_humans[2] = { 0, 0 };
    for (int n = 0; n < NET_MAX_NODES; n++) if (peers & (1u << n)) team_humans[n & 1]++;
    int per_team = team_humans[0] > team_humans[1] ? team_humans[0] : team_humans[1];
    if (per_team < 1) per_team = 1;
    /* everyone's pick from battle setup */
    for (int n = 0; n < NET_MAX_NODES; n++) node_class[n] = setup_class[n];
    int human[MAX_SHIPS];
    for (int i = 0; i < MAX_SHIPS; i++) human[i] = -1;
    for (int n = 0; n < NET_MAX_NODES; n++) {
        if (!(peers & (1u << n))) continue;
        int c = node_class[n];
        if (c < 0 || c >= NUM_CLASSES || !SHIPS[c].playable || SIDE_OF_NATION(SHIPS[c].nation) != (n & 1))
            c = player_class[n];                    /* no valid pick heard: that seat's default */
        human[(n & 1) * per_team + (n >> 1)] = c;
    }
    plan_fleets(per_team, human);
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_START); pk_u8(&p, NET_VERSION); pk_u8(&p, per_team); pk_u8(&p, peers); pk_u8(&p, g_map_index);
    for (int i = 0; i < per_team * 2; i++) pk_u8(&p, fleet_class[i]);
    net_send(NET_BROADCAST, p.b, p.n);
    new_game_net(per_team, peers);
}

/* ---- client -> host: commands ---- */
static void net_send_cmd(void)
{
    const ship_t *s = &ships[player_ship[0]];
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_CMD);
    pk_u8(&p, s->telegraph);
    pk_f32(&p, s->rudder);
    pk_f32(&p, s->aim_rel);
    pk_f32(&p, s->aim_elev);
    pk_u8(&p, net_fire_count);
    pk_u8(&p, net_sec_count);
    net_send(host_node, p.b, p.n);
}

static void net_host_apply_cmd(int node, rd_t *r)
{
    int si = node_ship[node];
    if (si < 0 || si >= num_ships) return;
    ship_t *s = &ships[si];
    unsigned tele = rd_u8(r);
    float rud = rd_f32(r), arel = rd_f32(r), aelev = rd_f32(r);
    uint8_t fire = rd_u8(r), sec = rd_u8(r);
    if (s->sinking || s->ai) return;
    if (tele < NUM_TELEGRAPH) s->telegraph = tele;
    s->rudder = clampf(rud, -1.0f, 1.0f);
    s->aim_rel = wrap_angle(arel);
    s->aim_elev = clampf(aelev, 0.0f, DEG2RAD(45.0f));
    for (int k = 0; k < 4 && host_last_fire[node] != fire; k++) { host_last_fire[node]++; fire_main(si); }
    host_last_fire[node] = fire;
    for (int k = 0; k < 4 && host_last_sec[node] != sec; k++) { host_last_sec[node]++; fire_secondary(si); }
    host_last_sec[node] = sec;
}

/* ---- host -> clients: state ---- */
static void net_send_state(void)
{
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_STATE);
    pk_u16(&p, ++net_state_seq);
    pk_u8(&p, game_state);
    pk_u8(&p, (uint8_t)(winner & 0xFF));
    pk_u8(&p, num_ships);
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        pk_f32(&p, s->x); pk_f32(&p, s->z); pk_f32(&p, s->h);
        pk_f32(&p, s->speed_kn); pk_f32(&p, s->rudder); pk_f32(&p, s->hp); pk_f32(&p, s->sink_t);
        pk_f32(&p, s->cur_elev); pk_f32(&p, s->aim_rel); pk_f32(&p, s->aim_elev);
        for (int t = 0; t < MAX_TURRETS; t++) pk_f32(&p, s->tur[t].rel);
        for (int t = 0; t < MAX_TURRETS; t++) pk_f32(&p, s->tur[t].reload);
        pk_f32(&p, s->sec_reload);
        pk_u8(&p, s->telegraph); pk_u8(&p, s->sinking); pk_u8(&p, s->next_gun); pk_u8(&p, (uint8_t)(s->target & 0xFF));
    }
    net_send(NET_BROADCAST, p.b, p.n);
}

static void net_client_apply_state(rd_t *r)
{
    uint16_t seq = rd_u16(r);
    if (net_have_seq && (int16_t)(seq - net_last_seq) <= 0) return;   /* old or repeated */
    net_have_seq = true; net_last_seq = seq;
    int gs = rd_u8(r), win = (int8_t)rd_u8(r), n = rd_u8(r);
    if (n != num_ships) return;
    int mine = player_ship[0];
    for (int i = 0; i < n; i++) {
        ship_t *s = &ships[i];
        float x = rd_f32(r), z = rd_f32(r), h = rd_f32(r);
        float spd = rd_f32(r), rud = rd_f32(r), hp = rd_f32(r), sink_t = rd_f32(r);
        float elev = rd_f32(r), arel = rd_f32(r), aelev = rd_f32(r);
        float trel[MAX_TURRETS], trl[MAX_TURRETS];
        for (int t = 0; t < MAX_TURRETS; t++) trel[t] = rd_f32(r);
        for (int t = 0; t < MAX_TURRETS; t++) trl[t] = rd_f32(r);
        float sec = rd_f32(r);
        unsigned tele = rd_u8(r), sinking = rd_u8(r), ng = rd_u8(r), tgt = rd_u8(r);
        /* ease toward the host's position; jump if far off */
        float ex = x - s->x, ez = z - s->z;
        if (ex * ex + ez * ez > 8.0f * 8.0f) { s->x = x; s->z = z; s->h = h; }
        else { s->x += ex * 0.35f; s->z += ez * 0.35f; s->h = wrap_angle(s->h + wrap_angle(h - s->h) * 0.35f); }
        s->speed_kn = spd;
        if (i == mine && hp < s->hp - 0.01f) s->rumble_heavy = fmaxf(s->rumble_heavy, 0.45f);
        s->hp = hp;
        if (sinking && !s->sinking) s->sink_t = sink_t;
        s->sinking = sinking;
        s->cur_elev = elev;
        for (int t = 0; t < MAX_TURRETS; t++) { s->tur[t].rel = trel[t]; s->tur[t].reload = trl[t]; }
        s->sec_reload = sec;
        s->next_gun = ng;
        if (i != mine) {                      /* our own controls stay local */
            s->telegraph = tele < NUM_TELEGRAPH ? tele : s->telegraph;
            s->rudder = rud;
            s->aim_rel = arel; s->aim_elev = aelev;
            s->target = (tgt < (unsigned)num_ships) ? (int)tgt : -1;
        }
    }
    if (gs == ST_OVER && game_state == ST_PLAY) { game_state = ST_OVER; winner = win; }
}

/* ---- receive ---- */
static void net_poll(void)
{
    static uint8_t buf[NET_MTU];
    int len, src;
    while ((len = net_recv(buf, sizeof(buf), &src)) > 0) {
        rd_t r = { buf, len, 1 };
        switch (buf[0]) {
        case PK_START:
            if (net_role == NET_CLIENT && game_state != ST_PLAY) {
                unsigned ver = rd_u8(&r), per_team = rd_u8(&r), peers = rd_u8(&r), map = rd_u8(&r);
                if (ver != NET_VERSION || per_team < 1 || per_team > MAX_SHIPS / 2) break;
                set_map((int)map);
                for (unsigned i = 0; i < per_team * 2; i++) {
                    unsigned c = rd_u8(&r);
                    fleet_class[i] = (c < NUM_CLASSES && SHIPS[c].playable) ? (int)c : 0;
                }
                new_game_net((int)per_team, peers);
            }
            break;
        case PK_PICK:                           /* a guest's ship choice in battle setup */
            if (net_role == NET_HOST && src < NET_MAX_NODES) {
                unsigned c = rd_u8(&r), conf = rd_u8(&r), round = rd_u8(&r);
                if (c < NUM_CLASSES && SHIPS[c].playable && SIDE_OF_NATION(SHIPS[c].nation) == (src & 1))
                    setup_class[src] = (int)c;
                if (conf && round == setup_round) setup_conf |= 1u << src;
                else setup_conf &= ~(1u << src);
            }
            break;
        case PK_SETUP:                          /* the host's view of battle setup */
            if (net_role == NET_CLIENT && game_state == ST_TITLE) {
                unsigned round = rd_u8(&r), map = rd_u8(&r), conf = rd_u8(&r);
                if (round != setup_round) { setup_round = (uint8_t)round; setup_mine_conf = false; }
                set_map((int)map);
                for (int n = 0; n < NET_MAX_NODES; n++) {
                    unsigned c = rd_u8(&r);
                    if (n != my_node && c < NUM_CLASSES) setup_class[n] = (int)c;
                }
                setup_conf = conf;
                if (menu != M_NC_SETUP) menu = M_NC_SETUP;
            }
            break;
        case PK_CMD:
            if (net_role == NET_HOST && game_state == ST_PLAY && src < NET_MAX_NODES) net_host_apply_cmd(src, &r);
            break;
        case PK_STATE:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_apply_state(&r);
            break;
        case PK_SHOTS:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_spawn_shots(&r);
            break;
        case PK_LOBBY:                          /* host ended the result screen */
            if (net_role == NET_CLIENT) { game_state = ST_TITLE; menu = M_NC_SETUP; setup_mine_conf = false; }
            break;
        }
    }
}

/* Battle setup starts: everyone's ship back to their seat's default pick. */
static void setup_begin(void)
{
    for (int n = 0; n < NET_MAX_NODES; n++) setup_class[n] = player_class[n];
    if (my_node >= 0) setup_class[my_node] = player_class[0] = player_class[my_node & 3];
    setup_conf = 0;
    setup_mine_conf = false;
    menu = M_NC_SETUP;
}

/* Our part in the NetCart session, from the device: once its lobby has
 * started, the battle setup and battle run as NET_HOST or NET_CLIENT.
 * Anything else is NET_OFF. */
static void net_update_role(void)
{
    int st = net_state();
    int role = NET_OFF;
    if (st == NS_GAME) role = net_is_host() ? NET_HOST : NET_CLIENT;
    if (role == NET_OFF && net_role != NET_OFF) {
        /* the session's game ended or was lost */
        if (game_state != ST_TITLE) { game_state = ST_TITLE; paused = false; }
        if (st == NS_HOSTING || st == NS_LOBBY) { menu = M_NC_LOBBY; net_message("BACK TO THE LOBBY"); }
        else { menu = M_NC; if (pending_cmd != NC_LEAVE && net_msg_timer <= 0.0f) net_message("CONNECTION LOST"); }
        my_node = host_node = -1;
    }
    if (role != NET_OFF) {
        my_node = net_node();
        host_node = net_host();
        if (net_role == NET_OFF) {             /* the lobby just started: battle setup */
            if (game_state != ST_TITLE) { game_state = ST_TITLE; paused = false; }
            net_role = role;
            setup_begin();
        }
    }
    net_role = role;
}

/* In a battle: hosts hand ships of departed players to the AI. */
static void net_check_peers(void)
{
    if (net_role != NET_HOST) return;
    unsigned peers = net_peers();
    for (int n = 0; n < NET_MAX_NODES; n++) {
        if ((net_session_peers & (1u << n)) && !(peers & (1u << n)) && node_ship[n] >= 0) {
            ships[node_ship[n]].ai = true;
            net_session_peers &= ~(1u << n);
            char m[40]; snprintf(m, sizeof(m), "PLAYER %d LEFT: AI TAKES OVER", n + 1);
            net_message(m);
        }
    }
}

static void net_draw_message(void)
{
    if (net_role != NET_OFF && net_msg_timer > 0.0f)
        rdpq_text_printf(NULL, FONT_HUD, 160 - (int)strlen(net_msg) * 4, 90, "^02%s", net_msg);
}

/* Battle setup traffic: guests send their pick, the host sends everything. */
static void setup_traffic(float dt)
{
    static float t;
    t -= dt;
    if (t > 0.0f) return;
    t = 0.25f;
    pk_t p = { .n = 0 };
    if (net_role == NET_CLIENT) {
        pk_u8(&p, PK_PICK); pk_u8(&p, setup_class[my_node]); pk_u8(&p, setup_mine_conf); pk_u8(&p, setup_round);
        net_send(host_node, p.b, p.n);
    } else {
        unsigned peers = net_peers();
        if (setup_mine_conf) setup_conf |= 1u << my_node; else setup_conf &= ~(1u << my_node);
        setup_conf &= peers;
        pk_u8(&p, PK_SETUP); pk_u8(&p, setup_round); pk_u8(&p, g_map_index); pk_u8(&p, setup_conf);
        for (int n = 0; n < NET_MAX_NODES; n++) pk_u8(&p, setup_class[n]);
        net_send(NET_BROADCAST, p.b, p.n);
    }
}

/* Called once a frame before anything else. */
static void net_frame_begin(float dt)
{
    if (net_msg_timer > 0.0f) { net_msg_timer -= dt; if (net_msg_timer < 0.0f) net_msg_timer = 0.0f; }
    if (!net_present()) { net_role = NET_OFF; return; }
    int err = net_error();
    if (err) { net_message(net_error_text(err)); net_clear_error(); }
    net_update_role();
    if (net_role == NET_OFF) return;
    net_poll();
    if (game_state == ST_PLAY) net_check_peers();
    if (game_state == ST_TITLE && menu == M_NC_SETUP) setup_traffic(dt);
}

/* Called once a frame after the simulation step. */
static void net_frame_end(float dt)
{
    if (net_role == NET_OFF || game_state == ST_TITLE) return;
    if (net_role == NET_CLIENT) {
        if (game_state == ST_PLAY) net_send_cmd();
        return;
    }
    net_flush_shots();
    net_state_timer -= dt;
    if (net_state_timer <= 0.0f) { net_send_state(); net_state_timer = 1.0f / 15.0f; }
}

/* Host ends the result screen: everyone back to battle setup. */
static void net_back_to_setup(void)
{
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_LOBBY);
    net_send(NET_BROADCAST, p.b, p.n);
    game_state = ST_TITLE;
    setup_round++;
    setup_conf = 0;
    setup_mine_conf = false;
    menu = M_NC_SETUP;
}

/* ---------------------------------------------------------------- menus
 * Main menu: SINGLE PLAYER, SPLIT SCREEN, NETCART.
 * NetCart: host or join a lobby (the NetCart device runs it), then battle
 * setup (ships and map, run by this game), then the battle. */
static int menu_sel, nc_sel, scan_sel;
static bool scanned;

static void menu_bg(const char *heading)
{
    rdpq_set_mode_fill(RGBA32(12, 22, 40, 255));
    rdpq_fill_rectangle(0, 0, 320, 240);
    rdpq_set_mode_fill(RGBA32(30, 60, 95, 255));
    rdpq_fill_rectangle(0, 196, 320, 240);
    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, 68, 14, "^01NAVAL COMBAT OPERATIONS");
    rdpq_text_printf(NULL, FONT_HUD, 96, 25, "ALPHA 0.10  by Xenocide21");
    if (heading) rdpq_text_printf(NULL, FONT_HUD, 160 - (int)strlen(heading) * 4, 40, "^01%s", heading);
}

static void centre(int y, const char *fmt, const char *s)
{
    char line[48];
    snprintf(line, sizeof(line), fmt, s);
    int vis = 0;                            /* skip ^NN colour codes when centring */
    for (const char *c = line; *c; c++) { if (*c == '^' && c[1] && c[2]) { c += 2; continue; } vis++; }
    rdpq_text_printf(NULL, FONT_HUD, 160 - vis * 4, y, "%s", line);
}

static void ship_line(int y, int cls, bool arrows)
{
    const shipclass_t *c = &SHIPS[cls];
    char line[48];
    snprintf(line, sizeof(line), arrows ? "< %s%s%s  %.0fKN %.1fKM >" : "%s%s%s  %.0fKN %.1fKM",
             c->name, c->hull_id[0] ? " " : "", c->hull_id, c->max_knots, c->range_km);
    centre(y, "%s", line);
}

static void map_line(int y, bool can_change)
{
    char line[48];
    snprintf(line, sizeof(line), can_change ? "MAP < %s >" : "MAP: %s", g_map->name);
    centre(y, "^01%s", line);
}

static void footer(const char *a, const char *b, const char *c)
{
    if (a) rdpq_text_printf(NULL, FONT_HUD, 8, 202, "%s", a);
    if (b) rdpq_text_printf(NULL, FONT_HUD, 8, 214, "%s", b);
    if (c) rdpq_text_printf(NULL, FONT_HUD, 8, 226, "%s", c);
}

static void draw_menu_message(int y)
{
    if (net_msg_timer > 0.0f) centre(y, "^02%s", net_msg);
}

static const char *seat_side(int n) { return (n & 1) ? "^02AXIS  " : "ALLIES"; }

static void render_menu(void)
{
    surface_t *disp = display_get();
    rdpq_attach(disp, NULL);
    char line[48];
    switch (menu) {
    case M_MAIN: {
        menu_bg(NULL);
        static const char *ITEM[3] = { "SINGLE PLAYER", "SPLIT SCREEN", "NETCART" };
        for (int i = 0; i < 3; i++) {
            snprintf(line, sizeof(line), menu_sel == i ? "> %s <" : "%s", ITEM[i]);
            centre(46 + i * 12, menu_sel == i ? "^01%s" : "%s", line);
        }
        if (menu_sel == 2 && !net_present()) centre(83, "^02%s", "NO NETCART CONNECTED");
        draw_menu_message(83);
        draw_controls_panel(85, 90);
        rdpq_set_mode_standard();
        footer(NULL, NULL, "UP/DN CHOOSE   A SELECT");
        break;
    }
    case M_SINGLE:
        menu_bg("SINGLE PLAYER");
        map_line(54, true);
        ship_line(66, player_class[0], true);
        centre(78, "%s", "YOUR FLEET AGAINST AN AI FLEET");
        draw_controls_panel(85, 84);
        rdpq_set_mode_standard();
        footer(NULL, NULL, "UP/DN SHIP  LT/RT MAP  START GO  B BACK");
        break;
    case M_SPLIT: {
        menu_bg("SPLIT SCREEN");
        map_line(54, true);
        for (int p = 0; p < MAX_PLAYERS; p++) {
            int y = 72 + p * 22;
            if (!joined[p]) {
                rdpq_text_printf(NULL, FONT_HUD, 24, y, "P%d %s  PRESS START TO JOIN", p + 1, seat_side(p));
                continue;
            }
            const shipclass_t *c = &SHIPS[player_class[p]];
            rdpq_text_printf(NULL, FONT_HUD, 24, y, "P%d %s  %s%s%s", p + 1, seat_side(p), c->name, c->hull_id[0] ? " " : "", c->hull_id);
            rdpq_text_printf(NULL, FONT_HUD, 96, y + 10, "%.0fKN  RANGE %.1fKM", c->max_knots, c->range_km);
        }
        int n = 0; for (int p = 0; p < MAX_PLAYERS; p++) n += joined[p];
        if (n < 2) centre(170, "%s", "PLAYERS 2-4: PRESS START TO JOIN");
        draw_menu_message(182);
        footer("EACH PLAYER: UP/DN SHIP", "P1: LT/RT MAP  START BEGIN  B BACK", "P2-P4: START TO JOIN OR LEAVE");
        break;
    }
    case M_NC:
        menu_bg("NETCART");
        if (!net_present()) {
            centre(70, "^02%s", "NO NETCART CONNECTED");
            centre(86, "%s", "PLUG IN A NETCART TO PLAY");
            centre(96, "%s", "WITH UP TO 4 CONSOLES");
            footer(NULL, "B BACK", NULL);
            break;
        }
        centre(58, "%s", "UP TO 4 CONSOLES, ONE PLAYER EACH");
        {
            static const char *ITEM[2] = { "HOST A GAME", "JOIN A GAME" };
            for (int i = 0; i < 2; i++) {
                snprintf(line, sizeof(line), nc_sel == i ? "> %s <" : "%s", ITEM[i]);
                centre(84 + i * 14, nc_sel == i ? "^01%s" : "%s", line);
            }
        }
        if (pending_cmd) centre(130, "%s", "PLEASE WAIT...");
        draw_menu_message(144);
        footer("UP/DN CHOOSE   A SELECT", "B BACK", NULL);
        break;
    case M_NC_SCAN: {
        menu_bg("JOIN A GAME");
        if (pending_cmd == NC_SCAN) { centre(90, "%s", "SEARCHING FOR GAMES..."); footer(NULL, "B BACK", NULL); break; }
        if (pending_cmd == NC_JOIN) { centre(90, "%s", "JOINING..."); break; }
        int n = net_lobby_count();
        if (n == 0) centre(60, "%s", "NO GAMES FOUND");
        if (n > 8) n = 8;
        for (int i = 0; i <= n; i++) {
            int y = 74 + i * 13;
            if (i == n) {
                snprintf(line, sizeof(line), scan_sel == i ? "> %s <" : "%s", "SEARCH AGAIN");
                centre(y + 6, scan_sel == i ? "^01%s" : "%s", line);
                break;
            }
            net_lobby_t lb;
            if (!net_lobby(i, &lb)) continue;
            snprintf(line, sizeof(line), "%s%-16s %d/%d %s", scan_sel == i ? "> " : "  ", lb.name, lb.players, lb.max_players,
                     lb.in_game ? "IN BATTLE" : "");
            rdpq_text_printf(NULL, FONT_HUD, 40, y, scan_sel == i ? "^01%s" : "%s", line);
        }
        draw_menu_message(182);
        footer("UP/DN CHOOSE   A JOIN", "B BACK", NULL);
        break;
    }
    case M_NC_LOBBY: {
        menu_bg("NETCART LOBBY");
        bool host = net_is_host();
        int me = net_node();
        unsigned peers = net_peers(), ready = net_ready_mask();
        centre(54, "%s", host ? "YOU ARE HOSTING" : "WAITING FOR THE HOST TO START");
        for (int n = 0; n < NET_MAX_NODES; n++) {
            int y = 72 + n * 14;
            net_player_t pl;
            if (!(peers & (1u << n)) || !net_player(n, &pl)) {
                rdpq_text_printf(NULL, FONT_HUD, 32, y, "%d  - OPEN -", n + 1);
                continue;
            }
            const char *st = n == net_host() ? "HOST" : (ready & (1u << n)) ? "^01READY" : "NOT READY";
            rdpq_text_printf(NULL, FONT_HUD, 32, y, "%d  %-16s %s%s", n + 1, pl.name, n == me ? "(YOU) " : "", st);
        }
        int np = bit_count(peers);
        bool all = (ready & peers) == peers;
        if (pending_cmd) centre(140, "%s", "PLEASE WAIT...");
        else if (host) centre(140, np < 2 ? "%s" : all ? "^01%s" : "%s",
                              np < 2 ? "WAITING FOR PLAYERS TO JOIN" : all ? "EVERYONE IS READY: PRESS START" : "WAITING FOR EVERYONE TO BE READY");
        else centre(140, (ready & (1u << me)) ? "^01%s" : "%s", (ready & (1u << me)) ? "YOU ARE READY" : "PRESS A WHEN YOU ARE READY");
        snprintf(line, sizeof(line), "PLAYERS %d/4   PING %dMS", np, net_rtt_ms());
        centre(156, "%s", line);
        draw_menu_message(172);
        if (host) footer("START BEGIN WHEN EVERYONE IS READY", "B CLOSE THE LOBBY", NULL);
        else footer("A READY / NOT READY", "B LEAVE", NULL);
        break;
    }
    case M_NC_SETUP: {
        menu_bg("BATTLE SETUP");
        bool host = net_role == NET_HOST;
        map_line(52, host && !setup_mine_conf);
        unsigned peers = net_peers();
        for (int n = 0; n < NET_MAX_NODES; n++) {
            int y = 68 + n * 22;
            if (!(peers & (1u << n))) { rdpq_text_printf(NULL, FONT_HUD, 16, y, "%d %s  -", n + 1, seat_side(n)); continue; }
            bool conf = n == my_node ? setup_mine_conf : (setup_conf >> n) & 1;
            const shipclass_t *c = &SHIPS[setup_class[n]];
            rdpq_text_printf(NULL, FONT_HUD, 16, y, "%s%d %s  %s%s%s", n == my_node ? "^01" : "", n + 1, seat_side(n),
                             c->name, c->hull_id[0] ? " " : "", c->hull_id);
            rdpq_text_printf(NULL, FONT_HUD, 88, y + 10, "%s%s", n == my_node ? "(YOU) " : "", conf ? "^01CONFIRMED" : "CHOOSING...");
        }
        bool all = (setup_conf | (setup_mine_conf ? 1u << my_node : 0)) == peers;
        if (host) centre(162, all ? "^01%s" : "%s", all ? "ALL CONFIRMED: PRESS START" : "WAITING FOR EVERYONE TO CONFIRM");
        else centre(162, "%s", setup_mine_conf ? "WAITING FOR THE HOST" : "CHOOSE YOUR SHIP AND CONFIRM");
        draw_menu_message(176);
        if (host) footer(setup_mine_conf ? "B CHANGE" : "UP/DN SHIP  LT/RT MAP  A CONFIRM", "START BEGIN THE BATTLE",
                         setup_mine_conf ? NULL : "B BACK TO THE LOBBY");
        else footer(setup_mine_conf ? "B CHANGE" : "UP/DN SHIP   A CONFIRM", setup_mine_conf ? NULL : "B LEAVE THE GAME", NULL);
        break;
    }
    }
#ifdef AUTOTEST
    {   /* test builds: memory in use, to keep an eye on display-list growth */
        heap_stats_t hs; sys_get_heap_stats(&hs);
        rdpq_text_printf(NULL, FONT_HUD, 8, 4, "HEAP %dK/%dK", hs.used / 1024, hs.total / 1024);
    }
#endif
    if (is_memory_expanded()) rdpq_text_printf(NULL, FONT_HUD, 280, 4, "8MB");
    rdpq_detach_show();
}

/* A NetCart command finished. */
static void command_done(int cmd, int result)
{
    if (result != NET_OK) {
        net_message(net_error_text(result));
        if (cmd == NC_JOIN || cmd == NC_SCAN) scanned = true;
        return;
    }
    switch (cmd) {
    case NC_HOST: menu = M_NC_LOBBY; break;
    case NC_SCAN: scanned = true; scan_sel = 0; break;
    case NC_JOIN: menu = M_NC_LOBBY; break;
    case NC_LEAVE: menu = M_NC; break;
    default: break;
    }
}

static void start_cmd(int cmd, uint32_t a0)
{
    if (pending_cmd) return;
    if (net_command(cmd, a0, 0)) pending_cmd = cmd;
}

static void start_single(void)
{
    joined[0] = true;
    for (int p = 1; p < MAX_PLAYERS; p++) joined[p] = false;
    new_game(1);
}

/* One frame of the menus: input, then drawing. */
static void menu_update(void)
{
    joypad_poll();
    joypad_buttons_t pr = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    if (pending_cmd) {
        int r = net_command_result();
        if (r != NET_RUNNING) { int c = pending_cmd; pending_cmd = 0; command_done(c, r); }
    }
#if (defined(AUTOTEST) || defined(PERFTEST)) && !defined(NET_TEST)
    static int frames;
    if (++frames > 90 && menu == M_MAIN) {
#ifdef PERFTEST
        joined[0] = true; new_game(5);
#else
        start_single();
#endif
        return;
    }
#endif
    switch (menu) {
    case M_MAIN:
        if (pr.d_up)   menu_sel = (menu_sel + 2) % 3;
        if (pr.d_down) menu_sel = (menu_sel + 1) % 3;
        if (pr.a || pr.start) {
            if (menu_sel == 0) menu = M_SINGLE;
            else if (menu_sel == 1) { menu = M_SPLIT; joined[0] = true; }
            else { menu = M_NC; nc_sel = 0; }
        }
        break;
    case M_SINGLE:
        if (pr.d_left)  set_map(g_map_index - 1);
        if (pr.d_right) set_map(g_map_index + 1);
        if (pr.d_up)    player_class[0] = next_class(0, player_class[0], -1);
        if (pr.d_down)  player_class[0] = next_class(0, player_class[0], +1);
        if (pr.b) menu = M_MAIN;
        else if (pr.start) start_single();
        break;
    case M_SPLIT: {
        if (pr.d_left)  set_map(g_map_index - 1);
        if (pr.d_right) set_map(g_map_index + 1);
        for (int p = 0; p < MAX_PLAYERS; p++) {
            joypad_buttons_t b = p ? joypad_get_buttons_pressed((joypad_port_t)p) : pr;
            if (p > 0 && b.start) joined[p] = !joined[p];
            if (!joined[p]) continue;
            if (b.d_up)   player_class[p] = next_class(p & 1, player_class[p], -1);
            if (b.d_down) player_class[p] = next_class(p & 1, player_class[p], +1);
        }
        int n = 0; for (int p = 0; p < MAX_PLAYERS; p++) n += joined[p];
        if (pr.b) menu = M_MAIN;
        else if (pr.start) {
            if (n < 2) net_message("NEED 2 OR MORE PLAYERS");
            else new_game(1);
        }
        break;
    }
    case M_NC:
        if (pr.b && !pending_cmd) { menu = M_MAIN; break; }
        if (!net_present()) break;
        if (pr.d_up || pr.d_down) nc_sel ^= 1;
        if ((pr.a || pr.start) && !pending_cmd) {
            if (nc_sel == 0) start_cmd(NC_HOST, NET_MAX_NODES);
            else { menu = M_NC_SCAN; scanned = false; scan_sel = 0; start_cmd(NC_SCAN, 1500); }
        }
        break;
    case M_NC_SCAN: {
        if (pr.b && pending_cmd != NC_JOIN) { menu = M_NC; break; }
        if (pending_cmd) break;
        int n = net_lobby_count(); if (n > 8) n = 8;
        if (pr.d_up)   scan_sel = (scan_sel + n) % (n + 1);
        if (pr.d_down) scan_sel = (scan_sel + 1) % (n + 1);
        if (pr.a || pr.start) {
            if (scan_sel >= n) start_cmd(NC_SCAN, 1500);
            else start_cmd(NC_JOIN, (uint32_t)scan_sel);
        }
        break;
    }
    case M_NC_LOBBY: {
        int st = net_state();
        if (st != NS_HOSTING && st != NS_LOBBY && !pending_cmd) { menu = M_NC; break; }
        if (pending_cmd) break;
        if (pr.b) { start_cmd(NC_LEAVE, 0); break; }
        if (net_is_host()) {
            unsigned peers = net_peers();
            if (pr.start) {
                if (bit_count(peers) < 2) net_message("WAITING FOR PLAYERS");
                else if ((net_ready_mask() & peers) != peers) net_message("NOT EVERYONE IS READY");
                else start_cmd(NC_START, 0);
            }
        } else if (pr.a) {
            start_cmd(NC_READY, (net_ready_mask() >> net_node()) & 1 ? 0 : 1);
        }
        break;
    }
    case M_NC_SETUP: {
        if (net_role == NET_OFF || pending_cmd) break;
        bool host = net_role == NET_HOST;
        if (!setup_mine_conf) {
            int side = my_node & 1;
            if (pr.d_up)   setup_class[my_node] = next_class(side, setup_class[my_node], -1);
            if (pr.d_down) setup_class[my_node] = next_class(side, setup_class[my_node], +1);
            if (host && (pr.d_left || pr.d_right)) {
                set_map(g_map_index + (pr.d_left ? -1 : 1));
                setup_round++; setup_conf = 0;        /* a new map: everyone confirms again */
            }
            if (pr.a) setup_mine_conf = true;
            else if (pr.b) start_cmd(host ? NC_END_GAME : NC_LEAVE, 0);
        } else if (pr.b) {
            setup_mine_conf = false;
        }
        player_class[0] = setup_class[my_node];
        if (host && pr.start) {
            unsigned peers = net_peers();
            unsigned conf = (setup_conf | (setup_mine_conf ? 1u << my_node : 0)) & peers;
            if (conf != peers) net_message("NOT EVERYONE HAS CONFIRMED");
            else net_host_start();
        }
        break;
    }
    }
    if (game_state == ST_TITLE) render_menu();
}

/* ---------------------------------------------------------------- main */

#ifdef SIMCHECK
/* Regression check (SIMCHECK=1): with a fixed time step and random seed the
 * simulation is deterministic, so a hash of every ship and shell, logged once
 * per simulated second, must not change when code is only moved around. */
static uint32_t sim_hash_f(uint32_t h, float f) { uint32_t u; memcpy(&u, &f, 4); return (h ^ u) * 16777619u; }
static uint32_t sim_hash_i(uint32_t h, int v) { return (h ^ (uint32_t)v) * 16777619u; }
static void sim_check(void)
{
    static int frame;
    if (game_state == ST_TITLE) return;
    if (++frame % 60) return;
    uint32_t h = 2166136261u;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        h = sim_hash_f(h, s->x); h = sim_hash_f(h, s->z); h = sim_hash_f(h, s->h);
        h = sim_hash_f(h, s->speed_kn); h = sim_hash_f(h, s->rudder); h = sim_hash_f(h, s->hp);
        h = sim_hash_f(h, s->aim_rel); h = sim_hash_f(h, s->aim_elev); h = sim_hash_f(h, s->cur_elev);
        h = sim_hash_f(h, s->sec_reload); h = sim_hash_i(h, s->target); h = sim_hash_i(h, s->sinking);
        h = sim_hash_i(h, s->telegraph); h = sim_hash_i(h, s->zoom); h = sim_hash_i(h, s->warn);
        for (int t = 0; t < s->c->nturrets; t++) { h = sim_hash_f(h, s->tur[t].rel); h = sim_hash_f(h, s->tur[t].reload); }
    }
    int live = 0;
    for (int i = 0; i < MAX_SHELLS; i++) if (shells[i].active) {
        live++;
        h = sim_hash_f(h, shells[i].x); h = sim_hash_f(h, shells[i].y); h = sim_hash_f(h, shells[i].z);
    }
    debugf("SIM t=%d state=%d ships=%d shells=%d hash=%08lx\n", frame / 60, game_state, num_ships, live, (unsigned long)h);
    /* also kept in RAM for tools/simcheck.js (the emulator has no debug log):
     * "SIMCHECK", entry count, then per second: state, ships, shells, hash */
    static uint32_t sim_log[4 + 4 * 600] = { 0x53494D43, 0x4845434B };
    volatile uint32_t *u = UncachedAddr(sim_log);
    int n = u[2];
    if (n < 600) {
        u[4 + n * 4] = game_state; u[5 + n * 4] = num_ships; u[6 + n * 4] = live; u[7 + n * 4] = h;
        u[2] = n + 1;
    }
}
#endif

int main(void)
{
    debug_init_emulog();
    debug_init_usblog();
    debugf("NCO: boot\n");

    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE_ANTIALIAS_DEDITHER);
    debugf("NCO: display ok\n");
    rdpq_init();
    debugf("NCO: rdpq ok\n");
    gl_init();
    debugf("NCO: gl ok\n");
    set_map(START_MAP);
    ships_init();
    ships_build_models();
    world_build_lists();
    joypad_init();
    debugf("NCO: joypad ok\n");

    rdpq_font_t *font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);
    rdpq_font_style(font, 1, &(rdpq_fontstyle_t){ .color = RGBA32(255, 215, 80, 255) });
    rdpq_font_style(font, 2, &(rdpq_fontstyle_t){ .color = RGBA32(255, 90, 70, 255) });
    rdpq_text_register_font(FONT_HUD, font);
    debugf("NCO: font ok, entering loop\n");

    glFogi(GL_FOG_MODE, GL_LINEAR);
    net_set_game(NET_GAME_ID, NET_VERSION);

#ifdef SIMCHECK
    srand(1);
#else
    srand((unsigned)get_ticks());
#endif
    uint64_t last = get_ticks_us();

    while (1) {
        uint64_t now = get_ticks_us();
        float raw_dt = (float)(now - last) / 1000000.0f;
        last = now;
        float dt = clampf(raw_dt, 0.001f, 0.1f);
#ifdef SIMCHECK
        raw_dt = dt = 1.0f / 60.0f;
#endif
        net_frame_begin(dt);

        if (game_state == ST_TITLE) {
            menu_update();
            continue;
        }

        joypad_poll();
        joypad_buttons_t p1 = joypad_get_buttons_pressed(JOYPAD_PORT_1);
        if (p1.l) show_perf = !show_perf;
        uint64_t sim_t0 = get_ticks_us();

        if (game_state == ST_OVER) {
            if (p1.start) {
                if (net_role == NET_HOST) net_back_to_setup();
                else if (net_role == NET_OFF) game_state = ST_TITLE;
            }
        } else {
            if (p1.start && net_role == NET_OFF) paused = !paused;   /* no pausing online */
            if (paused && p1.b) { paused = false; game_state = ST_TITLE; }   /* quit to the menu */
            if (!paused) {
                prof_begin();
                choose_targets();
                prof_mark(PF_TGT);
                for (int p = 0; p < num_players; p++) {
                    int si = player_ship[p];
                    if (ships[si].ai) continue;
#ifdef AUTOTEST
                    if (p == 0) {
                        /* Hands-free demo: scripted controller input drives P1's ship. */
                        static float demo_t = 0.0f;
                        demo_t += dt;
                        scripted_pad(si, demo_t, dt);
                        continue;
                    }
#endif
                    player_input(si, (joypad_port_t)p, dt);
                }
                prof_begin();
                if (net_role != NET_CLIENT)         /* clients follow the host's AI */
                    for (int i = 0; i < num_ships; i++) if (ships[i].ai) ai_update(i, dt);
                prof_mark(PF_AI);
                for (int i = 0; i < num_ships; i++) update_ship(&ships[i], dt);
                prof_mark(PF_UPD);
                /* Collision warnings are only for human players (a screen to
                 * show them on). The benchmark treats its 4 watched ships as
                 * humans so the test includes that cost. */
                {
#ifdef PERFTEST
                    int np = MAX_PLAYERS;
#else
                    int np = num_players;
#endif
                    /* ~5 checks a second per player, staggered across frames;
                     * between checks the countdown just runs down */
                    static float col_timer[MAX_PLAYERS] = { 0.0f, 0.05f, 0.1f, 0.15f };
                    for (int p = 0; p < np; p++) {
                        ship_t *ps = &ships[player_ship[p]];
                        col_timer[p] -= dt;
                        if (col_timer[p] <= 0.0f) {
                            predict_collision(ps);
                            col_timer[p] = 0.2f;
                        } else if (ps->warn) {
                            ps->warn_t = fmaxf(ps->warn_t - dt, 0.0f);
                        }
                    }
                }
                prof_mark(PF_COL);
                for (int p = 0; p < num_players; p++)
                    update_rumble(&ships[player_ship[p]], (joypad_port_t)p, dt, !ships[player_ship[p]].ai);
                prof_begin();
                update_shells(dt);
                prof_mark(PF_SHL);
                update_bullet_cams();

                /* a team loses when all its ships have gone down */
                int afloat[2] = { 0, 0 };
                for (int i = 0; i < num_ships; i++)
                    if (!(ships[i].sinking && ships[i].sink_t > 8.0f)) afloat[ships[i].team]++;
                if (game_state == ST_PLAY && net_role != NET_CLIENT && (afloat[0] == 0 || afloat[1] == 0)) {
                    game_state = ST_OVER;
                    winner = afloat[0] == 0 && afloat[1] == 0 ? 2 : (afloat[0] == 0 ? 1 : 0);
                }
            }
        }
        if (paused || game_state == ST_OVER) {
            /* motors off while paused or on the result screen */
            for (int p = 0; p < num_players; p++)
                update_rumble(&ships[player_ship[p]], (joypad_port_t)p, dt, false);
        }
        if (game_state == ST_OVER) {
            /* keep the sea alive behind the result screen */
            for (int i = 0; i < num_ships; i++) update_ship(&ships[i], dt);
            update_shells(dt);
        }
        net_frame_end(dt);
#ifdef SIMCHECK
        sim_check();
#endif
        uint64_t gfx_t0 = get_ticks_us();
        render_game();
        uint64_t gfx_t1 = get_ticks_us();

        /* frame statistics, averaged over half a second */
        {
            static float acc_t, acc_sim, acc_gfx; static int acc_n;
            acc_t += raw_dt; acc_sim += (gfx_t0 - sim_t0) / 1000.0f; acc_gfx += (gfx_t1 - gfx_t0) / 1000.0f; acc_n++;
            if (acc_t >= 0.5f) {
                perf_fps = acc_n / acc_t; perf_sim_ms = acc_sim / acc_n; perf_gfx_ms = acc_gfx / acc_n;
                acc_t = acc_sim = acc_gfx = 0.0f; acc_n = 0;
            }
        }
#ifdef PERFTEST
        /* Benchmark: 5 vs 5, cycling 1, 2 and 4 views every 20 s, with the
         * chase camera for 10 s then the scope for 10 s in each. */
        {
            static float bench_t, sum_fps, sum_sim, sum_gfx; static int nsamp, phase;
            static const int VIEWS[3] = { 1, 2, 4 };
            show_perf = true;
            if (game_state == ST_PLAY) {
                bench_t += dt;
                int half = fmodf(bench_t, 20.0f) < 10.0f ? 0 : 1;           /* 0 chase, 1 scope */
                for (int p = 0; p < MAX_PLAYERS; p++) ships[player_ship[p]].zoom = half ? 6 : 1;
                float ph = fmodf(bench_t, 10.0f);
                if (ph > 2.0f) {                                             /* skip warm-up */
                    sum_fps += 1.0f / raw_dt;
                    sum_sim += (gfx_t0 - sim_t0) / 1000.0f; sum_gfx += (gfx_t1 - gfx_t0) / 1000.0f;
                    nsamp++;
                    bench_res[half][phase][0] = sum_fps / nsamp;
                    bench_res[half][phase][1] = sum_sim / nsamp;
                    bench_res[half][phase][2] = sum_gfx / nsamp;
                }
                static int last_half = 0;
                if (half != last_half) { sum_fps = sum_sim = sum_gfx = 0.0f; nsamp = 0; last_half = half; }
                if (bench_t >= 20.0f) {
                    debugf("NCO PERF: views=%d ships=%d chase %.1ffps scope %.1ffps\n", num_players, num_ships,
                           bench_res[0][phase][0], bench_res[1][phase][0]);
                    bench_t = 0.0f; sum_fps = sum_sim = sum_gfx = 0.0f; nsamp = 0; last_half = 0;
                    phase = (phase + 1) % 3;
                    num_players = perf_views = VIEWS[phase];
                }
            }
        }
#endif
    }
}
