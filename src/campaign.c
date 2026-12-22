/*
 * Naval Combat Operations - the campaign (see campaign.h). The battles
 * themselves are in campaign_data.c; their sources in CAMPAIGN.md.
 */
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "campaign.h"
#include "battle.h"
#include "sim.h"
#include "damage.h"
#include "sub.h"
#include "air.h"

bool campaign_active;
int camp_battle, camp_side, camp_ship;
bool camp_timeout;
float camp_status[2];
char camp_msg[2][48];
float camp_msg_t;
const char *const DIFF_NAME[NUM_DIFF] = { "EASY", "MEDIUM", "HARD" };

/* difficulty: the enemy's gunnery error, the damage the player's side takes,
 * the damage the enemy takes (every weapon: shells, torpedoes, bombs, depth
 * charges), and the pay */
static const float DIFF_ERR[NUM_DIFF]   = { 1.4f, 1.0f, 0.8f };
static const float DIFF_TAKEN[NUM_DIFF] = { 0.8f, 1.0f, 1.15f };
static const float DIFF_DEALT[NUM_DIFF] = { 1.2f, 1.0f, 0.9f };
static const int   DIFF_PAY[NUM_DIFF]   = { 60, 100, 150 };

/* the battle being fought: each side's ships' indices in ships[], the
 * events' trigger times, each ship's hull at the start */
#define MAX_EVENTS 24
static int8_t gidx[2][CAMP_MAX_SIDE];
static float trig[MAX_EVENTS];
static bool fired[MAX_EVENTS];
static float hp0[MAX_SHIPS];
static bool goto_set[2];

int camp_count(int theater)
{
    int n = 0;
    for (int b = 0; b < CAMP_N; b++) n += CAMP[b].theater == theater;
    return n;
}

int camp_index(int theater, int k)
{
    for (int b = 0; b < CAMP_N; b++)
        if (CAMP[b].theater == theater && k-- == 0) return b;
    return -1;
}

bool camp_won(const profile_t *p, int b, int side)
{
    if (b < 0 || b >= CAMP_N) return false;
    int id = CAMP[b].id;
    return id < 32 && (p->camp_won[side & 1] >> id) & 1;
}

static bool won_any(const profile_t *p, int b) { return camp_won(p, b, 0) || camp_won(p, b, 1); }

/* open: the first of its theater, the one before it won, or won already
 * (a captain's wins from before the campaign had its later battles) */
bool camp_open(const profile_t *p, int b)
{
    int prev = -1;
    for (int k = 0; k < b; k++) if (CAMP[k].theater == CAMP[b].theater) prev = k;
    return prev < 0 || won_any(p, prev) || won_any(p, b);
}

int camp_reward_of(int cls, int hull, int *side)
{
    for (int b = 0; b < CAMP_N; b++)
        for (int s = 0; s < 2; s++)
            if (CAMP[b].reward[s].cls == cls && CAMP[b].reward[s].hull == hull) { if (side) *side = s; return b; }
    return -1;
}

bool camp_ship_unlocked(const profile_t *p, int cls, int hull)
{
    for (int b = 0; b < CAMP_N; b++)
        for (int s = 0; s < 2; s++)
            if (CAMP[b].reward[s].cls == cls && CAMP[b].reward[s].hull == hull && camp_won(p, b, s)) return true;
    return false;
}

void camp_record_win(profile_t *p)
{
    int id = CAMP[camp_battle].id;
    if (id < 32) p->camp_won[camp_side & 1] |= 1u << id;
}

int camp_pay_pct(const profile_t *p)
{
    return DIFF_PAY[p->difficulty < NUM_DIFF ? p->difficulty : DIFF_MEDIUM];
}

/* ---------------------------------------------------------------- helpers */

static int G(int side, int k) { return side >= 0 && side < 2 && k < CAMP_MAX_SIDE ? gidx[side][k] : -1; }
static bool alive(int i) { return i >= 0 && !ships[i].sinking; }
static float ux(float km_e) { return -km_e * 100.0f; }       /* map km (east) to world x */
static float uz(float km_n) { return km_n * 100.0f; }

/* a side's ships named in a mask (0: all of them), as a mask of indices in ships[] */
static uint16_t gmask(int side, uint16_t m)
{
    uint16_t g = 0;
    for (int k = 0; k < CAMP[camp_battle].n[side]; k++)
        if ((m == 0 || (m >> k & 1)) && G(side, k) >= 0) g |= (uint16_t)(1u << G(side, k));
    return g;
}
static int count(uint16_t g, bool afloat)
{
    int n = 0;
    for (int i = 0; i < num_ships; i++) if (g >> i & 1) n += afloat ? alive(i) : !alive(i);
    return n;
}
static int bits(uint16_t g) { int n = 0; while (g) { n += g & 1; g >>= 1; } return n; }

static void say(int side, const char *text)
{
    if (!text) return;
    if (side != 2 && side != camp_side) return;
    snprintf(camp_msg[0], sizeof(camp_msg[0]), "%s", camp_msg[1]);
    snprintf(camp_msg[1], sizeof(camp_msg[1]), "%s", text);
    camp_msg_t = 9.0f;
    battle_log("%s", text);
}

/* nearest enemy surface ship (or any submarine on the surface) to ship i, units */
static float nearest_foe(int i)
{
    float best = 1e9f;
    for (int j = 0; j < num_ships; j++) {
        if (ships[j].team == ships[i].team || ships[j].sinking) continue;
        float dx = ships[j].x - ships[i].x, dz = ships[j].z - ships[i].z;
        best = fminf(best, sqrtf(dx * dx + dz * dz));
    }
    return best;
}

static void set_goto(int i, float gx_km, float gz_km)
{
    if (i < 0 || !ships[i].ai) return;
    ships[i].brain.ord = AO_GOTO;
    ships[i].brain.ord_x = ux(gx_km);
    ships[i].brain.ord_z = uz(gz_km);
}

/* ---------------------------------------------------------------- start */

void camp_start(int b, int side, int k)
{
    const cbattle_t *cb = &CAMP[b];
    campaign_active = true;
    camp_battle = b; camp_side = side; camp_ship = k;
    camp_timeout = false;
    camp_msg[0][0] = camp_msg[1][0] = 0; camp_msg_t = 0.0f;
    camp_status[0] = camp_status[1] = 0.0f;
    set_map(cb->map);
    battle_clear();
    g_night = cb->night;
    int diff = cur_profile >= 0 ? profiles[cur_profile].difficulty : DIFF_MEDIUM;
    if (diff >= NUM_DIFF) diff = DIFF_MEDIUM;
    ai_err[side ^ 1] = DIFF_ERR[diff];
    dmg_taken[side] = DIFF_TAKEN[diff];
    dmg_taken[side ^ 1] = DIFF_DEALT[diff];
    num_ships = 0;
    memset(gidx, -1, sizeof(gidx));
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < cb->n[t] && num_ships < MAX_SHIPS; i++) {
            const cship_t *c = &cb->ships[t][i];
            bool mine = t == side && i == k;
            upg_t u = 0;
            /* her captain's own upgrades, if the captain owns that very ship */
            if (mine && cur_profile >= 0 && !profiles[cur_profile].stock) u = save_upg_of(c->cls, c->hull);
            int idx = num_ships++;
            gidx[t][i] = (int8_t)idx;
            battle_spawn(idx, c->cls, c->hull, u, t, ux(c->x_km), uz(c->z_km),
                         -DEG2RAD(c->heading_deg), c->knots, !mine);
            if (mine) {
                ships[idx].player = 0;
                player_ship[0] = idx;
                num_players = 1;
            }
        }
    /* orders for the computer's ships, from each side's objective */
    for (int t = 0; t < 2; t++) {
        const cobj_t *o = &cb->obj[t], *eo = &cb->obj[t ^ 1];
        uint16_t prio = 0;
        if (o->kind == OBJ_SINK || o->kind == OBJ_CAPTURE) prio |= o->mask ? gmask(t ^ 1, o->mask) : 0;
        if ((o->kind == OBJ_ESCAPE || o->kind == OBJ_REACH) && o->pre) prio |= gmask(t ^ 1, o->pre);
        /* and what the enemy needs: the ship that must get away, the ships it must keep afloat */
        if (eo->kind == OBJ_ESCAPE || eo->kind == OBJ_REACH) prio |= (uint16_t)(G(t ^ 1, eo->key) >= 0 ? 1u << G(t ^ 1, eo->key) : 0);
        if (eo->kind == OBJ_SURVIVE && eo->mask) prio |= gmask(t ^ 1, eo->mask);
        goto_set[t] = false;
        for (int i = 0; i < cb->n[t]; i++) {
            int g = G(t, i);
            if (g < 0) continue;
            ai_state_t *br = &ships[g].brain;
            const cship_t *c = &cb->ships[t][i];
            br->prio = prio;
            br->guard = -1;
            if (c->order) {
                br->ord = c->order - 1;
                if (br->ord == AO_GOTO) { br->ord_x = ux(c->ox); br->ord_z = uz(c->oz); }
                if (br->ord == AO_ESCORT) br->guard = G(t, (int)c->ox);
            } else if ((o->kind == OBJ_ESCAPE || o->kind == OBJ_REACH) && i != o->key) {
                br->ord = AO_ESCORT; br->guard = G(t, o->key);
            } else if (o->kind == OBJ_SURVIVE && o->mask >> i & 1 && (o->gx != 0.0f || o->gz != 0.0f)) {
                set_goto(g, o->gx, o->gz);                     /* the ships to save run for it */
            }
        }
    }
    /* a ship to be taken (OBJ_CAPTURE): she can be crippled, not sunk */
    for (int t = 0; t < 2; t++)
        if (cb->obj[t].kind == OBJ_CAPTURE)
            for (int k = 0; k < cb->n[t ^ 1]; k++)
                if (cb->obj[t].mask >> k & 1 && G(t ^ 1, k) >= 0) ships[G(t ^ 1, k)].hp_floor = ships[G(t ^ 1, k)].c->hp * 0.12f;
    memset(fired, 0, sizeof(fired));
    for (int e = 0; e < MAX_EVENTS; e++) trig[e] = -1.0f;
    for (int i = 0; i < num_ships; i++) hp0[i] = ships[i].hp;
#ifdef AUTOTEST_SAVE
    /* test build (SAVETEST=1): the enemy starts nearly sunk, so the battle ends soon */
    for (int i = 0; i < num_ships; i++) if (ships[i].team != side) ships[i].hp = 2.0f;
#endif
    battle_go();
}

/* ---------------------------------------------------------------- events */

static void fire_event(const cevent_t *e)
{
    int i = G(e->side, e->ship);
    switch (e->kind) {
    case CE_MSG: say(e->side, e->text); return;
    case CE_JAM:
        if (alive(i)) {
            ships[i].jam_rudder = e->a;
            ships[i].jam_t = e->b * 60.0f * ships[i].k_repair;   /* as long as on the day, whatever her damage control training */
            ships[i].rudder = e->a;
            damage_event(i, EV_JAM, 0);
        }
        break;
    case CE_SPEED:
        if (alive(i)) ships[i].speed_max = e->b > 0.5f ? fmaxf(ships[i].speed_max, e->a)   /* steam raised */
                                                       : fminf(ships[i].speed_max, e->a);
        break;
    case CE_TORP:
        if (alive(i)) damage_torpedo(i, -1, e->a, ships[i].c->length * (0.5f - e->b) * 0.9f);
        break;
    case CE_STRIKE: {
        int ti = G(e->tside, e->tship);
        if (alive(i) && alive(ti)) {
            float a = (float)(ti * 37 % 360) * 0.01745f;
            air_spawn_strike(i, (int)e->a, (int)e->b, ships[ti].x + sinf(a) * 600.0f, ships[ti].z + cosf(a) * 600.0f, ti);
        }
        break;
    }
    case CE_ORDER:
        if (alive(i) && ships[i].ai) {
            ships[i].brain.ord = (uint8_t)e->a;
            if (e->a == AO_GOTO && e->b >= 0.0f) set_goto(i, CAMP[camp_battle].obj[e->side].gx, CAMP[camp_battle].obj[e->side].gz);
        }
        break;
    case CE_BLIND:
        for (int k = 0; k < num_ships; k++) if (ships[k].team == e->side) ships[k].blind_t = e->a * 60.0f;
        break;
    case CE_HOLE:                                   /* a = 0: always; else only if she is shallower than a metres */
        if (!alive(i)) return;
        if (e->a > 0.0f && ships[i].depth >= e->a) { say(2, "THE PATTERN BURSTS ABOVE HER: SHE IS DEEP"); return; }
        ships[i].holed = true;
        break;
    case CE_TURRET:
        if (alive(i) && (int)e->a < ships[i].c->nturrets && ships[i].tur_state[(int)e->a] == TUR_OK) {
            ships[i].tur_state[(int)e->a] = TUR_OUT;
            ships[i].tur_fix[(int)e->a] = e->b * 60.0f;
            damage_event(i, EV_TUR_OUT, (int)e->a);
        }
        break;
    case CE_PRIO: {
        int ti = G(e->tside, e->tship);
        if (e->b > 0.5f) {                                  /* one ship's fire, shifted */
            if (alive(i) && ti >= 0) { ships[i].brain.prio = (uint16_t)(1u << ti); ships[i].brain.retarget = 0.0f; }
            break;
        }
        for (int k = 0; k < CAMP[camp_battle].n[e->side]; k++) {
            int g = G(e->side, k);
            if (g >= 0 && ti >= 0) ships[g].brain.prio |= (uint16_t)(1u << ti);
        }
        break;
    }
    }
    if (e->text) say(2, e->text);
}

static void run_events(void)
{
    const cbattle_t *cb = &CAMP[camp_battle];
    for (int k = 0; k < cb->nev && k < MAX_EVENTS; k++) {
        const cevent_t *e = &cb->ev[k];
        if (fired[k]) continue;
        if (trig[k] < 0.0f) {
            int w = G(e->wside, e->wship);
            bool on = e->when == W_TIME ? true
                    : e->when == W_SUNK ? (w >= 0 && ships[w].sinking)
                    : (w >= 0 && ships[w].hp < hp0[w] - 0.01f);
            if (on) trig[k] = e->when == W_TIME ? 0.0f : battle_time;
        }
        if (trig[k] >= 0.0f && battle_time >= trig[k] + e->t_min * 60.0f) { fired[k] = true; fire_event(e); }
    }
}

/* ---------------------------------------------------------------- objectives */

static void clockfmt(char *buf, int n, float s)
{
    if (s < 0.0f) s = 0.0f;
    snprintf(buf, n, "%d:%02d", (int)s / 60, (int)s % 60);
}

/* A side's objective now: done, failed (no longer possible), progress 0..1,
 * and a short line. */
static void judge(int t, bool *done, bool *failed, float *prog, char *buf, int n)
{
    const cbattle_t *cb = &CAMP[camp_battle];
    const cobj_t *o = &cb->obj[t];
    *done = *failed = false; *prog = 0.0f;
    char clk[24];
    switch (o->kind) {
    case OBJ_SINK: {
        uint16_t m = gmask(t ^ 1, o->mask);
        int need = o->need ? o->need : bits(m), sunk = count(m, false);
        *done = sunk >= need; *prog = need ? (float)sunk / need : 1.0f;
        if (buf) snprintf(buf, n, "%d OF %d SUNK", sunk, need);
        break;
    }
    case OBJ_SURVIVE: {
        uint16_t m = gmask(t, o->mask);
        int need = o->need ? o->need : bits(m), afloat = count(m, true);
        float left = cb->limit_min * 60.0f - battle_time;
        *failed = afloat < need;
        *prog = fminf(battle_time / fmaxf(cb->limit_min * 60.0f, 1.0f), 1.0f);
        clockfmt(clk, sizeof(clk), left);
        if (buf) snprintf(buf, n, "%d AFLOAT, HOLD %s", afloat, clk);
        break;
    }
    case OBJ_ESCAPE: case OBJ_REACH: {
        int f = G(t, o->key);
        if (!alive(f)) { *failed = true; if (buf) snprintf(buf, n, "%s", "LOST"); break; }
        uint16_t pm = o->pre ? gmask(t ^ 1, o->pre) : 0;
        if (pm && count(pm, true) > 0) {
            *prog = 0.0f;
            if (buf) snprintf(buf, n, "%d TO SINK FIRST", count(pm, true));
            break;
        }
        if (battle_time < o->after_min * 60.0f) {
            clockfmt(clk, sizeof(clk), o->after_min * 60.0f - battle_time);
            *prog = battle_time / (o->after_min * 60.0f) * 0.3f;
            if (buf) snprintf(buf, n, "WAIT %s", clk);
            break;
        }
        /* free to go: the computer's ship makes for it now */
        if (!goto_set[t]) { goto_set[t] = true; if (ships[f].ai) set_goto(f, o->gx, o->gz); }
        float gdx = ships[f].x - ux(o->gx), gdz = ships[f].z - uz(o->gz);
        float togo = sqrtf(gdx * gdx + gdz * gdz) / 100.0f;
        if (o->kind == OBJ_REACH) {
            float r = o->r_km > 0.0f ? o->r_km : 8.0f;
            *done = togo < r;
            *prog = 0.3f + 0.7f * fmaxf(0.0f, 1.0f - (togo - r) / 60.0f);
            if (buf) snprintf(buf, n, "%.0f KM TO GO", fmaxf(togo - r, 0.0f));
        } else {
            float r = (o->r_km > 0.0f ? o->r_km : 30.0f) * 100.0f, clear = nearest_foe(f);
            *done = clear > r || togo < 3.0f;
            *prog = 0.3f + 0.7f * fmaxf(fminf(clear / r, 1.0f), fmaxf(0.0f, 1.0f - togo / 60.0f));
            if (buf) snprintf(buf, n, "%.0f OF %.0f KM CLEAR", clear / 100.0f, r / 100.0f);
        }
        break;
    }
    case OBJ_CAPTURE: {
        int u = -1;
        for (int k = 0; k < cb->n[t ^ 1]; k++) if (o->mask >> k & 1) u = G(t ^ 1, k);
        if (u < 0 || ships[u].sinking) { *failed = true; if (buf) snprintf(buf, n, "%s", "SHE SANK"); break; }
        float hpct = ships[u].hp / ships[u].c->hp;
        bool beaten = hpct < 0.4f;
        if (beaten) {
            /* crippled: she blows her tanks and her crew abandon her; the
             * hunters' boarding parties go alongside */
            if (is_sub(&ships[u]) && ships[u].depth_cmd != DEPTH_SURFACE) sub_order_depth(&ships[u], DEPTH_SURFACE);
            ships[u].speed_max = fminf(ships[u].speed_max, 0.15f);
            if (ships[u].ai) { ships[u].brain.ord = AO_HOLD; }
            for (int i = 0; i < num_ships; i++) {
                ship_t *h = &ships[i];
                if (h->team != t || !h->ai || h->sinking || is_sub(h) || h->c->type == TYPE_CV) continue;
                h->brain.ord = AO_GOTO; h->brain.ord_x = ships[u].x; h->brain.ord_z = ships[u].z;
            }
        }
        float close = 1e9f;
        for (int i = 0; i < num_ships; i++) {
            if (ships[i].team != t || ships[i].sinking || is_sub(&ships[i])) continue;
            float dx = ships[i].x - ships[u].x, dz = ships[i].z - ships[u].z;
            close = fminf(close, sqrtf(dx * dx + dz * dz));
        }
        *done = beaten && !ship_submerged(&ships[u]) && close < 50.0f;
        *prog = beaten ? 0.6f + 0.4f * fmaxf(0.0f, 1.0f - close / 1000.0f) : 0.6f * (1.0f - hpct) / 0.6f;
        if (buf) {
            if (!beaten) snprintf(buf, n, "HULL %d%%, CRIPPLE HER", (int)(hpct * 100.0f));
            else if (ship_submerged(&ships[u])) snprintf(buf, n, "%s", "SHE IS SURFACING");
            else snprintf(buf, n, "BOARD HER: %.1f KM OFF", close / 100.0f);
        }
        break;
    }
    }
}

void camp_progress_text(int side, char *buf, int n)
{
    bool d, f; float p;
    judge(side, &d, &f, &p, buf, n);
}

void camp_objective_text(int b, int side, char *buf, int n)
{
    const cbattle_t *cb = &CAMP[b];
    const cobj_t *o = &cb->obj[side];
    if (o->text) { snprintf(buf, n, "%s", o->text); return; }
    snprintf(buf, n, "%s", o->kind == OBJ_SINK ? "SINK THE ENEMY" : o->kind == OBJ_SURVIVE ? "STAY AFLOAT" : "GET AWAY");
}

/* Each frame: the events, then each side's objective; the side that
 * completes its own first wins. */
void camp_update(float dt)
{
    if (!campaign_active) return;
    if (camp_msg_t > 0.0f) camp_msg_t -= dt;
    if (game_state != ST_PLAY) return;
    const cbattle_t *cb = &CAMP[camp_battle];
    run_events();
    bool done[2], failed[2];
    for (int t = 0; t < 2; t++) judge(t, &done[t], &failed[t], &camp_status[t], NULL, 0);
    int order[2] = { camp_side, camp_side ^ 1 };          /* a dead heat goes to the player */
    for (int k = 0; k < 2; k++) {
        int t = order[k];
        if (done[t] || failed[t ^ 1]) {
            /* a ship to be taken but sunk instead: neither side's day */
            winner = (!done[t] && cb->obj[t ^ 1].kind == OBJ_CAPTURE) ? 2 : t;
            game_state = ST_OVER;
            if (done[t]) battle_log("%s: OBJECTIVE COMPLETE", t ? "AXIS" : "ALLIES");
            else battle_log("%s: OBJECTIVE LOST", t ? "ALLIES" : "AXIS");
            return;
        }
    }
    if (battle_time >= cb->limit_min * 60.0f) {
        camp_timeout = true;
        winner = cb->tout;
        game_state = ST_OVER;
        battle_log("THE TIME LIMIT (%d MIN) IS REACHED", (int)(cb->limit_min + 0.5f));
    }
}
