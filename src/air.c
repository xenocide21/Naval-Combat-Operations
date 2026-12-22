/*
 * Naval Combat Operations - aircraft.
 *
 * A carrier's squadrons fly as flights of up to FLIGHT_MAX planes. An order
 * (the player's, on the full map, or the AI air officer's) launches one:
 * the planes take off one at a time and form up over the carrier, fly out
 * at their real cruising speed, and attack:
 *   torpedo bombers come down to the water, run in and drop their torpedoes
 *     on a lead for the target's course and speed, inside 1 km;
 *   dive bombers find the target from height, dive one after another and
 *     release about 450 m up; each bomb falls as a shell would;
 *   fighters fly combat air patrol over a point, going after enemy flights
 *     their side can see, or escort a strike and take on the fighters that
 *     come up at it.
 * Then they fly home, land one at a time, and are refuelled and rearmed.
 *
 * Anti-aircraft guns fire on every enemy flight in their reach, with each
 * gun's real rate of fire and range; the planes brought down come from the
 * rounds it took to bring one down, where that is known (see SHIPS.md).
 * Game figures, all flagged in SHIPS.md: launch and landing intervals,
 * rearming time, flight size, altitudes, how many guns bear and keep firing,
 * rounds per plane where no source gives it, and air combat.
 *
 * The host (or a local game) runs it all; a guest moves the flights on
 * between the host's reports (netplay.c).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "air.h"
#include "sim.h"
#include "sub.h"
#include "torpedo.h"
#include "damage.h"
#include "netplay.h"
#include "audio.h"

flight_t flights[MAX_FLIGHTS];
const char *const ORDER_NAME[NUM_ORDERS] = { "TORPEDO", "DIVE", "ESCORT", "CAP", "RECALL" };

#define LAUNCH_S     7.5f     /* one plane off the deck every 30 s real */
#define LAND_S       11.25f   /* one plane landed every 45 s real */
#define REARM_S      300.0f   /* refuel and rearm: 20 minutes real */
#define CRUISE_Y     120.0f   /* 1200 m */
#define CAP_Y        150.0f
#define TORP_RUN_Y   3.0f     /* torpedo bombers come down to 30 m to drop */
#define DIVE_FROM_Y  120.0f
#define RELEASE_Y    45.0f    /* dive bombers release about 450 m up */
#define SEARCH_R     600.0f   /* a strike finds ships within 6 km of where it was sent */
#define LOITER_S     120.0f   /* and searches that long */
#define CAP_S        600.0f   /* time on patrol */
#define ENDURANCE_S  1500.0f  /* game seconds a flight can stay up (100 minutes real) */
#define SEE_PLANES   1500.0f  /* lookouts see planes at 15 km */
#define RADAR_PLANES 3000.0f  /* radar sees them at 30 km (ships with radar) */
#define FIGHT_R      25.0f    /* flights this close are in a dogfight */
#define CLIMB        6.0f     /* units/s */
#define TURN         0.9f     /* radians/s */
#define AA_EVERY     0.25f    /* seconds between a ship's AA checks */
#define AA_SHARE     0.3f     /* of the guns: those that bear (about 0.6) and keep on firing at a flight (0.5) */
#define DP_REACH     800.0f   /* heavy dual-purpose guns' effective reach against planes (8 km) */
#define FK           0.016f   /* air combat: planes down a second per fighter with 10 gun-equivalents */

/* ---------------------------------------------------------------- AA guns */

/* Light AA gun types: practical rounds per minute (per barrel), effective
 * range (units) and rounds fired for each plane brought down. */
typedef struct { const char *name; float rpm, range, rpk; } aagun_t;
static const aagun_t AA_GUNS[] = {
    { "40 mm Bofors",     90.0f,  380.0f, 1500.0f },
    { "2-pdr",           115.0f,  350.0f, 1500.0f },
    { "3.7 cm",           30.0f,  200.0f, 1500.0f },
    { "25 mm Type 96",   110.0f,  300.0f, 1500.0f },
    { "20 mm Oerlikon",  285.0f,   91.0f, 2500.0f },
    { "2 cm C/30",       120.0f,  220.0f, 2500.0f },
    { "2 cm Flakvierling", 200.0f, 220.0f, 2500.0f },
    { "13.2 mm",         450.0f,  100.0f, 2500.0f },
    { "0.5-in Vickers",  525.0f,   70.0f, 2500.0f },
};

static void aa_add(shipclass_t *c, float range, float rounds_per_s, float rpk)
{
    if (rounds_per_s <= 0.0f || c->aa_n >= MAX_AA_GROUPS + 2) return;
    c->aa_r[c->aa_n] = range;
    c->aa_k[c->aa_n] = rounds_per_s / rpk;
    c->aa_n++;
}

void air_class_init(shipclass_t *c)
{
    c->aa_n = 0;
    for (int g = 0; g < MAX_AA_GROUPS; g++) {
        const aagroup_t *a = &c->aa[g];
        if (!a->name || !a->guns) continue;
        for (unsigned k = 0; k < sizeof(AA_GUNS) / sizeof(AA_GUNS[0]); k++)
            if (!strncmp(a->name, AA_GUNS[k].name, strlen(AA_GUNS[k].name))) {
                aa_add(c, AA_GUNS[k].range, a->guns * AA_GUNS[k].rpm / 60.0f * 4.0f, AA_GUNS[k].rpk);
                break;
            }
    }
    /* heavy dual-purpose guns: about 1000 rounds of 5-in/38 a plane without
     * the proximity fuze, seven times better with it (US ships from 1943) */
    bool vt = c->nation == NAT_US && c->fit && (strstr(c->fit, "1944") || strstr(c->fit, "1945"));
    float rpk = vt ? 140.0f : 1000.0f;
    float dp = 0.0f;
    for (int m = 0; m < c->nsec; m++) {
        const secgun_t *sg = &c->sec_gun[c->sec[m].gun];
        if (sg->aa) dp += c->sec[m].barrels * sg->rpm / 60.0f * 4.0f;
    }
    if (c->main_aa && c->reload_s > 0.0f) {
        for (int t = 0; t < c->nturrets; t++) dp += c->tur[t].barrels * 4.0f / c->reload_s;
    }
    aa_add(c, DP_REACH, dp, rpk);
}

/* ---------------------------------------------------------------- setup */

void air_reset(void) { memset(flights, 0, sizeof(flights)); }

void air_ship_reset(ship_t *s)
{
    for (int q = 0; q < MAX_SQUADRONS; q++) {
        s->sq_ready[q] = s->c->air[q].n;
        s->sq_rearm[q] = 0;
        s->sq_rearm_t[q] = 0.0f;
    }
    s->launch_fl = -1;
    s->launch_left = 0;
    s->deck_t = 0.0f;
    s->aa_t = 0.05f * (int)(s - ships);
}

void air_counts(const ship_t *s, int q, int *ready, int *aloft, int *rearm)
{
    int si = (int)(s - ships), n = 0;
    for (int i = 0; i < MAX_FLIGHTS; i++)
        if (flights[i].active && flights[i].owner == si && flights[i].sq == q) n += flights[i].planes;
    *ready = s->sq_ready[q]; *aloft = n; *rearm = s->sq_rearm[q];
}

static void report(ship_t *s, const char *text)
{
    snprintf(s->ev_text, sizeof(s->ev_text), "%s", text);
    s->ev_t = 3.0f;
}

/* ---------------------------------------------------------------- seeing */

bool air_seen(int team, const flight_t *f)
{
    if (f->team == team) return true;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        if (s->team != team || s->sinking || ship_submerged(s)) continue;
        float r = s->c->radar_km > 0.0f ? RADAR_PLANES : SEE_PLANES;
        float dx = f->x - s->x, dz = f->z - s->z;
        if (dx * dx + dz * dz < r * r) return true;
    }
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *o = &flights[i];
        if (!o->active || o->team != team) continue;
        float dx = f->x - o->x, dz = f->z - o->z;
        if (dx * dx + dz * dz < SEE_PLANES * SEE_PLANES) return true;
    }
    return false;
}

/* ---------------------------------------------------------------- orders */

static int new_flight(void)
{
    for (int i = 0; i < MAX_FLIGHTS; i++) if (!flights[i].active) return i;
    return -1;
}

/* the enemy ship nearest (x, z) within r that team can attack, or -1 */
static int ship_near(int team, float x, float z, float r)
{
    int best = -1; float bd = r * r;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (t->team == team || t->sinking || !ship_visible(team, t) || !ship_targetable(team, t)) continue;
        float dx = t->x - x, dz = t->z - z, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

bool air_order(int si, int order, float tx, float tz)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;
    if (c->type != TYPE_CV || s->sinking) return false;
    if (order == ORD_RECALL) {
        int n = 0;
        for (int i = 0; i < MAX_FLIGHTS; i++) {
            flight_t *f = &flights[i];
            if (!f->active || f->owner != si || f->state == FS_LAND || f->state == FS_HOME) continue;
            if (f->state == FS_LAUNCH) { s->launch_left = 0; s->launch_fl = -1; }
            f->state = FS_HOME; f->t = 0.0f; n++;
        }
        report(s, n ? "AIR GROUP RECALLED" : "NO FLIGHTS OUT");
        return n > 0;
    }
    int role = order == ORD_TORPEDO ? AC_TORPEDO : order == ORD_DIVE ? AC_DIVE : AC_FIGHTER;
    int q = -1;
    for (int k = 0; k < MAX_SQUADRONS; k++) if (c->air[k].ac && c->air[k].ac->role == role) { q = k; break; }
    if (q < 0) { report(s, role == AC_FIGHTER ? "NO FIGHTERS EMBARKED" : role == AC_DIVE ? "NO DIVE BOMBERS EMBARKED" : "NO TORPEDO BOMBERS EMBARKED"); return false; }
    if (!s->sq_ready[q]) { report(s, "NONE READY ON DECK"); return false; }
    if (s->launch_fl >= 0) { report(s, "DECK BUSY: LAUNCHING"); return false; }
    if (s->deck_t > 0.0f) { report(s, "FLIGHT DECK OUT OF ACTION"); return false; }
    int fi = new_flight();
    if (fi < 0) { report(s, "TOO MANY FLIGHTS UP"); return false; }
    int n = s->sq_ready[q] < FLIGHT_MAX ? s->sq_ready[q] : FLIGHT_MAX;
    flight_t *f = &flights[fi];
    float cs = cosf(s->h), sn = sinf(s->h);
    memset(f, 0, sizeof(*f));
    f->active = true; f->owner = (uint8_t)si; f->team = (uint8_t)s->team; f->sq = (uint8_t)q;
    f->planes = 1; f->state = FS_LAUNCH;
    f->mission = order == ORD_CAP ? MS_CAP : order == ORD_ESCORT ? MS_ESCORT : MS_STRIKE;
    f->target = -1; f->escort = -1; f->foe = -1; f->guard = -1;
    f->x = s->x + sn * c->fd_z1; f->z = s->z + cs * c->fd_z1; f->y = c->deck_y + c->fd_h; f->h = s->h;
    f->v = c->air[q].ac->cruise_kn * KNOTS_TO_UPS;
    f->tx = tx; f->tz = tz;
    if (f->mission == MS_STRIKE) f->target = (int8_t)ship_near(s->team, tx, tz, 100.0f);
    if (f->mission == MS_CAP) {
        /* sent over one of her own side's ships: it stays over her */
        float bd = 150.0f * 150.0f;
        for (int i = 0; i < num_ships; i++) {
            const ship_t *o = &ships[i];
            if (o->team != s->team || o->sinking) continue;
            float dx = o->x - tx, dz = o->z - tz, d = dx * dx + dz * dz;
            if (d < bd) { bd = d; f->guard = (int8_t)i; }
        }
    }
    if (f->mission == MS_ESCORT) {
        /* the strike launched last that is still on its way out */
        for (int i = 0; i < MAX_FLIGHTS; i++) {
            const flight_t *o = &flights[i];
            if (o->active && o->owner == si && o->mission == MS_STRIKE && (o->state == FS_LAUNCH || o->state == FS_OUT))
                f->escort = (int8_t)i;
        }
    }
    s->sq_ready[q] -= n;
    s->launch_fl = (int8_t)fi;
    s->launch_left = (uint8_t)(n - 1);
    f->act_t = LAUNCH_S;
    char buf[36];
    snprintf(buf, sizeof(buf), "%s: %d %s", ORDER_NAME[order], n, c->air[q].ac->short_name);
    report(s, buf);
    return true;
}

/* Campaign: a strike already in the air (the battle opens with it, as
 * Bismarck's did with Ark Royal's Swordfish): n planes of the role from
 * carrier ci's squadrons, at (x, z), going for ship ti. Returns the flight
 * or -1. */
int air_spawn_strike(int ci, int role, int n, float x, float z, int ti)
{
    ship_t *s = &ships[ci];
    const shipclass_t *c = s->c;
    if (c->type != TYPE_CV || s->sinking) return -1;
    int q = -1;
    for (int k = 0; k < MAX_SQUADRONS; k++) if (c->air[k].ac && c->air[k].ac->role == role) { q = k; break; }
    if (q < 0) return -1;
    if (n > FLIGHT_MAX) n = FLIGHT_MAX;       /* her deck is not drawn on: other carriers' aircraft */
    int fi = new_flight();
    if (n <= 0 || fi < 0) return -1;
    flight_t *f = &flights[fi];
    memset(f, 0, sizeof(*f));
    f->active = true; f->owner = (uint8_t)ci; f->team = (uint8_t)s->team; f->sq = (uint8_t)q;
    f->planes = (uint8_t)n; f->state = FS_OUT; f->mission = MS_STRIKE;
    f->target = (int8_t)ti; f->escort = -1; f->foe = -1; f->guard = -1;
    f->x = x; f->z = z; f->y = CRUISE_Y;
    f->h = atan2f(ships[ti].x - x, ships[ti].z - z);
    f->v = c->air[q].ac->cruise_kn * KNOTS_TO_UPS;
    f->tx = ships[ti].x; f->tz = ships[ti].z;
    f->ghost = true;
    return fi;
}

/* ---------------------------------------------------------------- flying */

/* turn toward (gx, gz) and ease toward altitude gy, at speed v */
static void fly_to(flight_t *f, float gx, float gz, float gy, float v, float dt)
{
    float want = atan2f(gx - f->x, gz - f->z);
    float d = wrap_angle(want - f->h), m = TURN * dt;
    f->h = wrap_angle(f->h + clampf(d, -m, m));
    f->v += clampf(v - f->v, -20.0f * dt, 20.0f * dt);
    f->y += clampf(gy - f->y, -CLIMB * 2.0f * dt, CLIMB * dt);
}

/* circle (cx, cz) at radius r */
static void orbit(flight_t *f, float cx, float cz, float r, float gy, float v, float dt)
{
    float a = atan2f(f->x - cx, f->z - cz) + 0.6f;     /* a point ahead round the circle */
    fly_to(f, cx + sinf(a) * r, cz + cosf(a) * r, gy, v, dt);
}

static void move(flight_t *f, float dt)
{
    f->x += sinf(f->h) * f->v * dt;
    f->z += cosf(f->h) * f->v * dt;
}

static void go_home(flight_t *f)
{
    f->state = FS_HOME; f->t = 0.0f; f->foe = -1;
}

/* a plane shot down; `by` the ship whose guns did it, or -1 */
static void plane_down(int fi, int by)
{
    flight_t *f = &flights[fi];
    if (!f->planes) return;
    f->planes--;
    if (f->owner < num_ships) ships[f->owner].st.planes_lost++;
    if (by >= 0 && by < num_ships) ships[by].st.planes_down++;
    spawn_particle(P_EXPLOSION, f->x, f->y, f->z);
    if (!f->planes) {
        f->active = false;
        ship_t *c = &ships[f->owner];
        if (c->launch_fl == fi) { c->launch_fl = -1; c->launch_left = 0; }
    }
}

/* the torpedo bombers' lead: the bearing to run a torpedo of speed v from
 * (x, z) to meet ship t, and how far it runs */
static bool lead_from(float x, float z, const ship_t *t, float v, float *yaw, float *dist)
{
    float vx = sinf(t->h) * ship_speed_ups(t), vz = cosf(t->h) * ship_speed_ups(t);
    float dx = t->x - x, dz = t->z - z;
    float a = vx * vx + vz * vz - v * v, b = 2.0f * (dx * vx + dz * vz), cc = dx * dx + dz * dz;
    float tt;
    if (fabsf(a) < 1e-4f) tt = -cc / b;
    else {
        float disc = b * b - 4.0f * a * cc;
        if (disc < 0.0f) return false;
        float r = sqrtf(disc), t1 = (-b - r) / (2.0f * a), t2 = (-b + r) / (2.0f * a);
        tt = t1 > 0.0f ? t1 : t2;
        if (t1 > 0.0f && t2 > 0.0f) tt = fminf(t1, t2);
    }
    if (tt <= 0.0f) return false;
    float px = dx + vx * tt, pz = dz + vz * tt;
    *yaw = atan2f(px, pz);
    *dist = v * tt;
    return true;
}

static void drop_torpedoes(int fi, const ship_t *t)
{
    flight_t *f = &flights[fi];
    const aircraft_t *ac = flight_ac(f);
    const torptype_t *tp = ac->torp;
    float v = tp->kn[0] * KNOTS_TO_UPS, range = tp->range_m[0] * 0.1f;
    float yaw, dist;
    if (!lead_from(f->x, f->z, t, v, &yaw, &dist)) yaw = atan2f(t->x - f->x, t->z - f->z);
    int n = f->planes;
    float sx = cosf(yaw), sz = -sinf(yaw);        /* across the run */
    for (int k = 0; k < n; k++) {
        float off = (k - (n - 1) * 0.5f) * 4.0f;   /* abreast, 40 m apart */
        float h = yaw + DEG2RAD(5.0f) * srand1();  /* each pilot's own aim (a game figure) */
        torp_spawn(f->owner, f->x + sx * off, f->z + sz * off, h, v, range, tp->warhead_kg, tp->wakeless);
    }
    ships[f->owner].st.torps += n;
    f->dropped = (uint8_t)n;
}

/* one dive bomber's bomb, aimed where the target will be when it lands */
static void drop_bomb(flight_t *f, const ship_t *t)
{
    const aircraft_t *ac = flight_ac(f);
    float vd = ac->max_kn * KNOTS_TO_UPS * 0.8f;
    float vy = -vd * sinf(DEG2RAD(70.0f));
    float y = RELEASE_Y;
    /* y + vy t - g/2 t^2 = 0 */
    float a = 0.5f * GRAVITY, tt = (vy + sqrtf(vy * vy + 4.0f * a * y)) / (2.0f * a);
    if (tt <= 0.0f) tt = 1.0f;
    float sp = ship_speed_ups(t);
    float px = t->x + sinf(t->h) * sp * tt, pz = t->z + cosf(t->h) * sp * tt;
    /* aiming error: up to about 90 m either way, most within 40 m (a game figure) */
    px += (srand1() + srand1()) * 4.5f;
    pz += (srand1() + srand1()) * 4.5f;
    float rx = f->x, rz = f->z;
    spawn_bomb(f->owner, rx, y, rz, (px - rx) / tt, vy, (pz - rz) / tt, ac->bomb_kg / 40.0f);
    ships[f->owner].st.bombs++;
    f->dropped++;
}

static void strike_update(int fi, float dt)
{
    flight_t *f = &flights[fi];
    const aircraft_t *ac = flight_ac(f);
    float cruise = ac->cruise_kn * KNOTS_TO_UPS, fast = ac->max_kn * KNOTS_TO_UPS;
    if (f->target >= 0 && (ships[f->target].sinking || !ship_targetable(f->team, &ships[f->target]))) {
        f->tx = ships[f->target].x; f->tz = ships[f->target].z;
        f->target = -1;
    }
    if (f->target < 0) {
        float dx = f->tx - f->x, dz = f->tz - f->z;
        if (dx * dx + dz * dz < SEARCH_R * SEARCH_R) {
            f->target = (int8_t)ship_near(f->team, f->tx, f->tz, SEARCH_R);
            if (f->target < 0) {
                /* search: circle where it was sent */
                orbit(f, f->tx, f->tz, 150.0f, CRUISE_Y, cruise, dt);
                if ((f->t += dt) > LOITER_S) go_home(f);
                return;
            }
        } else {
            fly_to(f, f->tx, f->tz, CRUISE_Y, cruise, dt);
            return;
        }
    }
    const ship_t *t = &ships[f->target];
    float dx = t->x - f->x, dz = t->z - f->z, d = sqrtf(dx * dx + dz * dz);
    if (ac->role == AC_TORPEDO) {
        const torptype_t *tp = ac->torp;
        float v = tp->kn[0] * KNOTS_TO_UPS;
        float drop = fminf(tp->range_m[0] * 0.1f * 0.6f, 100.0f);
        float yaw, dist;
        bool ok = lead_from(f->x, f->z, t, v, &yaw, &dist);
        float gx = ok ? f->x + sinf(yaw) * dist : t->x, gz = ok ? f->z + cosf(yaw) * dist : t->z;
        float gy = d < 450.0f ? TORP_RUN_Y : CRUISE_Y;
        fly_to(f, gx, gz, gy, d < 900.0f ? fast : cruise, dt);
        f->state = d < 900.0f ? FS_ATTACK : FS_OUT;
        if (ok && dist < drop + t->c->length * 0.5f && f->y < TORP_RUN_Y + 6.0f &&
            fabsf(wrap_angle(yaw - f->h)) < DEG2RAD(25.0f)) {
            drop_torpedoes(fi, t);
            go_home(f);
        }
    } else {
        /* dive bombers: over the target at height, then down one at a time */
        float sp = ship_speed_ups(t);
        float gx = t->x + sinf(t->h) * sp * 4.0f, gz = t->z + cosf(t->h) * sp * 4.0f;
        if (f->state != FS_ATTACK) {
            fly_to(f, gx, gz, DIVE_FROM_Y, d < 900.0f ? fast * 0.85f : cruise, dt);
            /* over her (inside the planes' turning circle): push over */
            if (d < 100.0f && f->y > DIVE_FROM_Y - 20.0f) { f->state = FS_ATTACK; f->act_t = 0.0f; }
            return;
        }
        orbit(f, gx, gz, 50.0f, RELEASE_Y + 15.0f, fast * 0.7f, dt);
        f->act_t -= dt;
        if (f->act_t <= 0.0f && f->dropped < f->planes && d < 90.0f) {
            drop_bomb(f, t);
            f->act_t = 1.0f;                   /* one a second (4 s real) */
        }
        if (f->dropped >= f->planes) go_home(f);
    }
}

/* fighters: the nearest enemy flight their side can see within r of (x, z),
 * bombers first */
static int foe_near(const flight_t *f, float x, float z, float r)
{
    int best = -1; float bd = 1e30f;
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *o = &flights[i];
        if (!o->active || o->team == f->team || o->state == FS_LAND) continue;
        float dx = o->x - x, dz = o->z - z, d = dx * dx + dz * dz;
        if (d > r * r || !air_seen(f->team, o)) continue;
        if (flight_ac(o)->role == AC_FIGHTER) d += 300.0f * 300.0f;   /* go for the bombers */
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static bool side_has_radar(int team)
{
    for (int i = 0; i < num_ships; i++)
        if (ships[i].team == team && !ships[i].sinking && ships[i].c->radar_km > 0.0f) return true;
    return false;
}

static void fighter_update(int fi, float dt)
{
    flight_t *f = &flights[fi];
    const aircraft_t *ac = flight_ac(f);
    float cruise = ac->cruise_kn * KNOTS_TO_UPS, fast = ac->max_kn * KNOTS_TO_UPS;
    if (f->foe >= 0 && !flights[f->foe].active) f->foe = -1;
    f->t += dt;
    if (f->mission == MS_ESCORT) {
        if (f->escort >= 0 && (!flights[f->escort].active || flights[f->escort].state == FS_HOME))
            f->escort = -1;
        if (f->escort < 0 && f->t > 5.0f) {
            /* nothing left to escort: patrol where it was sent */
            f->mission = MS_CAP; f->t = 0.0f;
        } else if (f->escort >= 0) {
            const flight_t *e = &flights[f->escort];
            /* take on fighters coming at the strike */
            if (f->foe < 0) {
                for (int i = 0; i < MAX_FLIGHTS; i++) {
                    const flight_t *o = &flights[i];
                    if (o->active && o->team != f->team && o->foe >= 0 && flights[o->foe].team == f->team) {
                        float dx = o->x - e->x, dz = o->z - e->z;
                        if (dx * dx + dz * dz < 250.0f * 250.0f) { f->foe = (int8_t)i; break; }
                    }
                }
            }
            if (f->foe < 0) {
                float bx = e->x - sinf(e->h) * 12.0f, bz = e->z - cosf(e->h) * 12.0f;
                float dx = bx - f->x, dz = bz - f->z;
                float v = sqrtf(dx * dx + dz * dz) > 30.0f ? fast : e->v;
                fly_to(f, bx, bz, fmaxf(e->y + 15.0f, 20.0f), v, dt);
                f->state = FS_OUT;
                return;
            }
        }
    }
    if (f->guard >= 0) {
        if (ships[f->guard].sinking) f->guard = -1;
        else { f->tx = ships[f->guard].x; f->tz = ships[f->guard].z; }
    }
    if (f->foe < 0) {
        float r = side_has_radar(f->team) ? RADAR_PLANES : SEE_PLANES * 0.5f;
        float dx = f->tx - f->x, dz = f->tz - f->z;
        bool on_station = dx * dx + dz * dz < 200.0f * 200.0f;
        if (on_station || f->state == FS_ATTACK) {
            f->state = FS_ATTACK;
            int k = foe_near(f, f->tx, f->tz, r);
            if (k >= 0) f->foe = (int8_t)k;
            else orbit(f, f->tx, f->tz, 60.0f, CAP_Y, cruise, dt);
        } else {
            fly_to(f, f->tx, f->tz, CAP_Y, cruise, dt);
        }
        if (f->mission == MS_CAP && f->t > CAP_S) go_home(f);
        if (f->foe < 0) return;
    }
    /* after the enemy flight */
    const flight_t *o = &flights[f->foe];
    fly_to(f, o->x, o->z, o->y + 3.0f, fast, dt);
    /* give up a chase that has run far from station (not an escort's) */
    float sx = f->x - f->tx, sz = f->z - f->tz;
    if (f->mission == MS_CAP && sx * sx + sz * sz > 4000.0f * 4000.0f) f->foe = -1;
}

/* dogfights: every fighter flight close to its foe shoots at it; bombers'
 * rear gunners and fighters shoot back */
static void air_combat(float dt)
{
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        flight_t *f = &flights[i];
        if (!f->active || f->foe < 0) continue;
        flight_t *o = &flights[f->foe];
        if (!o->active) continue;
        float dx = o->x - f->x, dy = o->y - f->y, dz = o->z - f->z;
        if (dx * dx + dy * dy + dz * dz > FIGHT_R * FIGHT_R) continue;
        const aircraft_t *fa = flight_ac(f), *oa = flight_ac(o);
        float speed = clampf(fa->max_kn / oa->max_kn, 0.6f, 1.6f);
        float k = FK * f->planes * fa->guns / 10.0f * speed * (oa->role == AC_FIGHTER ? 1.0f : 1.5f);
        o->hurt += k * dt * (0.5f + frand());
        /* a fighter jumped by fighters turns to fight them */
        if (oa->role == AC_FIGHTER && (o->foe < 0 || flight_ac(&flights[o->foe])->role != AC_FIGHTER)) o->foe = (int8_t)i;
        if (oa->role != AC_FIGHTER && oa->rear > 0.0f)
            f->hurt += FK * o->planes * oa->rear / 10.0f * dt * (0.5f + frand());
        if (frand() < dt * 4.0f) spawn_particle(P_FLASH, o->x + srand1() * 3.0f, o->y + srand1() * 2.0f, o->z + srand1() * 3.0f);
    }
    for (int i = 0; i < MAX_FLIGHTS; i++)
        while (flights[i].active && flights[i].hurt >= 1.0f) { flights[i].hurt -= 1.0f; plane_down(i, -1); }
}

/* a ship's anti-aircraft guns: on every enemy flight in reach, the guns
 * shared out among them */
static void aa_fire(int si, float dt)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;
    if (s->sinking || !c->aa_n || ship_submerged(s)) return;
    int in[MAX_FLIGHTS], n = 0;
    float d[MAX_FLIGHTS];
    float reach = 0.0f;
    for (int g = 0; g < c->aa_n; g++) reach = fmaxf(reach, c->aa_r[g]);
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *f = &flights[i];
        if (!f->active || f->team == s->team) continue;
        float dx = f->x - s->x, dy = f->y, dz = f->z - s->z, r2 = dx * dx + dy * dy + dz * dz;
        if (r2 > reach * reach) continue;
        d[n] = sqrtf(r2); in[n++] = i;
    }
    if (!n) return;
    for (int k = 0; k < n; k++) {
        flight_t *f = &flights[in[k]];
        float rate = 0.0f;
        for (int g = 0; g < c->aa_n; g++) if (d[k] < c->aa_r[g]) rate += c->aa_k[g];
        rate *= AA_SHARE / n;
        f->hurt += rate * dt * (0.5f + frand());
        if (frand() < 0.6f)
            spawn_particle(P_FLAK, f->x + srand1() * 10.0f, f->y + srand1() * 5.0f + 2.0f, f->z + srand1() * 10.0f);
        while (f->active && f->hurt >= 1.0f) { f->hurt -= 1.0f; plane_down(in[k], si); }
    }
}

/* a flight with no carrier left to land on goes into the sea */
static int carrier_for(const flight_t *f)
{
    if (!ships[f->owner].sinking) return f->owner;
    for (int i = 0; i < num_ships; i++)
        if (ships[i].team == f->team && !ships[i].sinking && ships[i].c->type == TYPE_CV) return i;
    return -1;
}

static void home_update(int fi, float dt)
{
    flight_t *f = &flights[fi];
    const aircraft_t *ac = flight_ac(f);
    float cruise = ac->cruise_kn * KNOTS_TO_UPS;
    int ci = carrier_for(f);
    if (ci < 0) {
        /* ditched */
        if (f->owner < num_ships) ships[f->owner].st.planes_lost += f->planes;
        f->planes = 0; f->active = false;
        return;
    }
    if (ci != f->owner) {
        /* land on another carrier of her side: her squadron of the same role */
        ship_t *c = &ships[ci];
        int role = ac->role, q = -1;
        for (int k = 0; k < MAX_SQUADRONS; k++) if (c->c->air[k].ac && c->c->air[k].ac->role == role) { q = k; break; }
        if (q < 0) for (int k = 0; k < MAX_SQUADRONS; k++) if (c->c->air[k].ac) { q = k; break; }
        if (q < 0) { f->active = false; return; }
        f->owner = (uint8_t)ci; f->sq = (uint8_t)q;
    }
    ship_t *c = &ships[f->owner];
    float dx = c->x - f->x, dz = c->z - f->z;
    if (f->state == FS_HOME) {
        fly_to(f, c->x, c->z, 40.0f, cruise, dt);
        if (dx * dx + dz * dz < 80.0f * 80.0f) {
            if (f->ghost) { f->active = false; return; }    /* home to their own decks */
            f->state = FS_LAND; f->act_t = LAND_S;
        }
        return;
    }
    /* landing circuit: one plane down at a time while the deck is clear */
    orbit(f, c->x, c->z, 50.0f, 25.0f, cruise * 0.7f, dt);
    if (c->launch_fl >= 0 || c->deck_t > 0.0f) return;
    f->act_t -= dt;
    if (f->act_t > 0.0f) return;
    f->act_t = LAND_S;
    f->planes--;
    if (!c->sq_rearm[f->sq]) c->sq_rearm_t[f->sq] = REARM_S;
    c->sq_rearm[f->sq]++;
    if (!f->planes) f->active = false;
}

void air_deck_hit(int si, bool bomb)
{
    ship_t *s = &ships[si];
    if (s->c->type != TYPE_CV) return;
    /* aircraft fuelled and armed on deck and in the hangar burn: a bomb
     * wrecks some and puts the flight deck out of action a while (game
     * figures) */
    float p = bomb ? 1.0f : 0.25f;
    if (frand() >= p) return;
    s->deck_t = fmaxf(s->deck_t, bomb ? 60.0f : 20.0f);
    int lose = bomb ? 1 + (int)(frand() * 4.0f) : 1;
    for (int k = 0; k < lose; k++) {
        int q = (int)(frand() * MAX_SQUADRONS);
        for (int j = 0; j < MAX_SQUADRONS; j++, q = (q + 1) % MAX_SQUADRONS)
            if (s->sq_ready[q]) { s->sq_ready[q]--; s->st.planes_lost++; break; }
            else if (s->sq_rearm[q]) { s->sq_rearm[q]--; s->st.planes_lost++; break; }
    }
}

/* ---------------------------------------------------------------- per frame */

static void carrier_update(int si, float dt)
{
    ship_t *s = &ships[si];
    if (s->c->type != TYPE_CV) return;
    if (s->deck_t > 0.0f) s->deck_t = fmaxf(s->deck_t - dt, 0.0f);
    for (int q = 0; q < MAX_SQUADRONS; q++) {
        if (!s->sq_rearm[q]) continue;
        s->sq_rearm_t[q] -= dt;
        if (s->sq_rearm_t[q] <= 0.0f && !s->sinking) {
            s->sq_ready[q] += s->sq_rearm[q];
            s->sq_rearm[q] = 0;
        }
    }
    if (s->launch_fl < 0) return;
    flight_t *f = &flights[s->launch_fl];
    if (s->sinking || !f->active) { s->launch_fl = -1; s->launch_left = 0; return; }
    if (s->deck_t > 0.0f) return;
    f->act_t -= dt;
    if (f->act_t > 0.0f) return;
    if (s->launch_left) {
        s->launch_left--;
        f->planes++;
        f->act_t = LAUNCH_S;
    }
    if (!s->launch_left) { s->launch_fl = -1; f->state = FS_OUT; f->t = 0.0f; }
}

void air_update(float dt)
{
    if (net_role == NET_CLIENT) {
        /* a guest moves them on between the host's reports */
        for (int i = 0; i < MAX_FLIGHTS; i++) if (flights[i].active) move(&flights[i], dt);
        return;
    }
    for (int i = 0; i < num_ships; i++) carrier_update(i, dt);
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        flight_t *f = &flights[i];
        if (!f->active) continue;
        f->aloft += dt;
        if (f->state == FS_LAUNCH) {
            ship_t *c = &ships[f->owner];
            orbit(f, c->x, c->z, 60.0f, 25.0f, flight_ac(f)->cruise_kn * KNOTS_TO_UPS * 0.8f, dt);
        } else if (f->state == FS_HOME || f->state == FS_LAND) {
            home_update(i, dt);
        } else {
            if (f->aloft > ENDURANCE_S) go_home(f);
            else if (f->mission == MS_STRIKE) strike_update(i, dt);
            else fighter_update(i, dt);
        }
        if (f->active) move(f, dt);
    }
    air_combat(dt);
    for (int i = 0; i < num_ships; i++) {
        ship_t *s = &ships[i];
        s->aa_t -= dt;
        if (s->aa_t <= 0.0f) { s->aa_t += AA_EVERY; aa_fire(i, AA_EVERY); }
    }
}

/* ---------------------------------------------------------------- AI air officer */

static bool has_flight(int si, int mission)
{
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *f = &flights[i];
        if (f->active && f->owner == si && f->mission == mission && f->state != FS_HOME && f->state != FS_LAND) return true;
    }
    return false;
}

static int ready_role(const ship_t *s, int role)
{
    for (int q = 0; q < MAX_SQUADRONS; q++)
        if (s->c->air[q].ac && s->c->air[q].ac->role == role) return s->sq_ready[q];
    return 0;
}

/* the AI's strike target: enemy carriers first, then battleships, then the
 * nearest; only ships surfaced and seen */
static int strike_target(const ship_t *s)
{
    int best = -1; float bs = 1e30f;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (t->team == s->team || t->sinking || !ship_visible(s->team, t) || !ship_targetable(s->team, t)) continue;
        float dx = t->x - s->x, dz = t->z - s->z, d = sqrtf(dx * dx + dz * dz);
        float score = d - (t->c->type == TYPE_CV ? 4000.0f : t->c->type == TYPE_BB ? 2000.0f : t->c->type == TYPE_SS ? -3000.0f : 0.0f);
        if (score < bs) { bs = score; best = i; }
    }
    return best;
}

void air_ai(int si, float dt)
{
    ship_t *s = &ships[si];
    if (s->c->type != TYPE_CV || s->sinking) return;
    static float think[MAX_SHIPS];
    think[si] -= dt;
    if (think[si] > 0.0f) return;
    think[si] = 3.0f + frand();
    if (s->launch_fl >= 0 || s->deck_t > 0.0f) return;
    /* combat air patrol over her own fleet: kept up while fighters last */
    int fighters = ready_role(s, AC_FIGHTER);
    if (!has_flight(si, MS_CAP) && fighters >= 4) {
        float cx = 0.0f, cz = 0.0f; int n = 0;
        for (int i = 0; i < num_ships; i++)
            if (ships[i].team == s->team && !ships[i].sinking) { cx += ships[i].x; cz += ships[i].z; n++; }
        cx /= n; cz /= n;
        /* over the ship nearest the fleet's centre */
        int g = si; float bd = 1e30f;
        for (int i = 0; i < num_ships; i++) {
            if (ships[i].team != s->team || ships[i].sinking) continue;
            float dx = ships[i].x - cx, dz = ships[i].z - cz, d = dx * dx + dz * dz;
            if (d < bd) { bd = d; g = i; }
        }
        air_order(si, ORD_CAP, ships[g].x, ships[g].z);
        return;
    }
    /* a strike in the air with no escort yet: send fighters with it */
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *f = &flights[i];
        if (!f->active || f->owner != si || f->mission != MS_STRIKE || f->state != FS_OUT) continue;
        bool escorted = false;
        for (int j = 0; j < MAX_FLIGHTS; j++)
            if (flights[j].active && flights[j].escort == i) escorted = true;
        if (!escorted && fighters >= 4 && f->t < 60.0f) {
            float tx = f->target >= 0 ? ships[f->target].x : f->tx, tz = f->target >= 0 ? ships[f->target].z : f->tz;
            air_order(si, ORD_ESCORT, tx, tz);
            return;
        }
    }
    /* strikes: torpedo bombers first, then dive bombers, on the best target */
    int t = strike_target(s);
    if (t < 0) return;
    float dx = ships[t].x - s->x, dz = ships[t].z - s->z;
    if (dx * dx + dz * dz > 7000.0f * 7000.0f) return;      /* too far yet */
    /* whichever squadron has more planes ready (torpedoes can't touch a submarine) */
    int tb = ships[t].c->type == TYPE_SS ? 0 : ready_role(s, AC_TORPEDO), db = ready_role(s, AC_DIVE);
    if (tb >= 3 && tb >= db) air_order(si, ORD_TORPEDO, ships[t].x, ships[t].z);
    else if (db >= 3) air_order(si, ORD_DIVE, ships[t].x, ships[t].z);
}
