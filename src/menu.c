/*
 * Naval Combat Operations - menus.
 */
#include <libdragon.h>
#include <stdio.h>
#include "menu.h"
#include "battle.h"
#include "netplay.h"
#include "hud.h"
#include "perf.h"
#include "audio.h"
#include "shipsel.h"
#include "gfx.h"

int menu = M_MAIN;
int pending_cmd;

/* ---------------------------------------------------------------- menus
 * Main menu: SINGLE PLAYER, SPLIT SCREEN, NETCART.
 * NetCart: host or join a lobby (the NetCart device runs it), then battle
 * setup (ships and map, run by this game), then the battle. */
static int menu_sel, nc_sel, scan_sel;
static bool scanned;

#define VERSION_LINE "ALPHA 0.10  BY XENOCIDE21"

/* The menus' backdrop: the dark sea with the name at the top and the footer
 * band, then the screen's heading in stencil letters. (The version line is
 * on the title screen.) */
static void menu_bg(const char *heading)
{
    if (!gfx_menu_bg()) {                       /* no art in the ROM: plain colours */
        rdpq_set_mode_fill(RGBA32(12, 22, 40, 255));
        rdpq_fill_rectangle(0, 0, 320, 240);
        rdpq_set_mode_fill(RGBA32(30, 60, 95, 255));
        rdpq_fill_rectangle(0, 196, 320, 240);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 160 - 23 * 3, 14, "^01NAVAL COMBAT OPERATIONS");
    }
    if (heading) gfx_head(160, 45, heading);
}

static void centre(int y, const char *fmt, const char *s)
{
    char line[48];
    snprintf(line, sizeof(line), fmt, s);
    int vis = 0;                            /* skip ^NN colour codes when centring */
    for (const char *c = line; *c; c++) { if (*c == '^' && c[1] && c[2]) { c += 2; continue; } vis++; }
    rdpq_text_printf(NULL, FONT_HUD, 160 - vis * 3, y, "%s", line);   /* the font is 6 px wide */
}

static void ship_line(int y, int cls, bool arrows)
{
    const shipclass_t *c = &SHIPS[cls];
    char line[48];
    snprintf(line, sizeof(line), arrows ? "< %s%s%s  %.0fKN %.1fKM >" : "%s%s%s  %.0fKN %.1fKM",
             c->name, c->hull_id[0] ? " " : "", c->hull_id, c->max_knots, c->range_km);
    centre(y, "%s", line);
}

static void map_line(int y, bool can_change)
{
    char line[48];
    snprintf(line, sizeof(line), can_change ? "MAP < %s >" : "MAP: %s", g_map->name);
    centre(y, "^01%s", line);
}

static void footer(const char *a, const char *b, const char *c)
{
    if (a) rdpq_text_printf(NULL, FONT_HUD, 8, 202, "%s", a);
    if (b) rdpq_text_printf(NULL, FONT_HUD, 8, 214, "%s", b);
    if (c) rdpq_text_printf(NULL, FONT_HUD, 8, 226, "%s", c);
}

static void draw_menu_message(int y)
{
    if (net_msg_timer > 0.0f) centre(y, "^02%s", net_msg);
}

static const char *seat_side(int n) { return (n & 1) ? "^02AXIS  " : "ALLIES"; }

static void render_menu(void)
{
    surface_t *disp = display_get();
    rdpq_attach(disp, NULL);
    char line[48];
    switch (menu) {
    case M_MAIN: {
        /* the title screen: the scene, the name, the three choices */
        if (gfx_title()) {
            gfx_logo(12, 8);
            centre(76, "^04%s", VERSION_LINE);
        } else {
            menu_bg(NULL);
        }
        static const char *ITEM[3] = { "SINGLE PLAYER", "SPLIT SCREEN", "NETCART" };
        gfx_panel(92, 98, 228, 146);
        for (int i = 0; i < 3; i++) {
            snprintf(line, sizeof(line), menu_sel == i ? "> %s <" : "%s", ITEM[i]);
            centre(113 + i * 13, menu_sel == i ? "^01%s" : "%s", line);
        }
        if (menu_sel == 2 && !net_present()) centre(160, "^02%s", "NO NETCART CONNECTED");
        draw_menu_message(160);
        gfx_panel(78, 216, 242, 234);
        centre(228, "%s", "UP/DN CHOOSE   A SELECT");
        break;
    }
    case M_SINGLE:
        menu_bg("SINGLE PLAYER");
        map_line(54, true);
        ship_line(66, player_class[0], true);
        centre(78, "%s", "YOUR FLEET AGAINST AN AI FLEET");
        draw_controls_panel(85, 84);
        rdpq_set_mode_standard();
        footer(NULL, NULL, "A SHIP SELECT  LT/RT MAP  START GO  B BACK");
        break;
    case M_SPLIT: {
        menu_bg("SPLIT SCREEN");
        map_line(54, true);
        for (int p = 0; p < MAX_PLAYERS; p++) {
            int y = 72 + p * 22;
            if (!joined[p]) {
                rdpq_text_printf(NULL, FONT_HUD, 24, y, "P%d %s  PRESS START TO JOIN", p + 1, seat_side(p));
                continue;
            }
            const shipclass_t *c = &SHIPS[player_class[p]];
            rdpq_text_printf(NULL, FONT_HUD, 24, y, "P%d %s  %s%s%s", p + 1, seat_side(p), c->name, c->hull_id[0] ? " " : "", c->hull_id);
            rdpq_text_printf(NULL, FONT_HUD, 96, y + 10, "%.0fKN  RANGE %.1fKM", c->max_knots, c->range_km);
        }
        int n = 0; for (int p = 0; p < MAX_PLAYERS; p++) n += joined[p];
        if (n < 2) centre(170, "%s", "PLAYERS 2-4: PRESS START TO JOIN");
        draw_menu_message(182);
        footer("EACH PLAYER: A SHIP SELECT, UP/DN NEXT SHIP", "P1: LT/RT MAP  START BEGIN  B BACK", "P2-P4: START TO JOIN OR LEAVE");
        break;
    }
    case M_NC:
        menu_bg("NETCART");
        if (!net_present()) {
            centre(70, "^02%s", "NO NETCART CONNECTED");
            centre(86, "%s", "PLUG IN A NETCART TO PLAY");
            centre(96, "%s", "WITH UP TO 4 CONSOLES");
            footer(NULL, "B BACK", NULL);
            break;
        }
        centre(58, "%s", "UP TO 4 CONSOLES, ONE PLAYER EACH");
        {
            static const char *ITEM[2] = { "HOST A GAME", "JOIN A GAME" };
            for (int i = 0; i < 2; i++) {
                snprintf(line, sizeof(line), nc_sel == i ? "> %s <" : "%s", ITEM[i]);
                centre(84 + i * 14, nc_sel == i ? "^01%s" : "%s", line);
            }
        }
        if (pending_cmd) centre(130, "%s", "PLEASE WAIT...");
        draw_menu_message(144);
        footer("UP/DN CHOOSE   A SELECT", "B BACK", NULL);
        break;
    case M_NC_SCAN: {
        menu_bg("JOIN A GAME");
        if (pending_cmd == NC_SCAN) { centre(90, "%s", "SEARCHING FOR GAMES..."); footer(NULL, "B BACK", NULL); break; }
        if (pending_cmd == NC_JOIN) { centre(90, "%s", "JOINING..."); break; }
        int n = net_lobby_count();
        if (n == 0) centre(60, "%s", "NO GAMES FOUND");
        if (n > 8) n = 8;
        for (int i = 0; i <= n; i++) {
            int y = 74 + i * 13;
            if (i == n) {
                snprintf(line, sizeof(line), scan_sel == i ? "> %s <" : "%s", "SEARCH AGAIN");
                centre(y + 6, scan_sel == i ? "^01%s" : "%s", line);
                break;
            }
            net_lobby_t lb;
            if (!net_lobby(i, &lb)) continue;
            snprintf(line, sizeof(line), "%s%-16s %d/%d %s", scan_sel == i ? "> " : "  ", lb.name, lb.players, lb.max_players,
                     lb.in_game ? "IN BATTLE" : "");
            rdpq_text_printf(NULL, FONT_HUD, 40, y, scan_sel == i ? "^01%s" : "%s", line);
        }
        draw_menu_message(182);
        footer("UP/DN CHOOSE   A JOIN", "B BACK", NULL);
        break;
    }
    case M_NC_LOBBY: {
        menu_bg("NETCART LOBBY");
        bool host = net_is_host();
        int me = net_node();
        unsigned peers = net_peers(), ready = net_ready_mask();
        centre(54, "%s", host ? "YOU ARE HOSTING" : "WAITING FOR THE HOST TO START");
        for (int n = 0; n < NET_MAX_NODES; n++) {
            int y = 72 + n * 14;
            net_player_t pl;
            if (!(peers & (1u << n)) || !net_player(n, &pl)) {
                rdpq_text_printf(NULL, FONT_HUD, 32, y, "%d  - OPEN -", n + 1);
                continue;
            }
            const char *st = n == net_host() ? "HOST" : (ready & (1u << n)) ? "^01READY" : "NOT READY";
            rdpq_text_printf(NULL, FONT_HUD, 32, y, "%d  %-16s %s%s", n + 1, pl.name, n == me ? "(YOU) " : "", st);
        }
        int np = bit_count(peers);
        bool all = (ready & peers) == peers;
        if (pending_cmd) centre(140, "%s", "PLEASE WAIT...");
        else if (host) centre(140, np < 2 ? "%s" : all ? "^01%s" : "%s",
                              np < 2 ? "WAITING FOR PLAYERS TO JOIN" : all ? "EVERYONE IS READY: PRESS START" : "WAITING FOR EVERYONE TO BE READY");
        else centre(140, (ready & (1u << me)) ? "^01%s" : "%s", (ready & (1u << me)) ? "YOU ARE READY" : "PRESS A WHEN YOU ARE READY");
        snprintf(line, sizeof(line), "PLAYERS %d/4   PING %dMS", np, net_rtt_ms());
        centre(156, "%s", line);
        draw_menu_message(172);
        if (host) footer("START BEGIN WHEN EVERYONE IS READY", "B CLOSE THE LOBBY", NULL);
        else footer("A READY / NOT READY", "B LEAVE", NULL);
        break;
    }
    case M_NC_SETUP: {
        menu_bg("BATTLE SETUP");
        bool host = net_role == NET_HOST;
        map_line(52, host && !setup_mine_conf);
        unsigned peers = net_peers();
        for (int n = 0; n < NET_MAX_NODES; n++) {
            int y = 68 + n * 22;
            if (!(peers & (1u << n))) { rdpq_text_printf(NULL, FONT_HUD, 16, y, "%d %s  -", n + 1, seat_side(n)); continue; }
            bool conf = n == my_node ? setup_mine_conf : (setup_conf >> n) & 1;
            const shipclass_t *c = &SHIPS[setup_class[n]];
            rdpq_text_printf(NULL, FONT_HUD, 16, y, "%s%d %s  %s%s%s", n == my_node ? "^01" : "", n + 1, seat_side(n),
                             c->name, c->hull_id[0] ? " " : "", c->hull_id);
            rdpq_text_printf(NULL, FONT_HUD, 88, y + 10, "%s%s", n == my_node ? "(YOU) " : "", conf ? "^01CONFIRMED" : "CHOOSING...");
        }
        bool all = (setup_conf | (setup_mine_conf ? 1u << my_node : 0)) == peers;
        if (host) centre(162, all ? "^01%s" : "%s", all ? "ALL CONFIRMED: PRESS START" : "WAITING FOR EVERYONE TO CONFIRM");
        else centre(162, "%s", setup_mine_conf ? "WAITING FOR THE HOST" : "CHOOSE YOUR SHIP AND CONFIRM");
        draw_menu_message(176);
        if (host) footer(setup_mine_conf ? "B CHANGE" : "A CHOOSE AND CONFIRM  LT/RT MAP", "START BEGIN THE BATTLE",
                         setup_mine_conf ? NULL : "B BACK TO THE LOBBY");
        else footer(setup_mine_conf ? "B CHANGE" : "A CHOOSE AND CONFIRM", setup_mine_conf ? NULL : "B LEAVE THE GAME", NULL);
        break;
    }
    }
#ifdef AUTOTEST
    {   /* test builds: memory in use, to keep an eye on display-list growth */
        heap_stats_t hs; sys_get_heap_stats(&hs);
        rdpq_text_printf(NULL, FONT_HUD, 220, 237, "HEAP %dK/%dK", hs.used / 1024, hs.total / 1024);
    }
#endif
    if (is_memory_expanded()) rdpq_text_printf(NULL, FONT_HUD, 296, 10, "^048MB");
    rdpq_detach_show();
}

/* A NetCart command finished. */
static void command_done(int cmd, int result)
{
    if (result != NET_OK) {
        net_message(net_error_text(result));
        if (cmd == NC_JOIN || cmd == NC_SCAN) scanned = true;
        return;
    }
    switch (cmd) {
    case NC_HOST: menu = M_NC_LOBBY; break;
    case NC_SCAN: scanned = true; scan_sel = 0; break;
    case NC_JOIN: menu = M_NC_LOBBY; break;
    case NC_LEAVE: menu = M_NC; break;
    default: break;
    }
}

static void start_cmd(int cmd, uint32_t a0)
{
    if (pending_cmd) return;
    if (net_command(cmd, a0, 0)) pending_cmd = cmd;
}

static void start_single(void)
{
    joined[0] = true;
    for (int p = 1; p < MAX_PLAYERS; p++) joined[p] = false;
    new_game(1);
}

/* One frame of the menus: input, then drawing. */
void menu_update(void)
{
    joypad_poll();
    joypad_buttons_t pr = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    if (pending_cmd) {
        int r = net_command_result();
        if (r != NET_RUNNING) { int c = pending_cmd; pending_cmd = 0; command_done(c, r); }
    }
#if (defined(AUTOTEST) || defined(PERFTEST)) && !defined(NET_TEST)
    static int frames;
    if (++frames > 90 && menu == M_MAIN) {
#ifdef PERFTEST
        joined[0] = true; new_game(5);
#else
        start_single();
#endif
        return;
    }
#endif
    /* ship select open over this menu: it takes its player's input and the screen */
    if (shipsel_is_open()) {
        if (menu == M_NC_SETUP && net_role == NET_OFF) shipsel_close();
        else {
            bool chose = shipsel_update();
            if (chose && menu == M_NC_SETUP) setup_mine_conf = true;   /* choosing confirms */
            if (menu == M_NC_SETUP) player_class[0] = setup_class[my_node];
            return;
        }
    }
    switch (menu) {
    case M_MAIN:
        if (pr.d_up)   menu_sel = (menu_sel + 2) % 3;
        if (pr.d_down) menu_sel = (menu_sel + 1) % 3;
        if (pr.a || pr.start) {
            if (menu_sel == 0) menu = M_SINGLE;
            else if (menu_sel == 1) { menu = M_SPLIT; joined[0] = true; }
            else { menu = M_NC; nc_sel = 0; }
        }
        break;
    case M_SINGLE:
        if (pr.d_left)  set_map(g_map_index - 1);
        if (pr.d_right) set_map(g_map_index + 1);
        if (pr.d_up)    player_class[0] = next_class(0, player_class[0], -1);
        if (pr.d_down)  player_class[0] = next_class(0, player_class[0], +1);
        if (pr.b) menu = M_MAIN;
        else if (pr.a) shipsel_open(0, 0, &player_class[0]);
        else if (pr.start) start_single();
        break;
    case M_SPLIT: {
        if (pr.d_left)  set_map(g_map_index - 1);
        if (pr.d_right) set_map(g_map_index + 1);
        for (int p = 0; p < MAX_PLAYERS; p++) {
            joypad_buttons_t b = p ? joypad_get_buttons_pressed((joypad_port_t)p) : pr;
            if (p > 0 && b.start) joined[p] = !joined[p];
            if (!joined[p]) continue;
            if (b.d_up)   player_class[p] = next_class(p & 1, player_class[p], -1);
            if (b.d_down) player_class[p] = next_class(p & 1, player_class[p], +1);
            if (b.a && !shipsel_is_open()) shipsel_open(p, p & 1, &player_class[p]);
        }
        int n = 0; for (int p = 0; p < MAX_PLAYERS; p++) n += joined[p];
        if (pr.b) menu = M_MAIN;
        else if (pr.start) {
            if (n < 2) net_message("NEED 2 OR MORE PLAYERS");
            else new_game(1);
        }
        break;
    }
    case M_NC:
        if (pr.b && !pending_cmd) { menu = M_MAIN; break; }
        if (!net_present()) break;
        if (pr.d_up || pr.d_down) nc_sel ^= 1;
        if ((pr.a || pr.start) && !pending_cmd) {
            if (nc_sel == 0) start_cmd(NC_HOST, NET_MAX_NODES);
            else { menu = M_NC_SCAN; scanned = false; scan_sel = 0; start_cmd(NC_SCAN, 1500); }
        }
        break;
    case M_NC_SCAN: {
        if (pr.b && pending_cmd != NC_JOIN) { menu = M_NC; break; }
        if (pending_cmd) break;
        int n = net_lobby_count(); if (n > 8) n = 8;
        if (pr.d_up)   scan_sel = (scan_sel + n) % (n + 1);
        if (pr.d_down) scan_sel = (scan_sel + 1) % (n + 1);
        if (pr.a || pr.start) {
            if (scan_sel >= n) start_cmd(NC_SCAN, 1500);
            else start_cmd(NC_JOIN, (uint32_t)scan_sel);
        }
        break;
    }
    case M_NC_LOBBY: {
        int st = net_state();
        if (st != NS_HOSTING && st != NS_LOBBY && !pending_cmd) { menu = M_NC; break; }
        if (pending_cmd) break;
        if (pr.b) { start_cmd(NC_LEAVE, 0); break; }
        if (net_is_host()) {
            unsigned peers = net_peers();
            if (pr.start) {
                if (bit_count(peers) < 2) net_message("WAITING FOR PLAYERS");
                else if ((net_ready_mask() & peers) != peers) net_message("NOT EVERYONE IS READY");
                else start_cmd(NC_START, 0);
            }
        } else if (pr.a) {
            start_cmd(NC_READY, (net_ready_mask() >> net_node()) & 1 ? 0 : 1);
        }
        break;
    }
    case M_NC_SETUP: {
        if (net_role == NET_OFF || pending_cmd) break;
        bool host = net_role == NET_HOST;
        if (!setup_mine_conf) {
            int side = my_node & 1;
            if (pr.d_up)   setup_class[my_node] = next_class(side, setup_class[my_node], -1);
            if (pr.d_down) setup_class[my_node] = next_class(side, setup_class[my_node], +1);
            if (host && (pr.d_left || pr.d_right)) {
                set_map(g_map_index + (pr.d_left ? -1 : 1));
                setup_round++; setup_conf = 0;        /* a new map: everyone confirms again */
            }
            if (pr.a) shipsel_open(0, side, &setup_class[my_node]);    /* choosing there confirms */
            else if (pr.b) start_cmd(host ? NC_END_GAME : NC_LEAVE, 0);
        } else if (pr.b) {
            setup_mine_conf = false;
        }
        player_class[0] = setup_class[my_node];
        if (host && pr.start) {
            unsigned peers = net_peers();
            unsigned conf = (setup_conf | (setup_mine_conf ? 1u << my_node : 0)) & peers;
            if (conf != peers) net_message("NOT EVERYONE HAS CONFIRMED");
            else net_host_start();
        }
        break;
    }
    }
    /* menu sounds, for whatever the press did on this screen */
    {
        bool join = false;
        if (menu == M_SPLIT)
            for (int p = 1; p < MAX_PLAYERS; p++) join |= joypad_get_buttons_pressed((joypad_port_t)p).start;
        if (pr.b) sfx_ui(UI_BACK);
        else if (pr.a || pr.start || join) sfx_ui(UI_SELECT);
        else if (pr.d_up || pr.d_down || pr.d_left || pr.d_right) sfx_ui(UI_MOVE);
    }
    if (shipsel_is_open()) return;          /* it draws from its next frame */
    if (game_state == ST_TITLE) render_menu();
}

