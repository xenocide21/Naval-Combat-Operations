/*
 * Naval Combat Operations - online play over NetCart (see NETPLAY.md).
 */
#include <libdragon.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "netplay.h"
#include "save.h"
#include "sim.h"
#include "menu.h"
#include "hud.h"
#include "audio.h"
#include "damage.h"
#include "sub.h"
#include "shipsel.h"
#include "torpedo.h"
#include "air.h"

int net_role = NET_OFF;
uint8_t net_fire_count, net_sec_count, net_torp_count, net_dc_count, net_air_count;

/* ---------------------------------------------------------------- network play
 * Orion NetCart sessions: up to 4 consoles, one player each, one screen each.
 * The host (the console that created the invite) runs the battle: AI, physics,
 * gunnery and damage. Clients send their commands (engine, rudder, aim and
 * fire presses) every frame, and receive the host's ship states 15 times a
 * second plus every shot fired. Between states a client moves the ships on
 * itself and eases them toward the host's figures, so motion stays smooth
 * with internet latency. Packet layouts: NETPLAY.md. */
enum { PK_START = 'G', PK_CMD = 'C', PK_PICK = 'P', PK_SETUP = 'U',
       PK_STATE = 'S', PK_SHOTS = 'F', PK_TORPS = 'T', PK_DCS = 'D', PK_LOBBY = 'L', PK_AIR = 'A', PK_REPORT = 'R' };

int setup_class[NET_MAX_NODES];
static upg_t setup_upg[NET_MAX_NODES];   /* the upgrades of each seat's picked ship (host) */
static uint8_t setup_hull[NET_MAX_NODES]; /* and which ship of the class */
unsigned setup_conf;
bool setup_mine_conf;
uint8_t setup_round;
bool net_night;

int my_node = -1;
static int host_node = -1;
static int node_ship[NET_MAX_NODES] = { -1, -1, -1, -1 };
static unsigned net_session_peers;          /* nodes in the running battle */
static float net_state_timer;
float net_msg_timer;
static uint16_t net_state_seq, net_last_seq;
static bool net_have_seq;
static uint8_t host_last_fire[NET_MAX_NODES], host_last_sec[NET_MAX_NODES], host_last_torp[NET_MAX_NODES], host_last_dc[NET_MAX_NODES], host_last_air[NET_MAX_NODES];
static float net_air_timer;
char net_msg[40];

typedef struct { uint8_t b[NET_MTU]; int n; } pk_t;
static void pk_u8(pk_t *p, unsigned v) { if (p->n < NET_MTU) p->b[p->n++] = (uint8_t)v; }
static void pk_u16(pk_t *p, unsigned v) { pk_u8(p, v >> 8); pk_u8(p, v); }
static void pk_f32(pk_t *p, float f) { uint32_t u; memcpy(&u, &f, 4); pk_u16(p, u >> 16); pk_u16(p, u & 0xFFFF); }

typedef struct { const uint8_t *b; int n, i; } rd_t;
static unsigned rd_u8(rd_t *r) { return r->i < r->n ? r->b[r->i++] : 0; }
static unsigned rd_u16(rd_t *r) { unsigned h = rd_u8(r); return (h << 8) | rd_u8(r); }
static void pk_u24(pk_t *p, unsigned v) { pk_u8(p, v >> 16); pk_u16(p, v & 0xFFFF); }
static unsigned rd_u24(rd_t *r) { unsigned h = rd_u8(r); return (h << 16) | rd_u16(r); }
static float rd_f32(rd_t *r) { uint32_t u = (uint32_t)rd_u16(r) << 16; u |= rd_u16(r); float f; memcpy(&f, &u, 4); return f; }

void net_message(const char *m) { snprintf(net_msg, sizeof(net_msg), "%s", m); net_msg_timer = 4.0f; sfx_ui(UI_ALERT); }

/* ---- shots fired on the host, forwarded to clients ---- */
typedef struct { uint8_t owner, big; float dmg, x, y, z, vx, vy, vz; } shot_ev_t;
static shot_ev_t shot_q[40];
static int shot_qn;

void net_queue_shot(int idx)
{
    if (shot_qn >= 40) return;
    const shell_t *sh = &shells[idx];
    shot_q[shot_qn++] = (shot_ev_t){ (uint8_t)sh->owner, (uint8_t)(sh->big | (sh->bomb << 1)), sh->dmg, sh->x, sh->y, sh->z, sh->vx, sh->vy, sh->vz };
}

static void net_flush_shots(void)
{
    if (!shot_qn) return;
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_SHOTS); pk_u8(&p, shot_qn);
    for (int i = 0; i < shot_qn; i++) {
        const shot_ev_t *e = &shot_q[i];
        pk_u8(&p, e->owner); pk_u8(&p, e->big); pk_f32(&p, e->dmg);
        pk_f32(&p, e->x); pk_f32(&p, e->y); pk_f32(&p, e->z);
        pk_f32(&p, e->vx); pk_f32(&p, e->vy); pk_f32(&p, e->vz);
    }
    net_send(NET_BROADCAST, p.b, p.n);
    shot_qn = 0;
}

static void net_client_spawn_shots(rd_t *r)
{
    int n = rd_u8(r), first = -1, last = -1;
    int mine = player_ship[0];
    for (int k = 0; k < n; k++) {
        shot_ev_t e;
        e.owner = rd_u8(r); e.big = rd_u8(r); e.dmg = rd_f32(r);
        e.x = rd_f32(r); e.y = rd_f32(r); e.z = rd_f32(r);
        e.vx = rd_f32(r); e.vy = rd_f32(r); e.vz = rd_f32(r);
        if (e.owner >= num_ships) continue;
        for (int i = 0; i < MAX_SHELLS; i++) {
            if (shells[i].active) continue;
            shells[i] = (shell_t){ .active = true, .x = e.x, .y = e.y, .z = e.z, .vx = e.vx, .vy = e.vy, .vz = e.vz,
                                   .owner = e.owner, .dmg = e.dmg, .big = e.big & 1, .bomb = (e.big >> 1) & 1,
                                   .ox = e.x, .oz = e.z, .heard = (e.big >> 1) & 1 };
            if (e.big >> 1) break;                  /* a bomb: no gun flash or report */
            if (e.big) spawn_particle(P_FLASH, e.x, e.y + 0.5f, e.z);
            {   /* the host only sends the shell: the gun's size comes from the ship */
                const shipclass_t *c = ships[e.owner].c;
                sfx_gun(e.owner, e.x, e.z, e.big ? c->caliber_mm : c->sec_gun[0].caliber_mm, e.big);
            }
            if (e.owner == mine && e.big) { if (first < 0) first = i; last = i; }
            break;
        }
    }
    if (first >= 0) consider_bullet_cam(mine, first, last);
}

/* ---- torpedoes launched on the host, forwarded to clients ---- */
static torp_t torp_q[16];
static int torp_qn;

void net_queue_torp(int idx)
{
    if (torp_qn < 16) torp_q[torp_qn++] = torps[idx];
}

static void net_flush_torps(void)
{
    if (!torp_qn) return;
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_TORPS); pk_u8(&p, torp_qn);
    for (int i = 0; i < torp_qn; i++) {
        const torp_t *t = &torp_q[i];
        pk_u8(&p, t->owner); pk_u8(&p, t->wakeless);
        pk_f32(&p, t->x); pk_f32(&p, t->z); pk_f32(&p, t->h); pk_f32(&p, t->v); pk_f32(&p, t->left); pk_f32(&p, t->dmg);
    }
    net_send(NET_BROADCAST, p.b, p.n);
    torp_qn = 0;
}

static void net_client_spawn_torps(rd_t *r)
{
    int n = rd_u8(r);
    for (int k = 0; k < n; k++) {
        unsigned owner = rd_u8(r), wakeless = rd_u8(r);
        float x = rd_f32(r), z = rd_f32(r), h = rd_f32(r), v = rd_f32(r), left = rd_f32(r), dmg = rd_f32(r);
        if (owner < (unsigned)num_ships) torp_spawn((int)owner, x, z, h, v, left, dmg, wakeless != 0);
    }
}

/* ---- depth charges dropped on the host, forwarded to clients ---- */
static dc_t dc_q[24];
static int dc_qn;

void net_queue_dc(int idx)
{
    if (dc_qn < 24) dc_q[dc_qn++] = dcs[idx];
}

static void net_flush_dcs(void)
{
    if (!dc_qn) return;
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_DCS); pk_u8(&p, dc_qn);
    for (int i = 0; i < dc_qn; i++) {
        const dc_t *d = &dc_q[i];
        pk_u8(&p, d->owner); pk_f32(&p, d->x); pk_f32(&p, d->z); pk_u8(&p, (unsigned)clampf(d->set, 0.0f, 255.0f));
    }
    net_send(NET_BROADCAST, p.b, p.n);
    dc_qn = 0;
}

static void net_client_spawn_dcs(rd_t *r)
{
    int n = rd_u8(r);
    for (int k = 0; k < n; k++) {
        unsigned owner = rd_u8(r);
        float x = rd_f32(r), z = rd_f32(r), set = (float)rd_u8(r);
        if (owner < (unsigned)num_ships) dc_spawn((int)owner, x, z, set);
    }
}

/* ---- starting a session battle ---- */
static int node_class[NET_MAX_NODES] = { -1, -1, -1, -1 };   /* host: each console's ship pick */

/* Start a session battle from fleet_class (filled by the host's plan, or by
 * the START packet on a client). */
static void new_game_net(int per_team, unsigned peers)
{
    shipsel_close();
    start_battle(per_team);                 /* all ships AI to begin with */
    g_night = net_night;                    /* the host's choice: everyone sees the same dark */
    per_team = num_ships / 2;
    for (int n = 0; n < NET_MAX_NODES; n++) {
        node_ship[n] = -1;
        if (!(peers & (1u << n))) continue;
        int idx = (n & 1) * per_team + (n >> 1);   /* same layout as split screen */
        node_ship[n] = idx;
        ships[idx].ai = false;                     /* a person commands it */
        ships[idx].player = -1;
        host_last_fire[n] = host_last_sec[n] = host_last_torp[n] = host_last_dc[n] = host_last_air[n] = 0;
    }
    num_players = 1;
    player_ship[0] = node_ship[my_node] >= 0 ? node_ship[my_node] : 0;
    ships[player_ship[0]].player = 0;
    net_session_peers = peers;
    net_fire_count = net_sec_count = net_torp_count = net_dc_count = net_air_count = 0;
    net_state_timer = 0.0f;
    net_have_seq = false;
    shot_qn = 0;
    torp_qn = 0;
    dc_qn = 0;
}

void net_host_start(void)
{
    unsigned peers = net_peers();
    int team_humans[2] = { 0, 0 };
    for (int n = 0; n < NET_MAX_NODES; n++) if (peers & (1u << n)) team_humans[n & 1]++;
    int per_team = team_humans[0] > team_humans[1] ? team_humans[0] : team_humans[1];
    if (per_team < 1) per_team = 1;
    /* everyone's pick from battle setup */
    for (int n = 0; n < NET_MAX_NODES; n++) node_class[n] = setup_class[n];
    int human[MAX_SHIPS];
    for (int i = 0; i < MAX_SHIPS; i++) human[i] = -1;
    for (int n = 0; n < NET_MAX_NODES; n++) {
        if (!(peers & (1u << n))) continue;
        int c = node_class[n];
        if (c < 0 || c >= NUM_CLASSES || !SHIPS[c].playable || SIDE_OF_NATION(SHIPS[c].nation) != (n & 1))
            c = player_class[n];                    /* no valid pick heard: that seat's default */
        human[(n & 1) * per_team + (n >> 1)] = c;
    }
    plan_fleets(per_team, human);
    /* each person's ship sails with her upgrades, unless the host chose stock ships */
    setup_upg[my_node] = save_upg_of(setup_class[my_node], player_hull[0]);
    setup_hull[my_node] = (uint8_t)player_hull[0];
    save_load_upgrades();                           /* the host captain's stock choice */
    memset(fleet_upg, 0, sizeof(fleet_upg));
    memset(fleet_hull, 0, sizeof(fleet_hull));
    for (int n = 0; n < NET_MAX_NODES; n++) {
        int idx = (n & 1) * per_team + (n >> 1);
        if (!(peers & (1u << n)) || human[idx] != setup_class[n]) continue;
        if (!stock_ships) fleet_upg[idx] = setup_upg[n] & UPG_BITS;
        fleet_hull[idx] = setup_hull[n] < class_hulls(setup_class[n]) ? setup_hull[n] : 0;
    }
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_START); pk_u8(&p, NET_VERSION); pk_u8(&p, per_team); pk_u8(&p, peers); pk_u8(&p, g_map_index | (net_night ? 0x80 : 0));
    for (int i = 0; i < per_team * 2; i++) { pk_u8(&p, fleet_class[i]); pk_u8(&p, fleet_hull[i]); pk_u24(&p, fleet_upg[i]); }
    net_send(NET_BROADCAST, p.b, p.n);
    new_game_net(per_team, peers);
}

/* ---- client -> host: commands ---- */
static void net_send_cmd(void)
{
    const ship_t *s = &ships[player_ship[0]];
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_CMD);
    pk_u8(&p, s->telegraph);
    pk_f32(&p, s->rudder);
    pk_f32(&p, s->aim_rel);
    pk_f32(&p, s->aim_elev);
    pk_u8(&p, net_fire_count);
    pk_u8(&p, net_sec_count);
    pk_u8(&p, net_torp_count);
    pk_u8(&p, s->tt_set);
    pk_u8(&p, s->depth_cmd); pk_u8(&p, net_dc_count); pk_u8(&p, s->dc_set);
    /* a carrier's air order: what, where, and a count so each is given once */
    pk_u8(&p, net_air_count); pk_u8(&p, s->order); pk_f32(&p, s->cur_x); pk_f32(&p, s->cur_z);
    net_send(host_node, p.b, p.n);
}

static void net_host_apply_cmd(int node, rd_t *r)
{
    int si = node_ship[node];
    if (si < 0 || si >= num_ships) return;
    ship_t *s = &ships[si];
    unsigned tele = rd_u8(r);
    float rud = rd_f32(r), arel = rd_f32(r), aelev = rd_f32(r);
    uint8_t fire = rd_u8(r), sec = rd_u8(r), torp = rd_u8(r), set = rd_u8(r);
    uint8_t depth = rd_u8(r), dc = rd_u8(r), dcset = rd_u8(r);
    uint8_t air = rd_u8(r), order = rd_u8(r);
    float ox = rd_f32(r), oz = rd_f32(r);
    if (s->sinking || s->ai) return;
    if (host_last_air[node] != air) {
        host_last_air[node] = air;
        if (order < NUM_ORDERS) air_order(si, order, clampf(ox, -MAP_HALF, MAP_HALF), clampf(oz, -MAP_HALF, MAP_HALF));
    }
    if (tele < NUM_TELEGRAPH) s->telegraph = tele;
    s->rudder = clampf(rud, -1.0f, 1.0f);
    s->aim_rel = wrap_angle(arel);
    s->aim_elev = clampf(aelev, 0.0f, DEG2RAD(45.0f));
    for (int k = 0; k < 4 && host_last_fire[node] != fire; k++) { host_last_fire[node]++; fire_main(si); }
    host_last_fire[node] = fire;
    for (int k = 0; k < 4 && host_last_sec[node] != sec; k++) { host_last_sec[node]++; fire_secondary(si); }
    host_last_sec[node] = sec;
    if (s->c->torp && set < s->c->torp->nset) s->tt_set = set;
    for (int k = 0; k < 4 && host_last_torp[node] != torp; k++) { host_last_torp[node]++; launch_torpedoes(si, s->h + s->aim_rel); }
    host_last_torp[node] = torp;
    if (is_sub(s) && depth != s->depth_cmd) sub_order_depth(s, depth);
    if (s->c->dc && dcset < s->c->dc->nset) s->dc_set = dcset;
    for (int k = 0; k < 4 && host_last_dc[node] != dc; k++) { host_last_dc[node]++; dc_pattern(si); }
    host_last_dc[node] = dc;
}

/* ---- host -> clients: aircraft, 5 times a second ---- */
static void net_send_air(void)
{
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_AIR);
    int n = 0;
    for (int i = 0; i < MAX_FLIGHTS; i++) n += flights[i].active;
    pk_u8(&p, n);
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *f = &flights[i];
        if (!f->active) continue;
        pk_u8(&p, i); pk_u8(&p, f->owner); pk_u8(&p, f->sq); pk_u8(&p, f->planes);
        pk_u8(&p, f->mission | (f->state << 4)); pk_u8(&p, (uint8_t)f->target);
        pk_f32(&p, f->x); pk_f32(&p, f->z);
        pk_u16(&p, (unsigned)clampf(f->y * 100.0f, 0.0f, 65535.0f));
        pk_u16(&p, (unsigned)((wrap_angle(f->h) + PI_F) * 10000.0f));
        pk_u16(&p, (unsigned)clampf(f->v * 100.0f, 0.0f, 65535.0f));
    }
    /* the carriers' squadrons: ready, rearming; launching; flight deck */
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        if (s->c->type != TYPE_CV) continue;
        pk_u8(&p, i);
        for (int q = 0; q < MAX_SQUADRONS; q++) { pk_u8(&p, s->sq_ready[q]); pk_u8(&p, s->sq_rearm[q]); }
        pk_u8(&p, (uint8_t)s->launch_fl); pk_u8(&p, s->launch_left);
        pk_u8(&p, (unsigned)clampf(s->deck_t, 0.0f, 255.0f));
    }
    pk_u8(&p, 0xFF);
    net_send(NET_BROADCAST, p.b, p.n);
}

static void net_client_apply_air(rd_t *r)
{
    bool seen[MAX_FLIGHTS] = { 0 };
    int n = rd_u8(r);
    for (int k = 0; k < n; k++) {
        unsigned i = rd_u8(r), owner = rd_u8(r), sq = rd_u8(r), planes = rd_u8(r), ms = rd_u8(r), tgt = rd_u8(r);
        float x = rd_f32(r), z = rd_f32(r);
        float y = rd_u16(r) / 100.0f, h = rd_u16(r) / 10000.0f - PI_F, v = rd_u16(r) / 100.0f;
        if (i >= MAX_FLIGHTS || owner >= (unsigned)num_ships || sq >= MAX_SQUADRONS || !ships[owner].c->air[sq].ac) continue;
        flight_t *f = &flights[i];
        if (!f->active || f->owner != owner) { memset(f, 0, sizeof(*f)); f->x = x; f->z = z; f->foe = f->escort = f->guard = -1; }
        f->active = true; f->owner = (uint8_t)owner; f->team = (uint8_t)ships[owner].team; f->sq = (uint8_t)sq;
        if (planes < f->planes && f->state != FS_LAND) spawn_particle(P_EXPLOSION, f->x, f->y, f->z);   /* shot down */
        f->planes = (uint8_t)planes; f->mission = ms & 15; f->state = ms >> 4; f->target = (int8_t)tgt;
        /* ease toward the host's position, as ships do */
        f->x += (x - f->x) * 0.5f; f->z += (z - f->z) * 0.5f;
        f->y = y; f->h = h; f->v = v;
        seen[i] = true;
    }
    for (int i = 0; i < MAX_FLIGHTS; i++)
        if (flights[i].active && !seen[i]) {
            if (flights[i].state != FS_LAND && flights[i].state != FS_HOME) spawn_particle(P_EXPLOSION, flights[i].x, flights[i].y, flights[i].z);
            flights[i].active = false;
        }
    for (;;) {
        unsigned i = rd_u8(r);
        if (i == 0xFF || i >= (unsigned)num_ships || r->i >= r->n) break;
        ship_t *s = &ships[i];
        for (int q = 0; q < MAX_SQUADRONS; q++) { s->sq_ready[q] = rd_u8(r); s->sq_rearm[q] = rd_u8(r); }
        s->launch_fl = (int8_t)rd_u8(r); s->launch_left = rd_u8(r);
        s->deck_t = rd_u8(r);
    }
}

/* ---- host -> clients: state ---- */
static void net_send_state(void)
{
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_STATE);
    pk_u16(&p, ++net_state_seq);
    pk_u8(&p, game_state);
    pk_u8(&p, (uint8_t)(winner & 0xFF));
    pk_u8(&p, num_ships);
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        pk_f32(&p, s->x); pk_f32(&p, s->z); pk_f32(&p, s->h);
        pk_f32(&p, s->speed_kn); pk_f32(&p, s->rudder); pk_f32(&p, s->hp); pk_f32(&p, s->sink_t);
        pk_f32(&p, s->cur_elev); pk_f32(&p, s->aim_rel); pk_f32(&p, s->aim_elev);
        for (int t = 0; t < s->c->nturrets; t++) pk_f32(&p, s->tur[t].rel);   /* only the turrets she has */
        /* each gun's reload, in 1/20 s (the longest, Yamato's, is 10 s) */
        for (int g = 0; g < s->c->nguns; g++) {
            float rl = s->tur[s->c->gun_tur[g]].reload[s->c->gun_bar[g]];
            pk_u8(&p, (unsigned)clampf(rl * 20.0f + 0.5f, 0.0f, 255.0f));
        }
        for (int m = 0; m < s->c->nsec; m++)          /* each secondary mount, 1/20 s */
            pk_u8(&p, (unsigned)clampf(s->sec_reload[m] * 20.0f + 0.5f, 0.0f, 255.0f));
        pk_u8(&p, s->telegraph); pk_u8(&p, s->sinking); pk_u8(&p, s->next_gun); pk_u8(&p, (uint8_t)(s->target & 0xFF));
        /* damage */
        unsigned ts = 0;
        for (int t = 0; t < MAX_TURRETS; t++) ts |= (unsigned)(s->tur_state[t] & 3) << (t * 2);
        pk_u16(&p, ts);
        for (int t = 0; t < s->c->nturrets; t++) pk_u8(&p, (unsigned)clampf(s->tur_fix[t] + 0.5f, 0.0f, 255.0f));
        pk_u8(&p, (unsigned)clampf(s->speed_max * 255.0f + 0.5f, 0.0f, 255.0f));
        pk_u8(&p, (s->fire_t > 0.0f) | (s->flood_t > 0.0f) << 1 | (s->jam_t > 0.0f) << 2);
        pk_u8(&p, (uint8_t)(int8_t)clampf(s->jam_rudder * 127.0f, -127.0f, 127.0f));
        pk_u8(&p, (uint8_t)(int8_t)clampf(s->fire_z / (s->c->length * 0.5f) * 127.0f, -127.0f, 127.0f));
        for (int k = 0; k < NUM_SECTIONS; k++)
            pk_u8(&p, (unsigned)clampf(s->sect_dmg[k] / (s->c->hp / NUM_SECTIONS) * 100.0f + 0.5f, 0.0f, 255.0f));
        pk_u8(&p, (uint8_t)(s->last_hit_by & 0xFF));
        if (s->c->torp) {                         /* torpedoes: tubes loaded, reload (2 s units), spares, setting */
            pk_u8(&p, s->tt_n[0] | s->tt_n[1] << 4); pk_u8(&p, s->tt_n[2] | s->tt_n[3] << 4);
            pk_u8(&p, (unsigned)clampf(s->tt_reload_t * 0.5f + 0.99f, 0.0f, 255.0f));
            pk_u8(&p, s->tt_spare); pk_u8(&p, s->tt_set);
        }
        if (is_sub(s)) {                          /* depth (m), ordered depth + holed, battery */
            pk_u8(&p, (unsigned)clampf(s->depth + 0.5f, 0.0f, 255.0f));
            pk_u8(&p, s->depth_cmd | s->holed << 2);
            pk_u8(&p, (unsigned)clampf(s->battery * 255.0f + 0.5f, 0.0f, 255.0f));
        }
        if (s->c->dc) {                           /* charges left, setting, thrower reload (1/4 s), racks' queue */
            pk_u8(&p, s->dc_left); pk_u8(&p, s->dc_set);
            pk_u8(&p, (unsigned)clampf(s->dc_reload_t * 4.0f + 0.99f, 0.0f, 255.0f)); pk_u8(&p, s->dc_queue);
        }
    }
    pk_f32(&p, battle_time);
    net_send(NET_BROADCAST, p.b, p.n);
    if (game_state == ST_OVER) {                  /* the battle report's figures, in a packet of their own */
        pk_t q = { .n = 0 };
        pk_u8(&q, PK_REPORT);
        pk_u8(&q, num_ships);
        for (int i = 0; i < num_ships; i++) {
            const battle_stats_t *st = &ships[i].st;
            pk_u16(&q, st->shots); pk_u16(&q, st->hits); pk_u16(&q, st->sec_shots); pk_u16(&q, st->sec_hits);
            pk_f32(&q, st->dealt); pk_f32(&q, st->taken); pk_u8(&q, st->kills);
            pk_u8(&q, st->torps); pk_u8(&q, st->torp_hits);
            pk_u8(&q, st->dcs); pk_u8(&q, st->dc_hits);
            pk_u8(&q, st->bombs); pk_u8(&q, st->bomb_hits); pk_u8(&q, st->planes_lost); pk_u8(&q, st->planes_down);
            pk_f32(&q, st->dealt_h); pk_u8(&q, st->kills_h);
        }
        net_send(NET_BROADCAST, q.b, q.n);
    }
}

static void net_client_apply_state(rd_t *r)
{
    uint16_t seq = rd_u16(r);
    if (net_have_seq && (int16_t)(seq - net_last_seq) <= 0) return;   /* old or repeated */
    net_have_seq = true; net_last_seq = seq;
    int gs = rd_u8(r), win = (int8_t)rd_u8(r), n = rd_u8(r);
    if (n != num_ships) return;
    int mine = player_ship[0];
    for (int i = 0; i < n; i++) {
        ship_t *s = &ships[i];
        float x = rd_f32(r), z = rd_f32(r), h = rd_f32(r);
        float spd = rd_f32(r), rud = rd_f32(r), hp = rd_f32(r), sink_t = rd_f32(r);
        float elev = rd_f32(r), arel = rd_f32(r), aelev = rd_f32(r);
        float trel[MAX_TURRETS] = { 0 }, grl[MAX_GUNS];
        for (int t = 0; t < s->c->nturrets; t++) trel[t] = rd_f32(r);
        for (int g = 0; g < s->c->nguns; g++) grl[g] = rd_u8(r) / 20.0f;
        float sec[MAX_SEC_MOUNTS];
        for (int m = 0; m < s->c->nsec; m++) sec[m] = rd_u8(r) / 20.0f;
        unsigned tele = rd_u8(r), sinking = rd_u8(r), ng = rd_u8(r), tgt = rd_u8(r);
        unsigned ts = rd_u16(r);
        float fix[MAX_TURRETS] = { 0 };
        for (int t = 0; t < s->c->nturrets; t++) fix[t] = rd_u8(r);
        float smax = rd_u8(r) / 255.0f;
        unsigned flags = rd_u8(r);
        float jam_rud = (int8_t)rd_u8(r) / 127.0f, fire_z = (int8_t)rd_u8(r) / 127.0f * s->c->length * 0.5f;
        float sect[NUM_SECTIONS];
        for (int k = 0; k < NUM_SECTIONS; k++) sect[k] = rd_u8(r) / 100.0f * (s->c->hp / NUM_SECTIONS);
        unsigned lhb = rd_u8(r);
        if (s->c->torp) {
            unsigned a = rd_u8(r), b = rd_u8(r);
            s->tt_n[0] = a & 15; s->tt_n[1] = a >> 4; s->tt_n[2] = b & 15; s->tt_n[3] = b >> 4;
            s->tt_reload_t = rd_u8(r) * 2.0f;
            s->tt_spare = (uint8_t)rd_u8(r);
            unsigned set = rd_u8(r);
            if (i != mine && set < (unsigned)s->c->torp->nset) s->tt_set = (uint8_t)set;
        }
        if (is_sub(s)) {
            s->depth = (float)rd_u8(r);
            unsigned dc = rd_u8(r);
            if (i != mine) s->depth_cmd = (uint8_t)(dc & 3);
            if ((dc & 4) && !s->holed) damage_event(i, EV_HOLED, 0);
            s->holed = (dc & 4) != 0;
            if (s->holed) s->depth_cmd = DEPTH_SURFACE;
            s->battery = rd_u8(r) / 255.0f;
        }
        if (s->c->dc) {
            s->dc_left = (uint8_t)rd_u8(r);
            unsigned set = rd_u8(r);
            if (i != mine && set < (unsigned)s->c->dc->nset) s->dc_set = (uint8_t)set;
            s->dc_reload_t = rd_u8(r) * 0.25f;
            s->dc_queue = (uint8_t)rd_u8(r);
        }
        /* damage: take the host's figures and report what changed */
        s->last_hit_by = lhb < (unsigned)num_ships ? (int)lhb : -1;
        for (int t = 0; t < MAX_TURRETS; t++) {
            unsigned st = (ts >> (t * 2)) & 3, was = s->tur_state[t];
            if (st != was && t < s->c->nturrets) {
                if (st == TUR_OUT && was == TUR_OK) damage_event(i, EV_TUR_OUT, t);
                else if (st == TUR_WRECKED) damage_event(i, EV_TUR_WRECKED, t);
                else if (st == TUR_OK) damage_event(i, EV_TUR_BACK, t);
            }
            s->tur_state[t] = (uint8_t)st;
            s->tur_fix[t] = fix[t];
        }
        if (smax < s->speed_max - 0.02f) damage_event(i, EV_ENGINE, (int)(smax * 100.0f + 0.5f));
        s->speed_max = smax;
        bool fire = flags & 1, flood = flags & 2, jam = flags & 4;
        if (!sinking) {
            if (fire != (s->fire_t > 0.0f)) damage_event(i, fire ? EV_FIRE : EV_FIRE_OUT, 0);
            if (flood != (s->flood_t > 0.0f)) damage_event(i, flood ? EV_FLOOD : EV_FLOOD_OK, 0);
            if (jam != (s->jam_t > 0.0f)) damage_event(i, jam ? EV_JAM : EV_JAM_OK, 0);
        }
        s->fire_t = fire ? 1.0f : 0.0f; s->fire_z = fire_z;
        s->flood_t = flood ? 1.0f : 0.0f;
        s->jam_t = jam ? 1.0f : 0.0f; s->jam_rudder = jam_rud;
        for (int k = 0; k < NUM_SECTIONS; k++) s->sect_dmg[k] = sect[k];
        if (sinking && !s->sinking) damage_event(i, EV_SUNK, 0);
        /* ease toward the host's position; jump if far off */
        float ex = x - s->x, ez = z - s->z;
        if (ex * ex + ez * ez > 8.0f * 8.0f) { s->x = x; s->z = z; s->h = h; }
        else { s->x += ex * 0.35f; s->z += ez * 0.35f; s->h = wrap_angle(s->h + wrap_angle(h - s->h) * 0.35f); }
        s->speed_kn = spd;
        if (is_sub(s) && ship_submerged(s) && hp < s->hp - 0.01f && !sinking) damage_event(i, EV_DC, 0);
        if (i == mine && hp < s->hp - 0.01f) s->rumble_heavy = fmaxf(s->rumble_heavy, 0.45f);
        s->hp = hp;
        if (sinking && !s->sinking) s->sink_t = sink_t;
        s->sinking = sinking;
        s->cur_elev = elev;
        for (int t = 0; t < s->c->nturrets; t++) s->tur[t].rel = trel[t];
        for (int g = 0; g < s->c->nguns; g++) s->tur[s->c->gun_tur[g]].reload[s->c->gun_bar[g]] = grl[g];
        for (int m = 0; m < s->c->nsec; m++) s->sec_reload[m] = sec[m];
        s->next_gun = ng < (unsigned)s->c->nguns ? (int)ng : 0;
        if (i != mine) {                      /* our own controls stay local */
            s->telegraph = tele < NUM_TELEGRAPH ? tele : s->telegraph;
            s->rudder = rud;
            s->aim_rel = arel; s->aim_elev = aelev;
            s->target = (tgt < (unsigned)num_ships) ? (int)tgt : -1;
        }
    }
    battle_time = rd_f32(r);
    if (gs == ST_OVER && game_state == ST_PLAY) { game_state = ST_OVER; winner = win; }
}

/* host -> clients: each ship's figures for the battle report, once the battle is over */
static void net_client_apply_report(rd_t *r)
{
    unsigned n = rd_u8(r);
    if (n > (unsigned)num_ships) return;
    for (unsigned i = 0; i < n && r->i < r->n; i++) {
        battle_stats_t *st = &ships[i].st;
        st->shots = rd_u16(r); st->hits = rd_u16(r); st->sec_shots = rd_u16(r); st->sec_hits = rd_u16(r);
            st->dealt = rd_f32(r); st->taken = rd_f32(r); st->kills = rd_u8(r);
            st->torps = (uint8_t)rd_u8(r); st->torp_hits = (uint8_t)rd_u8(r);
            st->dcs = (uint8_t)rd_u8(r); st->dc_hits = (uint8_t)rd_u8(r);
            st->bombs = (uint8_t)rd_u8(r); st->bomb_hits = (uint8_t)rd_u8(r); st->planes_lost = (uint8_t)rd_u8(r); st->planes_down = (uint8_t)rd_u8(r);
            st->dealt_h = rd_f32(r); st->kills_h = (uint8_t)rd_u8(r);
    }
}

/* ---- receive ---- */
static void net_poll(void)
{
    static uint8_t buf[NET_MTU];
    int len, src;
    while ((len = net_recv(buf, sizeof(buf), &src)) > 0) {
        rd_t r = { buf, len, 1 };
        switch (buf[0]) {
        case PK_START:
            if (net_role == NET_CLIENT && game_state != ST_PLAY) {
                unsigned ver = rd_u8(&r), per_team = rd_u8(&r), peers = rd_u8(&r), map = rd_u8(&r);
                if (ver != NET_VERSION || per_team < 1 || per_team > MAX_SHIPS / 2) break;
                net_night = map & 0x80;
                set_map((int)(map & 0x7f));
                for (unsigned i = 0; i < per_team * 2; i++) {
                    unsigned c = rd_u8(&r);
                    fleet_class[i] = (c < NUM_CLASSES && SHIPS[c].playable) ? (int)c : 0;
                    unsigned h = rd_u8(&r);
                    fleet_hull[i] = (uint8_t)(h < (unsigned)class_hulls(fleet_class[i]) ? h : 0);
                    fleet_upg[i] = rd_u24(&r) & UPG_BITS;
                }
                new_game_net((int)per_team, peers);
            }
            break;
        case PK_PICK:                           /* a guest's ship choice in battle setup */
            if (net_role == NET_HOST && src < NET_MAX_NODES) {
                unsigned c = rd_u8(&r), conf = rd_u8(&r), round = rd_u8(&r);
                upg_t u = rd_u24(&r) & UPG_BITS;
                unsigned h = rd_u8(&r);
                if (c < NUM_CLASSES && SHIPS[c].playable && SIDE_OF_NATION(SHIPS[c].nation) == (src & 1)) {
                    setup_class[src] = (int)c;
                    setup_upg[src] = u;
                    setup_hull[src] = (uint8_t)(h < (unsigned)class_hulls(c) ? h : 0);
                }
                if (conf && round == setup_round) setup_conf |= 1u << src;
                else setup_conf &= ~(1u << src);
            }
            break;
        case PK_SETUP:                          /* the host's view of battle setup */
            if (net_role == NET_CLIENT && game_state == ST_TITLE) {
                unsigned round = rd_u8(&r), map = rd_u8(&r), conf = rd_u8(&r);
                if (round != setup_round) { setup_round = (uint8_t)round; setup_mine_conf = false; }
                net_night = map & 0x80;
                set_map((int)(map & 0x7f));
                for (int n = 0; n < NET_MAX_NODES; n++) {
                    unsigned c = rd_u8(&r);
                    if (n != my_node && c < NUM_CLASSES) setup_class[n] = (int)c;
                }
                setup_conf = conf;
                if (menu != M_NC_SETUP) menu = M_NC_SETUP;
            }
            break;
        case PK_CMD:
            if (net_role == NET_HOST && game_state == ST_PLAY && src < NET_MAX_NODES) net_host_apply_cmd(src, &r);
            break;
        case PK_STATE:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_apply_state(&r);
            break;
        case PK_REPORT:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_apply_report(&r);
            break;
        case PK_SHOTS:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_spawn_shots(&r);
            break;
        case PK_TORPS:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_spawn_torps(&r);
            break;
        case PK_DCS:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_spawn_dcs(&r);
            break;
        case PK_AIR:
            if (net_role == NET_CLIENT && game_state != ST_TITLE) net_client_apply_air(&r);
            break;
        case PK_LOBBY:                          /* host ended the result screen */
            if (net_role == NET_CLIENT) { game_state = ST_TITLE; menu = M_NC_SETUP; setup_mine_conf = false; }
            break;
        }
    }
}

/* Battle setup starts: everyone's ship back to their seat's default pick. */
static void setup_begin(void)
{
    set_p1_side(0);                         /* online, seats keep their sides: odd seats Axis */
    for (int n = 0; n < NET_MAX_NODES; n++) setup_class[n] = player_class[n];
    if (my_node >= 0) {
        int side = my_node & 1;
        if (SIDE_OF_NATION(SHIPS[player_class[0]].nation) != side || !save_can_sail(player_class[0])) {
            player_class[0] = next_class(side, player_class[my_node & 3], 0);
            if (SIDE_OF_NATION(SHIPS[player_class[0]].nation) != side) player_class[0] = next_class(side, player_class[0], 1);
            player_hull[0] = save_first_hull(player_class[0]);
        }
        setup_class[my_node] = player_class[0];
    }
    setup_conf = 0;
    setup_mine_conf = false;
    menu = M_NC_SETUP;
}

/* Our part in the NetCart session, from the device: once its lobby has
 * started, the battle setup and battle run as NET_HOST or NET_CLIENT.
 * Anything else is NET_OFF. */
static void net_update_role(void)
{
    int st = net_state();
    int role = NET_OFF;
    if (st == NS_GAME) role = net_is_host() ? NET_HOST : NET_CLIENT;
    if (role == NET_OFF && net_role != NET_OFF) {
        /* the session's game ended or was lost */
        if (game_state != ST_TITLE) { game_state = ST_TITLE; paused = false; }
        if (st == NS_HOSTING || st == NS_LOBBY) { menu = M_NC_LOBBY; net_message("BACK TO THE LOBBY"); }
        else { menu = M_NC; if (pending_cmd != NC_LEAVE && net_msg_timer <= 0.0f) net_message("CONNECTION LOST"); }
        my_node = host_node = -1;
    }
    if (role != NET_OFF) {
        my_node = net_node();
        host_node = net_host();
        if (net_role == NET_OFF) {             /* the lobby just started: battle setup */
            if (game_state != ST_TITLE) { game_state = ST_TITLE; paused = false; }
            net_role = role;
            setup_begin();
        }
    }
    net_role = role;
}

/* In a battle: hosts hand ships of departed players to the AI. */
static void net_check_peers(void)
{
    if (net_role != NET_HOST) return;
    unsigned peers = net_peers();
    for (int n = 0; n < NET_MAX_NODES; n++) {
        if ((net_session_peers & (1u << n)) && !(peers & (1u << n)) && node_ship[n] >= 0) {
            ships[node_ship[n]].ai = true;
            net_session_peers &= ~(1u << n);
            char m[40]; snprintf(m, sizeof(m), "PLAYER %d LEFT: AI TAKES OVER", n + 1);
            net_message(m);
        }
    }
}

void net_draw_message(void)
{
    if (net_role != NET_OFF && net_msg_timer > 0.0f)
        rdpq_text_printf(NULL, FONT_HUD, 160 - (int)strlen(net_msg) * 4, 90, "^02%s", net_msg);
}

/* Battle setup traffic: guests send their pick, the host sends everything. */
static void setup_traffic(float dt)
{
    static float t;
    t -= dt;
    if (t > 0.0f) return;
    t = 0.25f;
    pk_t p = { .n = 0 };
    if (net_role == NET_CLIENT) {
        pk_u8(&p, PK_PICK); pk_u8(&p, setup_class[my_node]); pk_u8(&p, setup_mine_conf); pk_u8(&p, setup_round);
        pk_u24(&p, save_upg_of(setup_class[my_node], player_hull[0]));
        pk_u8(&p, player_hull[0]);
        net_send(host_node, p.b, p.n);
    } else {
        unsigned peers = net_peers();
        if (setup_mine_conf) setup_conf |= 1u << my_node; else setup_conf &= ~(1u << my_node);
        setup_conf &= peers;
        pk_u8(&p, PK_SETUP); pk_u8(&p, setup_round); pk_u8(&p, g_map_index | (net_night ? 0x80 : 0)); pk_u8(&p, setup_conf);
        for (int n = 0; n < NET_MAX_NODES; n++) pk_u8(&p, setup_class[n]);
        net_send(NET_BROADCAST, p.b, p.n);
    }
}

/* Called once a frame before anything else. */
void net_frame_begin(float dt)
{
    if (net_msg_timer > 0.0f) { net_msg_timer -= dt; if (net_msg_timer < 0.0f) net_msg_timer = 0.0f; }
    if (!net_present()) { net_role = NET_OFF; return; }
    int err = net_error();
    if (err) { net_message(net_error_text(err)); net_clear_error(); }
    net_update_role();
    if (net_role == NET_OFF) return;
    net_poll();
    if (game_state == ST_PLAY) net_check_peers();
    if (game_state == ST_TITLE && menu == M_NC_SETUP) setup_traffic(dt);
}

/* Called once a frame after the simulation step. */
void net_frame_end(float dt)
{
    if (net_role == NET_OFF || game_state == ST_TITLE) return;
    if (net_role == NET_CLIENT) {
        if (game_state == ST_PLAY) net_send_cmd();
        return;
    }
    net_flush_shots();
    net_flush_torps();
    net_flush_dcs();
    net_state_timer -= dt;
    if (net_state_timer <= 0.0f) { net_send_state(); net_state_timer = 1.0f / 15.0f; }
    net_air_timer -= dt;
    if (net_air_timer <= 0.0f) { net_send_air(); net_air_timer = 0.2f; }
}

/* Host ends the result screen: everyone back to battle setup. */
void net_back_to_setup(void)
{
    pk_t p = { .n = 0 };
    pk_u8(&p, PK_LOBBY);
    net_send(NET_BROADCAST, p.b, p.n);
    game_state = ST_TITLE;
    setup_round++;
    setup_conf = 0;
    setup_mine_conf = false;
    menu = M_NC_SETUP;
}

