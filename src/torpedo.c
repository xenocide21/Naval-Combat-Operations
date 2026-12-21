/*
 * Naval Combat Operations - torpedoes.
 *
 * Each ship carries her real torpedoes: the launchers where they were, the
 * speed settings and the range at each (NavWeaps), the warhead, and the
 * reloads she carried. A launch is a spread of every tube in one launcher,
 * fanned out to cover the target's likely turns, run straight on the bearing set; the warhead arms after
 * 250 m. Steam torpedoes leave a wake that can be seen from about 2.5 km;
 * the oxygen-fuelled Type 93 left almost none, so its tracks are seen at
 * under 1 km. Those two distances are game figures.
 */
#include <math.h>
#include <string.h>
#include "torpedo.h"
#include "sub.h"
#include "sim.h"
#include "damage.h"
#include "netplay.h"
#include "audio.h"

torp_t torps[MAX_TORPS];

#define SPOT_WAKE      25.0f      /* units: a steam torpedo's track seen */
#define SPOT_WAKELESS  8.0f       /* units: Type 93 */

void torp_reset(ship_t *s)
{
    const shipclass_t *c = s->c;
    for (int m = 0; m < MAX_TT_MOUNTS; m++) s->tt_n[m] = (c->torp && m < c->tt_mounts) ? c->tt[m].tubes : 0;
    s->tt_spare = (uint8_t)c->tt_spare;
    s->tt_reload_t = 0.0f;
    s->tt_set = 0;
    s->r_held = s->r_used = false;
    s->torp_warn_t = 0.0f;
}

float torp_speed(const shipclass_t *c, int k) { return c->torp ? c->torp->kn[k] * KNOTS_TO_UPS : 0.0f; }
float torp_range(const shipclass_t *c, int k) { return c->torp ? c->torp->range_m[k] * 0.1f : 0.0f; }

bool torp_mount_bears(const ttmount_t *m, float rel)
{
    float a = fabsf(rel);
    /* a submarine's fixed tubes: her torpedoes' gyros turned them up to 90
     * degrees onto the bearing after launch (a game figure for the arc) */
    if (m->fixed > 0) return a <= DEG2RAD(90.0f);
    if (m->fixed < 0) return a >= DEG2RAD(90.0f);
    if (a < DEG2RAD(30.0f) || a > DEG2RAD(150.0f)) return false;   /* not across the bow or stern */
    if (m->x == 0.0f) return true;                                  /* centreline: either beam */
    return (m->x > 0.0f) == (rel > 0.0f);                           /* beam launcher: its own side */
}

int torp_ready_mount(const ship_t *s, float rel)
{
    const shipclass_t *c = s->c;
    if (!c->torp) return -1;
    for (int m = 0; m < c->tt_mounts; m++)
        if (s->tt_n[m] > 0 && torp_mount_bears(&c->tt[m], rel)) return m;
    return -1;
}

int torp_loaded(const ship_t *s)
{
    int n = 0;
    for (int m = 0; m < s->c->tt_mounts && m < MAX_TT_MOUNTS; m++) n += s->tt_n[m];
    return n;
}

void torp_spawn(int owner, float x, float z, float h, float v, float left, float dmg, bool wakeless)
{
    for (int i = 0; i < MAX_TORPS; i++) {
        if (torps[i].active) continue;
        torps[i] = (torp_t){ .active = true, .owner = (uint8_t)owner, .wakeless = wakeless,
                             .x = x, .z = z, .h = h, .v = v, .run = 0.0f, .left = left, .dmg = dmg };
        if (net_role == NET_HOST) net_queue_torp(i);
        spawn_particle(P_SPLASH_SMALL, x, 0.0f, z);
        sfx_impact(IMPACT_SPLASH, x, z, false);
        return;
    }
}

int launch_torpedoes(int si, float yaw)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;
    if (s->sinking || !c->torp) return 0;
    if (s->depth > PERISCOPE_M + 2.0f) return 0;      /* too deep to see or to fire */
    float rel = wrap_angle(yaw - s->h);
    int m = torp_ready_mount(s, rel);
    if (m < 0) return 0;
    const ttmount_t *mt = &c->tt[m];
    /* the launcher's place in the world, and a start just clear of the hull */
    float cs = cosf(s->h), sn = sinf(s->h);
    float mx = s->x + mt->x * cs + mt->z * sn, mz = s->z - mt->x * sn + mt->z * cs;
    int set = s->tt_set < c->torp->nset ? s->tt_set : 0;
    float v = torp_speed(c, set), range = torp_range(c, set);
    int n = s->tt_n[m];
    /* the spread: fanned to cover where the target may have got to by the
     * time they arrive if she turns up to 20 degrees either way meanwhile
     * (her speed x the run x sin 20, each side), but no wider apart than
     * 0.8 of her length; 1 to 8 degrees between torpedoes, 1.5 with no target */
    float spread = TORP_SPREAD;
    const ship_t *t = target_of(s);
    if (t && n > 1) {
        float dx = t->x - s->x, dz = t->z - s->z, d = fmaxf(sqrtf(dx * dx + dz * dz), 1.0f);
        float width = fmaxf(2.0f * ship_speed_ups(t) * (d / v) * 0.34f, 0.8f * t->c->length * (n - 1));
        spread = clampf(width / (n - 1) / d, DEG2RAD(1.0f), DEG2RAD(8.0f));
    }
    for (int k = 0; k < n; k++) {
        float h = yaw + (k - (n - 1) * 0.5f) * spread + DEG2RAD(0.4f) * srand1();   /* gyro error */
        float off = c->beam * 0.5f + 0.3f;
        torp_spawn(si, mx + sinf(h) * off, mz + cosf(h) * off, h, v, range, c->torp->warhead_kg, c->torp->wakeless);
    }
    s->tt_n[m] = 0;
    s->st.torps += n;
    return n;
}

bool torp_intercept(const ship_t *s, const ship_t *t, float v, float *yaw, float *dist)
{
    float dx = t->x - s->x, dz = t->z - s->z;
    float ts = ship_speed_ups(t), vx = sinf(t->h) * ts, vz = cosf(t->h) * ts;
    float a = vx * vx + vz * vz - v * v, b = 2.0f * (dx * vx + dz * vz), cc = dx * dx + dz * dz;
    float tt;
    if (fabsf(a) < 1e-4f) {
        if (b >= 0.0f) return false;
        tt = -cc / b;
    } else {
        float disc = b * b - 4.0f * a * cc;
        if (disc < 0.0f) return false;
        float sq = sqrtf(disc), t1 = (-b - sq) / (2.0f * a), t2 = (-b + sq) / (2.0f * a);
        tt = t1 > 0.0f && (t1 < t2 || t2 <= 0.0f) ? t1 : t2;
        if (tt <= 0.0f) return false;
    }
    *yaw = atan2f(dx + vx * tt, dz + vz * tt);
    *dist = v * tt;
    return true;
}

bool torp_threat(const ship_t *s, float *comb_h, float *eta)
{
    int si = (int)(s - ships);
    float best = 1e9f;
    float sv = ship_speed_ups(s), wx = sinf(s->h) * sv, wz = cosf(s->h) * sv;
    for (int i = 0; i < MAX_TORPS; i++) {
        const torp_t *tp = &torps[i];
        if (!tp->active || tp->owner == si) continue;
        float rx = tp->x - s->x, rz = tp->z - s->z;
        float spot = tp->wakeless ? SPOT_WAKELESS : SPOT_WAKE;
        if (rx * rx + rz * rz > spot * spot) continue;
        float ux = sinf(tp->h) * tp->v - wx, uz = cosf(tp->h) * tp->v - wz;
        float uu = ux * ux + uz * uz;
        if (uu < 1e-4f) continue;
        float tc = -(rx * ux + rz * uz) / uu;                 /* time of closest approach */
        if (tc <= 0.0f || tc * tp->v > tp->left) continue;
        float mx = rx + ux * tc, mz = rz + uz * tc;
        float miss = s->c->length * 0.5f + 1.5f;
        if (mx * mx + mz * mz > miss * miss) continue;
        if (tc < best) {
            best = tc;
            /* comb the track: turn parallel to it, toward or away, whichever is the shorter turn */
            float toward = wrap_angle(tp->h + PI_F);
            *comb_h = fabsf(wrap_angle(toward - s->h)) < fabsf(wrap_angle(tp->h - s->h)) ? toward : tp->h;
        }
    }
    if (best > 1e8f) return false;
    *eta = best;
    return true;
}

static void torp_hit(int ti, torp_t *tp)
{
    ship_t *t = &ships[ti];
    spawn_particle(P_SPLASH_BIG, tp->x, 0.0f, tp->z);
    spawn_particle(P_EXPLOSION, tp->x, 0.4f, tp->z);
    sfx_impact(IMPACT_TORPEDO, tp->x, tp->z, true);
    if (!t->sinking) {
        int o = tp->owner;
        t->last_hit_by = o < num_ships ? o : -1;
        if (o < num_ships) { ships[o].hitmark = 4; ships[o].hitmark_t = 1.5f; }
        damage_event(ti, EV_TORP, 0);
        if (net_role != NET_CLIENT) {
            float lx, lz;
            ship_local(t, tp->x, tp->z, &lx, &lz);
            t->rumble_heavy = fmaxf(t->rumble_heavy, 0.8f);
            damage_torpedo(ti, o, tp->dmg, lz);
        }
    }
    tp->active = false;
}

void update_torpedoes(float dt)
{
    for (int i = 0; i < MAX_TORPS; i++) {
        torp_t *tp = &torps[i];
        if (!tp->active) continue;
        float step = tp->v * dt;
        tp->x += sinf(tp->h) * step;
        tp->z += cosf(tp->h) * step;
        tp->run += step;
        tp->left -= step;
        if (tp->left <= 0.0f || fabsf(tp->x) > MAP_HALF + 50.0f || fabsf(tp->z) > MAP_HALF + 50.0f) {
            tp->active = false;                   /* ran out: sinks at the end of its run */
            continue;
        }
        if (island_hit(tp->x, 0.0f, tp->z, NULL)) {
            spawn_particle(P_SPLASH_BIG, tp->x, 0.0f, tp->z);
            sfx_impact(IMPACT_DUST, tp->x, tp->z, true);
            tp->active = false;
            continue;
        }
        for (int t = 0; t < num_ships; t++) {
            if (t == tp->owner) continue;
            ship_t *sh = &ships[t];
            float dx = sh->x - tp->x, dz = sh->z - tp->z, hl = sh->c->length * 0.5f + 0.5f;
            if (dx * dx + dz * dz > hl * hl) continue;
            if (!ship_contains(sh, tp->x, -0.3f, tp->z)) continue;
            if (tp->run < TORP_ARM_RUN) { tp->active = false; break; }   /* not yet armed: a dud */
            torp_hit(t, tp);
            break;
        }
    }
}

void torp_ship_update(ship_t *s, float dt)
{
    const shipclass_t *c = s->c;
    if (s->torp_warn_t > 0.0f) s->torp_warn_t -= dt;
    if (s->sinking) return;
    if (c->torp && net_role != NET_CLIENT) {
        /* reloads: the empty launchers are reloaded together */
        bool empty = false;
        for (int m = 0; m < c->tt_mounts; m++) if (s->tt_n[m] < c->tt[m].tubes) empty = true;
        if (s->tt_reload_t > 0.0f) {
            s->tt_reload_t -= dt;
            if (s->tt_reload_t <= 0.0f) {
                s->tt_reload_t = 0.0f;
                for (int m = 0; m < c->tt_mounts && s->tt_spare > 0; m++) {
                    int want = c->tt[m].tubes - s->tt_n[m];
                    int k = want < s->tt_spare ? want : s->tt_spare;
                    s->tt_n[m] += k; s->tt_spare -= k;
                }
            }
        } else if (empty && s->tt_spare > 0 && c->tt_reload_min > 0.0f) {
            s->tt_reload_t = c->tt_reload_min * 60.0f / 4.0f;      /* time runs 4x */
        }
    }
    /* a track seen coming: warn whoever commands her */
    if (s->player >= 0) {
        float comb, eta;
        if (torp_threat(s, &comb, &eta)) {
            if (s->torp_warn_t <= 0.0f) sfx_ui(UI_ALERT);
            s->torp_warn_t = 0.6f;
            /* the nearest threatening track's bearing, for the HUD */
            float bd = 1e9f;
            for (int i = 0; i < MAX_TORPS; i++) {
                const torp_t *tp = &torps[i];
                if (!tp->active || tp->owner == (int)(s - ships)) continue;
                float dx = tp->x - s->x, dz = tp->z - s->z, d = dx * dx + dz * dz;
                if (d < bd) { bd = d; s->torp_warn_rel = wrap_angle(atan2f(dx, dz) - s->h); }
            }
        }
    }
}
