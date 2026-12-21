/*
 * Naval Combat Operations - ship select.
 *
 * Layout (320 x 240):
 *   title and side, then a row of five tabs, one per type of ship
 *   the chosen ship close up in open water, the camera circling her
 *   her name and particulars: nation, type, displacement, speed, main
 *   battery and range, secondaries, armour belt, and the battle her
 *   armament is taken from (see SHIPS.md)
 * L / R change tab, D-pad left / right change ship, the stick turns the
 * camera, A chooses, B goes back. Ships not yet in service (carriers and
 * submarines, for now) are listed with their particulars but can't be
 * chosen.
 */
#include <libdragon.h>
#include <GL/gl.h>
#include <GL/gl_integration.h>
#include <stdio.h>
#include <string.h>
#include "shipsel.h"
#include "gfx.h"
#include "battle.h"
#include "render.h"
#include "hud.h"
#include "audio.h"

#define CW 6                       /* the HUD font's character width, pixels */
#define MAXC   50                   /* characters on a line from x = 8 */
#define TAB_W  60
#define TAB_X0 10

static struct {
    bool open;
    int port, side, tab, pick;     /* pick: index within the tab */
    int *cls;
    float angle, msg_t;
} sel;

static const int SIDE_NATIONS[2][2] = { { NAT_US, NAT_UK }, { NAT_DE, NAT_JP } };
static const char *const TAB_NAME[NUM_TYPES] = { "BATTLESHIP", "CRUISER", "DESTROYER", "CARRIER", "SUBMARINE" };

/* Ships of our side in tab `type`; returns how many, writes class indices. */
static int tab_ships(int side, int type, int *out)
{
    int n = 0;
    for (int k = 0; k < 2; k++) {
        int c = SIDE_NATIONS[side][k] * NUM_TYPES + type;
        if (SHIPS[c].name) out[n++] = c;
    }
    return n;
}

static int current_class(void)
{
    int list[8], n = tab_ships(sel.side, sel.tab, list);
    if (n == 0) return -1;
    if (sel.pick >= n) sel.pick = n - 1;
    return list[sel.pick];
}

void shipsel_open(int port, int side, int *cls)
{
    sel.open = true;
    sel.port = port; sel.side = side; sel.cls = cls;
    sel.tab = SHIPS[*cls].type; sel.pick = 0;
    int list[8], n = tab_ships(side, sel.tab, list);
    for (int i = 0; i < n; i++) if (list[i] == *cls) sel.pick = i;
    sel.angle = 2.4f;              /* start on her bow quarter */
    sel.msg_t = 0.0f;
    showroom_setup(current_class());
}

bool shipsel_is_open(void) { return sel.open; }
int shipsel_port(void) { return sel.open ? sel.port : -1; }

void shipsel_close(void)
{
    sel.open = false;
    g_showroom = false;
}

/* Text centred on x = 160, skipping ^NN colour codes. */
static void centre(int y, const char *text)
{
    int vis = 0;
    for (const char *c = text; *c; c++) { if (*c == '^' && c[1] && c[2]) { c += 2; continue; } vis++; }
    rdpq_text_printf(NULL, FONT_HUD, 160 - vis * CW / 2, y, "%s", text);
}

/* "20 x 5-in/38 Mk 12" style lines for the secondary battery. */
static void secondary_text(const shipclass_t *c, char *out, int n)
{
    int k = 0;
    out[0] = 0;
    for (int g = 0; g < MAX_SEC_GUNS; g++) {
        if (!c->sec_gun[g].name) continue;
        int guns = 0;
        for (int m = 0; m < c->nsec; m++) if (c->sec[m].gun == g) guns += c->sec[m].barrels;
        if (guns == 0) continue;
        k += snprintf(out + k, n - k, "%s%d x %s", k ? ", " : "", guns, c->sec_gun[g].name);
        if (k >= n) break;
    }
    if (!out[0]) snprintf(out, n, "NONE");
}

/* Print text from x at most MAXC characters a line, breaking between words,
 * on at most maxl lines (the last cut short). Returns the lines used. */
static int wrap_text(int x, int y, const char *style, const char *s, int maxl)
{
    int lines = 0;
    while (*s && lines < maxl) {
        int n = (int)strlen(s);
        if (n > MAXC) {
            n = MAXC;
            if (lines + 1 < maxl) { while (n > 0 && s[n] != ' ') n--; if (n == 0) n = MAXC; }
        }
        rdpq_text_printf(NULL, FONT_HUD, x, y + lines * 10, "%s%.*s", style, n, s);
        s += n; while (*s == ' ') s++;
        lines++;
    }
    return lines ? lines : 1;
}

static void draw(void)
{
    int cls = current_class();
    const shipclass_t *c = cls >= 0 ? &SHIPS[cls] : NULL;
    const int VT = 38, VH = 112;                     /* the 3D window: rows VT .. VT+VH */

    surface_t *disp = display_get();
    rdpq_attach(disp, display_get_zbuf());
    gl_context_begin();
    render_begin_3d();
    if (c && c->playable) {
        view_t v;
        g_showroom = true;
        render_world_view(0, 0, 240 - VT - VH, 320, VH, &v);
        g_showroom = false;
    }
    glDisable(GL_SCISSOR_TEST);
    gl_context_end();

    /* frame: dark bands above and below the window */
    rdpq_set_mode_fill(RGBA32(12, 22, 40, 255));
    rdpq_fill_rectangle(0, 0, 320, VT);
    rdpq_fill_rectangle(0, VT + VH, 320, 240);
    if (!c || !c->playable) {                         /* no model yet: dark water */
        rdpq_set_mode_fill(RGBA32(20, 40, 66, 255));
        rdpq_fill_rectangle(0, VT, 320, VT + VH);
    }
    /* tabs */
    for (int t = 0; t < NUM_TYPES; t++) {
        int x0 = TAB_X0 + t * TAB_W, cur = t == sel.tab;
        rdpq_set_mode_fill(cur ? RGBA32(30, 60, 95, 255) : RGBA32(18, 32, 54, 255));
        rdpq_fill_rectangle(x0, 20, x0 + TAB_W - 1, VT);
        if (cur) {
            rdpq_set_mode_fill(RGBA32(255, 215, 80, 255));
            rdpq_fill_rectangle(x0, 20, x0 + TAB_W - 1, 21);
        }
    }
    rdpq_set_mode_standard();
    char line[64];
    snprintf(line, sizeof(line), "SHIP SELECT: %s", sel.side ? "AXIS" : "ALLIES");
    gfx_head(160, 15, line);
    for (int t = 0; t < NUM_TYPES; t++) {
        int list[8], n = tab_ships(sel.side, t, list);
        bool any = false;
        for (int i = 0; i < n; i++) any |= SHIPS[list[i]].playable;
        const char *nm = TAB_NAME[t];
        int x = TAB_X0 + t * TAB_W + TAB_W / 2 - (int)strlen(nm) * CW / 2;
        rdpq_text_printf(NULL, FONT_HUD, x, 32, t == sel.tab ? "^01%s" : any ? "%s" : "^02%s", nm);
    }

    if (!c) { centre(VT + VH / 2, "NONE IN THIS NAVY YET"); }
    else {
        int list[8], n = tab_ships(sel.side, sel.tab, list);
        if (!c->playable) centre(VT + VH / 2, "^02NOT YET IN SERVICE");
        /* name, with arrows when there are others in the tab */
        snprintf(line, sizeof(line), "%s%s%s%s%s", n > 1 ? "< " : "", c->name, c->hull_id[0] ? " " : "",
                 c->hull_id, n > 1 ? " >" : "");
        centre(VT + VH + 11, line);
        int y = VT + VH + 22, L = 8;
        rdpq_text_printf(NULL, FONT_HUD, L, y, "%s %s  %.0f T  %.0f KN  %d/%d",
                         NATION_NAME[c->nation], TYPE_NAME[c->type], c->disp_t, c->max_knots, sel.pick + 1, n);
        y += 10;
        if (c->type == TYPE_CV || c->type == TYPE_SS) {
            y += 10 * wrap_text(L, y, "", c->notes ? c->notes : "", 2);
            if (c->guns && c->guns[0]) { rdpq_text_printf(NULL, FONT_HUD, L, y, "GUNS %.*s", MAXC - 5, c->guns); y += 10; }
            if (c->type == TYPE_SS) {
                rdpq_text_printf(NULL, FONT_HUD, L, y, "DIVES %.0f S  TEST %.0f M  BATT %.0f H AT %.0f KN  %s%s",
                                 c->dive_s, c->test_depth_m, c->batt_h, c->batt_kn, c->radar ? "RADAR " : "NO RADAR",
                                 c->radar ? c->radar : "");
                y += 10;
            }
        } else {
            rdpq_text_printf(NULL, FONT_HUD, L, y, "MAIN %s  %.1f KM", c->guns, c->range_km);
            y += 10;
            char sec[96];
            secondary_text(c, sec, sizeof(sec));
            rdpq_text_printf(NULL, FONT_HUD, L, y, "SEC  %.*s", MAXC - 5, sec);
            y += 10;
            rdpq_text_printf(NULL, FONT_HUD, L, y, "BELT %.0f MM  RELOAD %.0f S", c->belt_mm, c->reload_s);
            if (c->tt_tubes) rdpq_text_printf(NULL, FONT_HUD, L + 25 * CW, y, "TUBES %d", c->tt_tubes);
            rdpq_text_printf(NULL, FONT_HUD, L + 35 * CW, y, "%s%s", c->radar ? "RADAR " : "NO RADAR", c->radar ? c->radar : "");
            y += 10;
            if (c->dc) {
                rdpq_text_printf(NULL, FONT_HUD, L, y, "DEPTH CHARGES %d  %d RACKS  %d THROWERS  SONAR", c->dc_load, c->dc_racks, c->dc_throwers);
                y += 10;
            }
        }
        if (c->fit) wrap_text(L, y, "^01", c->fit, 1);
    }
    if (sel.msg_t > 0.0f) centre(VT + VH - 8, "^02NOT YET IN SERVICE: CHOOSE ANOTHER");
    rdpq_text_printf(NULL, FONT_HUD, 8, 236, "L/R TYPE  LT/RT SHIP  STICK TURN  A CHOOSE  B BACK");
    rdpq_detach_show();
}

bool shipsel_update(void)
{
    if (!sel.open) return false;
    joypad_buttons_t b = joypad_get_buttons_pressed((joypad_port_t)sel.port);
    joypad_inputs_t in = joypad_get_inputs((joypad_port_t)sel.port);
    bool chose = false;
    int before = current_class();
    int list[8];
    if (b.l || b.r) {
        sel.tab = (sel.tab + (b.r ? 1 : NUM_TYPES - 1)) % NUM_TYPES;
        sel.pick = 0;
        sfx_ui(UI_MOVE);
    }
    int n = tab_ships(sel.side, sel.tab, list);
    if (n > 0 && (b.d_left || b.d_right)) {
        sel.pick = (sel.pick + (b.d_right ? 1 : n - 1)) % n;
        sfx_ui(UI_MOVE);
    }
    int cls = current_class();
    if (cls != before && cls >= 0) showroom_setup(cls);
    if (b.a) {
        if (cls >= 0 && SHIPS[cls].playable) {
            *sel.cls = cls;
            chose = true;
            sfx_ui(UI_SELECT);
            shipsel_close();
            return true;
        }
        sel.msg_t = 2.0f;
        sfx_ui(UI_BACK);
    } else if (b.b) {
        sfx_ui(UI_BACK);
        shipsel_close();
        return false;
    }
    /* the camera circles slowly; the stick turns it */
    sel.angle += 1.0f / 60.0f * (0.25f + in.stick_x / 85.0f * 1.5f);
    g_show_angle = sel.angle;
    if (sel.msg_t > 0.0f) sel.msg_t -= 1.0f / 60.0f;
    draw();
    return chose;
}
