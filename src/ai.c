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
 */
#include <math.h>
#include "ai.h"
#include "sim.h"
#include "torpedo.h"

#define THINK_S       0.5f       /* navigation check interval */
#define RETARGET_S    4.0f       /* target choice interval */
#ifndef NO_EVADE
#define NO_EVADE 0
#endif
#ifndef TT_STEADY
#define TT_STEADY     8.0f       /* seconds a target must have held her course */
#endif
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
    if (!c->torp || torp_loaded(s) == 0) return;
    int cand[2] = { s->target, nearest_enemy(s, s->x, s->z) };
    for (int k = 0; k < 2; k++) {
        if (cand[k] < 0 || (k == 1 && cand[1] == cand[0])) continue;
        const ship_t *t = &ships[cand[k]];
        if (t->sinking) continue;
        /* wait for her to hold a course, and to show her side: bows on she
         * is a narrow target and soon turns */
        if (t->steady_t < TT_STEADY) continue;
        float aob = fabsf(wrap_angle(atan2f(s->x - t->x, s->z - t->z) - t->h));
        if (aob < DEG2RAD(30.0f) || aob > DEG2RAD(150.0f)) continue;
        for (int set = 0; set < c->torp->nset; set++) {
            float v = torp_speed(c, set), yaw, dist;
            if (!torp_intercept(s, t, v, &yaw, &dist)) continue;
            if (dist > torp_range(c, set) * 0.85f || dist < TORP_ARM_RUN + 5.0f) continue;
            if (dist / v > TT_MAX_RUN) continue;                /* too long a run: she will have turned */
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
        if (t->team == s->team || !ship_alive(t)) continue;
        float d = dist_to(s, t);
        /* what we could do to her where we are, or at her best range */
        float v = firepower(s, t, fminf(d, s->c->maxr * 0.9f)) / t->c->hp;
        v *= 1.0f + 1.5f * (1.0f - t->hp / t->c->hp);         /* finish off the damaged */
        if (t->target == si) v *= 1.4f;                       /* the ship shooting at us */
        if (i == s->target) v *= 1.6f;                        /* keep the solution we have */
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
    float turn = STEP / s->c->turn_radius;        /* heading change per step at full rudder */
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
    float rd = d * (1.0f + 0.04f * miss * b->bias_r + 0.01f * b->jit);
    b->aim_yaw = atan2f(dx, dz) + 0.006f * miss * b->bias_b;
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
    b->sol += (1.0f - b->sol) * (ranging ? 0.3f : 0.2f);
    b->jit = srand1();
}

/* ---------------------------------------------------------------- the captain */

void ai_update(int si, float dt)
{
    ship_t *s = &ships[si];
    ai_state_t *b = &s->brain;
    if (s->sinking) return;

    /* target */
    b->retarget -= dt;
    if (b->retarget <= 0.0f || !target_of(s)) {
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
            want_h = s->h;
        }
        /* a torpedo track seen coming: comb it until it has passed */
        {
            float comb, eta;
            if (!NO_EVADE && torp_threat(s, &comb, &eta) && eta < 60.0f) { b->evade_t = eta + 5.0f; b->evade_h = comb; }
            if (b->evade_t > 0.0f) { b->evade_t -= THINK_S; want_h = b->evade_h; }
        }
        want_h = spread_out(s, want_h);
        b->course = clear_course(s, want_h);
    }

    /* stuck against an island, a ship or the map edge: go astern a while */
    if (b->backing > 0.0f) {
        b->backing -= dt;
        s->telegraph = 0;
        s->rudder = 0.0f;
    } else {
        if (fabsf(s->speed_kn) < 1.0f && s->telegraph > TELEGRAPH_STOP) b->stuck += dt; else b->stuck = 0.0f;
        if (b->stuck > 2.0f) { b->backing = 6.0f; b->stuck = 0.0f; }
        s->rudder = clampf(-wrap_angle(b->course - s->h) * 2.5f, -1.0f, 1.0f);
        s->telegraph = 6;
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
