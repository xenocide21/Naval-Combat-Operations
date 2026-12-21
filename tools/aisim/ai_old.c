/*
 * The AI as it was before the rework (alpha 0.10), for comparison in
 * aisim -o. Field names mapped to the new ship state.
 */
#include <math.h>
#include "../../src/ai.h"
#include "../../src/sim.h"

void ai_update_old(int si, float dt)
{
    ship_t *s = &ships[si];
    s->target = nearest_enemy(s, s->x, s->z);   /* as choose_targets did then */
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
        s->aim_elev = clampf(e * (1.0f + s->brain.jit), 0.0f, DEG2RAD(45.0f));
        s->brain.think -= dt;
        if (s->brain.think <= 0.0f) {
            fire_main(si); s->brain.jit = srand1() * 0.035f;
            s->brain.think = s->c->main_reload / s->c->nguns * 0.9f;
        }
        if (frand() < dt * 0.8f) fire_secondary(si);
    } else {
        s->aim_elev = DEG2RAD(20.0f);
    }
}
