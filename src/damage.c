/*
 * Naval Combat Operations - damage: hit locations, turrets, engines,
 * steering, fires, flooding, repairs, battle statistics and damage reports.
 *
 * The figures are game figures (time runs 4x), but the kinds of damage are
 * the ones that decided real gun battles: Bismarck's forward turrets were
 * knocked out by Rodney and King George V, Prince of Wales had turrets
 * jammed at the Denmark Strait, and fires and flooding wore ships down
 * between hits while their crews fought them.
 */
#include <stdio.h>
#include <string.h>
#include "damage.h"
#include "sim.h"
#include "netplay.h"
#include "air.h"
#include "battle.h"

float battle_time;

/* crew repair times, game seconds */
#define FIRE_S         30.0f
#define FLOOD_S        25.0f
#define JAM_S          22.0f
/* damage per second while burning or flooding, as a share of full hit points */
#define FIRE_DPS       0.0012f
#define FLOOD_DPS      0.0015f

void damage_reset(ship_t *s)
{
    for (int i = 0; i < MAX_TURRETS; i++) { s->tur_state[i] = TUR_OK; s->tur_fix[i] = 0.0f; }
    for (int k = 0; k < NUM_SECTIONS; k++) s->sect_dmg[k] = 0.0f;
    s->speed_max = 1.0f;
    s->fire_t = s->flood_t = s->jam_t = 0.0f;
    s->last_hit_by = -1;
    memset(&s->st, 0, sizeof(s->st));
    s->hitmark_t = 0.0f; s->ev_t = 0.0f; s->ev_text[0] = 0;
}

int hull_section(const ship_t *s, float lz)
{
    float f = lz / (s->c->length * 0.5f);
    return f > 0.6f ? HS_BOW : f > 0.15f ? HS_FORE : f > -0.3f ? HS_MID : f > -0.7f ? HS_AFT : HS_STERN;
}

/* ---------------------------------------------------------------- reports */

static void say(ship_t *s, const char *text)
{
    if (s->player < 0) return;                       /* only players read reports */
    snprintf(s->ev_text, sizeof(s->ev_text), "%s", text);
    s->ev_t = 3.5f;
}

#ifdef AISIM
int aisim_events[EV_SUNK + 1];       /* tools/aisim counts the reports */
#endif
void damage_event(int si, int ev, int param)
{
    ship_t *s = &ships[si];
#ifdef AISIM
    aisim_events[ev]++;
#endif
    char own[36], foe[36];
    char tl = (param >= 0 && param < s->c->nturrets) ? s->c->turret_letters[param] : '?';
    own[0] = foe[0] = 0;
    switch (ev) {
    case EV_TUR_OUT:     snprintf(own, 36, "^02%c TURRET KNOCKED OUT", tl); snprintf(foe, 36, "^01%s: %c TURRET OUT", s->sname, tl); break;
    case EV_TUR_WRECKED: snprintf(own, 36, "^02%c TURRET WRECKED", tl);     snprintf(foe, 36, "^01%s: %c TURRET WRECKED", s->sname, tl); break;
    case EV_TUR_BACK:    snprintf(own, 36, "%c TURRET BACK IN ACTION", tl); break;
    case EV_FIRE:        snprintf(own, 36, "^02FIRE ABOARD");               snprintf(foe, 36, "^01%s: ON FIRE", s->sname); break;
    case EV_FIRE_OUT:    snprintf(own, 36, "FIRE PUT OUT"); break;
    case EV_FLOOD:       snprintf(own, 36, "^02FLOODING");                  snprintf(foe, 36, "^01%s: FLOODING", s->sname); break;
    case EV_FLOOD_OK:    snprintf(own, 36, "FLOODING UNDER CONTROL"); break;
    case EV_ENGINE:      snprintf(own, 36, "^02ENGINE ROOM HIT: %d%% SPEED", param);
                         snprintf(foe, 36, "^01%s: ENGINES HIT", s->sname); break;
    case EV_JAM:         snprintf(own, 36, "^02STEERING GEAR JAMMED");      snprintf(foe, 36, "^01%s: STEERING JAMMED", s->sname); break;
    case EV_JAM_OK:      snprintf(own, 36, "STEERING REPAIRED"); break;
    case EV_TORP:        snprintf(own, 36, "^02TORPEDO HIT");               snprintf(foe, 36, "^01%s: TORPEDO HIT", s->sname); break;
    case EV_HOLED:       snprintf(own, 36, "^02PRESSURE HULL HOLED: CAN'T DIVE");
                         snprintf(foe, 36, "^01%s: HULL HOLED", s->sname); break;
    case EV_DC:          snprintf(own, 36, "^02DEPTH CHARGES CLOSE ABOARD");
                         snprintf(foe, 36, "^01%s: DEPTH CHARGE DAMAGE", s->sname); break;
    case EV_SUNK:        snprintf(foe, 36, "^01%s SUNK", s->sname); break;
    }
    if (own[0]) say(s, own);
    if (foe[0] && s->last_hit_by >= 0 && s->last_hit_by < num_ships) say(&ships[s->last_hit_by], foe);
}

/* ---------------------------------------------------------------- hits */

bool hit_feedback(int ti, const shell_t *sh)
{
    ship_t *t = &ships[ti];
    bool pen = armour_factor(sh, t) >= 1.0f;
    t->last_hit_by = sh->owner;
    ship_t *o = &ships[sh->owner];
    if (sh->big) {
        o->hitmark = pen ? 1 : 2;
        o->hitmark_t = 1.0f;
    } else if (o->hitmark_t <= 0.0f || o->hitmark == 3) {   /* a main battery hit isn't hidden by a secondary one */
        o->hitmark = 3;
        o->hitmark_t = 0.5f;
    }
    return pen;
}

/* Take hit points off ship ti, keeping the statistics; sinks her at zero. */
static void take_damage(int ti, float dmg, int section)
{
    ship_t *t = &ships[ti];
    if (t->sinking || dmg <= 0.0f) return;
    dmg *= t->k_taken * dmg_taken[t->team];          /* dockyard plating; campaign difficulty */
    if (dmg > t->hp) dmg = t->hp;
    if (t->hp - dmg < t->hp_floor) dmg = fmaxf(t->hp - t->hp_floor, 0.0f);   /* campaign: a ship to be taken, not sunk */
    t->hp -= dmg;
    t->sect_dmg[section] += dmg;
    t->st.taken += dmg;
    int by = t->last_hit_by;
    if (by >= 0 && by < num_ships) {
        ships[by].st.dealt += dmg;
        if (!t->ai) ships[by].st.dealt_h += dmg;    /* a person's ship */
    }
    if (t->hp <= 0.0f) {
        t->hp = 0.0f; t->sinking = true; t->sink_t = 0.0f;
        if (by >= 0 && by < num_ships) { ships[by].st.kills++; if (!t->ai) ships[by].st.kills_h++; }
        if (by >= 0 && by < num_ships && by != ti) battle_log("%s SUNK BY %s", t->sname, ships[by].sname);
        else battle_log("%s SUNK", t->sname);
        damage_event(ti, EV_SUNK, 0);
    }
}

static void start_fire(int ti, float lz)
{
    ship_t *t = &ships[ti];
    bool was = t->fire_t > 0.0f;
    t->fire_t = fminf(t->fire_t + FIRE_S * (0.7f + 0.6f * frand()), FIRE_S * 2.0f);
    if (!was) { t->fire_z = lz; damage_event(ti, EV_FIRE, 0); }
}

void damage_hit(int ti, const shell_t *sh, float lz)
{
    ship_t *t = &ships[ti];
    const shipclass_t *c = t->c;
    if (t->sinking) return;
    float af = armour_factor(sh, t);
    bool pen = af >= 1.0f;
    float k = sh->big ? 1.0f : 0.5f;                 /* secondary shells do less beyond their damage */
    int section = hull_section(t, lz);
    if (sh->owner >= 0 && sh->owner < num_ships) {
        if (sh->bomb) ships[sh->owner].st.bomb_hits++;
        else if (sh->big) ships[sh->owner].st.hits++; else ships[sh->owner].st.sec_hits++;
    }
    take_damage(ti, sh->dmg * af, section);
    if (t->sinking) return;
    if (sh->bomb || (sh->big && pen && sh->y > c->deck_y)) air_deck_hit(ti, sh->bomb);

    /* a turret where the shell struck */
    for (int i = 0; i < c->nturrets; i++) {
        const turret_def_t *td = &c->tur[i];
        if (fabsf(lz - td->z) > td->d * 0.5f + 1.0f) continue;
        if (t->tur_state[i] == TUR_WRECKED) break;
        float p = pen ? 0.4f * k : 0.1f * k;         /* through the armour; or jammed by a hit that wasn't */
        if (t->tur_state[i] == TUR_OUT) {
            if (pen && frand() < 0.5f * k) { t->tur_state[i] = TUR_WRECKED; damage_event(ti, EV_TUR_WRECKED, i); }
        } else if (frand() < p) {
            t->tur_state[i] = TUR_OUT;
            t->tur_fix[i] = TURRET_FIX_S * (0.8f + 0.4f * frand());
            damage_event(ti, EV_TUR_OUT, i);
        }
        break;
    }
    if (pen && section == HS_MID && frand() < 0.3f * k && t->speed_max > 0.41f) {
        t->speed_max = fmaxf(t->speed_max - 0.15f * t->k_engine, 0.4f);   /* engineering training */
        damage_event(ti, EV_ENGINE, (int)(t->speed_max * 100.0f + 0.5f));
    }
    if (pen && section == HS_STERN && frand() < 0.25f * k && t->jam_t <= 0.0f) {
        t->jam_t = JAM_S * (0.8f + 0.4f * frand());
        t->jam_rudder = t->rudder;
        damage_event(ti, EV_JAM, 0);
    }
    /* low hits let the sea in; high ones, and shells that burst on the armour, start fires */
    if (pen && sh->y < c->deck_y * 0.5f && frand() < 0.5f * k) {
        bool was = t->flood_t > 0.0f;
        t->flood_t = fminf(t->flood_t + FLOOD_S * (0.8f + 0.4f * frand()), FLOOD_S * 2.0f);
        if (!was) damage_event(ti, EV_FLOOD, 0);
    }
    if ((sh->y > c->deck_y || !pen) && frand() < (sh->big ? 0.3f : 0.1f))
        start_fire(ti, lz);
    /* a submarine caught on the surface: a hole in the pressure hull and she
     * can't dive again (half the hits that get through: a game figure) */
    if (c->type == TYPE_SS && !t->holed && pen && frand() < 0.5f) {
        t->holed = true;
        damage_event(ti, EV_HOLED, 0);
    }
}

/* Depth charges. A Mark VII was reckoned to split a pressure hull within
 * about 6 m and force a submarine to the surface within twice that
 * (Wikipedia); the reach falls off beyond. Damage: a share of her hull
 * points plus the charge's own (kg / 40), all of it inside the lethal
 * distance, 30% at twice it and none past three times it; two close
 * charges sink any of the four submarines. Those shares are game figures. */
void damage_depthcharge(int ti, int by, float charge_kg, float lethal_m, float dist_m)
{
    ship_t *t = &ships[ti];
    if (t->sinking || dist_m >= lethal_m * DC_REACH) return;
    /* full within the lethal distance (the hull split), falling to a third
     * at twice it (where the Mark VII forced a boat to the surface: here
     * half the time her pressure hull is holed and she can't dive), and to
     * nothing at five times it (leaks and broken gear; a game figure) */
    float f = dist_m <= lethal_m ? 1.0f
            : dist_m <= lethal_m * 2.0f ? 1.0f - 0.65f * (dist_m - lethal_m) / lethal_m
            : 0.35f * (DC_REACH - dist_m / lethal_m) / (DC_REACH - 2.0f);
    if (by >= 0 && by < num_ships) { t->last_hit_by = by; ships[by].st.dc_hits++; }
    take_damage(ti, (charge_kg / 40.0f + 0.35f * t->c->hp) * f, HS_MID);
    if (t->sinking) return;
    damage_event(ti, EV_DC, 0);
    bool was = t->flood_t > 0.0f;
    t->flood_t = fminf(t->flood_t + FLOOD_S * (0.5f + f), FLOOD_S * 3.0f);
    if (!was) damage_event(ti, EV_FLOOD, 0);
    if (dist_m <= lethal_m * 2.0f && !t->holed && frand() < 0.5f) {
        t->holed = true;
        t->depth_cmd = DEPTH_SURFACE;
        damage_event(ti, EV_HOLED, 0);
    }
    if (f > 0.5f && frand() < 0.5f && t->speed_max > 0.41f) {
        t->speed_max = fmaxf(t->speed_max - 0.2f * t->k_engine, 0.4f);
        damage_event(ti, EV_ENGINE, (int)(t->speed_max * 100.0f + 0.5f));
    }
}

/* A torpedo strikes below the belt, where a shell seldom does: its damage
 * is the warhead's (a Type 93's 490 kg does about what two 16-inch shells through the belt do), the sea
 * comes in, and a hit amidships can stop engines, one aft jam the steering,
 * as one did Bismarck's. Battleships' torpedo protection (bulges and layered
 * bulkheads) takes a quarter of it; that share is a game figure. */
void damage_torpedo(int ti, int by, float warhead_kg, float lz)
{
    ship_t *t = &ships[ti];
    if (t->sinking) return;
    int section = hull_section(t, lz);
    if (by >= 0 && by < num_ships) ships[by].st.torp_hits++;
    float dmg = warhead_kg / 18.0f * (t->c->type == TYPE_BB ? 0.75f : 1.0f);
    take_damage(ti, dmg, section);
    if (t->sinking) return;
    bool was = t->flood_t > 0.0f;
    t->flood_t = fminf(t->flood_t + FLOOD_S * (1.0f + 0.5f * frand()), FLOOD_S * 3.0f);
    if (!was) damage_event(ti, EV_FLOOD, 0);
    if ((section == HS_MID || section == HS_AFT) && frand() < 0.5f && t->speed_max > 0.41f) {
        t->speed_max = fmaxf(t->speed_max - 0.2f * t->k_engine, 0.4f);
        damage_event(ti, EV_ENGINE, (int)(t->speed_max * 100.0f + 0.5f));
    }
    if (section == HS_STERN && frand() < 0.7f) {
        if (t->jam_t <= 0.0f) { t->jam_rudder = t->rudder; damage_event(ti, EV_JAM, 0); }
        t->jam_t = fmaxf(t->jam_t, JAM_S * 2.0f * (0.8f + 0.4f * frand()));
    }
}

/* ---------------------------------------------------------------- over time */

void damage_update(ship_t *s, float dt)
{
    int si = (int)(s - ships);
    if (s->hitmark_t > 0.0f) s->hitmark_t -= dt;
    if (s->ev_t > 0.0f) s->ev_t -= dt;
    if (s->sinking) { s->fire_t = s->flood_t = s->jam_t = 0.0f; return; }
    if (net_role == NET_CLIENT) return;              /* the host's STATE carries the rest */
    float rdt = dt * s->k_repair;                    /* damage control training */
    for (int i = 0; i < s->c->nturrets; i++) {
        if (s->tur_state[i] != TUR_OUT) continue;
        s->tur_fix[i] -= rdt;
        if (s->tur_fix[i] <= 0.0f) { s->tur_state[i] = TUR_OK; damage_event(si, EV_TUR_BACK, i); }
    }
    if (s->fire_t > 0.0f) {
        take_damage(si, s->c->hp * FIRE_DPS * dt, hull_section(s, s->fire_z));
        s->fire_t -= rdt;
        if (s->fire_t <= 0.0f && !s->sinking) { s->fire_t = 0.0f; damage_event(si, EV_FIRE_OUT, 0); }
    }
    if (s->flood_t > 0.0f && !s->sinking) {
        take_damage(si, s->c->hp * FLOOD_DPS * s->k_flood * dt, HS_MID);
        s->flood_t -= rdt;
        if (s->flood_t <= 0.0f && !s->sinking) { s->flood_t = 0.0f; damage_event(si, EV_FLOOD_OK, 0); }
    }
    if (s->jam_t > 0.0f) {
        s->jam_t -= rdt;
        if (s->jam_t <= 0.0f) { s->jam_t = 0.0f; damage_event(si, EV_JAM_OK, 0); }
    }
}
