/*
 * AI battle simulator: runs the game's own simulation and AI (src/sim.c,
 * src/ai.c, src/battle.c, src/ships.c, src/maps.c) on a PC, with no
 * graphics or sound, to test the computer-controlled ships over many
 * battles in a few seconds.
 *
 *   make -C tools/aisim
 *   tools/aisim/aisim [options]
 *
 * Options:
 *   -n N        battles (default 20), seeds 1..N
 *   -s SEED     first seed (default 1)
 *   -m MAP      map 0-2, or -1 to cycle (default -1)
 *   -a LIST     Allied fleet, class letters: B battleship, C cruiser, D destroyer, V carrier, S submarine,
 *               e.g. -a BCD; nation by position alternates US/UK (default B)
 *   -x LIST     Axis fleet, same letters, alternating Germany/Japan (default B)
 *   -A CLASSES  Allied fleet by class index (nation*5+type), comma separated
 *   -X CLASSES  Axis fleet by class index
 *   -t SECONDS  time limit per battle in game seconds (default 900)
 *   -v          print a line every 10 s of each battle
 *   -l          one line per battle
 *   -d KM       start the fleets KM apart (default: the map's own, 45 km)
 *   -o          the Axis fleet uses the AI as it was before the rework (ai_old.c)
 *   -U HEX      the Allied ships' upgrades (src/game.h upg_t), e.g. -U 1fffff fully upgraded and refitted
 *   -c B        campaign battle B (index in CAMP[], src/campaign_data.c), every ship sailed by the
 *               computer to her side's objective; prints who won, how, and the battle's log
 *   -C          every campaign battle in turn (with -n seeds each): a table of results
 *   -P SIDE     campaign: the player's side (0 Allies, 1 Axis; default 0), sailed by the computer
 *               but with the difficulty applied as for a player on that side
 *   -D LEVEL    campaign difficulty 0 easy, 1 medium (default), 2 hard
 *   -J KM       campaign: nudge each ship under way by up to KM and 5 degrees at the start, per run
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../../src/battle.h"
#include "../../src/sim.h"
#include "../../src/save.h"

/* the save, which battle.c reads for player 1's ships: none here */
int cur_profile = -1;
profile_t profiles[SAVE_PROFILES];
int save_first_hull(int cls) { (void)cls; return 0; }

static upg_t upg_allies;
upg_t save_upg_of(int cls, int hull) { (void)cls; (void)hull; return upg_allies; }   /* campaign: the player's own ship (-U) */
#include "../../src/campaign.h"
#include "../../src/ai.h"
#include "../../src/netplay.h"
#include "../../src/audio.h"
#include "../../src/damage.h"
#include "../../src/air.h"

void ai_update_old(int si, float dt);
extern int aisim_events[EV_SUNK + 1];

/* ---- what the simulation needs from the parts left out ---- */
int net_role = NET_OFF;
void net_queue_shot(int i) { (void)i; }
void net_queue_torp(int i) { (void)i; }
void net_queue_dc(int i) { (void)i; }
float g_ro_x, g_ro_z, g_irs = 1.0f;
bool show_perf;
float perf_fps, perf_sim_ms, perf_gfx_ms;

/* ---- statistics, gathered through the sound hooks ---- */
static int st_main_shots[MAX_SHIPS], st_sec_shots[MAX_SHIPS];
static int st_main_hits[2], st_sec_hits[2];        /* hits scored by team */
static float st_dmg_taken[MAX_SHIPS];

void sfx_gun(int owner, float x, float z, float caliber_mm, bool main_battery)
{
    (void)x; (void)z; (void)caliber_mm;
    if (owner < 0 || owner >= MAX_SHIPS) return;
    if (main_battery) st_main_shots[owner]++; else st_sec_shots[owner]++;
}
void sfx_impact(int kind, float x, float z, bool big)
{
    if (kind != IMPACT_HIT) return;
    int best = -1; float bd = 1e30f;
    for (int i = 0; i < num_ships; i++) {
        float dx = ships[i].x - x, dz = ships[i].z - z, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    if (best < 0) return;
    int team = 1 - ships[best].team;
    if (big) st_main_hits[team]++; else st_sec_hits[team]++;
}
void sfx_ui(int what) { (void)what; }
void audio_start(void) {}
void audio_frame(float dt) { (void)dt; }

/* ---- fleets ---- */
static int parse_letters(const char *s, int side, int *out)
{
    static const int NAT[2][2] = { { NAT_US, NAT_UK }, { NAT_DE, NAT_JP } };
    int n = 0;
    for (; *s && n < MAX_SHIPS / 2; s++) {
        int type = *s == 'B' ? TYPE_BB : *s == 'C' ? TYPE_CR : *s == 'D' ? TYPE_DD : *s == 'S' ? TYPE_SS : *s == 'V' ? TYPE_CV : -1;
        if (type < 0) { fprintf(stderr, "unknown class letter %c\n", *s); exit(2); }
        out[n] = NAT[side][n & 1] * NUM_TYPES + type;
        n++;
    }
    return n;
}
static int parse_indices(const char *s, int *out)
{
    int n = 0;
    while (*s && n < MAX_SHIPS / 2) {
        out[n++] = atoi(s);
        while (*s && *s != ',') s++;
        if (*s == ',') s++;
    }
    return n;
}

/* One campaign battle, every ship the computer's: the winner (2 a draw, 3 unfinished). */
static int trace;
static int camp_pside;
static float jitter_km;
static int run_campaign(int b, int seed, bool print_log, float *len)
{
    srand(seed);
    camp_start(b, camp_pside, 0);
    /* the computer sails the player's ship too: as a computer ship, so she picks her own targets
       (a player's target follows the reticle) */
    for (int i = 0; i < num_ships; i++) { ships[i].ai = true; ships[i].player = -1; }
    /* -J: nudge each ship that is under way by up to jitter_km and 5 degrees, so the runs average over
       nearby lines of play rather than replay one (a person never sails the same line twice) */
    if (jitter_km > 0.0f)
        for (int i = 0; i < num_ships; i++) {
            ship_t *s = &ships[i];
            if (s->speed_kn < 0.5f) continue;                                  /* at anchor or stopped */
            float ox = s->x, oz = s->z;
            s->x += (rand() / (float)RAND_MAX * 2.0f - 1.0f) * jitter_km * 100.0f;
            s->z += (rand() / (float)RAND_MAX * 2.0f - 1.0f) * jitter_km * 100.0f;
            s->h += (rand() / (float)RAND_MAX * 2.0f - 1.0f) * 0.087f;
            for (int j = 0; j < NUM_ISLANDS; j++) {
                float dx = s->x - ISLANDS[j].x, dz = s->z - ISLANDS[j].z, r = ISLANDS[j].r + s->c->length * 0.5f;
                if (dx * dx + dz * dz < r * r) { s->x = ox; s->z = oz; break; }
            }
        }
    const float dt = 1.0f / 30.0f;   /* the game steps battles at 30 fps */
    float tmax = CAMP[b].limit_min * 60.0f + 5.0f;
    while (game_state == ST_PLAY && battle_time < tmax) {
        choose_targets();
        for (int i = 0; i < num_ships; i++) if (ships[i].ai) ai_update(i, dt);
        for (int i = 0; i < num_ships; i++) update_ship(&ships[i], dt);
        update_shells(dt);
        battle_time += dt;
        int afloat[2] = { 0, 0 };
        for (int i = 0; i < num_ships; i++)
            if (!(ships[i].sinking && ships[i].sink_t > 8.0f)) afloat[ships[i].team]++;
        if (afloat[0] == 0 || afloat[1] == 0) {
            game_state = ST_OVER;
            winner = afloat[0] == 0 && afloat[1] == 0 ? 2 : (afloat[0] == 0 ? 1 : 0);
        }
        camp_update(dt);
        static float next_tr;
        static float tr_step = 60.0f;
        if (battle_time < dt + 1e-4f) { const char *e = getenv("AISIM_TRACE_S"); tr_step = e ? (float)atof(e) : 60.0f; next_tr = tr_step; }
        if (print_log && trace && battle_time >= next_tr) {
            next_tr += tr_step;
            char a[48], x[48];
            camp_progress_text(0, a, sizeof(a)); camp_progress_text(1, x, sizeof(x));
            printf("    %4.1f min | Allies %-22s | Axis %-22s |", battle_time / 60.0f, a, x);
            for (int i = 0; i < num_ships; i++)
                printf(" %s %.0f%%@%.0f,%.0f %.0fkn o%d d%d/%d%s", ships[i].c->short_name, 100.0f * ships[i].hp / ships[i].c->hp,
                       -ships[i].x * 0.01f, ships[i].z * 0.01f, ships[i].speed_kn, ships[i].brain.ord * 100 + ships[i].telegraph * 10 + (ships[i].brain.backing > 0), ships[i].st.dcs, (int)ships[i].depth, ships[i].sinking ? "x" : "");
            printf("\n");
            for (int f = 0; f < MAX_FLIGHTS; f++)
                if (flights[f].active)
                    printf("      flight %d of %d m%d s%d planes %d tgt %d at %.0f,%.0f%s\n", f, flights[f].owner, flights[f].mission, flights[f].state,
                           flights[f].planes, flights[f].target, -flights[f].x * 0.01f, flights[f].z * 0.01f, flights[f].ghost ? " ghost" : "");
        }
    }
    *len = battle_time / 60.0f;
    if (print_log) {
        char a[48], x[48];
        camp_progress_text(0, a, sizeof(a)); camp_progress_text(1, x, sizeof(x));
        printf("  seed %d: %s after %.1f min%s | Allies %s | Axis %s\n", seed,
               game_state != ST_OVER ? "unfinished" : winner == 0 ? "ALLIES" : winner == 1 ? "AXIS" : "DRAW",
               *len, camp_timeout ? " (time)" : "", a, x);
        for (int k = 0; k < blog_n; k++) printf("      %5.1f min  %s\n", blog[k].t / 60.0f, blog[k].text);
        /* what the player's ship would be paid for a replay (no first-win bonus), as the game pays it */
        const ship_t *ps = &ships[player_ship[0]];
        int res = winner == 2 ? RES_DRAW : winner == ps->team ? RES_WIN : RES_LOSS;
        payout_t q;
        printf("    pay %u %s\n", (unsigned)pay_battle(&q, ps->c->idx, &ps->st, res, false, 0, camp_pay_pct(&profiles[cur_profile >= 0 ? cur_profile : 0])), ps->c->short_name);
    }
    return game_state != ST_OVER ? 3 : winner;
}

int main(int argc, char **argv)
{
    int camp = -1;
    bool camp_all = false;
    int battles = 20, seed0 = 1, map = -1, verbose = 0, lines = 0, old_axis = 0;
    float tmax = 900.0f, start_km = -1.0f;
    int fleet[2][MAX_SHIPS / 2], nf[2];
    nf[0] = parse_letters("B", 0, fleet[0]);
    nf[1] = parse_letters("B", 1, fleet[1]);
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(a, "-n")) { battles = atoi(v); i++; }
        else if (!strcmp(a, "-s")) { seed0 = atoi(v); i++; }
        else if (!strcmp(a, "-m")) { map = atoi(v); i++; }
        else if (!strcmp(a, "-t")) { tmax = (float)atof(v); i++; }
        else if (!strcmp(a, "-a")) { nf[0] = parse_letters(v, 0, fleet[0]); i++; }
        else if (!strcmp(a, "-x")) { nf[1] = parse_letters(v, 1, fleet[1]); i++; }
        else if (!strcmp(a, "-A")) { nf[0] = parse_indices(v, fleet[0]); i++; }
        else if (!strcmp(a, "-X")) { nf[1] = parse_indices(v, fleet[1]); i++; }
        else if (!strcmp(a, "-v")) verbose = 1;
        else if (!strcmp(a, "-l")) lines = 1;
        else if (!strcmp(a, "-o")) old_axis = 1;
        else if (!strcmp(a, "-U")) { upg_allies = (upg_t)strtoul(v, NULL, 16) & UPG_BITS; i++; }
        else if (!strcmp(a, "-d")) { start_km = (float)atof(v); i++; }
        else if (!strcmp(a, "-c")) { camp = atoi(v); i++; }
        else if (!strcmp(a, "-C")) camp_all = true;
        else if (!strcmp(a, "-J")) { jitter_km = (float)atof(v); i++; }
        else if (!strcmp(a, "-P")) { camp_pside = atoi(v) & 1; i++; }
        else if (!strcmp(a, "-D")) {            /* the difficulty, through a captain's profile */
            cur_profile = 0;
            profiles[0].difficulty = (uint8_t)atoi(v);
            i++;
        }
        else if (!strcmp(a, "-T")) trace = 1;
        else if (!strcmp(a, "-G")) {           /* check every campaign ship starts clear of land */
            ships_init();
            int bad = 0;
            for (int k = 0; k < CAMP_N; k++) {
                camp_start(k, 0, 0);
                for (int i = 0; i < num_ships; i++) {
                    const ship_t *s = &ships[i];
                    for (int j = 0; j < NUM_ISLANDS; j++) {
                        float dx = s->x - ISLANDS[j].x, dz = s->z - ISLANDS[j].z, r = ISLANDS[j].r + s->c->length * 0.5f;
                        if (dx * dx + dz * dz < r * r) {
                            printf("%s: %s at %.1f, %.1f km is on land\n", CAMP[k].name, s->c->short_name, -s->x * 0.01f, s->z * 0.01f);
                            bad++;
                            break;
                        }
                    }
                }
            }
            printf("%d ships on land\n", bad);
            return bad ? 1 : 0;
        }
        else if (!strcmp(a, "-L")) {           /* list the campaign: fleets, objectives, rewards */
            ships_init();
            for (int k = 0; k < CAMP_N; k++) {
                const cbattle_t *cb = &CAMP[k];
                printf("%s|%s|%s|%d|", cb->name, cb->date, cb->night ? "night" : "day", (int)cb->limit_min);
                for (int t = 0; t < 2; t++) {
                    for (int j = 0; j < cb->n[t]; j++) printf("%s%s", j ? ", " : "", hull_name(cb->ships[t][j].cls, cb->ships[t][j].hull));
                    printf("|%s|", cb->obj[t].text);
                }
                printf("%s|%s|%d\n", hull_name(cb->reward[0].cls, cb->reward[0].hull), hull_name(cb->reward[1].cls, cb->reward[1].hull), cb->bonus);
            }
            return 0;
        }
        else { fprintf(stderr, "unknown option %s (see the comment at the top of aisim.c)\n", a); return 2; }
    }
    if (camp >= 0 || camp_all) {
        ships_init();
        for (int b = camp_all ? 0 : camp; b < (camp_all ? CAMP_N : camp + 1); b++) {
            int res[4] = { 0, 0, 0, 0 }, tout = 0;
            float sum = 0.0f;
            if (!camp_all) printf("%s (%s): Allies '%s' / Axis '%s'\n", CAMP[b].name, CAMP[b].date, CAMP[b].obj[0].text, CAMP[b].obj[1].text);
            for (int k = 0; k < battles; k++) {
                float len;
                res[run_campaign(b, seed0 + k, !camp_all && (verbose || battles <= 5), &len)]++;
                tout += camp_timeout; sum += len;
            }
            printf("%-24s Allies %2d  Axis %2d  draws %2d  (time-outs %2d)  mean %.1f min of %.0f  history: %s\n", CAMP[b].name,
                   res[0], res[1], res[2], tout, sum / battles, CAMP[b].limit_min, CAMP[b].hist == 0 ? "Allies" : CAMP[b].hist == 1 ? "Axis" : "-");
        }
        return 0;
    }
    if (nf[0] != nf[1]) { fprintf(stderr, "both fleets need the same number of ships\n"); return 2; }
    int per_team = nf[0];

    ships_init();
    for (int t = 0; t < 2; t++)
        for (int k = 0; k < per_team; k++)
            if (fleet[t][k] < 0 || fleet[t][k] >= NUM_CLASSES || !SHIPS[fleet[t][k]].playable) {
                fprintf(stderr, "class %d is not playable\n", fleet[t][k]);
                return 2;
            }
    printf("%d battles, %d v %d:", battles, per_team, per_team);
    for (int t = 0; t < 2; t++) {
        printf(t ? "  vs " : " ");
        for (int k = 0; k < per_team; k++) printf("%s%s", k ? "," : "", SHIPS[fleet[t][k]].short_name);
    }
    printf("\n");

    int wins[3] = { 0, 0, 0 }, timeouts = 0;
    double sum_t = 0, sum_minr = 0, sum_secs = 0, sum_ground = 0, sum_edge = 0, sum_ram = 0;
    long tot_shots = 0, tot_hits = 0, tot_sec = 0, tot_sech = 0;
    long tot_torps[2] = { 0, 0 }, tot_torph[2] = { 0, 0 };
    long tot_dcs = 0, tot_dch = 0, subs = 0, subs_sunk = 0, sub_kills = 0;
    long cv[2] = {0}, cv_sunk[2] = {0}, cv_kills[2] = {0}, cv_bombs[2] = {0}, cv_bombh[2] = {0}, cv_torps[2] = {0}, cv_torph[2] = {0}, cv_lost[2] = {0}, aa_down[2] = {0};
    double cv_dealt[2] = {0};
    double sub_time[3] = { 0, 0, 0 };    /* time submarines spent surfaced, at periscope depth, deep */
    float bin_time[8] = { 0 };       /* time spent with the nearest enemy in each 5 km band */

    for (int b = 0; b < battles; b++) {
        srand(seed0 + b);
        set_map(map < 0 ? b % NUM_MAPS : map);
        for (int t = 0; t < 2; t++)
            for (int k = 0; k < per_team; k++) {
                fleet_class[t * per_team + k] = fleet[t][k];
                fleet_upg[t * per_team + k] = t == 0 ? upg_allies : 0;
            }
        start_battle(per_team);
        if (start_km > 0.0f)
            for (int i = 0; i < num_ships; i++) ships[i].z = (ships[i].team ? 0.5f : -0.5f) * start_km * 100.0f;
        memset(st_main_shots, 0, sizeof(st_main_shots)); memset(st_sec_shots, 0, sizeof(st_sec_shots));
        memset(st_main_hits, 0, sizeof(st_main_hits)); memset(st_sec_hits, 0, sizeof(st_sec_hits));
        memset(st_dmg_taken, 0, sizeof(st_dmg_taken));

        const float dt = 1.0f / 30.0f;   /* the game steps battles at 30 fps */
        float t = 0.0f, minr = 1e9f, next_log = 10.0f;
        int groundings = 0, edges = 0, rams = 0;
        float prev_speed[MAX_SHIPS];
        for (int i = 0; i < num_ships; i++) prev_speed[i] = ships[i].speed_kn;
        while (game_state == ST_PLAY && t < tmax) {
            choose_targets();
            for (int i = 0; i < num_ships; i++) {
                if (!ships[i].ai) continue;
                if (old_axis && ships[i].team == 1) ai_update_old(i, dt); else ai_update(i, dt);
            }
            for (int i = 0; i < num_ships; i++) {
                ship_t *s = &ships[i];
                float ox = s->x, oz = s->z;
                update_ship(s, dt);
                /* a stop from speed with the ship not moved: grounding, ramming or the map edge */
                if (!s->sinking && fabsf(prev_speed[i]) > 0.5f && s->speed_kn == 0.0f) {
                    float lim = MAP_HALF - 12.0f;
                    if (fabsf(ox) > lim - 2.0f || fabsf(oz) > lim - 2.0f) edges++;
                    else {
                        bool ship_contact = false;
                        for (int o = 0; o < num_ships; o++) {
                            if (o == i) continue;
                            float dx = ships[o].x - s->x, dz = ships[o].z - s->z;
                            if (dx * dx + dz * dz < (s->c->length + ships[o].c->length) * (s->c->length + ships[o].c->length) * 0.3f)
                                ship_contact = true;
                        }
                        if (ship_contact) rams++; else groundings++;
                        if (verbose)
                            printf("  t=%.1f %s stopped (%s) at %.0f,%.0f heading %.0f course %.0f rudder %.2f backing %.1f\n", t,
                                   s->c->short_name, ship_contact ? "ship" : "island", s->x, s->z, RAD2DEG(s->h),
                                   RAD2DEG(s->brain.course), s->rudder, s->brain.backing);
                    }
                }
                prev_speed[i] = s->speed_kn;
            }
            float hp0[MAX_SHIPS];
            for (int i = 0; i < num_ships; i++) hp0[i] = ships[i].hp;
            update_shells(dt);
            battle_time += dt;
            for (int i = 0; i < num_ships; i++) st_dmg_taken[i] += hp0[i] - ships[i].hp;

            /* nearest opposing pair, and time in each range band */
            float nearest = 1e9f;
            for (int i = 0; i < num_ships; i++) for (int j = 0; j < num_ships; j++) {
                if (ships[i].team != 0 || ships[j].team != 1 || ships[i].sinking || ships[j].sinking) continue;
                float dx = ships[i].x - ships[j].x, dz = ships[i].z - ships[j].z;
                float d = sqrtf(dx * dx + dz * dz);
                if (d < nearest) nearest = d;
            }
            if (nearest < 1e8f) {
                if (nearest < minr) minr = nearest;
                int band = (int)(nearest * 10.0f / 5000.0f);
                bin_time[band > 7 ? 7 : band] += dt;
            }

            for (int i = 0; i < num_ships; i++)
                if (ships[i].c->type == TYPE_SS && !ships[i].sinking)
                    sub_time[ships[i].depth < 4.0f ? 0 : ships[i].depth < 17.0f ? 1 : 2] += dt;
            int afloat[2] = { 0, 0 };
            for (int i = 0; i < num_ships; i++)
                if (!(ships[i].sinking && ships[i].sink_t > 8.0f)) afloat[ships[i].team]++;
            if (afloat[0] == 0 || afloat[1] == 0) {
                game_state = ST_OVER;
                winner = afloat[0] == 0 && afloat[1] == 0 ? 2 : (afloat[0] == 0 ? 1 : 0);
            }
            t += dt;
            if (verbose && t >= next_log) {
                next_log += 10.0f;
                printf("  t=%4.0f nearest %5.1f km |", t, nearest * 0.01f);
                for (int i = 0; i < num_ships; i++)
                {
                    printf(" %s %3.0f%% %4.1fkn want %4.1f sol %.2f%s", ships[i].c->short_name, 100.0f * ships[i].hp / ships[i].c->hp,
                           ships[i].speed_kn, ships[i].brain.want_range * 0.01f, ships[i].brain.sol, ships[i].sinking ? "x" : "");
                    if (ships[i].c->type == TYPE_SS)
                        printf(" [%.0fm bat %.0f%%%s]", ships[i].depth, ships[i].battery * 100.0f, ships[i].holed ? " holed" : "");
                    if (ships[i].c->dc) printf(" [dc %d hunt %d]", ships[i].dc_left, ships[i].brain.hunt - 1);
                    if (ships[i].c->type == TYPE_CV)
                        printf(" [air %d/%d/%d rearm %d/%d/%d]", ships[i].sq_ready[0], ships[i].sq_ready[1], ships[i].sq_ready[2],
                               ships[i].sq_rearm[0], ships[i].sq_rearm[1], ships[i].sq_rearm[2]);
                }
                printf("\n");
                for (int f = 0; f < MAX_FLIGHTS; f++)
                    if (flights[f].active)
                        printf("      flight %d %s m%d s%d planes %d tgt %d foe %d at %.0f,%.0f y %.0f\n", f, ships[flights[f].owner].c->air[flights[f].sq].ac->short_name,
                               flights[f].mission, flights[f].state, flights[f].planes, flights[f].target, flights[f].foe, flights[f].x, flights[f].z, flights[f].y);
            }
        }
        int w = game_state == ST_OVER ? winner : -1;
        if (w < 0) {
            timeouts++;
            /* on time, the side with more of its fleet's hit points left */
            float f[2] = { 0, 0 };
            for (int i = 0; i < num_ships; i++) f[ships[i].team] += ships[i].hp / ships[i].c->hp;
            w = f[0] > f[1] ? 0 : f[1] > f[0] ? 1 : 2;
        }
        wins[w]++;
        int shots = 0, sec = 0;
        for (int i = 0; i < num_ships; i++) { shots += st_main_shots[i]; sec += st_sec_shots[i]; }
        int hits = st_main_hits[0] + st_main_hits[1], sech = st_sec_hits[0] + st_sec_hits[1];
        tot_shots += shots; tot_hits += hits; tot_sec += sec; tot_sech += sech;
        for (int i = 0; i < num_ships; i++) { tot_torps[ships[i].team] += ships[i].st.torps; tot_torph[ships[i].team] += ships[i].st.torp_hits; }
        for (int i = 0; i < num_ships; i++) {
            tot_dcs += ships[i].st.dcs; tot_dch += ships[i].st.dc_hits;
            if (ships[i].c->type == TYPE_SS) { subs++; subs_sunk += ships[i].sinking; sub_kills += ships[i].st.kills; }
            if (ships[i].c->type == TYPE_CV) {
                int tm = ships[i].team;
                cv[tm]++; cv_sunk[tm] += ships[i].sinking; cv_kills[tm] += ships[i].st.kills;
                cv_bombs[tm] += ships[i].st.bombs; cv_bombh[tm] += ships[i].st.bomb_hits;
                cv_torps[tm] += ships[i].st.torps; cv_torph[tm] += ships[i].st.torp_hits;
                cv_lost[tm] += ships[i].st.planes_lost; cv_dealt[tm] += ships[i].st.dealt;
            }
            aa_down[ships[i].team] += ships[i].st.planes_down;
        }
        sum_t += t; sum_minr += minr; sum_ground += groundings; sum_edge += edges; sum_ram += rams;
        sum_secs += sec;
        if (lines)
            printf("seed %3d map %d: %s in %4.0f s%s, closest %4.1f km, main %4d shots %3d hits (%4.1f%%), sec %5d/%4d, ground %d edge %d ram %d | hp",
                   seed0 + b, g_map_index, w == 0 ? "Allies" : w == 1 ? "Axis  " : "draw  ", t, game_state == ST_OVER ? "" : " (time)",
                   minr * 0.01f, shots, hits, shots ? 100.0f * hits / shots : 0.0f, sec, sech, groundings, edges, rams);
        if (lines) {
            for (int i = 0; i < num_ships; i++) printf(" %s %.0f%%", ships[i].c->short_name, 100.0f * ships[i].hp / ships[i].c->hp);
            printf("\n");
        }
    }
    printf("Allies %d, Axis %d, draws %d, on time %d | mean length %.0f s, closest approach %.1f km\n",
           wins[0], wins[1], wins[2], timeouts, sum_t / battles, sum_minr / battles * 0.01);
    printf("main battery: %ld shots, %ld hits (%.1f%%) | secondaries: %ld rounds, %ld hits (%.1f%%)\n",
           tot_shots, tot_hits, tot_shots ? 100.0 * tot_hits / tot_shots : 0.0,
           tot_sec, tot_sech, tot_sec ? 100.0 * tot_sech / tot_sec : 0.0);
    printf("torpedoes: Allies %ld launched, %ld hits (%.1f%%) | Axis %ld launched, %ld hits (%.1f%%)\n",
           tot_torps[0], tot_torph[0], tot_torps[0] ? 100.0 * tot_torph[0] / tot_torps[0] : 0.0,
           tot_torps[1], tot_torph[1], tot_torps[1] ? 100.0 * tot_torph[1] / tot_torps[1] : 0.0);
    for (int tm = 0; tm < 2; tm++)
        if (cv[tm])
            printf("carriers (%s): %ld sailed, %ld sunk | bombs %ld, %ld hits | air torpedoes %ld, %ld hits | %ld ships sunk, damage %.0f | planes lost %ld; enemy planes downed by this side's guns %ld\n",
                   tm ? "Axis" : "Allies", cv[tm], cv_sunk[tm], cv_bombs[tm], cv_bombh[tm], cv_torps[tm], cv_torph[tm], cv_kills[tm], cv_dealt[tm], cv_lost[tm], aa_down[tm]);
    if (subs || tot_dcs) {
        double st = sub_time[0] + sub_time[1] + sub_time[2];
        printf("submarines: %ld sailed, %ld sunk, %ld ships sunk by them | surfaced %.0f%%, periscope %.0f%%, deep %.0f%% | depth charges %ld dropped, %ld damaging\n",
               subs, subs_sunk, sub_kills, st > 0 ? 100 * sub_time[0] / st : 0, st > 0 ? 100 * sub_time[1] / st : 0,
               st > 0 ? 100 * sub_time[2] / st : 0, tot_dcs, tot_dch);
    }
    printf("per battle: groundings %.2f, map edge %.2f, ship contacts %.2f\n",
           sum_ground / battles, sum_edge / battles, sum_ram / battles);
    static const char *EVN[] = { "turret out", "turret wrecked", "turret back", "fire", "fire out", "flooding",
                                 "flooding stopped", "engine hit", "steering jammed", "steering fixed", "torpedo hit", "hull holed", "depth charges", "sunk" };
    printf("damage reports per battle:");
    for (int e = 0; e <= EV_SUNK; e++) printf("%s %s %.1f", e ? "," : "", EVN[e], aisim_events[e] / (float)battles);
    printf("\n");
    float tot = 0; for (int i = 0; i < 8; i++) tot += bin_time[i];
    printf("range to nearest enemy:");
    for (int i = 0; i < 8; i++) printf(" %s%d km %.0f%%", i == 7 ? ">" : "", i == 7 ? 35 : i * 5 + 5, tot > 0 ? 100.0f * bin_time[i] / tot : 0.0f);
    printf("\n");
    return 0;
}
