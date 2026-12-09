/*
 * Naval Combat Operations - alpha 0.4
 * Nintendo 64, libdragon (preview branch, OpenGL).
 *
 * HMS King George V vs Bismarck on a 10 km sea with islands.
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

typedef struct { float x, z, r, h; } island_t;
static const island_t ISLANDS[] = {
    {    0.0f,    0.0f, 40.0f, 14.0f },
    { -180.0f,  120.0f, 30.0f, 10.0f },
    {  170.0f, -140.0f, 35.0f, 12.0f },
    { -260.0f, -230.0f, 25.0f,  9.0f },
    {  250.0f,  260.0f, 28.0f, 10.0f },
    {   70.0f,  190.0f, 18.0f,  7.0f },
    {  -95.0f, -150.0f, 20.0f,  8.0f },
};
#define NUM_ISLANDS (int)(sizeof(ISLANDS) / sizeof(ISLANDS[0]))

/* ---------------------------------------------------------------- state */

typedef struct {
    bool active;
    float x, y, z, vx, vy, vz;
    int owner;
    float dmg;
    bool big;
    bool will_hit;     /* predicted at launch to hit the enemy (player shells) */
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
static bool paused = false;
static bool two_player = false;
static int winner = -1;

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
            };
            return i;
        }
    }
    return -1;
}

/* Fly a copy of the shell forward against the target's current course and
 * speed. Used to decide whether bullet cam should follow it. */
static bool predict_hit(const shell_t *sh, const ship_t *target)
{
    shell_t s = *sh;
    ship_t t = *target;
    float tv = ship_speed_ups(&t);
    const float dt = 1.0f / 60.0f;
    for (int step = 0; step < 60 * 25; step++) {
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

/* ---------------------------------------------------------------- weapons */

static bool turret_on_target(const ship_t *s, int i)
{
    const turret_def_t *td = &s->c->tur[i];
    float want = wrap_angle(s->aim_rel - td->facing);
    if (fabsf(want) > 2.6f) return false;          /* blocked by own superstructure */
    if (fabsf(want - s->tur[i].rel) > 0.02f) return false;
    return fabsf(s->cur_elev - s->aim_elev) < 0.01f;
}

static void fire_main(int si)
{
    ship_t *s = &ships[si];
    ship_t *enemy = &ships[1 - si];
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
            int idx = spawn_shell(si, bx, ty + sinf(s->cur_elev) * c->barrel_len, bz,
                                  tyaw + srand1() * 0.006f,
                                  s->cur_elev + srand1() * 0.004f,
                                  c->shell_speed * (1.0f + srand1() * 0.008f),
                                  c->main_damage, true);
            if (idx >= 0) { if (first_new < 0) first_new = idx; last_new = idx; }
        }
        spawn_particle(P_FLASH, bx, ty + 0.5f, bz);
        s->tur[i].reload = c->main_reload;
        fired = true;
    }

    /* Bullet cam, killing shot only: predict which of this salvo's shells
     * will hit, add up damage from every one of our shells still in the air
     * that is going to hit, and follow this salvo only if that sinks her. */
    if (fired && !s->ai && first_new >= 0 && !enemy->sinking) {
        int follow = -1;
        for (int i = first_new; i <= last_new; i++) {
            if (shells[i].active && shells[i].owner == si) {
                shells[i].will_hit = predict_hit(&shells[i], enemy);
                if (shells[i].will_hit) follow = i;
            }
        }
        float pending = 0.0f;
        for (int i = 0; i < MAX_SHELLS; i++)
            if (shells[i].active && shells[i].owner == si && shells[i].will_hit) pending += shells[i].dmg;
        if (follow >= 0 && s->cam_shell < 0 && s->cam_hold <= 0.0f && enemy->hp - pending <= 0.0f) {
            s->cam_shell = follow;
            s->cam_hold = 0.0f;
        }
    }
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
    ship_t *t = &ships[1 - si];
    if (s->sec_reload > 0.0f || !secondary_in_range(s, t) || t->sinking) return;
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
        spawn_shell(si, s->x + ox + sinf(s->h) * along, 1.6f, s->z + oz + cosf(s->h) * along,
                    yaw + srand1() * 0.012f, e + srand1() * 0.006f, s->c->sec_speed, 1.0f, false);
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
    for (int i = 0; i < WAKE_POINTS; i++) s->wake_age[i] = 99.0f;
}

static void new_game(void)
{
    memset(shells, 0, sizeof(shells));
    memset(parts, 0, sizeof(parts));
    reset_ship(&ships[0], &CLASS_KGV, 0, 0.0f, -330.0f, 0.0f, false);
    reset_ship(&ships[1], &CLASS_BISMARCK, 1, 30.0f, 330.0f, PI_F, !two_player);
#ifdef AUTOTEST_KILLCAM
    ships[1].hp = 20.0f;   /* test build: Bismarck starts nearly sunk */
#endif
    winner = -1;
    paused = false;
    game_state = ST_PLAY;
}

/* ---------------------------------------------------------------- input / AI */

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
    float tvy = s->zoom <= 3 ? ay * 300.0f : ay * fmaxf(40.0f, s->aim_range * fov * 1.5f);
    float k = clampf(dt * 12.0f, 0.0f, 1.0f);          /* ease in and out */
    s->aim_vx += (tvx - s->aim_vx) * k;
    s->aim_vy += (tvy - s->aim_vy) * k;
    s->aim_rel = wrap_angle(s->aim_rel - s->aim_vx * dt);
    s->aim_range = clampf(s->aim_range + s->aim_vy * dt, 25.0f, maxr);
    s->aim_elev = elev_for_range(s->c->shell_speed, s->aim_range);

    /* Zoom: A in, B out */
    if (pr.a && s->zoom < ZOOM_LEVELS) { s->zoom++; cancel_bullet_cam(s); }
    if (pr.b && s->zoom > 1)           { s->zoom--; cancel_bullet_cam(s); }

    if (pr.z) fire_main(si);
    if (pr.r) fire_secondary(si);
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
    ship_t *e = &ships[1 - si];
    joypad_buttons_t pr = {0}, hd = {0};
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
    ship_t *t = &ships[1 - si];
    if (s->sinking) return;

    float dx = t->x - s->x, dz = t->z - s->z;
    float dist = sqrtf(dx * dx + dz * dz);
    float bearing = atan2f(dx, dz);

    /* Manoeuvre: close to ~380 units then run broadside. */
    float side = wrap_angle(s->h - bearing) >= 0.0f ? 1.0f : -1.0f;
    float desired;
    if (dist > 460.0f)      desired = bearing + 0.6f * side;
    else if (dist < 280.0f) desired = bearing + 2.3f * side;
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
    if (fabsf(s->x) > MAP_HALF - 90.0f || fabsf(s->z) > MAP_HALF - 90.0f)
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
static void predict_collision(ship_t *s, const ship_t *other)
{
    s->warn = false;
    float v = ship_speed_ups(s);
    if (s->sinking || fabsf(v) < 0.3f) return;
    float x = s->x, z = s->z, h = s->h;
    float yaw_rate = -s->rudder * v / s->c->turn_radius;
    ship_t o = *other;
    float ov = ship_speed_ups(other);
    float hl = s->c->length * 0.5f;
    const float STEP = 0.25f;
    for (float t = STEP; t <= 8.0f; t += STEP) {
        h += yaw_rate * STEP;
        x += sinf(h) * v * STEP;
        z += cosf(h) * v * STEP;
        o.x += sinf(o.h) * ov * STEP;
        o.z += cosf(o.h) * ov * STEP;
        for (int p = -1; p <= 1; p++) {
            float px = x + sinf(h) * p * hl * 0.95f, pz = z + cosf(h) * p * hl * 0.95f;
            for (int i = 0; i < NUM_ISLANDS; i++) {
                float dx = px - ISLANDS[i].x, dz = pz - ISLANDS[i].z;
                float r = ISLANDS[i].r + 2.0f;
                if (dx * dx + dz * dz < r * r) {
                    s->warn = true; s->warn_t = t;
                    s->warn_x = ISLANDS[i].x; s->warn_z = ISLANDS[i].z;
                    return;
                }
            }
            if (!(o.sinking && o.sink_t > 4.0f)) {
                float lx, lz;
                ship_local(&o, px, pz, &lx, &lz);
                if (fabsf(lz) < o.c->length * 0.5f + 1.0f && fabsf(lx) < o.c->beam * 0.5f + 2.5f) {
                    s->warn = true; s->warn_t = t;
                    s->warn_x = o.x; s->warn_z = o.z;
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
    {
        const ship_t *o = &ships[s == &ships[0] ? 1 : 0];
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
    for (int i = 0; i < MAX_SHIPS; i++) {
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
    for (int i = 0; i < MAX_SHIPS; i++) {
        ship_t *s = &ships[i];
        if (s->cam_shell < 0) continue;
        const shell_t *sh = &shells[s->cam_shell];
        if (!sh->active) continue;
        const ship_t *t = &ships[1 - i];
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
    const int SUB = 3;
    float sdt = dt / SUB;
    for (int i = 0; i < MAX_SHELLS; i++) {
        shell_t *sh = &shells[i];
        if (!sh->active) continue;
        for (int k = 0; k < SUB && sh->active; k++) {
            sh->vy -= GRAVITY * sdt;
            sh->x += sh->vx * sdt; sh->y += sh->vy * sdt; sh->z += sh->vz * sdt;

            for (int t = 0; t < MAX_SHIPS; t++) {
                if (t == sh->owner) continue;
                ship_t *target = &ships[t];
                if (ship_contains(target, sh->x, sh->y, sh->z)) {
                    if (!target->sinking) {
                        target->rumble_heavy = fmaxf(target->rumble_heavy, sh->big ? 0.45f : 0.2f);
                        target->hp -= sh->dmg;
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
            } else if (fabsf(sh->x) > 800.0f || fabsf(sh->z) > 800.0f) {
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

static void draw_sea(float fx, float fz)
{
    glDepthMask(GL_FALSE);
    /* libdragon's RSP vertex format is 16-bit fixed point (about +/-1024
     * units), so the sea is drawn relative to the snapped focus point with
     * every vertex kept well inside that range. Fog is per vertex, so the near
     * sea is small tiles; checker tiles also give a sense of motion. */
    const float T = 60.0f;
    const int N = 8;
    int cx = (int)floorf(fx / T), cz = (int)floorf(fz / T);
    glPushMatrix();
    glTranslatef(cx * T, 0.0f, cz * T);
    glBegin(GL_QUADS);
    for (int i = -N; i <= N; i++) {
        for (int j = -N; j <= N; j++) {
            if ((cx + i + cz + j) & 1) glColor3f(0.14f, 0.31f, 0.47f);
            else                        glColor3f(0.12f, 0.28f, 0.43f);
            float x0 = i * T, z0 = j * T;
            quad_y(x0, z0, x0 + T, z0 + T, 0.0f);
        }
    }
    /* Outer ring out to ~990 units, beyond the fog on the far side. */
    const float I0 = -N * T, I1 = (N + 1) * T, O0 = -990.0f, O1 = 990.0f;
    glColor3f(0.12f, 0.28f, 0.43f);
    for (int k = 0; k < 2; k++) {
        float a = k ? I1 : O0, b = k ? O1 : I0;
        for (float x = O0; x < O1; x += 220.0f) {          /* north/south strips */
            float x1 = fminf(x + 220.0f, O1);
            quad_y(x, a, x1, b, 0.0f);
        }
        for (float z = I0; z < I1; z += 220.0f) {          /* east/west strips */
            float z1 = fminf(z + 220.0f, I1);
            quad_y(a, z, b, z1, 0.0f);
        }
    }
    glEnd();
    glPopMatrix();

    /* wakes */
    glBegin(GL_QUADS);
    glColor3f(0.85f, 0.90f, 0.95f);
    for (int s = 0; s < MAX_SHIPS; s++) {
        for (int i = 0; i < WAKE_POINTS; i++) {
            float a = ships[s].wake_age[i];
            if (a > 7.0f) continue;
            float w = 0.8f + a * 0.6f;
            quad_y(ships[s].wake_x[i] - w, ships[s].wake_z[i] - w, ships[s].wake_x[i] + w, ships[s].wake_z[i] + w, 0.0f);
        }
    }
    glEnd();
    glDepthMask(GL_TRUE);
}

static void draw_islands(void)
{
    const int SEG = 10;
    for (int k = 0; k < NUM_ISLANDS; k++) {
        const island_t *is = &ISLANDS[k];
        float rr[3] = { is->r, is->r * 0.85f, is->r * 0.45f };
        float yy[3] = { -0.5f, 1.2f, is->h * 0.7f };
        glBegin(GL_QUADS);
        for (int ring = 0; ring < 2; ring++) {
            if (ring == 0) glColor3f(0.70f, 0.64f, 0.45f);
            else           glColor3f(0.28f, 0.45f, 0.22f);
            for (int i = 0; i < SEG; i++) {
                float a0 = TWO_PI_F * i / SEG, a1 = TWO_PI_F * (i + 1) / SEG;
                glVertex3f(is->x + sinf(a0) * rr[ring], yy[ring], is->z + cosf(a0) * rr[ring]);
                glVertex3f(is->x + sinf(a1) * rr[ring], yy[ring], is->z + cosf(a1) * rr[ring]);
                glVertex3f(is->x + sinf(a1) * rr[ring + 1], yy[ring + 1], is->z + cosf(a1) * rr[ring + 1]);
                glVertex3f(is->x + sinf(a0) * rr[ring + 1], yy[ring + 1], is->z + cosf(a0) * rr[ring + 1]);
            }
        }
        glEnd();
        glBegin(GL_TRIANGLES);
        glColor3f(0.22f, 0.36f, 0.18f);
        for (int i = 0; i < SEG; i++) {
            float a0 = TWO_PI_F * i / SEG, a1 = TWO_PI_F * (i + 1) / SEG;
            glVertex3f(is->x + sinf(a0) * rr[2], yy[2], is->z + cosf(a0) * rr[2]);
            glVertex3f(is->x + sinf(a1) * rr[2], yy[2], is->z + cosf(a1) * rr[2]);
            glVertex3f(is->x, is->h, is->z);
        }
        glEnd();
    }
}

static void draw_boundary(void)
{
    for (int i = -5; i <= 5; i++) {
        float p = i * 100.0f;
        cube(p, -MAP_HALF, 0.0f, 0.6f, 8.0f, 0.8f, 0.15f, 0.12f);
        cube(p,  MAP_HALF, 0.0f, 0.6f, 8.0f, 0.8f, 0.15f, 0.12f);
        cube(-MAP_HALF, p, 0.0f, 0.6f, 8.0f, 0.8f, 0.15f, 0.12f);
        cube( MAP_HALF, p, 0.0f, 0.6f, 8.0f, 0.8f, 0.15f, 0.12f);
    }
}

static void draw_effects(const float eye[3])
{
    for (int i = 0; i < MAX_SHELLS; i++) {
        if (!shells[i].active) continue;
        /* shells right next to the camera (bullet cam) would fill the screen */
        float ex = shells[i].x - eye[0], ey = shells[i].y - eye[1], ez = shells[i].z - eye[2];
        if (ex * ex + ey * ey + ez * ez < 14.0f * 14.0f) continue;
        float sz = shells[i].big ? 0.2f : 0.12f;
        cube(shells[i].x, shells[i].y - sz, shells[i].z, sz, sz * 2.0f, 1.0f, 0.85f, 0.4f);
    }
    for (int i = 0; i < MAX_PARTICLES; i++) {
        particle_t *p = &parts[i];
        if (!p->active) continue;
        float f = p->t / p->life;
        switch (p->type) {
        case P_SPLASH_BIG:
            cube(p->x, 0.0f, p->z, 1.3f, 12.0f * sinf(f * PI_F), 0.92f, 0.95f, 1.0f);
            break;
        case P_SPLASH_SMALL:
            cube(p->x, 0.0f, p->z, 0.5f, 4.0f * sinf(f * PI_F), 0.92f, 0.95f, 1.0f);
            break;
        case P_EXPLOSION: {
            float s = 0.8f + f * 1.6f;
            cube(p->x, p->y - s * 0.5f, p->z, s, s * 1.5f, 1.0f, 0.55f - f * 0.4f, 0.1f);
            break; }
        case P_FLASH:
            cube(p->x, p->y - 1.0f, p->z, 1.5f, 2.0f, 1.0f, 0.9f, 0.5f);
            break;
        case P_DUST:
            cube(p->x, p->y - 0.5f, p->z, 0.6f + f * 1.0f, 2.0f, 0.55f, 0.48f, 0.35f);
            break;
        }
    }
}

/* Enemy marker: a coloured triangle over each other ship, scaled with
 * distance so it stays readable across the map. Drawn without fog. */
/* A camera-facing bar: corners at (x0..x1, y0..y1) in the plane spanned by
 * the camera's right vector (rx, rz) and world up, around (cx, cy, cz). */
static void bb_quad(float cx, float cy, float cz, float rx, float rz, float x0, float x1, float y0, float y1)
{
    glVertex3f(cx + rx * x0, cy + y0, cz + rz * x0);
    glVertex3f(cx + rx * x1, cy + y0, cz + rz * x1);
    glVertex3f(cx + rx * x1, cy + y1, cz + rz * x1);
    glVertex3f(cx + rx * x0, cy + y1, cz + rz * x0);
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
        float cy = sz * 0.6f, t = sz * 0.12f, gap = sz * 0.3f;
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
    for (int i = 0; i < MAX_SHIPS; i++) {
        if (i == viewer || (ships[i].sinking && ships[i].sink_t > 4.0f)) continue;
        float dx = ships[i].x - eye[0], dz = ships[i].z - eye[2];
        float d = sqrtf(dx * dx + dz * dz);
        float s = fmaxf(1.5f, d * 0.018f);
        float yaw = atan2f(dx, dz);
        float rx = cosf(yaw) * s, rz = -sinf(yaw) * s;
        float y = 10.0f + s;
        if (ships[i].team == 0) glColor3f(0.3f, 0.6f, 1.0f);
        else                    glColor3f(1.0f, 0.3f, 0.25f);
        glVertex3f(ships[i].x - rx, y + s * 1.4f, ships[i].z - rz);
        glVertex3f(ships[i].x + rx, y + s * 1.4f, ships[i].z + rz);
        glVertex3f(ships[i].x, y, ships[i].z);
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
    float yaw = s->h + s->aim_rel;
    float dx = sinf(yaw), dz = cosf(yaw);

    if (s->cam_hold > 0.0f) {
        memcpy(v.eye, s->hold_eye, sizeof(v.eye));
        memcpy(v.at, s->hold_at, sizeof(v.at));
        v.fov = 45.0f; v.fog_start = 450.0f; v.fog_end = 1000.0f; v.bullet = true;
        return v;
    }
    if (s->cam_shell >= 0 && shells[s->cam_shell].active) {
        const shell_t *sh = &shells[s->cam_shell];
        float sp = sqrtf(sh->vx * sh->vx + sh->vy * sh->vy + sh->vz * sh->vz);
        float nx = sh->vx / sp, ny = sh->vy / sp, nz = sh->vz / sp;
        v.eye[0] = sh->x - nx * 6.0f; v.eye[1] = sh->y - ny * 6.0f + 1.5f; v.eye[2] = sh->z - nz * 6.0f;
        v.at[0] = sh->x + nx * 10.0f; v.at[1] = sh->y + ny * 10.0f; v.at[2] = sh->z + nz * 10.0f;
        v.fov = 50.0f; v.fog_start = 450.0f; v.fog_end = 1000.0f; v.bullet = true;
        return v;
    }
    if (s->zoom <= 3) {
        int k = s->zoom - 1;
        v.eye[0] = s->x - dx * TP_BACK[k]; v.eye[1] = TP_UP[k]; v.eye[2] = s->z - dz * TP_BACK[k];
        v.at[0] = s->x + dx * 40.0f;       v.at[1] = 2.0f;      v.at[2] = s->z + dz * 40.0f;
        v.fog_end = TP_FOGEND[k];
        v.fog_start = v.fog_end * 0.35f;
        v.zfar = 1500.0f;
        return v;
    }
    /* Scope: look from the bridge toward where the guns will land. */
    float D = fmaxf(range_for_elev(s->c->shell_speed, s->aim_elev), 40.0f);
    v.eye[0] = s->x + sinf(s->h) * 2.0f; v.eye[1] = 9.0f; v.eye[2] = s->z + cosf(s->h) * 2.0f;
    v.at[0] = s->x + dx * D;             v.at[1] = 0.0f; v.at[2] = s->z + dz * D;
    v.fov = SCOPE_FOV[s->zoom - 4];
    v.znear = 4.0f;
    v.fog_end = clampf(D + 300.0f, 650.0f, 1000.0f);  /* RSP fog limit ~1023 */
    v.fog_start = v.fog_end * 0.6f;
    v.zfar = v.fog_end + 20.0f;
    v.scope = true;
    return v;
}

static const GLfloat SKY[4] = { 0.67f, 0.75f, 0.83f, 1.0f };

static void render_world_view(int viewer, int vx, int vy, int vw, int vh, view_t *out)
{
    ship_t *s = &ships[viewer];
    view_t v = compute_view(s);
    *out = v;

    glViewport(vx, vy, vw, vh);
    glScissor(vx, vy, vw, vh);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(v.fov, (float)vw / (float)vh, v.znear, v.zfar);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(v.eye[0], v.eye[1], v.eye[2], v.at[0], v.at[1], v.at[2], 0.0f, 1.0f, 0.0f);

    glFogf(GL_FOG_START, v.fog_start);
    glFogf(GL_FOG_END, v.fog_end);
    glFogfv(GL_FOG_COLOR, SKY);

    float fx = v.scope ? v.at[0] : (v.bullet ? v.at[0] : s->x);
    float fz = v.scope ? v.at[2] : (v.bullet ? v.at[2] : s->z);
    draw_sea(fx, fz);
    draw_islands();
    draw_boundary();
    for (int i = 0; i < MAX_SHIPS; i++) {
        if (i == viewer && v.scope) continue;   /* don't look through our own mast */
        draw_ship(&ships[i]);
    }
    draw_effects(v.eye);
    draw_markers(viewer, v.eye);
    if (!v.bullet) draw_reticles(viewer, v.eye, v.scope);
}

/* ---------------------------------------------------------------- 2D overlay */

static void fill_rect(int x0, int y0, int x1, int y1)
{
    if (x1 > x0 && y1 > y0) rdpq_fill_rectangle(x0, y0, x1, y1);
}

/* Large round scope: black outside a circle filling most of the view. */
static void draw_scope_mask(int top, int w, int h)
{
    float cx = w * 0.5f, cy = h * 0.5f, R = h * 0.48f;
    rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
    for (int y = 0; y < h; y++) {
        float dy = y + 0.5f - cy;
        if (fabsf(dy) >= R) { fill_rect(0, top + y, w, top + y + 1); continue; }
        float half = sqrtf(R * R - dy * dy);
        fill_rect(0, top + y, (int)(cx - half), top + y + 1);
        fill_rect((int)(cx + half), top + y, w, top + y + 1);
    }
    /* crosshair with range ticks */
    rdpq_set_mode_fill(RGBA32(20, 20, 20, 255));
    int icx = (int)cx, icy = top + (int)cy, r = (int)R;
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
static void draw_collision_warning(const ship_t *s, int top, int w, int h, const view_t *v)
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
    float cx = w * 0.5f, cy = top + h * 0.5f;
    float px, py;
    if (v->scope) {
        float R = h * 0.48f + 14.0f;
        px = cx + dx * R; py = cy + dy * R;
    } else {
        px = cx + dx * (w * 0.5f - 18.0f); py = cy + dy * (h * 0.5f - 18.0f);
    }
    px = clampf(px, 12.0f, w - 12.0f);
    py = clampf(py, top + 12.0f, top + h - 12.0f);

    float tip[2]  = { px + dx * 10.0f, py + dy * 10.0f };
    float b1[2]   = { px - dx * 6.0f - dy * 8.0f, py - dy * 6.0f + dx * 8.0f };
    float b2[2]   = { px - dx * 6.0f + dy * 8.0f, py - dy * 6.0f - dx * 8.0f };
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    rdpq_set_prim_color(RGBA32(255, 40, 30, 255));
    rdpq_triangle(&TRIFMT_FILL, tip, b1, b2);
    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, w / 2 - 52, top + 52, "^02COLLISION %.1fs", s->warn_t);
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
    int ly = oy + 116;
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly,      "STICK AIM GUNS");
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly + 11, "Z     FIRE SALVO");
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly + 22, "R     SECONDARY");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly,      "C UP/DN ENGINE");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly + 11, "C LT/RT RUDDER");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly + 22, "A/B ZOOM IN/OUT");
}

static void draw_hud(int viewer, int top, int w, int h, const view_t *v)
{
    ship_t *s = &ships[viewer];
    ship_t *t = &ships[1 - viewer];
    const shipclass_t *c = s->c;

    if (v->scope) draw_scope_mask(top, w, h);
    rdpq_set_mode_standard();

    int hull_pct = (int)(100.0f * s->hp / c->hp + 0.5f);
    rdpq_text_printf(NULL, FONT_HUD, 14, top + 16, "%s  HULL %d%%", c->name, hull_pct);
    int rud = (int)(fabsf(s->rudder) * 35.0f + 0.5f);
    rdpq_text_printf(NULL, FONT_HUD, 14, top + 26, "%s %4.1fkn  RUD %2d%s",
                     TELEGRAPH_NAME[s->telegraph], s->speed_kn, rud,
                     rud == 0 ? "" : (s->rudder > 0.0f ? "S" : "P"));

    int brg = (int)(RAD2DEG(-s->aim_rel) + 360.5f) % 360;
    float rng_km = range_for_elev(c->shell_speed, s->aim_elev) * 0.01f;
    float tdx = t->x - s->x, tdz = t->z - s->z;
    float tgt_km = sqrtf(tdx * tdx + tdz * tdz) * 0.01f;
    rdpq_text_printf(NULL, FONT_HUD, 14, top + h - 22, "BRG %03d EL %4.1f RNG %3.1fkm TGT %3.1fkm",
                     brg, RAD2DEG(s->aim_elev), rng_km, tgt_km);

    /* Gun bars: one per main turret. Each empties when that turret fires and
     * refills over its reload. Green = loaded and on the reticle, yellow =
     * loaded but still training (or blocked), orange = reloading. A white
     * tick marks the turret that fires next. */
    const int BAR_W = 26, BAR_H = 6, CELL = 38, BX0 = 38;
    int by0 = top + h - 19;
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
    rdpq_text_printf(NULL, FONT_HUD, 14, top + h - 12, "Z%d", s->zoom);
    for (int i = 0; i < c->nturrets; i++)
        rdpq_text_printf(NULL, FONT_HUD, BX0 + i * CELL, top + h - 12, "%c", c->turret_letters[i]);
    int sx0 = BX0 + c->nturrets * CELL + 4;
    if (s->sec_reload > 0.0f)
        rdpq_text_printf(NULL, FONT_HUD, sx0, top + h - 12, "SEC %d", (int)(s->sec_reload + 0.99f));
    else
        rdpq_text_printf(NULL, FONT_HUD, sx0, top + h - 12, "SEC %s", secondary_in_range(s, t) ? "RDY" : "OOR");

    draw_collision_warning(s, top, w, h, v);
    rdpq_set_mode_standard();
    if (v->bullet)
        rdpq_text_printf(NULL, FONT_HUD, w / 2 - 40, top + 40, "^01BULLET CAM");
    if (s->sinking)
        rdpq_text_printf(NULL, FONT_HUD, w / 2 - 60, top + h / 2 + 24, "^02%s IS SINKING", c->short_name);
}

static void draw_center_text(void)
{
    if (game_state == ST_OVER) {
        const char *msg = winner == 0 ? "VICTORY: ROYAL NAVY"
                        : winner == 1 ? "VICTORY: KRIEGSMARINE" : "BOTH SHIPS LOST: DRAW";
        rdpq_text_printf(NULL, FONT_HUD, 160 - 80, 108, "^01%s", msg);
        rdpq_text_printf(NULL, FONT_HUD, 160 - 68, 124, "PRESS START TO RESTART");
    } else if (paused) {
        rdpq_set_mode_fill(RGBA32(10, 18, 32, 255));
        rdpq_fill_rectangle(0, 20, 320, 220);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 160 - 24, 40, "^01PAUSED");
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

    view_t v0, v1;
    if (two_player) {
        render_world_view(0, 0, 120, 320, 120, &v0);
        render_world_view(1, 0, 0, 320, 120, &v1);
    } else {
        render_world_view(0, 0, 0, 320, 240, &v0);
    }
    glDisable(GL_SCISSOR_TEST);
    gl_context_end();

    if (two_player) {
        draw_hud(0, 0, 320, 120, &v0);
        draw_hud(1, 120, 320, 120, &v1);
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(0, 119, 320, 121);
        rdpq_set_mode_standard();
    } else {
        draw_hud(0, 0, 320, 240, &v0);
    }
    draw_center_text();
    rdpq_detach_show();
}

static void render_title(void)
{
    surface_t *disp = display_get();
    rdpq_attach(disp, NULL);
    rdpq_set_mode_fill(RGBA32(12, 22, 40, 255));
    rdpq_fill_rectangle(0, 0, 320, 240);
    rdpq_set_mode_fill(RGBA32(30, 60, 95, 255));
    rdpq_fill_rectangle(0, 196, 320, 240);
    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, 68, 18, "^01NAVAL COMBAT OPERATIONS");
    rdpq_text_printf(NULL, FONT_HUD, 96, 30, "ALPHA 0.4  by Xenocide21");
    rdpq_text_printf(NULL, FONT_HUD, 40, 44, "HMS KING GEORGE V  vs  BISMARCK");
    draw_controls_panel(85, 52);
    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, 24, 212, two_player ? "2 PLAYERS (P2: START TO LEAVE)"
                                                         : "1 PLAYER VS AI (P2: START TO JOIN)");
    rdpq_text_printf(NULL, FONT_HUD, 96, 228, "^01P1: PRESS START");
    rdpq_detach_show();
}

/* ---------------------------------------------------------------- main */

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
    joypad_init();
    debugf("NCO: joypad ok\n");

    rdpq_font_t *font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);
    rdpq_font_style(font, 1, &(rdpq_fontstyle_t){ .color = RGBA32(255, 215, 80, 255) });
    rdpq_font_style(font, 2, &(rdpq_fontstyle_t){ .color = RGBA32(255, 90, 70, 255) });
    rdpq_text_register_font(FONT_HUD, font);
    debugf("NCO: font ok, entering loop\n");

    glFogi(GL_FOG_MODE, GL_LINEAR);

    srand((unsigned)get_ticks());
    uint64_t last = get_ticks_us();

    while (1) {
        uint64_t now = get_ticks_us();
        float dt = (float)(now - last) / 1000000.0f;
        last = now;
        dt = clampf(dt, 0.001f, 0.1f);

        if (game_state == ST_TITLE) {
            joypad_poll();
            /* Player 2 joins by pressing Start: some emulators report a
             * controller in every port, so "connected" alone isn't enough. */
            if (joypad_get_buttons_pressed(JOYPAD_PORT_2).start) two_player = !two_player;
            render_title();
            joypad_buttons_t pr = joypad_get_buttons_pressed(JOYPAD_PORT_1);
#ifdef AUTOTEST
            static int title_frames = 0;
            if (++title_frames > 90) pr.start = 1;
#endif
#ifdef AUTOTEST
            two_player = false;
#endif
            if (pr.start) {
                new_game();
            }
            continue;
        }

        joypad_poll();
        joypad_buttons_t p1 = joypad_get_buttons_pressed(JOYPAD_PORT_1);

        if (game_state == ST_OVER) {
            if (p1.start) game_state = ST_TITLE;
        } else {
            if (p1.start) paused = !paused;
            if (!paused) {
#ifdef AUTOTEST
                /* Hands-free demo: scripted controller input drives KGV. */
                {
                    static float demo_t = 0.0f;
                    demo_t += dt;
                    scripted_pad(0, demo_t, dt);
                }
#else
                player_input(0, JOYPAD_PORT_1, dt);
#endif
                if (two_player) player_input(1, JOYPAD_PORT_2, dt);
                else            ai_update(1, dt);
                for (int i = 0; i < MAX_SHIPS; i++) update_ship(&ships[i], dt);
                for (int i = 0; i < MAX_SHIPS; i++) predict_collision(&ships[i], &ships[1 - i]);
                update_rumble(&ships[0], JOYPAD_PORT_1, dt, true);
                if (two_player) update_rumble(&ships[1], JOYPAD_PORT_2, dt, true);
                update_shells(dt);
                update_bullet_cams();
                for (int i = 0; i < MAX_SHIPS; i++) {
                    if (ships[i].sinking && ships[i].sink_t > 8.0f && game_state == ST_PLAY) {
                        game_state = ST_OVER;
                        /* both going down counts as a draw */
                        winner = ships[1 - i].sinking ? 2 : 1 - i;
                    }
                }
            }
        }
        if (paused || game_state == ST_OVER) {
            /* motors off while paused or on the result screen */
            update_rumble(&ships[0], JOYPAD_PORT_1, dt, false);
            update_rumble(&ships[1], JOYPAD_PORT_2, dt, false);
        }
        if (game_state == ST_OVER) {
            /* keep the sea alive behind the result screen */
            for (int i = 0; i < MAX_SHIPS; i++) update_ship(&ships[i], dt);
            update_shells(dt);
        }
        render_game();
    }
}
