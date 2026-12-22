/*
 * Naval Combat Operations - simulation: ballistics, hits, gunnery, movement.
 */
#include <libdragon.h>
#include <math.h>
#include <string.h>
#include "sim.h"
#include "netplay.h"
#include "audio.h"
#include "damage.h"
#include "torpedo.h"
#include "sub.h"
#include "air.h"

/* ---------------------------------------------------------------- targets */

ship_t *target_of(ship_t *s)
{
    if (s->target < 0 || s->target >= num_ships) return NULL;
    ship_t *t = &ships[s->target];
    return ship_alive(t) ? t : NULL;
}

/* Nearest enemy that is still afloat, or -1. */
int nearest_enemy(const ship_t *s, float x, float z)
{
    int best = -1; float bd = 1e30f;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *o = &ships[i];
        if (o->team == s->team || !ship_alive(o) || !ship_targetable(s->team, o)) continue;
        float dx = o->x - x, dz = o->z - z, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* ---------------------------------------------------------------- ballistics */

/* Solve for where to aim at a moving target: returns elevation (or -1) and
 * writes the predicted impact point. */
float solve_lead(const ship_t *from, const ship_t *to, float v, float *px, float *pz)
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

void ship_local(const ship_t *s, float wx, float wz, float *lx, float *lz)
{
    float dx = wx - s->x, dz = wz - s->z;
    float c = cosf(s->h), sn = sinf(s->h);
    *lx = dx * c - dz * sn;
    *lz = dx * sn + dz * c;
}

/* Is a world point inside the ship: her hull up to the deck, the deckhouse
 * and bridge tower, the funnels or a main turret? The same shapes as her
 * model (ships.c), so a shell on a flat trajectory that would pass over the
 * deck misses, as it would have. */
bool ship_contains(const ship_t *s, float wx, float wy, float wz)
{
    if (s->sinking && s->sink_t > 4.0f) return false;
    if (ship_submerged(s)) return false;                  /* shells pass over a submerged boat */
    const shipclass_t *c = s->c;
    float top = c->deck_y + fmaxf(c->super_h + c->fd_h, 3.4f * c->k);
    if (wy > top || wy < -0.8f) return false;
    float qx = wx - s->x, qz = wz - s->z, hl = c->length * 0.5f;
    if (qx * qx + qz * qz > hl * hl) return false;      /* quick reject */
    float lx, lz;
    ship_local(s, wx, wz, &lx, &lz);
    if (lz < -hl || lz > hl) return false;
    float ax = fabsf(lx), hb = c->beam * 0.5f;
    if (wy < c->deck_y) {                                 /* the hull, narrowing to the bow */
        float taper = lz > hl * 0.4f ? (hl - lz) / (hl * 0.6f) : 1.0f;
        return ax <= hb * taper + 0.2f;
    }
    float k = c->k, h1 = 1.4f * k, up = wy - c->deck_y;
    if (c->type == TYPE_CV) {                             /* hangar and flight deck, and the island */
        if (lz >= c->fd_z0 && lz <= c->fd_z1 && ax <= hb && up < c->fd_h) return true;
        float ix = c->island_side * hb * 0.8f;
        return lz >= c->super_z0 && lz <= c->super_z1 && fabsf(lx - ix) <= hb * 0.16f + 0.1f && up < c->fd_h + c->super_h * 0.8f;
    }
    if (lz >= c->super_z0 && lz <= c->super_z1 && ax <= hb * 0.7f && up < h1) return true;            /* deckhouse */
    if (lz >= c->super_z1 - 1.8f * k && lz <= c->super_z1 - 0.3f * k && ax <= hb * 0.45f && up < c->super_h)
        return true;                                                                                       /* bridge tower */
    float fw = 0.55f * fmaxf(k, 0.6f), fd = 0.6f * fmaxf(k, 0.6f);
    for (int f = 0; f < c->funnels; f++)
        if (fabsf(lz - c->funnel_z[f]) <= fd && ax <= fw && up < 3.2f * k) return true;
    for (int i = 0; i < c->nturrets; i++) {
        const turret_def_t *td = &c->tur[i];
        if (fabsf(lz - td->z) <= td->d * 0.5f && ax <= td->w * 0.5f && up < td->y + 0.75f * fmaxf(k, 0.5f)) return true;
    }
    return false;
}

bool island_hit(float x, float y, float z, int *which)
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

void spawn_particle(int type, float x, float y, float z)
{
    static const float LIFE[] = { 2.6f, 1.4f, 1.6f, 0.25f, 1.2f, 1.2f };
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!parts[i].active) {
            parts[i] = (particle_t){ .active = true, .type = type, .x = x, .y = y, .z = z, .t = 0.0f, .life = LIFE[type] };
            return;
        }
    }
}

/* pen0: belt penetration at point blank (mm); maxr: the gun's maximum range */
static int spawn_shell(int owner, float x, float y, float z, float yaw, float elev, float v, float dmg, bool big,
                       float pen0, float maxr)
{
    ships[owner].flash_t = 20.0f;                /* at night her flashes give her away */
    for (int i = 0; i < MAX_SHELLS; i++) {
        if (!shells[i].active) {
            float ce = cosf(elev);
            shells[i] = (shell_t){
                .active = true, .x = x, .y = y, .z = z,
                .vx = v * ce * sinf(yaw), .vy = v * sinf(elev), .vz = v * ce * cosf(yaw),
                .owner = owner, .dmg = dmg, .big = big,
                .ox = x, .oz = z,
                .pen0 = pen0, .maxr = maxr,
            };
            if (net_role == NET_HOST) net_queue_shot(i);
            return i;
        }
    }
    return -1;
}

/* A bomb dropped by one of carrier `owner`'s planes (air.c): it falls and
 * strikes like a shell. */
int spawn_bomb(int owner, float x, float y, float z, float vx, float vy, float vz, float dmg)
{
    for (int i = 0; i < MAX_SHELLS; i++) {
        if (!shells[i].active) {
            shells[i] = (shell_t){ .active = true, .x = x, .y = y, .z = z, .vx = vx, .vy = vy, .vz = vz,
                                   .owner = owner, .dmg = dmg, .big = true, .bomb = true, .ox = x, .oz = z,
                                   .pen0 = 1000.0f, .maxr = 1000.0f, .heard = true };
            if (net_role == NET_HOST) net_queue_shot(i);
            return i;
        }
    }
    return -1;
}

/* Armour: penetration falls from its point-blank value to 60% at the gun's
 * maximum range. A shell that can't get through the target's belt still
 * wrecks superstructure and does a quarter of its damage. */
float armour_factor(const shell_t *sh, const ship_t *target)
{
    if (sh->bomb) return 1.0f;        /* a bomb comes down through the deck (deck armour isn't modelled) */
    float dx = sh->x - sh->ox, dz = sh->z - sh->oz;
    return pen_at(sh->pen0, sqrtf(dx * dx + dz * dz), sh->maxr) >= target->c->belt_mm ? 1.0f : 0.25f;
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

/* Targets: AI ships pick their own in ai.c, or else engage the nearest enemy. A player's target is the enemy
 * nearest to where their reticle lands, so aiming at a ship selects it. */
void choose_targets(void)
{
    for (int i = 0; i < num_ships; i++) {
        ship_t *s = &ships[i];
        if (s->player < 0) {
            /* computer ships choose their own (ai.c); this is the fallback */
            if (!(s->ai && target_of(s))) s->target = nearest_enemy(s, s->x, s->z);
            continue;
        }
        float yaw = s->h + s->aim_rel;
        float D = range_for_elev(s->c->shell_speed, s->aim_elev);
        s->target = nearest_enemy(s, s->x + sinf(yaw) * D, s->z + cosf(yaw) * D);
    }
}

/* ---------------------------------------------------------------- weapons */

bool turret_on_target(const ship_t *s, int i)
{
    if (s->tur_state[i] != TUR_OK) return false;     /* knocked out or wrecked */
    const turret_def_t *td = &s->c->tur[i];
    float want = wrap_angle(s->aim_rel - td->facing);
    if (fabsf(want) > 2.6f) return false;          /* blocked by own superstructure */
    if (fabsf(want - s->tur[i].rel) > 0.02f) return false;
    return fabsf(s->cur_elev - s->aim_elev) < 0.01f;
}

/* Bullet cam, killing shot only: predict which of a new salvo's shells
 * will hit, add up damage from every one of our shells still in the air
 * that is going to hit, and follow this salvo only if that sinks her. */
void consider_bullet_cam(int si, int first_new, int last_new)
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

/* The gun the next Z press fires: the next loaded gun in the rotation that is
 * on target; failing that the next loaded gun (its turret still training);
 * failing that the next in the rotation. */
int next_gun_to_fire(const ship_t *s)
{
    const shipclass_t *c = s->c;
    int loaded = -1;
    for (int k = 0; k < c->nguns; k++) {
        int g = (s->next_gun + k) % c->nguns;
        if (s->tur[c->gun_tur[g]].reload[c->gun_bar[g]] > 0.0f || s->tur_state[c->gun_tur[g]] != TUR_OK) continue;
        if (turret_on_target(s, c->gun_tur[g])) return g;
        if (loaded < 0) loaded = g;
    }
    return loaded >= 0 ? loaded : s->next_gun;
}

void fire_main(int si)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;

    if (s->depth > 1.0f) return;                 /* the deck gun's under water */
    /* One gun per press: the next loaded gun in the rotation whose turret is
     * trained on the reticle fires; the other guns keep their loads. */
    for (int k = 0; k < c->nguns; k++) {
        int g = (s->next_gun + k) % c->nguns;
        int i = c->gun_tur[g], b = c->gun_bar[g];
        if (s->tur[i].reload[b] > 0.0f || !turret_on_target(s, i)) continue;
        s->next_gun = (g + 1) % c->nguns;
        const turret_def_t *td = &c->tur[i];
        float tyaw = s->h + td->facing + s->tur[i].rel;
        float side = barrel_offset(td, b);              /* across the turret, +X = port */
        float tx = s->x + sinf(s->h) * td->z + cosf(tyaw) * side;
        float tz = s->z + cosf(s->h) * td->z - sinf(tyaw) * side;
        float ty = 1.1f + td->y + 0.4f;
        float bx = tx + sinf(tyaw) * c->barrel_len;
        float bz = tz + cosf(tyaw) * c->barrel_len;
        /* dispersion: drawn one at a time, so the order is fixed (the
         * order of evaluating function arguments is not) */
        float kd = s->k_disp * s->k_rf * c->fc;                   /* crew training and fire control */
        float d_yaw = srand1() * 0.006f * kd;
        float d_elev = srand1() * 0.004f * kd;
        float d_speed = srand1() * 0.008f * kd;
        int idx = spawn_shell(si, bx, ty + sinf(s->cur_elev) * c->barrel_len, bz,
                              tyaw + d_yaw, s->cur_elev + d_elev, c->shell_speed * (1.0f + d_speed),
                              c->main_damage * s->k_dmg, true, c->pen0 * s->k_pen, c->maxr);
        spawn_particle(P_FLASH, bx, ty + 0.5f, bz);
        sfx_gun(si, bx, bz, c->caliber_mm, true);
        s->tur[i].reload[b] = c->main_reload * s->k_reload * s->k_main_reload;
        s->st.shots++;
        if (idx >= 0 && s->player >= 0) consider_bullet_cam(si, idx, idx);
        return;
    }
}

/* Is the target inside the range of any of the ship's secondary guns? */
bool secondary_in_range(const ship_t *s, const ship_t *t)
{
    float dx = t->x - s->x, dz = t->z - s->z, d = sqrtf(dx * dx + dz * dz);
    const shipclass_t *c = s->c;
    for (int m = 0; m < c->nsec; m++)
        if (d < c->sec_gun[c->sec[m].gun].maxr * 0.95f) return true;
    return false;
}

/* Can secondary mount m bear on a target at bearing rel (relative to the
 * bow)? Side mounts fire to their own side, from about 10 degrees off the
 * bow to 10 degrees off the stern; centreline mounts train like turrets. */
static bool sec_bears(const secmount_t *m, float rel)
{
    if (m->arc > 0) return rel > 0.17f && rel < PI_F - 0.17f;           /* port */
    if (m->arc < 0) return rel < -0.17f && rel > -(PI_F - 0.17f);       /* starboard */
    return fabsf(wrap_angle(rel - m->facing)) < 2.6f;
}

/* Secondary battery (R): every loaded mount that bears on the nearest enemy
 * and has the range fires, each gun type aiming itself with lead. */
#ifdef SIMCHECK
uint32_t sim_sec_shots;   /* secondary rounds fired, for tools/simcheck.js */
#endif
void fire_secondary(int si)
{
    ship_t *s = &ships[si];
    const shipclass_t *c = s->c;
    if (c->nsec <= 0 || s->depth > 1.0f) return;
    int ti = nearest_enemy(s, s->x, s->z);
    if (ti < 0) return;
    ship_t *t = &ships[ti];
    float dx = t->x - s->x, dz = t->z - s->z, dist = sqrtf(dx * dx + dz * dz);
    /* aim once per gun type */
    float el[MAX_SEC_GUNS], yaw[MAX_SEC_GUNS];
    for (int g = 0; g < MAX_SEC_GUNS; g++) {
        el[g] = -1.0f; yaw[g] = 0.0f;
        if (c->sec_gun[g].maxr <= 0.0f || dist > c->sec_gun[g].maxr * 0.95f) continue;
        float px, pz;
        el[g] = solve_lead(s, t, c->sec_gun[g].speed, &px, &pz);
        yaw[g] = atan2f(px - s->x, pz - s->z);
    }
    float sh = sinf(s->h), ch = cosf(s->h), y = c->deck_y + 0.6f;
    /* Each mount's director has its own error: secondaries had simple fire
     * control, and spread wider the longer the range. Drawn per mount, so a
     * mount's shells fall together. Range errors become elevation errors
     * (d(range)/range = 2 d(elev) / tan(2 elev), about d(elev)/elev). */
    for (int m = 0; m < c->nsec; m++) {
        const secmount_t *mt = &c->sec[m];
        const secgun_t *g = &c->sec_gun[mt->gun];
        if (s->sec_reload[m] > 0.0f || el[mt->gun] < 0.0f) continue;
        if (!sec_bears(mt, wrap_angle(yaw[mt->gun] - s->h))) continue;
        float mx = s->x + ch * mt->x + sh * mt->z;      /* mount position, +x = port */
        float mz = s->z - sh * mt->x + ch * mt->z;
        float rerr = srand1() * (0.015f + 0.06f * dist / g->maxr);     /* share of the range */
        float m_elev = el[mt->gun] * (1.0f + rerr);
        float m_yaw = yaw[mt->gun] + srand1() * (0.004f + 0.006f * dist / g->maxr);
        for (int b = 0; b < mt->barrels; b++) {
            float d_yaw = srand1() * 0.012f * s->k_disp;
            float d_elev = srand1() * 0.006f * s->k_disp;
            spawn_shell(si, mx, y, mz, m_yaw + d_yaw, m_elev + d_elev, g->speed, g->damage, false,
                        g->pen0, g->maxr);
        }
        s->st.sec_shots += mt->barrels;
        s->sec_reload[m] = g->reload * s->k_reload * s->k_sec_reload;
        sfx_gun(si, mx, mz, g->caliber_mm, false);
#ifdef SIMCHECK
        sim_sec_shots += mt->barrels;
#endif
    }
}

/* ---------------------------------------------------------------- simulation */

/* Collision warning: run our ship forward up to 8 s on its current speed
 * and rudder (the other ship on its current course) and report the first
 * predicted contact with an island or the other ship. */
void predict_collision(ship_t *s)
{
    s->warn = false;
    float v = ship_speed_ups(s);
    if (s->sinking || fabsf(v) < 0.3f) return;
    const float STEP = 0.4f;
    /* own path: rotate the heading vector by a fixed step each iteration
     * instead of calling sin/cos inside the loop */
    float fx = sinf(s->h), fz = cosf(s->h);
    float dh = -s->rudder * v / (s->c->turn_radius * s->k_turn) * STEP;
    float cr = cosf(dh), sr = sinf(dh);
    float x = s->x, z = s->z;
    float hl = s->c->length * 0.5f * 0.95f;

    /* other ships: heading and velocity once */
    float osh[MAX_SHIPS], och[MAX_SHIPS], ovx[MAX_SHIPS], ovz[MAX_SHIPS];
    bool oact[MAX_SHIPS];
    for (int oi = 0; oi < num_ships; oi++) {
        const ship_t *o = &ships[oi];
        oact[oi] = o != s && !(o->sinking && o->sink_t > 4.0f) && !ship_submerged(o) && !ship_submerged(s);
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

void update_ship(ship_t *s, float dt)
{
    const shipclass_t *c = s->c;

    if (s->sinking) {
        s->sink_t += dt;
        s->speed_kn *= (1.0f - clampf(dt * 0.5f, 0.0f, 1.0f));
    } else {
        float target = ship_top_knots(s) * TELEGRAPH_FRAC[s->telegraph] * s->speed_max * (s->flood_t > 0.0f ? 0.9f : 1.0f);
        float acc = 1.3f * dt;
        if (s->speed_kn < target) s->speed_kn = fminf(s->speed_kn + acc, target);
        else                      s->speed_kn = fmaxf(s->speed_kn - acc * 1.4f, target);
    }

    damage_update(s, dt);
    torp_ship_update(s, dt);
    sub_update(s, dt);
    if (s->jam_t > 0.0f) s->rudder = s->jam_rudder;      /* steering gear jammed */
    float v = ship_speed_ups(s);
    float ox = s->x, oz = s->z;
    s->h = wrap_angle(s->h - s->rudder * v / (c->turn_radius * s->k_turn) * dt);
    if (fabsf(wrap_angle(s->h - s->steady_h)) > DEG2RAD(5.0f)) { s->steady_h = s->h; s->steady_t = 0.0f; }
    else s->steady_t += dt;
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
        if (o == s || ship_submerged(o) || ship_submerged(s)) continue;   /* she passes under */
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
        for (int b = 0; b < c->tur[i].barrels; b++)
            if (s->tur[i].reload[b] > 0.0f) s->tur[i].reload[b] -= dt;
        if (s->tur_state[i] != TUR_OK) continue;      /* out of action: doesn't train */
        float want = clampf(wrap_angle(s->aim_rel - c->tur[i].facing), -2.6f, 2.6f);
        float step = c->turret_rate * s->k_turret * dt;
        float d = want - s->tur[i].rel;
        s->tur[i].rel += clampf(d, -step, step);
    }
    float es = DEG2RAD(8.0f) * dt;
    s->cur_elev += clampf(s->aim_elev - s->cur_elev, -es, es);
    for (int m = 0; m < c->nsec; m++)
        if (s->sec_reload[m] > 0.0f) s->sec_reload[m] -= dt;

    /* Wake */
    for (int i = 0; i < WAKE_POINTS; i++) s->wake_age[i] += dt;
    s->wake_timer += dt;
    if (s->wake_timer > 0.35f && fabsf(v) > 0.6f && !s->sinking && !ship_submerged(s)) {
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
void update_bullet_cams(void)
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

void update_shells(float dt)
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
                    if (!target->sinking) {
                        hit_feedback(t, sh);
                        if (net_role != NET_CLIENT) {
                            target->rumble_heavy = fmaxf(target->rumble_heavy, sh->big ? 0.45f : 0.2f);
                            float lx, lz;
                            ship_local(target, sh->x, sh->z, &lx, &lz);
                            damage_hit(t, sh, lz);
                        }
                    }
                    spawn_particle(P_EXPLOSION, sh->x, sh->y, sh->z);
                    sfx_impact(IMPACT_HIT, sh->x, sh->z, sh->big);
                    sh->active = false;
                    shell_ended(i, true, sh->x, sh->y, sh->z, sh);
                    break;
                }
            }
            if (!sh->active) break;
            if (island_hit(sh->x, sh->y, sh->z, NULL)) {
                spawn_particle(P_DUST, sh->x, sh->y, sh->z);
                sfx_impact(IMPACT_DUST, sh->x, sh->z, sh->big);
                sh->active = false;
                shell_ended(i, false, sh->x, sh->y, sh->z, sh);
            } else if (sh->y < 0.0f) {
                spawn_particle(sh->big ? P_SPLASH_BIG : P_SPLASH_SMALL, sh->x, 0.0f, sh->z);
                sfx_impact(IMPACT_SPLASH, sh->x, sh->z, sh->big);
                sh->active = false;
                shell_ended(i, false, sh->x, 0.0f, sh->z, sh);
            } else if (fabsf(sh->x) > MAP_HALF + 500.0f || fabsf(sh->z) > MAP_HALF + 500.0f) {
                sh->active = false;
                shell_ended(i, false, sh->x, sh->y, sh->z, sh);
            }
        }
    }
    update_torpedoes(dt);
    update_depth_charges(dt);
    air_update(dt);
    sonar_update(dt);
    night_update(dt);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!parts[i].active) continue;
        parts[i].t += dt;
        if (parts[i].t >= parts[i].life) parts[i].active = false;
    }
}
