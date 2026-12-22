/*
 * Naval Combat Operations - computer-controlled ships.
 *
 * Each AI ship, roughly as a WWII captain and gunnery officer would:
 *  - picks a target: one it can hurt, near, damaged or shooting at it,
 *    and keeps it unless a much better one turns up
 *  - picks a range to fight at, from both ships' guns and armour: where
 *    its shells get through the enemy's belt and the enemy's don't get
 *    through its own (the "immune zone"), or simply out of reach of
 *    heavier guns
 *  - steers to hold that range with its guns bearing (broadside when at
 *    the range, turning in or away to open or close it), zigzags under
 *    fire, keeps clear of islands, the map edge and its own ships, and
 *    backs off anything it runs into
 *  - ranges in: the first salvos fall off target and walk in as its fire
 *    control builds a solution; a target that changes course or speed, or
 *    its own turning, spoils the solution. Ranging salvos use one gun per
 *    turret; once ranged in it fires full broadsides
 *  - fires its secondaries whenever an enemy is in their reach
 *  - launches torpedoes at a target its fish can catch, aimed ahead of her
 *    on her present course and speed, at the fastest setting that still
 *    reaches, never across its own ships' path; destroyers and cruisers
 *    with torpedoes close bigger ships to torpedo range
 *  - turns to comb a torpedo track it sees coming
 *  - escorts with sonar and depth charges hunt submerged submarines: one
 *    escort to a contact, slowed so its sonar can hear, running in to
 *    where she will be when the charges reach her depth, and dropping a
 *    pattern there; then opening out and coming round again, a different
 *    depth setting each time. Ships without depth charges keep clear of
 *    a contact, and shoot a submarine on the surface
 *  - a submarine's captain transits on the surface, dives to periscope
 *    depth as the enemy draws near, works ahead of her target and fires
 *    when her tubes bear, goes deep when an escort has her and is close,
 *    and comes up to recharge when no one is near
 */
#include <math.h>
#include "ai.h"
#include "sim.h"
#include "torpedo.h"
#include "sub.h"
#include "air.h"

#define THINK_S       0.5f       /* navigation check interval */
#define RETARGET_S    4.0f       /* target choice interval */
#ifndef NO_EVADE
#define NO_EVADE 0
#endif
#ifndef TT_STEADY
#define TT_STEADY     8.0f       /* seconds a target must have held her course */
#endif
#define SUB_TT_UNITS  250.0f     /* a submarine fires from within 2.5 km */
#ifndef TT_MAX_RUN
#define TT_MAX_RUN    60.0f      /* longest torpedo run the AI will try, game seconds (4 minutes) */
#endif

/* ---------------------------------------------------------------- torpedoes */

/* Would a torpedo run from (x, z) on yaw for dist units pass close to one
 * of her own side's ships? */
static bool track_fouls_friend(const ship_t *s, float x, float z, float yaw, float dist)
{
    float fx = sinf(yaw), fz = cosf(yaw);
    for (int i = 0; i < num_ships; i++) {
        const ship_t *o = &ships[i];
        if (o == s || o->team != s->team || o->sinking) continue;
        float dx = o->x - x, dz = o->z - z;
        float along = dx * fx + dz * fz;
        if (along < 0.0f || along > dist * 1.2f) continue;
        float across = fabsf(dx * fz - dz * fx);
        if (across < o->c->length * 0.5f + 6.0f) return true;
    }
    return false;
}

/* Once a second: a spread at the target, or the nearest enemy, if one of the
 * settings can catch her, a loaded launcher bears, and the track is clear. */
static void torpedoes(int si)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;
    if (!c->torp || torp_loaded(s) == 0 || s->depth > PERISCOPE_M + 2.0f) return;
    int cand[2] = { s->target, nearest_enemy(s, s->x, s->z) };
    for (int k = 0; k < 2; k++) {
        if (cand[k] < 0 || (k == 1 && cand[1] == cand[0])) continue;
        const ship_t *t = &ships[cand[k]];
        if (t->sinking) continue;
        /* wait for her to hold a course, and to show her side: bows on she
         * is a narrow target and soon turns */
        if (t->steady_t < TT_STEADY) continue;
        float aob = fabsf(wrap_angle(atan2f(s->x - t->x, s->z - t->z) - t->h));
        /* a submarine with an escort bearing down on her may fire "down the throat" */
        bool throat = is_sub(s) && aob < DEG2RAD(30.0f) && hypotf(t->x - s->x, t->z - s->z) < 120.0f;
        if ((aob < DEG2RAD(30.0f) && !throat) || aob > DEG2RAD(150.0f)) continue;
        for (int set = 0; set < c->torp->nset; set++) {
            float v = torp_speed(c, set), yaw, dist;
            if (!torp_intercept(s, t, v, &yaw, &dist)) continue;
            if (dist > torp_range(c, set) * 0.85f || dist < TORP_ARM_RUN + 5.0f) continue;
            if (dist / v > TT_MAX_RUN) continue;                /* too long a run: she will have turned */
            if (is_sub(s) && dist > SUB_TT_UNITS) continue;     /* a submarine closes in first: she has few to spare */
            yaw += DEG2RAD(2.0f) * srand1();                  /* her course and speed, estimated */
            if (torp_ready_mount(s, wrap_angle(yaw - s->h)) < 0) break;
            if (track_fouls_friend(s, s->x, s->z, yaw, dist)) break;
            s->tt_set = (uint8_t)set;
            launch_torpedoes(si, yaw);
            return;
        }
    }
}

/* ---------------------------------------------------------------- estimates */

/* Rough chance that a shell fired at a ship of length len (units) at range
 * d hits, once ranged in. Used only to compare ranges and targets. */
static float hit_chance(float d, float len)
{
    float k = d / 120.0f;
    return (len / 25.0f) / (1.0f + k * k);
}

/* Damage per second ship a could do to ship b at range d (units), with its
 * main battery and its secondaries (one side's worth), counting armour. */
static float firepower(const ship_t *a, const ship_t *b, float d)
{
    const shipclass_t *c = a->c, *bc = b->c;
    float out = 0.0f;
    if (d < c->maxr * 0.97f) {
        float arm = pen_at(c->pen0, d, c->maxr) >= bc->belt_mm ? 1.0f : 0.25f;
        out += c->nguns * c->main_damage / c->main_reload * arm * hit_chance(d, bc->length);
    }
    for (int m = 0; m < c->nsec; m++) {
        const secgun_t *g = &c->sec_gun[c->sec[m].gun];
        if (d > g->maxr * 0.95f) continue;
        float arm = pen_at(g->pen0, d, g->maxr) >= bc->belt_mm ? 1.0f : 0.25f;
        out += 0.5f * c->sec[m].barrels * g->damage / g->reload * arm * hit_chance(d, bc->length);
    }
    return out;
}

/* How well a fight at range d goes for s against t: the share of t's hit
 * points s takes per second, less (somewhat discounted: a captain is there
 * to fight) the share of its own that t takes. */
static float exchange(const ship_t *s, const ship_t *t, float d)
{
    return firepower(s, t, d) / t->c->hp - 0.7f * firepower(t, s, d) / s->c->hp;
}

/* The range to fight t at: the best exchange inside our own gun range. */
static float best_range(const ship_t *s, const ship_t *t)
{
    float lo = fmaxf(s->c->maxr * 0.25f, 40.0f), hi = s->c->maxr * 0.9f;
    float best = hi, bv = -1e30f;
    for (int k = 0; k <= 16; k++) {
        float d = lo + (hi - lo) * k / 16.0f;
        float v = exchange(s, t, d);
        if (v > bv + 1e-9f) { bv = v; best = d; }
    }
    return best;
}

/* ---------------------------------------------------------------- targets */

static float dist_to(const ship_t *a, const ship_t *b)
{
    float dx = b->x - a->x, dz = b->z - a->z;
    return sqrtf(dx * dx + dz * dz);
}

static int pick_target(const ship_t *s)
{
    int si = (int)(s - ships), best = -1;
    float bv = -1e30f;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (t->team == s->team || !ship_alive(t) || !ship_targetable(s->team, t)) continue;
        float d = dist_to(s, t);
        /* what we could do to her where we are, or at her best range */
        float v = firepower(s, t, fminf(d, s->c->maxr * 0.9f)) / t->c->hp;
        v *= 1.0f + 1.5f * (1.0f - t->hp / t->c->hp);         /* finish off the damaged */
        if (t->target == si) v *= 1.4f;                       /* the ship shooting at us */
        if (i == s->target) v *= 1.6f;                        /* keep the solution we have */
        if (s->brain.prio >> i & 1) v *= 4.0f;                /* campaign: the ships her side is after */
        v /= 1.0f + d / s->c->maxr;                            /* nearer is sooner */
        if (v > bv) { bv = v; best = i; }
    }
    return best;
}

/* ---------------------------------------------------------------- navigation */

/* What a navigation check looks at, gathered once by clear_course: the
 * islands near enough to matter, and the other ships' positions and
 * velocities. */
static int near_isl[MAX_ISLANDS], n_near;
static float o_x[MAX_SHIPS], o_z[MAX_SHIPS], o_vx[MAX_SHIPS], o_vz[MAX_SHIPS], o_need[MAX_SHIPS];
static int n_oth;

/* Is the way clear if the ship turns to heading h (at full rudder, on its
 * real turning circle) and steams on for `ahead` units? Returns the room
 * left along the way (units, larger is better, at most 100); negative
 * means blocked. */
static float clearance(const ship_t *s, float h, float ahead)
{
    const float STEP = 8.0f;                      /* units between checks */
    const float FAR = 100.0f;                     /* room beyond this isn't measured */
    float margin = s->c->beam * 0.5f + 8.0f;
    float lim = MAP_HALF - 60.0f;
    float v = fmaxf(ship_speed_ups(s), 2.0f);
    float turn = STEP / (s->c->turn_radius * s->k_turn);        /* heading change per step at full rudder */
    float x = s->x, z = s->z, room = FAR;
    float hl = s->c->length * 0.5f;
    /* the heading turns by a fixed step until it reaches h: rotate the
     * heading vector rather than calling sin/cos at every step */
    float left = wrap_angle(h - s->h);
    int turning = fabsf(left) > 1e-4f ? (int)(fabsf(left) / turn) + 1 : 0;
    float cr = cosf(turn), sr = sinf(left > 0.0f ? turn : -turn);
    float fx = sinf(s->h), fz = cosf(s->h);
    for (float dist = STEP; dist <= ahead; dist += STEP) {
        if (turning > 0) {
            float nfx = fx * cr + fz * sr, nfz = fz * cr - fx * sr;
            fx = nfx; fz = nfz;
            if (--turning == 0) { fx = sinf(h); fz = cosf(h); }
        }
        x += fx * STEP; z += fz * STEP;
        float bx = x + fx * hl, bz = z + fz * hl;  /* the bow leads */
        for (int k = 0; k < n_near; k++) {
            const island_t *is = &ISLANDS[near_isl[k]];
            float dx = bx - is->x, dz = bz - is->z, reach = is->r + margin + room;
            if (dx * dx + dz * dz >= reach * reach) continue;
            float gap = sqrtf(dx * dx + dz * dz) - is->r - margin;
            if (gap < room) room = gap;
        }
        float edge = fminf(lim - fabsf(bx), lim - fabsf(bz));
        if (edge < room) room = edge;
        /* other ships where they will be when we get there */
        float t = dist / v;
        for (int i = 0; i < n_oth; i++) {
            float dx = x - (o_x[i] + o_vx[i] * t), dz = z - (o_z[i] + o_vz[i] * t), reach = o_need[i] + room;
            if (dx * dx + dz * dz >= reach * reach) continue;
            float gap = sqrtf(dx * dx + dz * dz) - o_need[i];
            if (gap < room) room = gap;
        }
        if (room < 0.0f) return room;
    }
    return room;
}

/* The heading nearest `want` that is clear (keeping the last choice while
 * it is clear and not far off, so the ship doesn't hunt between two); if
 * none is clear, the one with the most room. */
static float clear_course(const ship_t *s, float want)
{
    float ahead = clampf(ship_speed_ups(s) * 20.0f, s->c->length * 2.0f + 40.0f, 180.0f);
    n_near = 0;
    for (int i = 0; i < NUM_ISLANDS; i++) {
        float dx = ISLANDS[i].x - s->x, dz = ISLANDS[i].z - s->z, r = ahead + ISLANDS[i].r + 40.0f;
        if (dx * dx + dz * dz < r * r) near_isl[n_near++] = i;
    }
    n_oth = 0;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *o = &ships[i];
        if (o == s || (o->sinking && o->sink_t > 4.0f)) continue;
        if (ship_submerged(o) || ship_submerged(s)) continue;     /* one passes under the other */
        float ov = ship_speed_ups(o);
        o_x[n_oth] = o->x; o_z[n_oth] = o->z;
        o_vx[n_oth] = sinf(o->h) * ov; o_vz[n_oth] = cosf(o->h) * ov;
        o_need[n_oth] = (s->c->length + o->c->length) * 0.5f + 10.0f;
        n_oth++;
    }
    float prev = s->brain.course;
    if (fabsf(wrap_angle(prev - want)) < DEG2RAD(50.0f) && fabsf(wrap_angle(prev - want)) > DEG2RAD(1.0f)
        && clearance(s, prev, ahead) > 0.0f) {
        /* the last choice is still clear: edge it back toward want if that is clear too */
        float step = clampf(wrap_angle(want - prev), -DEG2RAD(15.0f), DEG2RAD(15.0f));
        float nh = wrap_angle(prev + step);
        return clearance(s, nh, ahead) > 0.0f ? nh : prev;
    }
    float best = want, broom = -1e30f;
    for (int k = 0; k <= 16; k++) {
        /* want, then alternately either side in 15 degree steps */
        float off = (k + 1) / 2 * DEG2RAD(15.0f) * ((k & 1) ? 1.0f : -1.0f);
        float h = wrap_angle(want + off);
        float room = clearance(s, h, ahead);
        if (room > 0.0f) return h;
        if (room > broom) { broom = room; best = h; }
    }
    return best;
}

/* Steer away from friendly ships that are too close (a column needs room). */
static float spread_out(const ship_t *s, float want)
{
    float vx = sinf(want), vz = cosf(want);
    for (int i = 0; i < num_ships; i++) {
        const ship_t *o = &ships[i];
        if (o == s || o->team != s->team || !ship_alive(o)) continue;
        float dx = s->x - o->x, dz = s->z - o->z, d = sqrtf(dx * dx + dz * dz);
        float keep = 60.0f + (s->c->length + o->c->length);
        if (d < keep && d > 0.1f) {
            float w = (keep - d) / keep * 1.5f;
            vx += dx / d * w; vz += dz / d * w;
        }
    }
    return atan2f(vx, vz);
}

/* ---------------------------------------------------------------- gunnery */

/* Are enemy heavy shells about to fall close to s? (They would be seen
 * coming: the splashes of the salvo before, or the guns' flashes.) */
static bool shells_falling_close(const ship_t *s)
{
    for (int i = 0; i < MAX_SHELLS; i++) {
        const shell_t *sh = &shells[i];
        if (!sh->active || !sh->big || ships[sh->owner].team == s->team || sh->vy > 0.0f) continue;
        float t = (sh->vy + sqrtf(sh->vy * sh->vy + 2.0f * GRAVITY * fmaxf(sh->y, 0.0f))) / GRAVITY;
        float lx = sh->x + sh->vx * t - s->x, lz = sh->z + sh->vz * t - s->z;
        if (lx * lx + lz * lz < 50.0f * 50.0f) return true;
    }
    return false;
}

static void new_error(ai_state_t *b)
{
    b->bias_r = (frand() < 0.5f ? -1.0f : 1.0f) * (0.5f + 0.5f * frand());
    b->bias_b = srand1();
}

/* Work out a firing solution for t, with the error of the current
 * solution: sets the guns' bearing (world) and elevation. Returns false if
 * t is out of range. */
static bool aim(ship_t *s, const ship_t *t)
{
    ai_state_t *b = &s->brain;
    float px, pz;
    float e = solve_lead(s, t, s->c->shell_speed, &px, &pz);
    float dx = px - s->x, dz = pz - s->z, d = sqrtf(dx * dx + dz * dz);
    float miss = 1.0f - b->sol;
    /* range error: up to 4% of the range unranged, 1% scatter ranged in */
    float k = ai_err[s->team];                          /* difficulty */
    float rd = d * (1.0f + 0.04f * miss * b->bias_r * k + 0.01f * b->jit * k);
    b->aim_yaw = atan2f(dx, dz) + 0.006f * miss * b->bias_b * k;
    if (e < 0.0f) return false;
    float el = elev_for_range(s->c->shell_speed, rd);
    if (el < 0.0f) el = DEG2RAD(45.0f);
    s->aim_elev = clampf(el, 0.0f, DEG2RAD(45.0f));
    return true;
}

/* Fire control: watch for anything that spoils the solution. */
static void track(ship_t *s, const ship_t *t, float dt)
{
    ai_state_t *b = &s->brain;
    int ti = (int)(t - ships);
    if (ti != b->last_target) {
        b->last_target = ti;
        b->sol = 0.0f;
        new_error(b);
    } else {
        float dh = fabsf(wrap_angle(t->h - b->t_h));
        float dv = fabsf(t->speed_kn - b->t_kn) / fmaxf(t->c->max_knots, 1.0f);
        float own = fabsf(wrap_angle(s->h - b->own_h));
        float before = b->sol;
        b->sol *= expf(-(dh * 1.2f + dv * 1.5f + own * 0.1f));   /* own turns: the fire-control table allows for them */
        if (before - b->sol > 0.2f) new_error(b);          /* a new problem to solve */
    }
    b->t_h = t->h; b->t_kn = t->speed_kn; b->own_h = s->h;
    (void)dt;
}

/* Main battery: ranging salvos (one gun per turret) until the solution is
 * good, then full broadsides. Each salvo improves the solution. */
static void gunnery(int si, float dt)
{
    ship_t *s = &ships[si];
    ai_state_t *b = &s->brain;
    const shipclass_t *c = s->c;
    int bearing = 0, ready = 0;
    for (int g = 0; g < c->nguns; g++) {
        int i = c->gun_tur[g];
        if (s->tur_state[i] != TUR_OK) continue;         /* out of action */
        if (fabsf(wrap_angle(s->aim_rel - c->tur[i].facing)) > 2.6f) continue;
        bearing++;
        if (s->tur[i].reload[c->gun_bar[g]] <= 0.0f && turret_on_target(s, i)) ready++;
    }
    if (bearing == 0 || ready == 0) { b->salvo_wait = 0.0f; return; }
    bool ranging = b->sol < 0.45f;
    int want = ranging ? (bearing + 1) / 2 : bearing;
    b->salvo_wait += dt;
    if (ready < want && b->salvo_wait < 2.0f) return;
    int n = ranging ? (ready < want ? ready : want) : ready;
    for (int k = 0; k < n; k++) fire_main(si);
    b->salvo_wait = 0.0f;
    /* spotting the fall of shot: each salvo halves the error, more or less */
    b->sol += (1.0f - b->sol) * (ranging ? 0.3f : 0.2f) / ai_err[s->team];
    b->jit = srand1();
}

/* ---------------------------------------------------------------- anti-submarine */

#define HUNT_KM        6.0f      /* contacts farther than this are left to others */
#define HUNT_KN       19.0f      /* hunting speed: below the 20 knots sonar is deaf at */
#define AVOID_UNITS  300.0f      /* ships without depth charges keep 3 km from a contact */
#define SEARCH_ERR   100.0f      /* a submarine's reported position is good to about 1 km */

static bool hunter(const ship_t *s) { return s->c->dc && s->c->sonar_km > 0.0f && s->dc_left > 0; }

/* The fastest telegraph setting that stays at or under kn knots. */
static uint8_t telegraph_for(const ship_t *s, float kn)
{
    float top = fmaxf(ship_top_knots(s) * s->speed_max, 1.0f);
    uint8_t best = 3;
    for (int k = 3; k < NUM_TELEGRAPH; k++) if (TELEGRAPH_FRAC[k] * top <= kn + 0.01f) best = (uint8_t)k;
    return best;
}

/* Is an enemy submarine still in the fight under water? Nearest one to s, or -1. */
static int submerged_enemy(const ship_t *s)
{
    int best = -1; float bd = 1e30f;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *o = &ships[i];
        if (o->team == s->team || !ship_alive(o) || !ship_submerged(o)) continue;
        float d = dist_to(s, o);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* The depth setting for this pattern: a periscope seen, the shallowest;
 * otherwise each pattern on a contact tries the next, starting from the
 * second deepest (a boat being hunted goes deep). */
static uint8_t dc_setting(const ship_t *s, const ship_t *u)
{
    int n = s->c->dc->nset;
    if (u->seen_t < 5.0f) return 0;
    return (uint8_t)((s->brain.dc_try + (n > 2 ? n - 2 : 0)) % n);
}

/* An escort's anti-submarine work, at each navigation check. Returns true
 * when hunting a contact or searching for a submarine, with the course to
 * steer and the speed to make. */
static bool hunt(int si, bool have_target, float *want_h)
{
    ship_t *s = &ships[si];
    ai_state_t *b = &s->brain;
    if (!hunter(s)) { b->hunt = 0; return false; }
    float cx, cz, vx, vz, age;
    int k = b->hunt - 1;
    if (k < 0 || !sonar_contact(s->team, k, &cx, &cz, &vx, &vz, &age)) {
        /* the nearest contact in reach that no nearer friend is hunting */
        int best = -1; float bd = HUNT_KM * 100.0f;
        for (int i = 0; i < num_ships; i++) {
            float x, z;
            if (!sonar_contact(s->team, i, &x, &z, NULL, NULL, NULL)) continue;
            float d = sqrtf((x - s->x) * (x - s->x) + (z - s->z) * (z - s->z));
            if (d > bd) continue;
            bool taken = false;
            for (int f = 0; f < num_ships && !taken; f++) {
                const ship_t *o = &ships[f];
                if (o == s || o->team != s->team || !ship_alive(o) || o->brain.hunt != i + 1) continue;
                taken = sqrtf((x - o->x) * (x - o->x) + (z - o->z) * (z - o->z)) < d;
            }
            if (!taken) { bd = d; best = i; }
        }
        if (best != k) { b->dc_try = 0; b->hunt_t = 0.0f; }
        k = best;
        b->hunt = k + 1;
        if (k >= 0) sonar_contact(s->team, k, &cx, &cz, &vx, &vz, &age);
    }
    if (k < 0) {
        /* no contact: with no one else to fight, search where a submarine
         * was last reported (as signals and sightings gave it) */
        int u = have_target ? -1 : submerged_enemy(s);
        if (u < 0) return false;
        b->srch_t -= THINK_S;
        if (b->srch_t <= 0.0f) {
            b->srch_t = 60.0f;
            b->srch_x = ships[u].x + srand1() * SEARCH_ERR;
            b->srch_z = ships[u].z + srand1() * SEARCH_ERR;
        }
        float dx = b->srch_x - s->x, dz = b->srch_z - s->z, d = sqrtf(dx * dx + dz * dz);
        if (d < 20.0f) b->srch_t = 0.0f;                         /* nothing here: ask again */
        *want_h = atan2f(dx, dz);
        b->want_tele = d < s->c->sonar_km * 120.0f ? telegraph_for(s, HUNT_KN) : 0;
        return true;
    }
    const ship_t *u = &ships[k];
    if (s->dc_queue == 0) s->dc_set = dc_setting(s, u);     /* not while the racks are still rolling */
    b->want_tele = telegraph_for(s, HUNT_KN);
    if (b->hunt_t > 0.0f) {                                       /* opening out after a pattern */
        b->hunt_t -= THINK_S;
        *want_h = s->h;
        return true;
    }
    /* where she will be when charges dropped on arrival reach her depth */
    float sink = s->c->dc->set_m[s->dc_set] / (s->c->dc->sink_mps * 4.0f);
    float v = fmaxf(ship_speed_ups(s), 2.0f);
    float dx = cx - s->x, dz = cz - s->z, d = sqrtf(dx * dx + dz * dz);
    float tgo = age + d / v + sink;
    float px = cx + vx * tgo, pz = cz + vz * tgo;
    *want_h = atan2f(px - s->x, pz - s->z);
    /* over the spot: the racks roll their charges from the stern one after
     * another, so start when the spot is half the string's length astern
     * of where the first will go */
    float fx = sinf(s->h), fz = cosf(s->h), hl = s->c->length * 0.5f;
    float ax = cx + vx * (age + sink) - (s->x - fx * hl), az = cz + vz * (age + sink) - (s->z - fz * hl);
    float along = ax * fx + az * fz, across = fabsf(ax * fz - az * fx);
    float half = (s->c->dc_per_rack > 1 ? (s->c->dc_per_rack - 1) * 0.75f : 0.0f) * v * 0.5f;
    if (along <= half && along > -half - 4.0f && across < 4.0f) {
        if (dc_pattern(si)) {
            b->dc_try++;
            b->hunt_t = 10.0f;                                    /* run on, then come round */
        }
    }
    return true;
}

/* Ships that can't fight a submarine keep clear of one: a contact within
 * AVOID_UNITS turns them away. Returns true with the course if so. */
static bool avoid_subs(const ship_t *s, float *want_h)
{
    float bd = AVOID_UNITS, bx = 0.0f, bz = 0.0f;
    bool any = false;
    for (int i = 0; i < num_ships; i++) {
        float x, z;
        if (!sonar_contact(s->team, i, &x, &z, NULL, NULL, NULL)) continue;
        float d = sqrtf((x - s->x) * (x - s->x) + (z - s->z) * (z - s->z));
        if (d < bd) { bd = d; bx = x; bz = z; any = true; }
    }
    if (!any) return false;
    float away = atan2f(s->x - bx, s->z - bz);
    /* turn away only as far as needed: keep her at least 100 degrees off the bow */
    float rel = wrap_angle(*want_h - away);
    if (fabsf(rel) > DEG2RAD(80.0f)) *want_h = wrap_angle(away + (rel > 0.0f ? 1.0f : -1.0f) * DEG2RAD(80.0f));
    return true;
}

/* ---------------------------------------------------------------- the submarine captain */

#define SUB_DIVE_UNITS  2500.0f   /* dives when an enemy is within 25 km (her masts in sight) */
#define SUB_SAFE_UNITS  1500.0f   /* surfaces to recharge with no one within 15 km */
#define SUB_THREAT_UNITS 250.0f   /* goes deep with an escort that has her within 2.5 km */

/* A submarine's target: the biggest prize she can reach, not another submarine if she can help it. */
static int sub_target(const ship_t *s)
{
    int best = -1; float bv = -1e30f;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (t->team == s->team || !ship_alive(t) || !ship_targetable(s->team, t)) continue;
        float v = t->c->hp / (1.0f + dist_to(s, t) / 1500.0f);
        if (is_sub(t)) v *= 0.2f;
        if (i == s->target) v *= 1.3f;
        if (s->brain.prio >> i & 1) v *= 6.0f;
        if (v > bv) { bv = v; best = i; }
    }
    return best;
}

static void sub_captain(int si, float dt)
{
    ship_t *s = &ships[si];
    ai_state_t *b = &s->brain;
    const shipclass_t *c = s->c;

    b->retarget -= dt;
    if (b->retarget <= 0.0f || !target_of(s) || !ship_targetable(s->team, target_of(s))) {
        s->target = sub_target(s);
        b->retarget = RETARGET_S + 0.1f * (si % 10);
        if (s->target >= 0) b->want_range = c->maxr > 0.0f ? c->maxr * 0.6f : 0.0f;
    }
    ship_t *t = target_of(s);

    b->think -= dt;
    if (b->think <= 0.0f) {
        b->think = THINK_S;
        /* the situation: the nearest enemy, the nearest escort that has her on its sonar, charges in the water */
        float dn = 1e9f, dthreat = 1e9f;
        const ship_t *threat = NULL;
        bool held = sonar_contact(1 - s->team, si, NULL, NULL, NULL, NULL, NULL);
        for (int i = 0; i < num_ships; i++) {
            const ship_t *o = &ships[i];
            if (o->team == s->team || !ship_alive(o) || ship_submerged(o)) continue;
            float d = dist_to(s, o);
            if (d < dn) dn = d;
            if (hunter(o) && d < dthreat) { dthreat = d; threat = o; }
        }
        bool charges = false;
        for (int i = 0; i < MAX_DCS; i++)
            if (dcs[i].active && ships[dcs[i].owner].team != s->team
                && (dcs[i].x - s->x) * (dcs[i].x - s->x) + (dcs[i].z - s->z) * (dcs[i].z - s->z) < 30.0f * 30.0f) charges = true;

        int cmd;
        if (b->deep_t > 0.0f) {
            b->deep_t -= THINK_S;
            cmd = DEPTH_DEEP;
            if (b->deep_t <= 0.0f && held && dthreat < SUB_THREAT_UNITS) b->deep_t = 20.0f;   /* still on top of her */
        } else if ((held && dthreat < SUB_THREAT_UNITS) || charges) {
            b->deep_t = 40.0f + 20.0f * frand();
            cmd = DEPTH_DEEP;
        } else if (dn > SUB_DIVE_UNITS || (s->battery < 0.5f && dn > SUB_SAFE_UNITS)) {
            cmd = DEPTH_SURFACE;
        } else {
            cmd = DEPTH_PERISCOPE;
        }
        if (s->battery <= 0.0f && dn > SUB_THREAT_UNITS) cmd = DEPTH_SURFACE;   /* flat: no choice */
        sub_order_depth(s, cmd);

        float want_h = s->h;
        b->want_tele = 0;
        if (s->depth_cmd == DEPTH_DEEP && threat) {
            /* deep: creep away from the escort, across her track; with a
             * place to make for (campaign), creep toward it, edging away
             * from the escort's side */
            float away = atan2f(s->x - threat->x, s->z - threat->z);
            want_h = away + DEG2RAD(50.0f) * (si & 1 ? 1.0f : -1.0f);
            if (b->ord == AO_GOTO) {
                float go = atan2f(b->ord_x - s->x, b->ord_z - s->z);
                want_h = go + clampf(wrap_angle(away - go), -DEG2RAD(35.0f), DEG2RAD(35.0f));
            }
            b->want_tele = telegraph_for(s, c->batt_kn * 1.5f);
        } else if (b->ord == AO_GOTO) {
            /* campaign: making for a place (her work done, slipping away) */
            want_h = atan2f(b->ord_x - s->x, b->ord_z - s->z);
        } else if (t) {
            /* work ahead of the target: steer for where she will be */
            float d = dist_to(s, t), myv = fmaxf(ship_top_knots(s) * KNOTS_TO_UPS, 0.5f);
            float lead = fminf(d / myv, 90.0f);
            float tv = ship_speed_ups(t);
            float px = t->x + sinf(t->h) * tv * lead, pz = t->z + cosf(t->h) * tv * lead;
            want_h = atan2f(px - s->x, pz - s->z);
            /* a ship stopped or at anchor: lie off on her beam, 600 m out,
             * past the torpedoes' arming run, not on top of her */
            if (tv < 0.5f && d < 90.0f) {
                float beam = t->h + (wrap_angle(atan2f(s->x - t->x, s->z - t->z) - t->h) >= 0.0f ? 1.0f : -1.0f) * PI_F * 0.5f;
                want_h = atan2f(t->x + sinf(beam) * 60.0f - s->x, t->z + cosf(beam) * 60.0f - s->z);
            }
            /* husband the battery when the target is still far */
            if (ship_submerged(s) && s->battery < 0.25f && d > 600.0f) b->want_tele = telegraph_for(s, c->batt_kn * 1.5f);
        } else {
            /* nothing on the surface to attack: make for where the enemy was last reported */
            int u = submerged_enemy(s);
            if (u >= 0) want_h = atan2f(ships[u].x - s->x, ships[u].z - s->z);
        }
        want_h = spread_out(s, want_h);
        b->course = clear_course(s, want_h);
    }

    if (b->backing > 0.0f) {
        b->backing -= dt;
        s->telegraph = 0;
        s->rudder = 0.0f;
    } else {
        if (fabsf(s->speed_kn) < 0.5f && s->telegraph > TELEGRAPH_STOP && ship_top_knots(s) > 0.0f) b->stuck += dt; else b->stuck = 0.0f;
        if (b->stuck > 2.0f) { b->backing = 6.0f; b->stuck = 0.0f; }
        s->rudder = clampf(-wrap_angle(b->course - s->h) * 2.5f, -1.0f, 1.0f);
        s->telegraph = b->want_tele ? b->want_tele : 6;
    }

    /* the deck gun, on the surface */
    if (t && !ship_submerged(s) && c->nguns > 0) {
        b->aim_t -= dt;
        if (b->aim_t <= 0.0f || (int)(t - ships) != b->last_target) {
            if ((int)(t - ships) != b->last_target) track(s, t, THINK_S);
            b->aim_ok = aim(s, t);
            b->aim_t = 0.1f;
        }
        s->aim_rel = wrap_angle(b->aim_yaw - s->h);
        if (b->aim_ok) gunnery(si, dt);
    }
    b->tt_t -= dt;
    if (b->tt_t <= 0.0f) { b->tt_t = 1.0f; torpedoes(si); }
}

/* ---------------------------------------------------------------- the carrier captain */

/* A carrier keeps out of gun range, 25 km or more from the nearest enemy,
 * stationed behind her own fleet; her air officer (air.c) runs the air
 * group. Her guns fire on anything that comes close. */
#define CV_STANDOFF  2500.0f
#define CV_BEHIND    800.0f

static void carrier_captain(int si, float dt)
{
    ship_t *s = &ships[si];
    ai_state_t *b = &s->brain;
    air_ai(si, dt);
    b->think -= dt;
    if (b->think <= 0.0f) {
        b->think = THINK_S;
        int ni = nearest_enemy(s, s->x, s->z);
        float fx = 0.0f, fz = 0.0f, ex = 0.0f, ez = 0.0f;
        int nf = 0, ne = 0;
        for (int i = 0; i < num_ships; i++) {
            const ship_t *o = &ships[i];
            if (o->sinking || i == si) continue;
            if (o->team == s->team) { fx += o->x; fz += o->z; nf++; }
            else if (ship_targetable(s->team, o)) { ex += o->x; ez += o->z; ne++; }
        }
        float want_h = s->h;
        b->want_tele = 0;
        float ed = 1e30f;
        if (ni >= 0) ed = dist_to(s, &ships[ni]);
        if (b->ord == AO_GOTO) {
            /* campaign: running for a place; she turns away only from an enemy close ahead */
            want_h = atan2f(b->ord_x - s->x, b->ord_z - s->z);
            if (ni >= 0 && ed < CV_STANDOFF * 0.6f) {
                float away = atan2f(s->x - ships[ni].x, s->z - ships[ni].z);
                if (fabsf(wrap_angle(away - want_h)) > DEG2RAD(90.0f)) want_h = away;
            }
        } else if (b->ord == AO_HOLD) {
            b->want_tele = TELEGRAPH_STOP;
        } else if (ni >= 0 && ed < CV_STANDOFF) {
            want_h = atan2f(s->x - ships[ni].x, s->z - ships[ni].z);       /* away */
        } else if (nf) {
            fx /= nf; fz /= nf;
            /* station: behind the fleet, on the side away from the enemy */
            float dx = 0.0f, dz = s->team ? -1.0f : 1.0f;
            if (ne) {
                ex /= ne; ez /= ne;
                float l = sqrtf((ex - fx) * (ex - fx) + (ez - fz) * (ez - fz));
                if (l > 1.0f) { dx = (ex - fx) / l; dz = (ez - fz) / l; }
            }
            float px = fx - dx * CV_BEHIND, pz = fz - dz * CV_BEHIND;
            float sx = px - s->x, sz = pz - s->z, sd = sqrtf(sx * sx + sz * sz);
            if (sd > 200.0f) want_h = atan2f(sx, sz);
            else { want_h = atan2f(dx, dz); b->want_tele = 4; }               /* on station: half speed */
        } else if (ni >= 0) {
            /* alone: hold off at about the stand-off distance, toward the middle of the sea */
            if (ed < CV_STANDOFF * 1.5f) want_h = atan2f(s->x - ships[ni].x, s->z - ships[ni].z);
            else { want_h = atan2f(-s->x, -s->z); b->want_tele = 4; }
        }
        /* not into a corner: turn in from the edge of the sea */
        float edge = MAP_HALF - 500.0f;
        if (fabsf(s->x) > edge || fabsf(s->z) > edge) {
            float in = atan2f(-s->x, -s->z);
            if (fabsf(wrap_angle(want_h - in)) > DEG2RAD(80.0f)) want_h = in + (wrap_angle(want_h - in) > 0.0f ? DEG2RAD(80.0f) : -DEG2RAD(80.0f));
        }
        avoid_subs(s, &want_h);
        {
            float comb, eta;
            if (!NO_EVADE && torp_threat(s, &comb, &eta) && eta < 60.0f) { b->evade_t = eta + 5.0f; b->evade_h = comb; }
            if (b->evade_t > 0.0f) { b->evade_t -= THINK_S; want_h = b->evade_h; }
        }
        want_h = spread_out(s, want_h);
        b->course = clear_course(s, want_h);
    }
    if (b->backing > 0.0f) {
        b->backing -= dt;
        s->telegraph = 0;
        s->rudder = 0.0f;
    } else {
        if (fabsf(s->speed_kn) < 1.0f && s->telegraph > TELEGRAPH_STOP) b->stuck += dt; else b->stuck = 0.0f;
        if (b->stuck > 2.0f) { b->backing = 6.0f; b->stuck = 0.0f; }
        s->rudder = clampf(-wrap_angle(b->course - s->h) * 2.5f, -1.0f, 1.0f);
        s->telegraph = b->want_tele ? b->want_tele : 6;
    }
    b->sec_t -= dt;
    if (b->sec_t <= 0.0f && s->c->nsec > 0) {
        b->sec_t = 0.25f;
        int ni = nearest_enemy(s, s->x, s->z);
        if (ni >= 0 && secondary_in_range(s, &ships[ni])) fire_secondary(si);
    }
}

/* ---------------------------------------------------------------- campaign orders */

/* A ship under campaign orders (campaign.c) bends the course the captain
 * chose: one making for a place steers for it, weaving under fire but not
 * turning to fight; an escort fights what comes near the ship she screens
 * and otherwise keeps station on her. */
static void orders(ship_t *s, const ship_t *t, float *want_h)
{
    ai_state_t *b = &s->brain;
    if (b->ord == AO_FIGHT && s->c->merchant && t) {
        /* a merchantman never closes: she turns her stern to the enemy */
        *want_h = atan2f(s->x - t->x, s->z - t->z);
        b->want_tele = 0;
        return;
    }
    if (b->ord == AO_GOTO) {
        float dx = b->ord_x - s->x, dz = b->ord_z - s->z;
        *want_h = atan2f(dx, dz) + b->weave * 0.6f;
        b->want_tele = dx * dx + dz * dz < 150.0f * 150.0f ? 4 : 0;    /* there: half speed */
    } else if (b->ord == AO_ESCORT && b->guard >= 0 && b->guard < num_ships && !ships[b->guard].sinking) {
        const ship_t *g = &ships[b->guard];
        float gd = dist_to(s, g);
        bool near_threat = t && (dist_to(g, t) < s->c->maxr * 0.8f || dist_to(s, t) < s->c->maxr * 0.6f);
        if (gd > 1200.0f || !near_threat) {
            /* station: 1 km on her beam, the side we are on */
            float side = wrap_angle(atan2f(s->x - g->x, s->z - g->z) - g->h) >= 0.0f ? 1.0f : -1.0f;
            float px = g->x + sinf(g->h + side * DEG2RAD(60.0f)) * 100.0f, pz = g->z + cosf(g->h + side * DEG2RAD(60.0f)) * 100.0f;
            float dx = px - s->x, dz = pz - s->z;
            if (dx * dx + dz * dz > 60.0f * 60.0f) { *want_h = atan2f(dx, dz); b->want_tele = 0; }
            else { *want_h = g->h; b->want_tele = (uint8_t)(g->telegraph ? g->telegraph : TELEGRAPH_STOP); }
        }
    }
}

/* ---------------------------------------------------------------- the captain */

void ai_update(int si, float dt)
{
    ship_t *s = &ships[si];
    ai_state_t *b = &s->brain;
    if (s->sinking) return;
    if (is_sub(s)) { sub_captain(si, dt); return; }
    if (s->c->type == TYPE_CV) { carrier_captain(si, dt); return; }

    /* target */
    b->retarget -= dt;
    if (b->retarget <= 0.0f || !target_of(s) || !ship_targetable(s->team, target_of(s))) {
        int nt = pick_target(s);
        s->target = nt;
        b->retarget = RETARGET_S + 0.1f * (si % 10);     /* staggered between ships */
        if (nt >= 0) {
            b->want_range = best_range(s, &ships[nt]);
            /* torpedoes loaded and a bigger ship to use them on: close to
             * about two thirds of the middle setting's range */
            const shipclass_t *c = s->c;
            if (c->torp && torp_loaded(s) > 0 && ships[nt].c->hp > c->hp * 2.0f) {
                int mid = c->torp->nset > 1 ? 1 : 0;
                b->want_range = fminf(b->want_range, torp_range(c, mid) * 0.65f);
            }
        }
    }
    ship_t *t = target_of(s);

    /* navigation, every THINK_S (ships staggered so they don't all think at once) */
    b->think -= dt;
    if (b->think <= 0.0f) {
        b->think = THINK_S;
        if (t) track(s, t, THINK_S);
        b->under_fire = shells_falling_close(s) ? 0.0f : b->under_fire + THINK_S;

        float want_h;
        if (t) {
            float d = dist_to(s, t);
            float bearing = atan2f(t->x - s->x, t->z - s->z);
            /* angle off the bow to hold the target at: 90 at the chosen
             * range, turning in when too far and away when too close; at
             * least 40 degrees so the after turrets still bear */
            float err = (d - b->want_range) / fmaxf(b->want_range, 1.0f);
            float aob = DEG2RAD(90.0f) - clampf(err * 2.5f, -1.0f, 1.0f) * DEG2RAD(50.0f);
            /* far outside the range we want: point in harder, giving up the
             * after turrets, or a ship running away at nearly our speed is
             * never caught */
            if (err > 0.6f) aob = DEG2RAD(25.0f);
            if (d > s->c->maxr * 1.05f) aob = DEG2RAD(15.0f);           /* out of range: close in */
            /* campaign: the ship her side is after is running for a place:
             * chase her down, bows on, rather than hold the range */
            if ((b->prio >> (int)(t - ships) & 1) && t->ai && t->brain.ord == AO_GOTO && err > -0.3f)
                aob = fminf(aob, DEG2RAD(30.0f));
            /* keep the target on the side it is on now, unless the turn is short the other way */
            float rel = wrap_angle(bearing - s->h);                       /* + = target to port */
            if (b->side == 0) b->side = rel >= 0.0f ? 1 : -1;
            float h1 = bearing - aob * b->side, h2 = bearing + aob * b->side;
            if (fabsf(wrap_angle(h2 - s->h)) + DEG2RAD(40.0f) < fabsf(wrap_angle(h1 - s->h))) b->side = -b->side;
            want_h = bearing - aob * b->side;
            /* zigzag when shells are falling close: legs of 8 to 16 s */
            b->weave_t -= THINK_S;
            if (b->under_fire < 20.0f) {
                if (b->weave_t <= 0.0f || (b->under_fire == 0.0f && b->weave_t > 4.0f && frand() < 0.15f)) {
                    b->weave = (b->weave > 0.0f ? -1.0f : 1.0f) * DEG2RAD(10.0f + 12.0f * frand());
                    b->weave_t = 8.0f + 8.0f * frand();
                }
            } else if (b->weave_t <= 0.0f) {
                b->weave = 0.0f;
            }
            want_h += b->weave;
        } else {
            /* no enemy in sight (only submarines left, under water): keep
             * to the middle of the sea area rather than steam off */
            float dc = sqrtf(s->x * s->x + s->z * s->z);
            want_h = dc > 500.0f ? atan2f(-s->x, -s->z) : s->h + DEG2RAD(30.0f);
            /* at night: search toward the enemy her side knows is out there */
            if (g_night) {
                float best = 1e30f;
                for (int j = 0; j < num_ships; j++) {
                    const ship_t *o = &ships[j];
                    if (o->team == s->team || !ship_alive(o) || ship_submerged(o)) continue;
                    float d2 = (o->x - s->x) * (o->x - s->x) + (o->z - s->z) * (o->z - s->z);
                    if (d2 < best) { best = d2; want_h = atan2f(o->x - s->x, o->z - s->z); }
                }
            }
        }
        /* submarines: an escort hunts a contact (or searches, with no one
         * else to fight); a ship without depth charges keeps clear */
        b->want_tele = t ? 0 : 5;                          /* no enemy in sight: three-quarters speed */
        if (!hunt(si, t != NULL, &want_h)) avoid_subs(s, &want_h);
        /* a torpedo track seen coming: comb it until it has passed */
        {
            float comb, eta;
            if (!NO_EVADE && torp_threat(s, &comb, &eta) && eta < 60.0f) { b->evade_t = eta + 5.0f; b->evade_h = comb; }
            if (b->evade_t > 0.0f) { b->evade_t -= THINK_S; want_h = b->evade_h; }
        }
        orders(s, t, &want_h);
        want_h = spread_out(s, want_h);
        b->course = clear_course(s, want_h);
    }

    /* at anchor (campaign): no way on her; the guns still fight */
    if (b->ord == AO_HOLD) { s->telegraph = TELEGRAPH_STOP; s->rudder = 0.0f; b->backing = 0.0f; }
    else
    /* stuck against an island, a ship or the map edge: go astern a while */
    if (b->backing > 0.0f) {
        b->backing -= dt;
        s->telegraph = 0;
        s->rudder = 0.0f;
    } else {
        if (fabsf(s->speed_kn) < 1.0f && s->telegraph > TELEGRAPH_STOP) b->stuck += dt; else b->stuck = 0.0f;
        if (b->stuck > 2.0f) { b->backing = 6.0f; b->stuck = 0.0f; }
        s->rudder = clampf(-wrap_angle(b->course - s->h) * 2.5f, -1.0f, 1.0f);
        s->telegraph = b->want_tele ? b->want_tele : 6;
    }

    /* gunnery */
    if (t) {
        /* a new solution ten times a second (or at once for a new target);
         * between them the guns hold their bearing as the ship turns */
        b->aim_t -= dt;
        if (b->aim_t <= 0.0f || (int)(t - ships) != b->last_target) {
            b->aim_ok = aim(s, t);
            b->aim_t = 0.1f;
        }
        s->aim_rel = wrap_angle(b->aim_yaw - s->h);
        if (b->aim_ok) gunnery(si, dt);
    } else {
        s->aim_elev = DEG2RAD(20.0f);
    }
    b->tt_t -= dt;
    if (b->tt_t <= 0.0f) { b->tt_t = 1.0f; torpedoes(si); }
    /* secondaries fire themselves at the nearest enemy in reach, mount by
     * mount; checked four times a second (their reloads are a second or more) */
    b->sec_t -= dt;
    if (b->sec_t <= 0.0f && s->c->nsec > 0) {
        b->sec_t = 0.25f;
        int ni = nearest_enemy(s, s->x, s->z);
        if (ni >= 0 && secondary_in_range(s, &ships[ni])) fire_secondary(si);
    }
}
