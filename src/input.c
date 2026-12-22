/*
 * Naval Combat Operations - controller input, the AUTOTEST demo player and
 * the Rumble Pak.
 */
#include <libdragon.h>
#include <math.h>
#include "input.h"
#include "render.h"
#include "sim.h"
#include "netplay.h"
#include "torpedo.h"
#include "sub.h"
#include "tacmap.h"
#include "air.h"

/* ---------------------------------------------------------------- input */

static void cancel_bullet_cam(ship_t *s) { s->cam_shell = -1; s->cam_hold = 0.0f; }

#ifdef TRAILER
extern volatile uint32_t trailer_pad[4];
#endif
static void apply_pad(int si, joypad_buttons_t pr, joypad_buttons_t hd, joypad_inputs_t in, float dt)
{
#ifdef TRAILER
    if (num_players > 0 && si == player_ship[0]) {      /* for the trailer's controller overlay */
        trailer_pad[0] |= pr.raw; trailer_pad[1] = hd.raw;
        trailer_pad[2] = (uint32_t)(uint8_t)in.stick_x | (uint32_t)(uint8_t)in.stick_y << 8;
        trailer_pad[3]++;
    }
#endif
    ship_t *s = &ships[si];

    if (s->sinking) { s->map_open = false; return; }

    /* L: the full map. While it is open the stick and A / B work the map. */
    tacmap_input(s, &pr, &in, dt);

    /* R is also the torpedo shift: held with Z it launches torpedoes, with
     * C-up / C-down it sets their speed. R pressed and let go on its own
     * fires the secondaries. */
    bool r_now = hd.r || pr.r, r_release = s->r_held && !r_now;
    if (r_now && !s->r_held) s->r_used = false;
    s->r_held = r_now;

    if (r_now && s->c->torp) {
        int ns = s->c->torp->nset;
        if (pr.c_up && s->tt_set > 0)       { s->tt_set--; s->r_used = true; }   /* faster */
        if (pr.c_down && s->tt_set < ns - 1) { s->tt_set++; s->r_used = true; }  /* slower, longer */
    } else {
        /* Engine telegraph: C-up / C-down */
        if (pr.c_up && s->telegraph < NUM_TELEGRAPH - 1) s->telegraph++;
        if (pr.c_down && s->telegraph > 0) s->telegraph--;
    }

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

    /* D-pad: a submarine's depth (up shallower, down deeper); an escort's
     * depth charges (down drops a pattern, left / right the depth setting) */
    bool dc = false;
    if (is_sub(s)) {
        if (pr.d_up)   sub_order_depth(s, s->depth_cmd - 1);
        if (pr.d_down) sub_order_depth(s, s->depth_cmd + 1);
    } else if (s->c->dc) {
        if (pr.d_left && s->dc_set > 0) s->dc_set--;
        if (pr.d_right && s->dc_set < s->c->dc->nset - 1) s->dc_set++;
        dc = pr.d_down;
    }

    bool torp = pr.z && r_now, main = pr.z && !r_now, sec = r_release && !s->r_used;
    if (torp) s->r_used = true;
    if (net_role == NET_CLIENT) {           /* the host fires for us */
        if (main) net_fire_count++;
        if (sec) net_sec_count++;
        if (torp) net_torp_count++;
        if (dc) net_dc_count++;
    } else {
        if (dc) dc_pattern(si);
        if (main) fire_main(si);
        if (sec) fire_secondary(si);
        if (torp) launch_torpedoes(si, s->h + s->aim_rel);
    }
}

void player_input(int si, joypad_port_t port, float dt)
{
    apply_pad(si, joypad_get_buttons_pressed(port), joypad_get_buttons_held(port),
              joypad_get_inputs(port), dt);
}

#if defined(AUTOTEST) || defined(TRAILER)
/* Demo "player": builds controller input like a person would and feeds it
 * through the same code as a real pad, so the demo exercises the controls. */
void scripted_pad(int si, float t, float dt)
{
    ship_t *s = &ships[si];
    ship_t *e = target_of(s);
    joypad_buttons_t pr = {0}, hd = {0};
#ifdef AUTOTEST_SCENE
    {   /* scenery: every 4 s the ship jumps to the next viewpoint (x, z, heading,
         * zoom), stopped, guns ahead, to look at land from near and far */
        static const float V[][4] = {
#if START_MAP == 2
            { -850.0f, -900.0f, -1.5708f, 1 }, { -1350.0f, -900.0f, -1.5708f, 1 }, { -1650.0f, -900.0f, -1.5708f, 1 },
            { -1850.0f, -900.0f, -1.5708f, 1 }, { -1980.0f, -900.0f, -1.5708f, 2 }, { -1650.0f, -900.0f, -1.5708f, 6 },
            { 1000.0f, 1000.0f, 1.5708f, 1 }, { 1600.0f, 1000.0f, 1.5708f, 1 }, { -600.0f, 3000.0f, -2.2f, 1 },
#else
            { 0.0f, -900.0f, 0.0f, 1 }, { 0.0f, -560.0f, 0.0f, 1 }, { 0.0f, -380.0f, 0.0f, 1 },
            { 0.0f, -260.0f, 0.0f, 2 }, { 0.0f, -560.0f, 0.0f, 6 }, { 2500.0f, -2500.0f, -0.6f, 1 },
            { -2300.0f, -1500.0f, 0.9f, 1 }, { -900.0f, 1900.0f, 2.6f, 1 }, { 900.0f, -2200.0f, -0.3f, 1 },
#endif
        };
        int n = (int)(sizeof(V) / sizeof(V[0])), k = ((int)(t / 4.0f)) % n;
        static int last = -1;
        if (k != last) {
            last = k;
            s->x = V[k][0]; s->z = V[k][1]; s->h = V[k][2]; s->zoom = (int)V[k][3];
            for (int i = 0; i < WAKE_POINTS; i++) s->wake_age[i] = 99.0f;
        }
        s->speed_kn = 0.0f; s->telegraph = 2; s->aim_rel = 0.0f; s->rudder = 0.0f;
        apply_pad(si, pr, hd, (joypad_inputs_t){0}, dt);
        return;
    }
#endif
#ifdef AUTOTEST_MAP
    /* the map: open it at 2 s, run the cursor toward the enemy, zoom in at
     * 6 s, close it at 12 s (the HUD minimap and radar), open it again at 20 s */
    {
        static int step;
        static const float AT[4] = { 2.0f, 6.0f, 12.0f, 20.0f };
        if (step < 4 && t >= AT[step]) { if (step == 1) pr.a = 1; else pr.l = 1; step++; }
        if (s->map_open) {
            joypad_inputs_t in = {0};
            if (e && t < 6.0f) {
                float dx = e->x - s->cur_x, dz = e->z - s->cur_z;
                if (dx * dx + dz * dz > 40000.0f) { in.stick_x = (int8_t)clampf(-dx * 0.05f, -60, 60); in.stick_y = (int8_t)clampf(dz * 0.05f, -60, 60); }
            }
            apply_pad(si, pr, hd, in, dt);
            return;
        }
    }
#endif
    /* a carrier: air orders on the map. Torpedo strike on the enemy at 4 s,
     * dive bombers at 97 s, the map open again from 200 s */
    if (s->c->type == TYPE_CV) {
        int ni = nearest_enemy(s, s->x, s->z);
        const ship_t *en = ni >= 0 ? &ships[ni] : NULL;
        static int step;
        static const float AT[] = { 1.0f, 4.0f, 10.0f, 95.0f, 96.0f, 97.0f, 100.0f, 200.0f };
        if (step < 8 && t >= AT[step]) {
            if (step == 1 || step == 5) pr.z = 1;
            else if (step == 4) pr.d_right = 1;
            else pr.l = 1;
            step++;
        }
        joypad_inputs_t in = {0};
        if (s->map_open && en) {
            float dx = en->x - s->cur_x, dz = en->z - s->cur_z;
            if (dx * dx + dz * dz > 100.0f) { in.stick_x = (int8_t)clampf(-dx * 0.1f, -70, 70); in.stick_y = (int8_t)clampf(dz * 0.1f, -70, 70); }
        }
        static int tp;
        if (tp < 1 && t > 1.0f) { pr.c_up = 1; tp++; }
        apply_pad(si, pr, hd, in, dt);
        return;
    }
    /* submarine: periscope depth early on; deep from 40 s to 55 s of every minute */
    if (is_sub(s)) {
        float cyc = fmodf(t, 60.0f);
        int want = t < 2.0f ? s->depth_cmd : (cyc > 40.0f && cyc < 55.0f) ? DEPTH_DEEP : DEPTH_PERISCOPE;
        static float last_d;
        if (want != s->depth_cmd && t - last_d > 0.5f) { last_d = t; if (want > s->depth_cmd) pr.d_down = 1; else pr.d_up = 1; }
    }
    /* escort: run in on the nearest sonar contact, the depth set to her
     * periscope depth, and drop a pattern over her */
    float cd = 0.0f;
    int k = s->c->dc ? sonar_nearest(s, &cd) : -1;
    if (k >= 0 && cd < 300.0f) {
        float cx, cz, vx, vz, age;
        joypad_inputs_t none = {0};
        if (sonar_contact(s->team, k, &cx, &cz, &vx, &vz, &age)) {
            float want = wrap_angle(atan2f(cx + vx * age - s->x, cz + vz * age - s->z) - s->h);
            if (want > 0.08f) hd.c_left = 1; else if (want < -0.08f) hd.c_right = 1;
            if (s->dc_set > 0 && fmodf(t, 0.5f) < dt) pr.d_left = 1;
            static float last_dc = -99.0f;
            if (cd < 6.0f + age * fabsf(ship_speed_ups(s)) && t - last_dc > 12.0f) { pr.d_down = 1; last_dc = t; }
        }
        static int tp;
        if (tp < 1 && t > 1.0f) { pr.c_up = 1; tp++; }            /* to Half (sonar can hear) */
        apply_pad(si, pr, hd, none, dt);
        return;
    }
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

    /* torpedoes: for 27 s in every 40 (early, before the enemy's own
     * spread can arrive), hold R and swing the reticle onto the torpedo
     * intercept, then press Z */
    float tyaw, tdist;
    int tset = 0;                                   /* fastest setting: least lead */
    bool torp_phase = s->c->torp && torp_loaded(s) > 0 && fmodf(t, 40.0f) > 3.0f && fmodf(t, 40.0f) < 30.0f
                      && torp_intercept(s, e, torp_speed(s->c, tset), &tyaw, &tdist) && tdist < torp_range(s->c, tset);

    /* rudder: steer to keep the enemy (in the torpedo phase, the torpedo
     * intercept, so the tubes bear) about 70 degrees off the bow */
    float brg = torp_phase ? tyaw : atan2f(e->x - s->x, e->z - s->z);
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
    if (torp_phase) { rel = wrap_angle(tyaw - s->h); want_r = s->aim_range; hd.r = 1; }
    float dx = wrap_angle(rel - s->aim_rel), dy = want_r - s->aim_range;
    in.stick_x = (int8_t)clampf(-dx * 300.0f, -80.0f, 80.0f);
    in.stick_y = (int8_t)clampf(dy * 0.6f, -80.0f, 80.0f);

    /* fire: Z every 1.5 s once roughly on target */
    if (torp_phase) {
        if (s->tt_set > tset && fmodf(t, 1.0f) < dt) pr.c_up = 1;        /* R + C-up: faster setting */
        else if (s->tt_set < tset && fmodf(t, 1.0f) < dt) pr.c_down = 1;
        if (fabsf(dx) < 0.04f && fmodf(t, 40.0f) > 8.0f) pr.z = 1;
    } else {
        if (el >= 0.0f && fabsf(dx) < 0.03f && t - last_z > 1.5f) { pr.z = 1; last_z = t; }
        if (fmodf(t, 9.0f) < dt) pr.r = 1;
    }
#ifdef TRAILER
    {   extern volatile int trailer_fire;
        if (trailer_fire > 0) { pr.z = 1; trailer_fire--; } }
#endif

    /* zoom: A steps in to level 7, then B steps back out, repeating */
    if (!torp_phase && s->cam_shell < 0 && s->cam_hold <= 0.0f && t - last_zoom > 1.2f) {
        float cyc = fmodf(t, 40.0f);
        if (cyc > 8.0f && cyc < 25.0f && s->zoom < 7) { pr.a = 1; last_zoom = t; }
        else if (cyc > 32.0f && s->zoom > 1)         { pr.b = 1; last_zoom = t; }
    }
    apply_pad(si, pr, hd, in, dt);
}
#endif

/* Rumble pak: heavy (solid) on hits taken, grounding or ramming; light
 * (short pulses) while a collision is predicted within 3 s, denser as it
 * gets closer. The pak only has on/off, so "light" is a duty cycle. */
void update_rumble(ship_t *s, joypad_port_t port, float dt, bool active)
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
