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
#include "save.h"
#include "campaign.h"
#include "sub.h"
#include "render.h"
#include <GL/gl.h>
#include <GL/gl_integration.h>
#include <string.h>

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
    char line[64];
    snprintf(line, sizeof(line), fmt, s);
    int vis = 0;                            /* skip ^NN colour codes when centring */
    for (const char *c = line; *c; c++) { if (*c == '^' && c[1] && c[2]) { c += 2; continue; } vis++; }
    rdpq_text_printf(NULL, FONT_HUD, 160 - vis * 3, y, "%s", line);   /* the font is 6 px wide */
}

static void ship_line(int y, int cls, int hull, bool arrows)
{
    const shipclass_t *c = &SHIPS[cls];
    char line[48];
    const char *hid = hull_id(cls, hull);
    snprintf(line, sizeof(line), arrows ? "< %s%s%s  %.0fKN %.1fKM >" : "%s%s%s  %.0fKN %.1fKM",
             hull_name(cls, hull), hid[0] ? " " : "", hid, c->max_knots, c->range_km);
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

static const char *side_name(int side) { return side ? "^02AXIS  " : "ALLIES"; }
static const char *seat_side(int n) { return side_name(n & 1); }          /* online seats */

/* ---------------------------------------------------------------- captains
 * CAPTAINS (from the title, or before a mode when no captain is chosen):
 * three slots. A on a slot opens its choices: sail as this captain, the
 * service record, rename, copy to the Controller Pak, delete; on an empty
 * slot, a new captain or one loaded from the Controller Pak. */
static int capt_sel, act_sel, after_capt = -1;   /* after_capt: the menu to go on to once a captain is chosen */
static bool del_confirm;
static char name_buf[SAVE_NAME_LEN + 1];
static int name_len, name_cx, name_cy, name_slot, name_rename;
static int rec_page, rec_slot;
static char pak_names[16][SAVE_NAME_LEN + 1];
static int pak_n, pak_sel;
static const char NAME_GRID[3][14] = { "ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "0123456789 .-" };

static const char *pname(const profile_t *p)
{
    static char b[SAVE_NAME_LEN + 1];
    memcpy(b, p->name, SAVE_NAME_LEN); b[SAVE_NAME_LEN] = 0;
    return b;
}

static int capt_actions(int slot, const char **items)
{
    if (profiles[slot].used) {
        items[0] = "SAIL AS THIS CAPTAIN"; items[1] = "SERVICE RECORD"; items[2] = "RENAME";
        items[3] = "COPY TO CONTROLLER PAK"; items[4] = "DELETE";
        return 5;
    }
    items[0] = "NEW CAPTAIN"; items[1] = "LOAD FROM CONTROLLER PAK";
    return 2;
}

static void open_name(int slot, bool rename)
{
    name_slot = slot; name_rename = rename;
    memset(name_buf, 0, sizeof(name_buf));
    name_len = 0;
    if (rename) { snprintf(name_buf, sizeof(name_buf), "%s", pname(&profiles[slot])); name_len = (int)strlen(name_buf); }
    name_cx = name_cy = 0;
    menu = M_NAME;
}

/* A captain is chosen: on to the mode that asked for one, or the title. */
/* The captain's dashboard (DASHBOARD on the title, once a captain is
 * chosen): her campaign, shipyard, ships to buy, NetCart battles and record.
 * Screens opened from it go back to it. */
static bool in_dash;
static int dash_sel;
static int home(void) { return in_dash && cur_profile >= 0 ? M_DASH : M_MAIN; }

static void captain_chosen(void)
{
    if (after_capt < 0) { in_dash = true; dash_sel = 0; }       /* chosen from the title: her dashboard */
    menu = after_capt >= 0 ? after_capt : M_DASH;
    if (menu == M_SPLIT) joined[0] = true;
    after_capt = -1;
}

static void draw_captains(void)
{
    menu_bg("CAPTAINS");
    if (!save_chip()) centre(56, "^02%s", "NO SAVE CHIP: RECORDS LAST UNTIL POWER OFF");
    else centre(56, "%s", after_capt >= 0 ? "CHOOSE A CAPTAIN TO KEEP YOUR RECORD" : "THREE CAPTAINS, EACH WITH A RECORD");
    for (int i = 0; i < SAVE_PROFILES; i++) {
        int y = 72 + i * 26;
        bool on = capt_sel == i;
        if (on) gfx_panel(36, y - 10, 284, y + 18);
        const profile_t *p = &profiles[i];
        if (!p->used) {
            rdpq_text_printf(NULL, FONT_HUD, 48, y, "%s%d  - EMPTY -", on ? "^01" : "", i + 1);
            continue;
        }
        class_rec_t t; save_totals(p, &t);
        rdpq_text_printf(NULL, FONT_HUD, 48, y, "%s%d  %s%s", on ? "^01" : "", i + 1, pname(p), i == cur_profile ? "  ^03(SAILING)" : "");
        rdpq_text_printf(NULL, FONT_HUD, 66, y + 10, "BATTLES %u  WON %u  SUNK %u", t.battles, t.wins, t.sunk);
    }
    if (menu == M_CAPT_ACT) {
        const char *items[5]; int n = capt_actions(capt_sel, items);
        gfx_panel(70, 144, 250, 150 + n * 11 + 2);
        for (int i = 0; i < n; i++) {
            const char *t = items[i];
            if (del_confirm && i == act_sel) t = "DELETE? A YES  B NO";
            centre(156 + i * 11, act_sel == i ? "^01%s" : "%s", t);
        }
    } else {
        draw_menu_message(170);
    }
    if (save_busy()) rdpq_text_printf(NULL, FONT_HUD, 264, 30, "^01SAVING");
    footer(NULL, "UP/DN CHOOSE   A SELECT", "B BACK");
}

static void draw_name(void)
{
    menu_bg(name_rename ? "RENAME CAPTAIN" : "NEW CAPTAIN");
    char shown[SAVE_NAME_LEN + 2];
    snprintf(shown, sizeof(shown), "%s%s", name_buf, name_len < SAVE_NAME_LEN ? "_" : "");
    gfx_panel(100, 62, 220, 82);
    centre(75, "^01%s", shown);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 13; c++) {
            char ch = NAME_GRID[r][c];
            int x = 82 + c * 12, y = 106 + r * 16;
            bool on = r == name_cy && c == name_cx;
            if (on) gfx_panel(x - 3, y - 9, x + 9, y + 4);
            rdpq_text_printf(NULL, FONT_HUD, x, y, on ? "^01%c" : "%c", ch == ' ' ? '_' : ch);
        }
    draw_menu_message(170);
    footer("D-PAD CHOOSE   A ADD A LETTER   B RUB OUT", "START DONE", "Z CANCEL");
}

static void draw_records(void)
{
    const profile_t *p = &profiles[rec_slot];
    char line[56];
    menu_bg("SERVICE RECORD");
    int sailed[NUM_CLASSES], ns = 0;
    for (int c = 0; c < NUM_CLASSES; c++) if (p->rec[c].battles) sailed[ns++] = c;
    int pages = 1 + (ns + 7) / 8;
    if (rec_page >= pages) rec_page = pages - 1;
    snprintf(line, sizeof(line), "CAPTAIN %s   PAGE %d/%d", pname(p), rec_page + 1, pages);
    centre(56, "^01%s", line);
    if (rec_page == 0) {
        class_rec_t t; save_totals(p, &t);
        int fav = -1; for (int c = 0; c < NUM_CLASSES; c++) if (p->rec[c].battles && (fav < 0 || p->rec[c].battles > p->rec[fav].battles)) fav = c;
        snprintf(line, sizeof(line), "BATTLES %u   WON %u   LOST %u   DRAWN %u", t.battles, t.wins, t.losses,
                 t.battles - t.wins - t.losses);
        centre(70, "%s", line);
        snprintf(line, sizeof(line), "SHIPS SUNK %u   DAMAGE DONE %lu", t.sunk, (unsigned long)t.dealt);
        centre(81, "%s", line);
        snprintf(line, sizeof(line), "HITS %lu OF %lu (%lu%%)", (unsigned long)t.hits, (unsigned long)t.shots,
                 t.shots ? (unsigned long)(t.hits * 100ull / t.shots) : 0ul);
        centre(92, "%s", line);
        if (fav >= 0) { snprintf(line, sizeof(line), "MOST SAILED: %s", SHIPS[fav].name); centre(103, "%s", line); }
        gfx_panel(16, 112, 304, 192);
        rdpq_text_printf(NULL, FONT_HUD, 24, 123, "^01BEST BATTLES   RESULT MAP           DMG SUNK");
        int shown = 0;
        for (int k = 0; k < SAVE_BEST; k++) {
            const best_t *b = &p->best[k];
            if (!b->number) continue;
            static const char *RES[3] = { "LOST", "^03WON ", "DRAW" };
            const map_t *m = map_get(b->map < NUM_MAPS ? b->map : 0);
            rdpq_text_printf(NULL, FONT_HUD, 24, 136 + shown * 11, "%d %-13.13s %s^00   %-13.13s %4u %3u",
                             k + 1, SHIPS[b->cls < NUM_CLASSES ? b->cls : 0].name, RES[b->result % 3], m->name, b->dealt, b->sunk);
            shown++;
        }
        if (!shown) rdpq_text_printf(NULL, FONT_HUD, 24, 136, "NO BATTLES YET");
    } else {
        rdpq_text_printf(NULL, FONT_HUD, 16, 72, "^01SHIP              BTL  WON  SUNK  DAMAGE  HIT%%");
        for (int i = 0; i < 8; i++) {
            int k = (rec_page - 1) * 8 + i;
            if (k >= ns) break;
            const class_rec_t *r = &p->rec[sailed[k]];
            rdpq_text_printf(NULL, FONT_HUD, 16, 86 + i * 12, "%-17.17s %4u %4u %5u %7lu  %3lu",
                             SHIPS[sailed[k]].name, r->battles, r->wins, r->sunk, (unsigned long)r->dealt,
                             r->shots ? (unsigned long)(r->hits * 100ull / r->shots) : 0ul);
        }
    }
    footer(NULL, "LEFT/RIGHT PAGE", "B BACK");
}

static void draw_pak_list(void)
{
    menu_bg("LOAD FROM PAK");
    if (pak_n <= 0) centre(80, "%s", "NO CAPTAINS ON THIS CONTROLLER PAK");
    for (int i = 0; i < pak_n; i++) {
        char line[32];
        snprintf(line, sizeof(line), pak_sel == i ? "> %s <" : "%s", pak_names[i]);
        centre(74 + i * 12, pak_sel == i ? "^01%s" : "%s", line);
    }
    draw_menu_message(190);
    footer(NULL, "UP/DN CHOOSE   A LOAD", "B BACK");
}

/* Input for the captain screens. */
static void captains_input(joypad_buttons_t pr)
{
    switch (menu) {
    case M_CAPTAINS:
        if (pr.d_up)   capt_sel = (capt_sel + SAVE_PROFILES - 1) % SAVE_PROFILES;
        if (pr.d_down) capt_sel = (capt_sel + 1) % SAVE_PROFILES;
        if (pr.a) { menu = M_CAPT_ACT; act_sel = 0; del_confirm = false; }
        else if (pr.b) { menu = M_MAIN; after_capt = -1; in_dash = false; }
        break;
    case M_CAPT_ACT: {
        const char *items[5]; int n = capt_actions(capt_sel, items);
        if (del_confirm) {
            if (pr.a) { save_delete(capt_sel); del_confirm = false; menu = M_CAPTAINS; net_message("CAPTAIN DELETED"); }
            else if (pr.b) del_confirm = false;
            break;
        }
        if (pr.d_up)   act_sel = (act_sel + n - 1) % n;
        if (pr.d_down) act_sel = (act_sel + 1) % n;
        if (pr.b) { menu = M_CAPTAINS; break; }
        if (!pr.a) break;
        if (!profiles[capt_sel].used) {
            if (act_sel == 0) open_name(capt_sel, false);
            else {
                pak_n = save_cpak_list(pak_names, 16); pak_sel = 0;
                if (pak_n < 0) { menu = M_CAPTAINS; net_message("NO CONTROLLER PAK IN P1'S CONTROLLER"); }
                else menu = M_PAK_LIST;
            }
            break;
        }
        switch (act_sel) {
        case 0: save_select(capt_sel); captain_chosen(); break;
        case 1: rec_slot = capt_sel; rec_page = 0; menu = M_RECORDS; break;
        case 2: open_name(capt_sel, true); break;
        case 3: { const char *e = save_cpak_export(capt_sel); menu = M_CAPTAINS; net_message(e ? e : "COPIED TO THE CONTROLLER PAK"); break; }
        case 4: del_confirm = true; break;
        }
        break;
    }
    case M_NAME: {
        if (pr.d_left)  name_cx = (name_cx + 12) % 13;
        if (pr.d_right) name_cx = (name_cx + 1) % 13;
        if (pr.d_up)    name_cy = (name_cy + 2) % 3;
        if (pr.d_down)  name_cy = (name_cy + 1) % 3;
        if (pr.a && name_len < SAVE_NAME_LEN) { name_buf[name_len++] = NAME_GRID[name_cy][name_cx]; name_buf[name_len] = 0; }
        if (pr.b && name_len > 0) name_buf[--name_len] = 0;
        if (pr.z) { menu = M_CAPTAINS; break; }
        if (pr.start) {
            while (name_len > 0 && name_buf[name_len - 1] == ' ') name_buf[--name_len] = 0;
            int lead = 0; while (name_buf[lead] == ' ') lead++;
            if (!name_buf[lead]) { net_message("GIVE YOUR CAPTAIN A NAME"); break; }
            if (name_rename) { save_rename(name_slot, name_buf + lead); menu = M_CAPTAINS; }
            else { save_new(name_slot, name_buf + lead); captain_chosen(); }
        }
        break;
    }
    case M_RECORDS:
        if (pr.d_left && rec_page > 0) rec_page--;
        if (pr.d_right) rec_page++;            /* draw_records holds it to the last page */
        if (pr.b) menu = in_dash ? M_DASH : M_CAPTAINS;
        break;
    case M_PAK_LIST:
        if (pak_n > 0) {
            if (pr.d_up)   pak_sel = (pak_sel + pak_n - 1) % pak_n;
            if (pr.d_down) pak_sel = (pak_sel + 1) % pak_n;
            if (pr.a) {
                const char *e = save_cpak_import(capt_sel, pak_names[pak_sel]);
                if (e) net_message(e);
                else { net_message("CAPTAIN LOADED"); captain_chosen(); }
                break;
            }
        }
        if (pr.b) menu = M_CAPTAINS;
        break;
    }
}


/* ---------------------------------------------------------------- shipyard
 * SHIPYARD (from the title): the captain's ships, each with her own
 * upgrades and rating. A on a ship opens her yard: crew training, her real
 * refit (where she had one) and the four dockyard tiers, paid in credits.
 * R on the list switches stock ships (everyone sails unimproved) on or off. */
static int yard_sel, yard_top, yrow, ych[NUM_TIERS];
static char yard_msg[40];
static float yard_msg_t;
enum { YR_CREW = 0, YR_REFIT = NUM_CREW, YR_TIER = NUM_CREW + 1, YR_ROWS = NUM_CREW + 1 + NUM_TIERS };
static const char *const CREW_NAME[NUM_CREW] = { "GUNNERY", "LOADING", "DAMAGE CONTROL", "ENGINEERING" };
static const char *const CREW_TEXT[NUM_CREW] = { "FALL OF SHOT -8% A LEVEL", "RELOADS -5% A LEVEL",
                                                 "REPAIRS, FIRES, PUMPS +20% A LEVEL", "ENGINE HITS COST -20% A LEVEL" };

static void yard_say(const char *m) { snprintf(yard_msg, sizeof(yard_msg), "%s", m); yard_msg_t = 2.5f; }

static void yard_open_ship(int k)
{
    yard_sel = k; yrow = 0;
    upg_t u = owned_upg(&profiles[cur_profile].owned[k]);
    for (int t = 0; t < NUM_TIERS; t++) ych[t] = upg_tier(u, t) ? upg_tier(u, t) : 1;
    menu = M_YARD_SHIP;
}

static void draw_yard(void)
{
    const profile_t *p = &profiles[cur_profile];
    char line[56];
    menu_bg("SHIPYARD");
    snprintf(line, sizeof(line), "CAPTAIN %s   CREDITS %lu", pname(p), (unsigned long)p->credits);
    centre(56, "^01%s", line);
    rdpq_text_printf(NULL, FONT_HUD, 24, 70, "^01SHIP                        FIT     RATING");
    if (yard_sel < yard_top) yard_top = yard_sel;
    if (yard_sel >= yard_top + 9) yard_top = yard_sel - 8;
    for (int i = 0; i < 9 && yard_top + i < p->nowned; i++) {
        int k = yard_top + i;
        const owned_t *o = &p->owned[k];
        upg_t u = owned_upg(o);
        int tiers = 0; for (int t = 0; t < NUM_TIERS; t++) tiers += upg_tier(u, t) != 0;
        rdpq_text_printf(NULL, FONT_HUD, 16, 83 + i * 11, "%s%c %-27.27s %-7s %4d", k == yard_sel ? "^01" : "",
                         k == yard_sel ? '>' : ' ', hull_name(o->cls, o->hull),
                         (u & UPG_REFIT) && has_refit[o->cls] ? "REFIT" : tiers ? "TIER" : "STOCK", upg_rating(o->cls, u));
    }
    snprintf(line, sizeof(line), "STOCK SHIPS FOR EVERYONE: %s", p->stock ? "^02ON" : "OFF");
    centre(186, "%s", line);
    footer(NULL, "UP/DN CHOOSE   A OPEN HER YARD   R STOCK SHIPS", "Z BUY SHIPS   B BACK");
}

static void draw_yard_ship(void)
{
    const profile_t *p = &profiles[cur_profile];
    const owned_t *o = &p->owned[yard_sel];
    upg_t u = owned_upg(o);
    char line[64];
    menu_bg("SHIPYARD");
    snprintf(line, sizeof(line), "%s   RATING %d   CREDITS %lu", hull_short(o->cls, o->hull), upg_rating(o->cls, u), (unsigned long)p->credits);
    centre(56, "^01%s", line);
    for (int r = 0; r < YR_ROWS; r++) {
        int y = 70 + r * 11;
        const char *hi = r == yrow ? "^01>" : " ";
        if (r < YR_REFIT) {
            int lv = upg_crew(u, r);
            char cost[16] = "TRAINED";
            if (lv < 3) snprintf(cost, sizeof(cost), "%5u CR", COST_CREW(lv + 1));
            rdpq_text_printf(NULL, FONT_HUD, 16, y, "%s CREW %-14s %s%s%s%s  %s", hi, CREW_NAME[r],
                             lv > 0 ? "*" : "-", lv > 1 ? "*" : "-", lv > 2 ? "*" : "-", "", cost);
        } else if (r == YR_REFIT) {
            if (!has_refit[o->cls]) rdpq_text_printf(NULL, FONT_HUD, 16, y, "%s REFIT  ^04NONE: HER FIT WAS HER LAST", hi);
            else rdpq_text_printf(NULL, FONT_HUD, 16, y, "%s REFIT  %s", hi, (u & UPG_REFIT) ? "^03FITTED" : "5000 CR  (HISTORICAL)");
        } else {
            int t = r - YR_TIER, have = upg_tier(u, t), ch = r == yrow ? ych[t] : (have ? have : 0);
            const char *nm = ch ? TIER_CHOICE[t][ch - 1].name : "-";
            bool locked = t > 0 && !upg_tier(u, t - 1);
            rdpq_text_printf(NULL, FONT_HUD, 16, y, "%s %-15s %s%-18s%s %s", hi, TIER_NAME[t],
                             r == yrow ? "<" : " ", nm, r == yrow ? ">" : " ",
                             locked ? "^04LOCKED" : have && have == ch ? "^03FITTED" : "");
            if (!locked && !(have && have == ch) && r == yrow)
                rdpq_text_printf(NULL, FONT_HUD, 262, y, "%5lu CR", (unsigned long)TIER_COST[t]);
        }
    }
    /* what the chosen row does */
    const char *what;
    if (yrow < YR_REFIT) what = CREW_TEXT[yrow];
    else if (yrow == YR_REFIT) what = has_refit[o->cls] ? REFIT_TEXT[o->cls] : "SHE HAD NO LATER WARTIME REFIT";
    else what = TIER_CHOICE[yrow - YR_TIER][ych[yrow - YR_TIER] - 1].text;
    centre(176, "^04%s", what);
    if (yard_msg_t > 0.0f) { yard_msg_t -= 1.0f / 60.0f; centre(187, "^02%s", yard_msg); }
    else if (yrow == YR_REFIT && has_refit[o->cls]) centre(187, "%s", REFIT[o->cls].fit);
    else if (yrow < YR_REFIT) centre(187, "%s", "CREW TRAINING (GAME UPGRADE, NOT HISTORICAL)");
    else if (yrow >= YR_TIER) centre(187, "%s", "DOCKYARD FIT (GAME UPGRADE, NOT HISTORICAL)");
    footer("UP/DN CHOOSE   LEFT/RIGHT FIT   A BUY", "TIERS IN ORDER: I, II, III, IV", "B BACK");
}

/* BUY SHIPS (Z in the Shipyard): ships for sale, with their price. */
typedef struct { uint8_t cls, hull; } sale_t;
static int buy_sel, buy_top;
static int sale_list(sale_t *out, int max)
{
    const profile_t *p = &profiles[cur_profile];
    int n = 0;
    for (int c = 0; c < NUM_CLASSES; c++)
        for (int h = 0; h < class_hulls(c) && n < max; h++)
            if (save_for_sale(p, c, h)) out[n++] = (sale_t){ (uint8_t)c, (uint8_t)h };
    return n;
}

/* Like her yard: the list on the left; on the right a window with the ship
 * chosen, turning slowly (the ship select showroom), and what she is. */
#define BUY_ROWS 11
static bool buy_from_dash;
static int buy_shown_cls = -1, buy_shown_hull = -1;
static void open_buy(bool dash) { menu = M_YARD_BUY; buy_sel = buy_top = 0; buy_shown_cls = -1; g_show_angle = 2.4f; buy_from_dash = dash; }
static void draw_yard_buy(void)
{
    const profile_t *p = &profiles[cur_profile];
    static sale_t list[NUM_CLASSES * MAX_HULLS];
    int n = sale_list(list, NUM_CLASSES * MAX_HULLS);
    char line[64];
    if (buy_sel >= n) buy_sel = n ? n - 1 : 0;
    if (buy_sel < buy_top) buy_top = buy_sel;
    if (buy_sel >= buy_top + BUY_ROWS) buy_top = buy_sel - BUY_ROWS + 1;
    const int WX = 176, WY = 70, WW = 136, WH = 80;      /* the window, screen rows from the top */

    surface_t *disp = display_get();
    rdpq_attach(disp, display_get_zbuf());
    menu_bg("BUY SHIPS");
    snprintf(line, sizeof(line), "CAPTAIN %s   CREDITS %lu   FLEET %d/%d", pname(p), (unsigned long)p->credits, p->nowned, SAVE_OWNED);
    centre(56, "^01%s", line);
    gfx_panel(WX - 4, WY - 4, WX + WW + 4, WY + WH + 4);
    if (n) {
        int cls = list[buy_sel].cls, hull = list[buy_sel].hull;
        if (cls != buy_shown_cls || hull != buy_shown_hull) {
            showroom_setup(cls, hull, 0);                   /* as she comes: no upgrades */
            buy_shown_cls = cls; buy_shown_hull = hull;
        }
        g_show_angle += 0.25f / 60.0f;
        rdpq_set_mode_standard();
        gl_context_begin();
        render_begin_3d_window(WX, 240 - WY - WH, WW, WH);
        view_t v;
        g_showroom = true;
        render_world_view(0, WX, 240 - WY - WH, WW, WH, &v);
        g_showroom = false;
        glDisable(GL_SCISSOR_TEST);
        gl_context_end();
        rdpq_set_mode_standard();
    }

    /* the list */
    rdpq_text_printf(NULL, FONT_HUD, 10, 70, "^01%-17s %6s", "SHIP", "PRICE");
    if (n == 0) rdpq_text_printf(NULL, FONT_HUD, 10, 90, "%s", "^04NOTHING FOR SALE");
    for (int i = 0; i < BUY_ROWS && buy_top + i < n; i++) {
        int k = buy_top + i;
        bool afford = p->credits >= ship_price(list[k].cls);
        rdpq_text_printf(NULL, FONT_HUD, 4, 82 + i * 10, "%s%c%-17.17s %6lu", k == buy_sel ? "^01" : afford ? "" : "^04",
                         k == buy_sel ? '>' : ' ', hull_short(list[k].cls, list[k].hull), (unsigned long)ship_price(list[k].cls));
    }
    if (buy_top > 0) rdpq_text_printf(NULL, FONT_HUD, 160, 82, "%s", "^");
    if (buy_top + BUY_ROWS < n) rdpq_text_printf(NULL, FONT_HUD, 160, 82 + (BUY_ROWS - 1) * 10, "%s", "v");

    /* what she is, under the window */
    if (n) {
        int cls = list[buy_sel].cls, hull = list[buy_sel].hull;
        const shipclass_t *c = &SHIPS[cls];
        const char *hid = hull_id(cls, hull);
        int x = WX - 2, y = WY + WH + 10;
        rdpq_text_printf(NULL, FONT_HUD, x, y, "^01%.22s", hull_name(cls, hull)); y += 10;
        snprintf(line, sizeof(line), "%s%s%s CLASS", hid[0] ? hid : "", hid[0] ? "  " : "", hull_short(cls, 0));
        rdpq_text_printf(NULL, FONT_HUD, x, y, "%.23s", line); y += 10;
        rdpq_text_printf(NULL, FONT_HUD, x, y, "%s %s", SIDE_OF_NATION(c->nation) ? "^02AXIS^00" : "ALLIES", TYPE_NAME[c->type]); y += 10;
        rdpq_text_printf(NULL, FONT_HUD, x, y, "%.0f KN  %.0f T", c->max_knots, c->disp_t); y += 10;
        rdpq_text_printf(NULL, FONT_HUD, x, y, "PRICE ^01%lu^00 CR", (unsigned long)ship_price(cls));
    }
    if (yard_msg_t > 0.0f) { yard_msg_t -= 1.0f / 60.0f; rdpq_text_printf(NULL, FONT_HUD, 8, 196, "^02%.26s", yard_msg); }
    footer(NULL, "UP/DN CHOOSE   A BUY   SISTERS OF YOUR SHIPS, AND", "B BACK         SHIPS OF CAMPAIGN BATTLES WON");
#ifdef AUTOTEST
    {   heap_stats_t hs; sys_get_heap_stats(&hs);
        rdpq_text_printf(NULL, FONT_HUD, 220, 237, "HEAP %dK/%dK", hs.used / 1024, hs.total / 1024); }
#endif
    rdpq_detach_show();
}

static void yard_input(joypad_buttons_t pr)
{
    profile_t *p = &profiles[cur_profile];
    if (menu == M_YARD) {
        if (pr.d_up)   yard_sel = (yard_sel + p->nowned - 1) % p->nowned;
        if (pr.d_down) yard_sel = (yard_sel + 1) % p->nowned;
        if (pr.r) { p->stock = !p->stock; save_settings(); }
        if (pr.z) { open_buy(false); return; }
        if (pr.a) yard_open_ship(yard_sel);
        else if (pr.b) menu = home();
        return;
    }
    if (menu == M_YARD_BUY) {
        static sale_t list[NUM_CLASSES * MAX_HULLS];
        int n = sale_list(list, NUM_CLASSES * MAX_HULLS);
        if (n && pr.d_up)   buy_sel = (buy_sel + n - 1) % n;
        if (n && pr.d_down) buy_sel = (buy_sel + 1) % n;
        if (n && pr.a) { const char *e = save_buy_ship(list[buy_sel].cls, list[buy_sel].hull); yard_say(e ? e : "SHE JOINS YOUR FLEET"); }
        if (pr.b) menu = buy_from_dash ? M_DASH : M_YARD;
        return;
    }
    if (pr.d_up)   yrow = (yrow + YR_ROWS - 1) % YR_ROWS;
    if (pr.d_down) yrow = (yrow + 1) % YR_ROWS;
    if (yrow >= YR_TIER && (pr.d_left || pr.d_right)) {
        int t = yrow - YR_TIER, n = 0;
        while (n < MAX_TIER_CHOICES && TIER_CHOICE[t][n].name) n++;
        ych[t] = (ych[t] - 1 + (pr.d_right ? 1 : n - 1)) % n + 1;
    }
    if (pr.a) {
        const char *e = yrow < YR_REFIT ? save_buy_crew(yard_sel, yrow)
                      : yrow == YR_REFIT ? save_buy_refit(yard_sel)
                      : save_buy_tier(yard_sel, yrow - YR_TIER, ych[yrow - YR_TIER]);
        yard_say(e ? e : "DONE");
    }
    if (pr.b) menu = M_YARD;
}


/* ---------------------------------------------------------------- campaign
 * CAMPAIGN: the two theaters' battles in date order. LEFT/RIGHT the theater,
 * UP/DOWN the battle, R the side, Z the difficulty, A the briefing. A battle
 * opens once the one before it in its theater is won (on either side). The
 * briefing lists both fleets; UP/DOWN chooses the ship you command. */
static int camp_th, camp_sel, camp_pick, camp_side_sel, camp_saved_map = -1;

static int camp_cur(void) { return camp_index(camp_th, camp_sel); }

static void draw_camp(void)
{
    const profile_t *p = &profiles[cur_profile];
    char line[64];
    menu_bg("CAMPAIGN");
    snprintf(line, sizeof(line), "%s%s%s", camp_th == TH_ATLANTIC ? "^01< ATLANTIC >^00   " : "ATLANTIC   ",
             camp_th == TH_PACIFIC ? "^01< PACIFIC >^00" : "PACIFIC", "");
    centre(58, "%s", line);
    gfx_panel(14, 66, 306, 72 + 10 * camp_count(camp_th) + 4);
    for (int k = 0; k < camp_count(camp_th); k++) {
        int b = camp_index(camp_th, k);
        bool open = camp_open(p, b);
        snprintf(line, sizeof(line), "%c %-22.22s %-19.19s %s%s", k == camp_sel ? '>' : ' ', CAMP[b].name, CAMP[b].date,
                 camp_won(p, b, 0) ? "A" : "-", camp_won(p, b, 1) ? "X" : "-");
        rdpq_text_printf(NULL, FONT_HUD, 22, 79 + 10 * k, open ? (k == camp_sel ? "^01%s" : "%s") : "^04%s", line);
    }
    int b = camp_cur();
    if (b >= 0 && !camp_open(p, b)) centre(152, "^02%s", "WIN THE BATTLE BEFORE IT TO OPEN THIS ONE");
    else if (b >= 0) centre(152, "^04%s", CAMP[b].place);
    snprintf(line, sizeof(line), "SIDE: %s     DIFFICULTY: %s", camp_side_sel ? "AXIS" : "ALLIES", DIFF_NAME[p->difficulty < NUM_DIFF ? p->difficulty : 1]);
    centre(163, "%s", line);
    static const char *DIFF_TEXT[NUM_DIFF] = { "THE ENEMY SHOOTS WORSE, YOU TAKE LESS: PAY 75%",
                                               "AS IN ANY BATTLE: PAY 100%", "THE ENEMY SHOOTS BETTER, YOU TAKE MORE: PAY 150%" };
    centre(173, "^04%s", DIFF_TEXT[p->difficulty < NUM_DIFF ? p->difficulty : 1]);
    centre(183, "^04%s", "A WIN UNLOCKS ONE SHIP TO BUY (A/X: WON AS)");
    draw_menu_message(192);
    footer("LEFT/RIGHT THEATER  UP/DN BATTLE", "R SIDE   Z DIFFICULTY", "A BRIEFING   B BACK");
}

static void draw_camp_brief(void)
{
    int b = camp_cur();
    const cbattle_t *cb = &CAMP[b];
    char line[64];
    menu_bg(cb->name);
    snprintf(line, sizeof(line), "%s  %s", cb->date, cb->place);
    centre(57, "^04%s", line);
    gfx_panel(8, 63, 312, 101);
    for (int i = 0; i < 3; i++) if (cb->brief[camp_side_sel][i]) centre(74 + 10 * i, "%s", cb->brief[camp_side_sel][i]);
    camp_objective_text(b, camp_side_sel, line, sizeof(line));
    centre(110, "^01OBJECTIVE: %s", line);
    {
        const cship_t *r = &cb->reward[camp_side_sel];
        snprintf(line, sizeof(line), "%sWIN TO UNLOCK %s", cb->night ? "AT NIGHT.  " : "", hull_name(r->cls, r->hull));
        centre(120, "^04%s", line);
    }
    rdpq_text_printf(NULL, FONT_HUD, 12, 131, "%s", camp_side_sel ? "^02YOUR FLEET (AXIS)" : "YOUR FLEET (ALLIES)");
    rdpq_text_printf(NULL, FONT_HUD, 172, 131, "%s", camp_side_sel ? "ENEMY" : "^02ENEMY");
    for (int t = 0; t < 2; t++) {
        int side = t == 0 ? camp_side_sel : camp_side_sel ^ 1;
        for (int k = 0; k < cb->n[side]; k++) {
            const cship_t *c = &cb->ships[side][k];
            bool me = t == 0 && k == camp_pick;
            snprintf(line, sizeof(line), "%c%s", me ? '>' : ' ', hull_short(c->cls, c->hull));
            rdpq_text_printf(NULL, FONT_HUD, t ? 172 : 12, 141 + 8 * k, me ? "^01%s" : "%s", line);
        }
    }
    const cship_t *mine = &cb->ships[camp_side_sel][camp_pick];
    const profile_t *p = &profiles[cur_profile];
    bool owned = save_owned(p, mine->cls, mine->hull) >= 0 && !p->stock;
    upg_t u = owned ? save_upg_of(mine->cls, mine->hull) : 0;
    snprintf(line, sizeof(line), "^01%s  %s  RATING %d", hull_name(mine->cls, mine->hull), TYPE_NAME[SHIPS[mine->cls].type], upg_rating(mine->cls, u));
    footer(line, owned ? "YOUR SHIP: SAILS WITH HER UPGRADES" : "NOT YOURS: SAILS AS SHE WAS",
           "UP/DN YOUR SHIP   A START   B BACK");
}

static void camp_input(joypad_buttons_t pr)
{
    profile_t *p = &profiles[cur_profile];
    if (menu == M_CAMP) {
        int n = camp_count(camp_th);
        if (pr.d_left || pr.d_right) { camp_th ^= 1; camp_sel = 0; }
        if (pr.d_up)   camp_sel = (camp_sel + n - 1) % n;
        if (pr.d_down) camp_sel = (camp_sel + 1) % n;
        if (pr.r) camp_side_sel ^= 1;
        if (pr.z) save_set_difficulty((p->difficulty + 1) % NUM_DIFF);
        if (pr.b) { menu = home(); return; }
        if (pr.a && camp_open(p, camp_cur())) { menu = M_CAMP_BRIEF; camp_pick = 0; }
        return;
    }
    const cbattle_t *cb = &CAMP[camp_cur()];
    int n = cb->n[camp_side_sel];
    if (pr.d_up)   camp_pick = (camp_pick + n - 1) % n;
    if (pr.d_down) camp_pick = (camp_pick + 1) % n;
    if (pr.b) { menu = M_CAMP; return; }
    if (pr.a || pr.start) {
        save_settings();
        camp_saved_map = g_map_index;
        save_load_upgrades();
        joined[0] = true;
        for (int q = 1; q < MAX_PLAYERS; q++) joined[q] = false;
        camp_start(camp_cur(), camp_side_sel, camp_pick);
    }
}

/* Back from a campaign battle: to its briefing, on the quick battles' map. */
static void camp_back(void)
{
    g_night = false;
    campaign_active = false;
    set_map(camp_saved_map >= 0 ? camp_saved_map : 0);
    menu = M_CAMP_BRIEF;
}

static const char *DASH_ITEM[] = { "CAMPAIGN", "SHIPYARD: UPGRADES", "BUY SHIPS", "NETCART BATTLE", "SERVICE RECORD", "CHANGE CAPTAIN" };
static const char *DASH_TEXT[] = {
    "14 REAL BATTLES: EACH WIN UNLOCKS A SHIP",
    "YOUR SHIPS: CREW TRAINING, REFITS AND DOCKYARD TIERS",
    "SHIPS YOUR CAMPAIGN WINS HAVE UNLOCKED",
    "HOST OR JOIN A BATTLE OVER THE NETCART",
    "BATTLES, KILLS AND BEST BATTLES, SHIP BY SHIP",
    "LOAD, MAKE OR MANAGE A CAPTAIN" };
#define DASH_N 6

static void draw_dash(void)
{
    const profile_t *p = &profiles[cur_profile];
    char line[64];
    menu_bg("DASHBOARD");
    snprintf(line, sizeof(line), "CAPTAIN %s", pname(p));
    centre(56, "^01%s", line);
    /* her record, at a glance */
    unsigned battles = 0, wins = 0, sunk = 0;
    for (int c = 0; c < MAX_CLASSES; c++) { battles += p->rec[c].battles; wins += p->rec[c].wins; sunk += p->rec[c].sunk; }
    int won = 0, best = 0;
    for (int b = 0; b < CAMP_N; b++) won += camp_won(p, b, 0) + camp_won(p, b, 1);
    for (int i = 0; i < p->nowned; i++) {
        int r = upg_rating(p->owned[i].cls, owned_upg(&p->owned[i]));
        if (r > best) best = r;
    }
    gfx_panel(8, 64, 150, 150);
    rdpq_text_printf(NULL, FONT_HUD, 16, 76,  "CREDITS   ^01%lu", (unsigned long)p->credits);
    rdpq_text_printf(NULL, FONT_HUD, 16, 88,  "FLEET     %d SHIPS", p->nowned);
    rdpq_text_printf(NULL, FONT_HUD, 16, 100, "BEST SHIP RATING %d", best);
    rdpq_text_printf(NULL, FONT_HUD, 16, 112, "BATTLES   %u (%u WON)", battles, wins);
    rdpq_text_printf(NULL, FONT_HUD, 16, 124, "SHIPS SUNK %u", sunk);
    rdpq_text_printf(NULL, FONT_HUD, 16, 136, "CAMPAIGN  %d/%d  %s", won, CAMP_N * 2, DIFF_NAME[p->difficulty]);
    /* where to go */
    gfx_panel(160, 64, 312, 150);
    for (int i = 0; i < DASH_N; i++) {
        bool on = dash_sel == i;
        bool off = i == 3 && !net_present();
        rdpq_text_printf(NULL, FONT_HUD, 168, 76 + i * 12, on ? "^01> %s" : off ? "^04  %s" : "  %s", DASH_ITEM[i]);
    }
    centre(164, "^04%s", DASH_TEXT[dash_sel]);
    if (dash_sel == 3 && !net_present()) centre(176, "^02%s", "NO NETCART CONNECTED");
    else draw_menu_message(176);
    footer(NULL, "UP/DN CHOOSE   A SELECT", "B TITLE");
}

static void dash_input(joypad_buttons_t pr)
{
    if (cur_profile < 0) { menu = M_MAIN; in_dash = false; return; }
    if (pr.d_up)   dash_sel = (dash_sel + DASH_N - 1) % DASH_N;
    if (pr.d_down) dash_sel = (dash_sel + 1) % DASH_N;
    if (pr.b) { menu = M_MAIN; in_dash = false; return; }
    if (!(pr.a || pr.start)) return;
    switch (dash_sel) {
    case 0: camp_side_sel = p1_side; menu = M_CAMP; battle_pays = true; break;
    case 1: yard_top = 0; menu = M_YARD; break;
    case 2: open_buy(true); break;
    case 3: menu = M_NC; nc_sel = 0; battle_pays = true; break;
    case 4: rec_slot = cur_profile; rec_page = 0; menu = M_RECORDS; break;
    case 5: in_dash = false; menu = M_CAPTAINS; after_capt = -1; capt_sel = cur_profile; break;
    }
}

/* Going into a mode: a captain first, unless one is sailing or there's no save chip. */
static void go_mode(int m)
{
#ifdef AUTOTEST
    const bool ask = false;             /* test builds (the NetCart harness) go straight in */
#else
    const bool ask = true;
#endif
    if (ask && cur_profile < 0 && save_chip()) {
        after_capt = m;
        menu = M_CAPTAINS;
        for (capt_sel = 0; capt_sel < SAVE_PROFILES - 1 && profiles[capt_sel].used; capt_sel++) {}
        if (profiles[capt_sel].used) capt_sel = 0;
        return;
    }
    menu = m;
    if (m == M_SPLIT) joined[0] = true;
}

static void render_menu(void)
{
    if (menu == M_YARD_BUY && cur_profile >= 0) { draw_yard_buy(); return; }   /* draws its own frame, with a 3D window */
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
        const char *ITEM[4] = { cur_profile >= 0 ? "DASHBOARD" : "CAPTAINS", "QUICK PLAY", "MULTIPLAYER", "NETCART" };
        gfx_panel(92, 100, 228, 164);
        for (int i = 0; i < 4; i++) {
            snprintf(line, sizeof(line), menu_sel == i ? "> %s <" : "%s", ITEM[i]);
            centre(115 + i * 12, menu_sel == i ? "^01%s" : "%s", line);
        }
        if (cur_profile >= 0) {
            snprintf(line, sizeof(line), "CAPTAIN %s   %lu CREDITS", pname(&profiles[cur_profile]), (unsigned long)profiles[cur_profile].credits);
            centre(190, "^04%s", line);
        }
        if (menu_sel == 3 && !net_present()) centre(202, "^02%s", "NO NETCART CONNECTED");
        else if (menu_sel == 0 && cur_profile < 0) centre(202, "^04%s", "LOAD A CAPTAIN: CAMPAIGN, SHIPYARD, RECORDS");
        else draw_menu_message(202);
        gfx_panel(78, 216, 242, 234);
        centre(228, "%s", "UP/DN CHOOSE   A SELECT");
        break;
    }
    case M_SINGLE:
        menu_bg("QUICK PLAY");
        map_line(54, true);
        if (cur_profile >= 0) {
            snprintf(line, sizeof(line), "SIDE < %s >   %s %d", p1_side ? "AXIS" : "ALLIES",
                     profiles[cur_profile].stock ? "STOCK SHIPS, RATING" : "RATING",
                     profiles[cur_profile].stock ? 100 : upg_rating(player_class[0], save_upg_of(player_class[0], player_hull[0])));
            centre(64, "%s", line);
        } else centre(64, "SIDE < %s >", p1_side ? "AXIS" : "ALLIES");
        ship_line(74, player_class[0], player_hull[0], true);
        draw_controls_panel(85, 84);
        rdpq_set_mode_standard();
        footer(NULL, NULL, "A SHIPS  LT/RT MAP  R SIDE  START GO  B BACK");
        break;
    case M_SPLIT: {
        menu_bg("MULTIPLAYER");
        map_line(54, true);
        for (int p = 0; p < MAX_PLAYERS; p++) {
            int y = 72 + p * 22;
            if (!joined[p]) {
                rdpq_text_printf(NULL, FONT_HUD, 24, y, "P%d %s  PRESS START TO JOIN", p + 1, side_name(seat_side_of(p)));
                continue;
            }
            const shipclass_t *c = &SHIPS[player_class[p]];
            rdpq_text_printf(NULL, FONT_HUD, 24, y, "P%d %s  %s%s%s", p + 1, side_name(seat_side_of(p)), hull_name(player_class[p], player_hull[p]),
                             hull_id(player_class[p], player_hull[p])[0] ? " " : "", hull_id(player_class[p], player_hull[p]));
            rdpq_text_printf(NULL, FONT_HUD, 96, y + 10, "%.0fKN  RANGE %.1fKM", c->max_knots, c->range_km);
        }
        int n = 0; for (int p = 0; p < MAX_PLAYERS; p++) n += joined[p];
        if (n < 2) centre(170, "%s", "PLAYERS 2-4: PRESS START TO JOIN");
        draw_menu_message(182);
        footer("EACH PLAYER: A SHIP SELECT, UP/DN NEXT SHIP", "P1: LT/RT MAP  R SIDES  START BEGIN  B BACK", "P2-P4: START TO JOIN OR LEAVE");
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
    case M_CAPTAINS:
    case M_CAPT_ACT: draw_captains(); break;
    case M_NAME:     draw_name(); break;
    case M_RECORDS:  draw_records(); break;
    case M_DASH:     draw_dash(); break;
    case M_PAK_LIST: draw_pak_list(); break;
    case M_YARD:     if (cur_profile >= 0) draw_yard(); break;
    case M_YARD_SHIP: if (cur_profile >= 0) draw_yard_ship(); break;
    case M_CAMP:      if (cur_profile >= 0) draw_camp(); break;
    case M_CAMP_BRIEF: if (cur_profile >= 0) draw_camp_brief(); break;
    case M_NC_SETUP: {
        menu_bg("BATTLE SETUP");
        bool host = net_role == NET_HOST;
        map_line(54, host && !setup_mine_conf);
        centre(64, net_night ? "^01%s" : "%s", net_night ? "NIGHT: RADAR, STAR SHELL AND GUN FLASHES" : "DAY");
        unsigned peers = net_peers();
        for (int n = 0; n < NET_MAX_NODES; n++) {
            int y = 76 + n * 21;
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
        if (host) footer(setup_mine_conf ? "B CHANGE" : "A CHOOSE  LT/RT MAP  R DAY/NIGHT", "START BEGIN THE BATTLE",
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
    save_settings();
    save_load_upgrades();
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
#elif defined(CAMPTEST)
        joined[0] = true; camp_saved_map = 0; battle_pays = true; camp_start(CAMPTEST - 1, CAMPSIDE, CAMPSHIP);
#elif defined(TRAILER)
        { extern volatile int trailer_fleet;
          save_settings(); save_load_upgrades(); joined[0] = true;
          for (int p = 1; p < MAX_PLAYERS; p++) joined[p] = false;
          new_game(trailer_fleet > 0 ? trailer_fleet : 1); }
#else
        start_single();
#endif
        return;
    }
#endif
    if (campaign_active) camp_back();
    /* ship select open over this menu: it takes its player's input and the screen */
    if (shipsel_is_open()) {
        if (menu == M_NC_SETUP && net_role == NET_OFF) shipsel_close();
        else {
            bool chose = shipsel_update();
            if (chose && menu == M_NC_SETUP) setup_mine_conf = true;   /* choosing confirms */
            if (menu == M_NC_SETUP) setup_class[my_node] = player_class[0];
            return;
        }
    }
    switch (menu) {
    case M_MAIN:
        if (pr.d_up)   menu_sel = (menu_sel + 3) % 4;
        if (pr.d_down) menu_sel = (menu_sel + 1) % 4;
        if (pr.a || pr.start) {
            in_dash = false;
            battle_pays = false;               /* only the Dashboard's battles pay credits */
            if (menu_sel == 0) {
                if (cur_profile >= 0) { in_dash = true; menu = M_DASH; }
                else {
                    menu = M_CAPTAINS; after_capt = -1;
                    for (capt_sel = 0; capt_sel < SAVE_PROFILES - 1 && !profiles[capt_sel].used; capt_sel++) {}
                    if (!profiles[capt_sel].used) capt_sel = 0;
                }
            }
            else if (menu_sel == 1) go_mode(M_SINGLE);
            else if (menu_sel == 2) go_mode(M_SPLIT);
            else { go_mode(M_NC); nc_sel = 0; }
        }
        break;
    case M_DASH:
        dash_input(pr);
        break;
    case M_CAPTAINS: case M_CAPT_ACT: case M_NAME: case M_RECORDS: case M_PAK_LIST:
        captains_input(pr);
        break;
    case M_YARD: case M_YARD_SHIP: case M_YARD_BUY:
        if (cur_profile < 0 || profiles[cur_profile].nowned == 0) menu = home();
        else yard_input(pr);
        break;
    case M_CAMP: case M_CAMP_BRIEF:
        if (cur_profile < 0) menu = home();
        else camp_input(pr);
        break;
    case M_SINGLE:
        if (pr.d_left)  set_map(next_quick_map(g_map_index, -1));
        if (pr.d_right) set_map(next_quick_map(g_map_index, +1));
        if (pr.r)       set_p1_side(p1_side ^ 1);
        if (pr.d_up)    next_ship(0, p1_side, -1);
        if (pr.d_down)  next_ship(0, p1_side, +1);
        if (pr.b) { save_settings(); menu = M_MAIN; }
        else if (pr.a) shipsel_open(0, p1_side, &player_class[0], &player_hull[0]);
        else if (pr.start) start_single();
        break;
    case M_SPLIT: {
        if (pr.d_left)  set_map(next_quick_map(g_map_index, -1));
        if (pr.d_right) set_map(next_quick_map(g_map_index, +1));
        for (int p = 0; p < MAX_PLAYERS; p++) {
            joypad_buttons_t b = p ? joypad_get_buttons_pressed((joypad_port_t)p) : pr;
            if (p > 0 && b.start) joined[p] = !joined[p];
            if (!joined[p]) continue;
            if (b.d_up)   next_ship(p, seat_side_of(p), -1);
            if (b.d_down) next_ship(p, seat_side_of(p), +1);
            if (b.a && !shipsel_is_open()) shipsel_open(p, seat_side_of(p), &player_class[p], &player_hull[p]);
        }
        if (pr.r) set_p1_side(p1_side ^ 1);
        int n = 0; for (int p = 0; p < MAX_PLAYERS; p++) n += joined[p];
        if (pr.b) { save_settings(); menu = M_MAIN; }
        else if (pr.start) {
            if (n < 2) net_message("NEED 2 OR MORE PLAYERS");
            else { save_settings(); save_load_upgrades(); new_game(1); }
        }
        break;
    }
    case M_NC:
        if (pr.b && !pending_cmd) { menu = home(); break; }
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
            if (pr.d_up)   { next_ship(0, side, -1); setup_class[my_node] = player_class[0]; }
            if (pr.d_down) { next_ship(0, side, +1); setup_class[my_node] = player_class[0]; }
            if (host && (pr.d_left || pr.d_right)) {
                set_map(next_any_map(g_map_index, pr.d_left ? -1 : 1));
                setup_round++; setup_conf = 0;        /* a new map: everyone confirms again */
            }
            if (host && pr.r) {                       /* day or night */
                net_night = !net_night;
                setup_round++; setup_conf = 0;
            }
            if (pr.a) shipsel_open(0, side, &player_class[0], &player_hull[0]);    /* choosing there confirms */
            else if (pr.b) start_cmd(host ? NC_END_GAME : NC_LEAVE, 0);
        } else if (pr.b) {
            setup_mine_conf = false;
        }
        setup_class[my_node] = player_class[0];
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
        else if (pr.d_up || pr.d_down || pr.d_left || pr.d_right || ((menu == M_SINGLE || menu == M_SPLIT || menu == M_YARD) && pr.r)) sfx_ui(UI_MOVE);
    }
    if (shipsel_is_open()) return;          /* it draws from its next frame */
    if (game_state == ST_TITLE) render_menu();
}

