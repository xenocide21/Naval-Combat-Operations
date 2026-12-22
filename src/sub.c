/*
 * Naval Combat Operations - submarines and anti-submarine warfare.
 *
 * A submarine has three depths, chosen on the D-pad: surfaced (her diesels,
 * her full surface speed and her deck gun, but seen like any ship),
 * periscope depth (on her battery at her slow submerged speed; she can
 * fire torpedoes, and only her periscope shows) and deep (her test depth,
 * hidden and below most depth charges' reach, but she can't fire). Diving
 * to periscope depth takes her real diving time; going deeper or coming up
 * from deep, about 1 m a second (a game figure). Submerged, she runs on her
 * battery: it lasts her real endurance at her economical speed, and less
 * the faster she goes (power rises with the cube of the speed); on the
 * surface the diesels recharge it in about an hour (a game figure).
 *
 * Escorts find a submerged submarine with sonar (ASDIC, or hydrophones):
 * out to about 2.3 km, not inside about 150 m (the beam passed over her
 * and contact was lost), and not above 20 knots, when the sea noise of
 * their own speed drowned it out. The first and last limits are game
 * figures based on the war's experience. A sighted periscope is a contact
 * too. They attack with depth-charge patterns: throwers fire abeam and the
 * racks roll charges astern, each set to a depth. Sonar gave no depth: the
 * captain chooses the setting.
 */
#include <math.h>
#include <string.h>
#include "sub.h"
#include "sim.h"
#include "damage.h"
#include "netplay.h"
#include "audio.h"

dc_t dcs[MAX_DCS];

#define DEEP_RATE        4.0f     /* metres per game second below periscope depth (1 m/s real) */
#define RECHARGE_S     900.0f     /* game seconds to recharge from flat (one hour real) */
#define SONAR_MIN       15.0f     /* units: inside this the contact is lost */
#define SONAR_MAX_KN    20.0f     /* knots: faster than this, own noise drowns the echo */
#define PERI_SPOT      150.0f     /* units: a periscope's feather seen when she's under way */
#define PERI_SPOT_SLOW  50.0f     /* units: when she's barely moving */
#define CONTACT_KEEP    30.0f     /* seconds a lost contact is remembered */
#define THROWER_RELOAD   7.5f     /* game seconds (30 s real) to reload the throwers */
#define RACK_GAP         0.75f    /* game seconds (3 s real) between rack charges */

/* ---------------------------------------------------------------- diving */

void sub_reset(ship_t *s)
{
    s->depth = 0.0f;
    s->depth_cmd = DEPTH_SURFACE;
    s->holed = false;
    s->battery = 1.0f;
    s->seen_t = 99.0f;
    s->dc_left = s->c->dc ? s->c->dc_load : 0;
    s->dc_set = 0;
    s->dc_queue = 0;
    s->dc_queue_t = s->dc_reload_t = 0.0f;
}

void sub_order_depth(ship_t *s, int cmd)
{
    if (!is_sub(s) || s->sinking) return;
    if (cmd < DEPTH_SURFACE) cmd = DEPTH_SURFACE;
    if (cmd > DEPTH_DEEP) cmd = DEPTH_DEEP;
    if (s->holed) cmd = DEPTH_SURFACE;
    s->depth_cmd = (uint8_t)cmd;
}

static float depth_wanted(const ship_t *s)
{
    if (s->holed) return 0.0f;
    switch (s->depth_cmd) {
    case DEPTH_PERISCOPE: return PERISCOPE_M;
    case DEPTH_DEEP:      return s->c->test_depth_m;
    default:              return 0.0f;
    }
}

float ship_top_knots(const ship_t *s)
{
    const shipclass_t *c = s->c;
    if (!is_sub(s) || !ship_submerged(s)) return c->max_knots * s->k_speed;
    return s->battery > 0.0f ? c->sub_knots : 0.0f;
}

void sub_update(ship_t *s, float dt)
{
    const shipclass_t *c = s->c;
    /* depth-charge pattern in progress: the racks roll one charge each, in turn */
    if (s->dc_reload_t > 0.0f) s->dc_reload_t -= dt;
    if (s->dc_queue > 0) {
        s->dc_queue_t -= dt;
        if (s->dc_queue_t <= 0.0f && !s->sinking) {
            float cs = cosf(s->h), sn = sinf(s->h);
            int n = c->dc_racks;
            for (int r = 0; r < n && s->dc_left > 0; r++) {
                float lx = (n > 1) ? (r - (n - 1) * 0.5f) * c->beam / n : 0.0f;   /* across the stern */
                float lz = -c->length * 0.5f - 0.5f;
                if (net_role != NET_CLIENT) dc_spawn((int)(s - ships), s->x + lx * cs + lz * sn, s->z - lx * sn + lz * cs, c->dc->set_m[s->dc_set]);
                s->dc_left--;
            }
            s->dc_queue--;
            s->dc_queue_t = RACK_GAP;
        }
    }
    if (!is_sub(s)) return;
    if (s->sinking) { if (s->depth > AWASH_M) s->depth += dt * 2.0f; return; }   /* lost under water: she goes on down */

    /* diving and surfacing */
    float want = depth_wanted(s);
    float top = PERISCOPE_M / fmaxf(c->dive_s * 0.25f, 1.0f);    /* surface <-> periscope in her diving time */
    float rate = s->depth < PERISCOPE_M - 0.01f || want < PERISCOPE_M ? top : DEEP_RATE;
    if (s->depth < want) s->depth = fminf(s->depth + rate * dt, want);
    else                 s->depth = fmaxf(s->depth - rate * dt, want);

    /* battery: hours real at her economical speed, shorter as the cube of
     * the speed above it; recharged on the surface */
    if (ship_submerged(s)) {
        float v = fabsf(s->speed_kn) / fmaxf(c->batt_kn, 0.5f);
        float use = fmaxf(v * v * v, 0.25f) / (c->batt_h * 3600.0f * 0.25f);
        s->battery = fmaxf(s->battery - use * dt, 0.0f);
    } else {
        s->battery = fminf(s->battery + dt / RECHARGE_S, 1.0f);
    }
    s->seen_t += dt;
}

/* ---------------------------------------------------------------- seeing */

bool ship_visible(int team, const ship_t *s)
{
    if (s->team == team) return true;
    if (!ship_submerged(s)) return !g_night || s->lit[team];
    return s->seen_t < 1.0f;                 /* her periscope, sighted */
}

bool ship_targetable(int team, const ship_t *s)
{
    if (ship_submerged(s)) return false;
    return !g_night || s->team == team || s->lit[team];
}

/* Night (campaign battles fought in the dark). A side sees a ship when one
 * of its ships has her within its lookouts' reach (7 km; 3 km for a
 * submarine on the surface, low in the water) or its radar's, or when she
 * gives herself away: her guns' flashes (for 20 s after she fires) or her
 * fires can be seen 15 km off. Game figures; see CAMPAIGN.md. */
bool g_night;
#define NIGHT_LOOKOUT  700.0f
#define NIGHT_LOOK_SUB 300.0f
#define NIGHT_FLASH   1500.0f
void night_update(float dt)
{
    for (int i = 0; i < num_ships; i++) {
        if (ships[i].flash_t > 0.0f) ships[i].flash_t -= dt;
        if (ships[i].blind_t > 0.0f) ships[i].blind_t -= dt;
    }
    if (!g_night) return;
    for (int i = 0; i < num_ships; i++) {
        ship_t *s = &ships[i];
        for (int team = 0; team < 2; team++) {
            if (team == s->team) { s->lit[team] = true; continue; }
            bool seen = false;
            float give = (s->flash_t > 0.0f || s->fire_t > 0.0f) ? NIGHT_FLASH : 0.0f;
            for (int j = 0; j < num_ships && !seen; j++) {
                const ship_t *o = &ships[j];
                if (o->team != team || !ship_alive(o)) continue;
                float dx = o->x - s->x, dz = o->z - s->z, d2 = dx * dx + dz * dz;
                float r = is_sub(s) ? NIGHT_LOOK_SUB : NIGHT_LOOKOUT;
                if (o->c->radar_km > 0.0f && !ship_submerged(o) && o->blind_t <= 0.0f) r = fmaxf(r, o->c->radar_km * 100.0f);
                r = fmaxf(r, give);
                seen = d2 < r * r;
            }
            s->lit[team] = seen;
        }
    }
}

/* ---------------------------------------------------------------- sonar */

typedef struct { bool on; float x, z, vx, vz, age; float ax, az, aage; } contact_t;
static contact_t contacts[2][MAX_SHIPS];
static float ping_t;

void sonar_reset(void)
{
    memset(contacts, 0, sizeof(contacts));
    ping_t = 0.0f;
    memset(dcs, 0, sizeof(dcs));
}

static void fix(int team, int si, float x, float z)
{
    contact_t *k = &contacts[team][si];
    /* her course and speed: from fixes at least 4 s apart (each fix has its
     * error), smoothed; a contact regained after a long gap starts afresh */
    if (!k->on || k->age >= 8.0f) {
        k->vx = k->vz = 0.0f;
        k->ax = x; k->az = z; k->aage = 0.0f;
    } else if (k->aage >= 4.0f) {
        float vx = (x - k->ax) / k->aage, vz = (z - k->az) / k->aage;
        k->vx += (vx - k->vx) * 0.5f; k->vz += (vz - k->vz) * 0.5f;
        k->ax = x; k->az = z; k->aage = 0.0f;
    }
    k->on = true; k->x = x; k->z = z; k->age = 0.0f;
}

void sonar_update(float dt)
{
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < num_ships; i++) {
            contact_t *k = &contacts[t][i];
            if (!k->on) continue;
            k->age += dt;
            k->aage += dt;
            if (k->age > CONTACT_KEEP || ships[i].sinking || !ship_submerged(&ships[i])) k->on = false;
        }
    ping_t -= dt;
    if (ping_t > 0.0f) return;
    ping_t = 1.0f;
    for (int j = 0; j < num_ships; j++) {
        ship_t *u = &ships[j];
        if (!is_sub(u) || u->sinking || !ship_submerged(u)) continue;
        int enemy = 1 - u->team;
        bool found = false;
        float best = 1e9f;
        for (int i = 0; i < num_ships; i++) {
            const ship_t *o = &ships[i];
            if (o->team != enemy || o->sinking) continue;
            float dx = u->x - o->x, dz = u->z - o->z, d = sqrtf(dx * dx + dz * dz);
            /* her periscope: seen when she is at periscope depth, nearer if she is barely moving */
            if (u->depth <= PERISCOPE_M + 2.0f && !ship_submerged(o)
                && d < (fabsf(u->speed_kn) > 3.0f ? PERI_SPOT : PERI_SPOT_SLOW)) {
                u->seen_t = 0.0f;
                fix(enemy, j, u->x, u->z);
                found = true;
                break;
            }
            if (o->c->sonar_km <= 0.0f || ship_submerged(o)) continue;
            if (d > o->c->sonar_km * 100.0f || d < SONAR_MIN || fabsf(o->speed_kn) > SONAR_MAX_KN) continue;
            if (d < best) best = d;
        }
        if (found || best > 1e8f) continue;
        /* an echo: her position give or take 3% of the range */
        float err = 0.5f + best * 0.015f;
        fix(enemy, j, u->x + srand1() * err, u->z + srand1() * err);
    }
}

bool sonar_contact(int team, int si, float *x, float *z, float *vx, float *vz, float *age)
{
    if (team < 0 || team > 1 || si < 0 || si >= num_ships) return false;
    const contact_t *k = &contacts[team][si];
    if (!k->on) return false;
    if (x) *x = k->x;
    if (z) *z = k->z;
    if (vx) *vx = k->vx;
    if (vz) *vz = k->vz;
    if (age) *age = k->age;
    return true;
}

int sonar_nearest(const ship_t *s, float *dist)
{
    int best = -1; float bd = 1e30f;
    for (int i = 0; i < num_ships; i++) {
        const contact_t *k = &contacts[s->team][i];
        if (!k->on) continue;
        float dx = k->x - s->x, dz = k->z - s->z, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    if (dist) *dist = best >= 0 ? sqrtf(bd) : 0.0f;
    return best;
}

/* ---------------------------------------------------------------- depth charges */

int dc_count(void)
{
    int n = 0;
    for (int i = 0; i < MAX_DCS; i++) n += dcs[i].active;
    return n;
}

void dc_spawn(int owner, float x, float z, float set_m)
{
    const shipclass_t *c = ships[owner].c;
    if (!c->dc) return;
    ships[owner].st.dcs++;
    for (int i = 0; i < MAX_DCS; i++) {
        if (dcs[i].active) continue;
        dcs[i] = (dc_t){ .active = true, .owner = (uint8_t)owner, .x = x, .z = z, .y = 0.0f, .set = set_m,
                         .v = c->dc->sink_mps * 4.0f, .kg = c->dc->charge_kg, .lethal = c->dc->lethal_m };
        if (net_role == NET_HOST) net_queue_dc(i);
        spawn_particle(P_SPLASH_SMALL, x, 0.0f, z);
        return;
    }
}

bool dc_pattern(int si)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;
    if (!c->dc || s->sinking || s->dc_left == 0 || s->dc_queue > 0) return false;
    if (c->dc_racks == 0 && s->dc_reload_t > 0.0f) return false;     /* throwers only, and reloading */
    float cs = cosf(s->h), sn = sinf(s->h);
    /* throwers, if loaded: half to port, half to starboard, staggered along the deck */
    if (c->dc_throwers > 0 && s->dc_reload_t <= 0.0f) {
        float off = c->dc_throw_m * 0.1f + c->beam * 0.5f;
        for (int k = 0; k < c->dc_throwers && s->dc_left > 0; k++) {
            float lx = (k & 1) ? -off : off;
            float lz = -c->length * 0.15f - (k / 2) * c->length * 0.08f;
            if (net_role != NET_CLIENT) dc_spawn(si, s->x + lx * cs + lz * sn, s->z - lx * sn + lz * cs, c->dc->set_m[s->dc_set]);
            s->dc_left--;
        }
        s->dc_reload_t = THROWER_RELOAD;
    }
    s->dc_queue = c->dc_racks > 0 ? c->dc_per_rack : 0;
    s->dc_queue_t = 0.0f;
    return true;
}

static void burst(int i)
{
    dc_t *d = &dcs[i];
    d->active = false;
    spawn_particle(P_SPLASH_BIG, d->x, 0.0f, d->z);
    sfx_impact(IMPACT_DEPTHCHARGE, d->x, d->z, true);
    if (net_role == NET_CLIENT) return;               /* the host's STATE brings the damage */
    for (int j = 0; j < num_ships; j++) {
        ship_t *u = &ships[j];
        if (!is_sub(u) || u->sinking) continue;
        float dx = (u->x - d->x) * 10.0f, dz = (u->z - d->z) * 10.0f, dy = u->depth - d->y;
        float dist = sqrtf(dx * dx + dz * dz + dy * dy);
        if (dist < d->lethal * DC_REACH) {
            u->rumble_heavy = fmaxf(u->rumble_heavy, dist < d->lethal * 1.5f ? 0.6f : 0.3f);
            damage_depthcharge(j, d->owner, d->kg, d->lethal, dist);
        }
    }
}

void update_depth_charges(float dt)
{
    for (int i = 0; i < MAX_DCS; i++) {
        dc_t *d = &dcs[i];
        if (!d->active) continue;
        d->y += d->v * dt;
        if (d->y >= d->set) burst(i);
    }
}
