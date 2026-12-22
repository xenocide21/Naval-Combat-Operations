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

bool campaign_active;
int camp_battle, camp_side, camp_ship;
const char *const DIFF_NAME[NUM_DIFF] = { "EASY", "MEDIUM", "HARD" };

/* difficulty: the enemy's gunnery error, the damage the player's side takes,
 * and the pay */
static const float DIFF_ERR[NUM_DIFF]   = { 1.6f, 1.0f, 0.7f };
static const float DIFF_TAKEN[NUM_DIFF] = { 0.7f, 1.0f, 1.25f };
static const int   DIFF_PAY[NUM_DIFF]   = { 75, 100, 150 };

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
    return b >= 0 && b < 32 && (p->camp_won[side & 1] >> b) & 1;
}

static bool won_any(const profile_t *p, int b) { return camp_won(p, b, 0) || camp_won(p, b, 1); }

bool camp_open(const profile_t *p, int b)
{
    int prev = -1;
    for (int k = 0; k < b; k++) if (CAMP[k].theater == CAMP[b].theater) prev = k;
    return prev < 0 || won_any(p, prev);
}

bool camp_ship_unlocked(const profile_t *p, int cls, int hull)
{
    for (int b = 0; b < CAMP_N; b++) {
        if (!won_any(p, b)) continue;
        for (int s = 0; s < 2; s++)
            for (int k = 0; k < CAMP[b].n[s]; k++)
                if (CAMP[b].ships[s][k].cls == cls && CAMP[b].ships[s][k].hull == hull) return true;
    }
    return false;
}

void camp_record_win(profile_t *p)
{
    if (camp_battle >= 0 && camp_battle < 32) p->camp_won[camp_side & 1] |= 1u << camp_battle;
}

int camp_pay_pct(const profile_t *p)
{
    return DIFF_PAY[p->difficulty < NUM_DIFF ? p->difficulty : DIFF_MEDIUM];
}

void camp_start(int b, int side, int k)
{
    const cbattle_t *cb = &CAMP[b];
    campaign_active = true;
    camp_battle = b; camp_side = side; camp_ship = k;
    set_map(cb->map);
    battle_clear();
    int diff = cur_profile >= 0 ? profiles[cur_profile].difficulty : DIFF_MEDIUM;
    if (diff >= NUM_DIFF) diff = DIFF_MEDIUM;
    ai_err[side ^ 1] = DIFF_ERR[diff];
    dmg_taken[side] = DIFF_TAKEN[diff];
    num_ships = 0;
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < cb->n[t] && num_ships < MAX_SHIPS; i++) {
            const cship_t *c = &cb->ships[t][i];
            bool mine = t == side && i == k;
            upg_t u = 0;
            /* her captain's own upgrades, if the captain owns that very ship */
            if (mine && cur_profile >= 0 && !profiles[cur_profile].stock) u = save_upg_of(c->cls, c->hull);
            int idx = num_ships++;
            battle_spawn(idx, c->cls, c->hull, u, t, -c->x_km * 100.0f, c->z_km * 100.0f,
                         -DEG2RAD(c->heading_deg), c->knots, !mine);
            if (mine) {
                ships[idx].player = 0;
                player_ship[0] = idx;
                num_players = 1;
            }
        }
#ifdef AUTOTEST_SAVE
    /* test build (SAVETEST=1): the enemy starts nearly sunk, so the battle ends soon */
    for (int i = 0; i < num_ships; i++) if (ships[i].team != side) ships[i].hp = 2.0f;
#endif
    battle_go();
}

static bool alive(int i) { return i >= 0 && !ships[i].sinking; }

void camp_objective_text(int b, int side, char *buf, int n)
{
    const cbattle_t *cb = &CAMP[b];
    const cship_t *own = &cb->ships[side][0], *foe = &cb->ships[side ^ 1][0];
    switch (cb->obj[side]) {
    case OBJ_SINK_FLAG: snprintf(buf, n, "SINK %s", hull_name(foe->cls, foe->hull)); break;
    case OBJ_SINK_CV:   snprintf(buf, n, "SINK THE ENEMY CARRIERS"); break;
    case OBJ_SURVIVE:   snprintf(buf, n, "KEEP YOUR CARRIERS AFLOAT %d MINUTES", (int)cb->time_min); break;
    case OBJ_ESCAPE:    snprintf(buf, n, "GET %s 30 KM CLEAR", hull_name(own->cls, own->hull)); break;
    case OBJ_REACH:     snprintf(buf, n, "BRING %s TO %s", hull_name(own->cls, own->hull), cb->reach_name); break;
    default:            snprintf(buf, n, "SINK EVERY ENEMY SHIP"); break;
    }
}

/* The objectives, each frame (the usual "every ship sunk" check in main.c
 * runs too). */
void camp_update(void)
{
    if (!campaign_active || game_state != ST_PLAY) return;
    const cbattle_t *cb = &CAMP[camp_battle];
    int first[2] = { -1, -1 }, cv[2] = { 0, 0 }, cv_afloat[2] = { 0, 0 };
    for (int i = 0; i < num_ships; i++) {
        int t = ships[i].team;
        if (first[t] < 0) first[t] = i;
        if (ships[i].c->type == TYPE_CV) { cv[t]++; cv_afloat[t] += alive(i); }
    }
    for (int t = 0; t < 2; t++) {
        int f = first[t], ef = first[t ^ 1];
        bool won = false;
        switch (cb->obj[t]) {
        case OBJ_SINK_FLAG: won = ef >= 0 && !alive(ef); break;
        case OBJ_SINK_CV:   won = cv[t ^ 1] > 0 && cv_afloat[t ^ 1] == 0; break;
        case OBJ_SURVIVE:   won = battle_time >= cb->time_min * 60.0f && (cv[t] ? cv_afloat[t] > 0 : alive(f)); break;
        case OBJ_ESCAPE:
            if (alive(f) && battle_time > 60.0f) {
                float nearest = 1e9f;                      /* 30 km clear of every enemy: away */
                for (int i = 0; i < num_ships; i++) {
                    if (ships[i].team == t || ships[i].sinking) continue;
                    float dx = ships[i].x - ships[f].x, dz = ships[i].z - ships[f].z;
                    nearest = fminf(nearest, sqrtf(dx * dx + dz * dz));
                }
                won = nearest > 3000.0f;
            }
            break;
        case OBJ_REACH:
            if (alive(f)) {
                float dx = ships[f].x + cb->reach_e * 100.0f, dz = ships[f].z - cb->reach_n * 100.0f;
                won = dx * dx + dz * dz < 800.0f * 800.0f;
            }
            break;
        default: break;
        }
        if (won) { winner = t; game_state = ST_OVER; return; }
    }
}
