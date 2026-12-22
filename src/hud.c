/*
 * Naval Combat Operations - 2D overlay: HUD, scope mask, collision warning,
 * controls diagram, pause and result text; and the whole battle frame.
 */
#include <libdragon.h>
#include <GL/gl.h>
#include <GL/gl_integration.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "hud.h"
#include "campaign.h"
#include "render.h"
#include "sim.h"
#include "netplay.h"
#include "save.h"
#include "perf.h"
#include "damage.h"
#include "torpedo.h"
#include "sub.h"
#include "tacmap.h"
#include "air.h"

/* ---------------------------------------------------------------- 2D overlay */

static void fill_rect(int x0, int y0, int x1, int y1)
{
    if (x1 > x0 && y1 > y0) rdpq_fill_rectangle(x0, y0, x1, y1);
}

/* Large round scope: black outside a circle filling most of the view. */
static void draw_scope_mask(int left, int top, int w, int h)
{
    float cx = w * 0.5f, cy = h * 0.5f, R = h * 0.48f;
    rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
    for (int y = 0; y < h; y++) {
        float dy = y + 0.5f - cy;
        if (fabsf(dy) >= R) { fill_rect(left, top + y, left + w, top + y + 1); continue; }
        float half = sqrtf(R * R - dy * dy);
        fill_rect(left, top + y, left + (int)(cx - half), top + y + 1);
        fill_rect(left + (int)(cx + half), top + y, left + w, top + y + 1);
    }
    /* crosshair with range ticks */
    rdpq_set_mode_fill(RGBA32(20, 20, 20, 255));
    int icx = left + (int)cx, icy = top + (int)cy, r = (int)R;
    fill_rect(icx - r, icy, icx - 4, icy + 1);
    fill_rect(icx + 4, icy, icx + r, icy + 1);
    fill_rect(icx, icy - r, icx + 1, icy - 4);
    fill_rect(icx, icy + 4, icx + 1, icy + r);
    for (int t = 1; t <= 4; t++) {
        int o = t * r / 5;
        fill_rect(icx - 2, icy + o, icx + 3, icy + o + 1);
        fill_rect(icx - o, icy - 2, icx - o + 1, icy + 3);
        fill_rect(icx + o, icy - 2, icx + o + 1, icy + 3);
    }
}

/* Red arrow pointing toward a predicted collision. In the scope it sits in
 * the black area outside the circle; otherwise at the screen edge. It is
 * steady when contact is more than 3 s away, then blinks faster. */
static void draw_collision_warning(const ship_t *s, int left, int top, int w, int h, const view_t *v)
{
    if (!s->warn || v->bullet) return;
    if (s->warn_t < 3.0f) {
        uint32_t ms = (uint32_t)(get_ticks_us() / 1000);
        uint32_t period = s->warn_t < 1.5f ? 120 : 220;
        if ((ms / period) & 1) return;
    }
    float cam_yaw = atan2f(v->at[0] - v->eye[0], v->at[2] - v->eye[2]);
    float obs_yaw = atan2f(s->warn_x - v->eye[0], s->warn_z - v->eye[2]);
    float th = wrap_angle(obs_yaw - cam_yaw);
    float dx = -sinf(th), dy = -cosf(th);         /* screen: up = ahead, left = port */
    float cx = left + w * 0.5f, cy = top + h * 0.5f;
    float px, py;
    if (v->scope) {
        float R = h * 0.48f + 14.0f;
        px = cx + dx * R; py = cy + dy * R;
    } else {
        px = cx + dx * (w * 0.5f - 18.0f); py = cy + dy * (h * 0.5f - 18.0f);
    }
    px = clampf(px, left + 12.0f, left + w - 12.0f);
    py = clampf(py, top + 12.0f, top + h - 12.0f);

    float tip[2]  = { px + dx * 10.0f, py + dy * 10.0f };
    float b1[2]   = { px - dx * 6.0f - dy * 8.0f, py - dy * 6.0f + dx * 8.0f };
    float b2[2]   = { px - dx * 6.0f + dy * 8.0f, py - dy * 6.0f - dx * 8.0f };
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    rdpq_set_prim_color(RGBA32(255, 40, 30, 255));
    rdpq_triangle(&TRIFMT_FILL, tip, b1, b2);
    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - (w <= 160 ? 36 : 52), top + (w <= 160 ? 52 : 62), w <= 160 ? "^02COLL %.1fs" : "^02COLLISION %.1fs", s->warn_t);
}

static void fill_circle(int cx, int cy, int r)
{
    for (int y = -r; y <= r; y++) {
        int half = (int)sqrtf((float)(r * r - y * y) + 0.5f);
        rdpq_fill_rectangle(cx - half, cy + y, cx + half + 1, cy + y + 1);
    }
}

/* Stylised N64 controller with the game's button layout labelled below it.
 * The diagram is 150 x 100 px with its top-left at (ox, oy). */
void draw_controls_panel(int ox, int oy)
{
    #define R(x0, y0, x1, y1) rdpq_fill_rectangle(ox + (x0), oy + (y0), ox + (x1), oy + (y1))
    rdpq_set_mode_fill(RGBA32(95, 95, 102, 255));         /* L / R shoulders */
    R(8, 0, 42, 6); R(108, 0, 142, 6);
    rdpq_set_mode_fill(RGBA32(178, 178, 184, 255));       /* body and prongs */
    R(8, 4, 142, 44); R(4, 9, 146, 40);
    R(10, 40, 40, 78); R(13, 78, 37, 84);
    R(60, 40, 90, 94); R(63, 94, 87, 100);
    R(110, 40, 140, 78); R(113, 78, 137, 84);
    rdpq_set_mode_fill(RGBA32(70, 70, 76, 255));          /* D-pad */
    R(16, 19, 34, 25); R(22, 13, 28, 31);
    rdpq_set_mode_fill(RGBA32(55, 55, 60, 255));          /* stick well, Z trigger */
    fill_circle(ox + 75, oy + 54, 10);
    R(69, 78, 81, 88);
    rdpq_set_mode_fill(RGBA32(225, 225, 228, 255));       /* stick cap */
    fill_circle(ox + 75, oy + 54, 5);
    rdpq_set_mode_fill(RGBA32(205, 40, 40, 255));         /* Start */
    fill_circle(ox + 75, oy + 22, 3);
    rdpq_set_mode_fill(RGBA32(40, 150, 70, 255));         /* B */
    fill_circle(ox + 102, oy + 20, 4);
    rdpq_set_mode_fill(RGBA32(40, 70, 200, 255));         /* A */
    fill_circle(ox + 109, oy + 31, 4);
    rdpq_set_mode_fill(RGBA32(240, 200, 40, 255));        /* C buttons */
    fill_circle(ox + 128, oy + 12, 3); fill_circle(ox + 128, oy + 30, 3);
    fill_circle(ox + 119, oy + 21, 3); fill_circle(ox + 137, oy + 21, 3);
    #undef R

    rdpq_set_mode_standard();
    rdpq_text_printf(NULL, FONT_HUD, ox + 71, oy + 87, "Z");
    int ly = oy + 106;
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly,      "STICK AIM GUNS");
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly + 10, "Z FIRE  L MAP");
    rdpq_text_printf(NULL, FONT_HUD, 20,  ly + 20, "R SEC  R+Z TORPS");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly,      "C UP/DN ENGINE");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly + 10, "C LT/RT RUDDER");
    rdpq_text_printf(NULL, FONT_HUD, 168, ly + 20, "A/B ZOOM IN/OUT");
}

/* Damage diagram: the hull seen from the side, stern to bow (bow on the
 * right), one block per section coloured by the damage it has taken; an
 * orange mark over a fire, a blue line under flooding. 62 x 9 px at (x, y). */
static void draw_damage_diagram(const ship_t *s, int x, int y)
{
    static const int W[NUM_SECTIONS] = { 10, 13, 14, 13, 10 };    /* bow .. stern */
    float share = s->c->hp / NUM_SECTIONS;
    int bx = x + 62;                                  /* drawn from the bow, leftward */
    for (int k = 0; k < NUM_SECTIONS; k++) {
        int w = W[k], x1 = bx, x0 = bx - w;
        float f = s->sect_dmg[k] / share;
        color_t c = f <= 0.01f ? RGBA32(70, 150, 80, 255) : f < 0.5f ? RGBA32(225, 205, 60, 255)
                  : f < 1.0f   ? RGBA32(235, 130, 40, 255) : RGBA32(220, 45, 35, 255);
        rdpq_set_mode_fill(c);
        if (k == HS_BOW) {                            /* a pointed bow */
            rdpq_fill_rectangle(x0, y + 2, x1 - 4, y + 7);
            rdpq_fill_rectangle(x1 - 4, y + 3, x1 - 1, y + 7);
        } else if (k == HS_STERN) {
            rdpq_fill_rectangle(x0 + 1, y + 2, x1, y + 7);
        } else {
            rdpq_fill_rectangle(x0, y + 2, x1, y + 7);
        }
        bx = x0 - 1;
    }
    uint32_t ms = (uint32_t)(get_ticks_us() / 1000);
    if (s->fire_t > 0.0f && ((ms / 150) & 1)) {
        int sec = hull_section(s, s->fire_z), px = x + 62;
        for (int k = 0; k < sec; k++) px -= W[k] + 1;
        px -= W[sec] / 2;
        rdpq_set_mode_fill(RGBA32(255, 140, 20, 255));
        rdpq_fill_rectangle(px - 2, y, px + 2, y + 2);
    }
    if (s->flood_t > 0.0f) {
        rdpq_set_mode_fill(RGBA32(60, 120, 255, 255));
        rdpq_fill_rectangle(x + 8, y + 8, x + 54, y + 9);
    }
}

/* Damage states that are still going on, as one short line. */
static void damage_flags(const ship_t *s, char *out, int n, bool compact)
{
    int k = 0;
    out[0] = 0;
    if (s->fire_t > 0.0f)        k += snprintf(out + k, n - k, compact ? "FIRE " : "FIRE  ");
    if (s->flood_t > 0.0f)       k += snprintf(out + k, n - k, compact ? "FLD " : "FLOODING  ");
    if (s->jam_t > 0.0f)         k += snprintf(out + k, n - k, compact ? "JAM " : "RUDDER JAMMED  ");
    if (s->speed_max < 0.99f && k < n)
        snprintf(out + k, n - k, compact ? "E%d" : "ENGINES %d%%", (int)(s->speed_max * 100.0f + 0.5f));
}

static const char *TELEGRAPH_SHORT[NUM_TELEGRAPH] = {
    "FULL AST", "HALF AST", "STOP", "SLOW", "HALF", "STD", "FULL"
};

/* Per-player HUD inside its viewport (left, top, w, h). Quarter-screen views
 * (4 players) use a compact layout. */
static void draw_hud(int viewer, int left, int top, int w, int h, const view_t *v)
{
    ship_t *s = &ships[viewer];
    ship_t *t = target_of(s);
    int ni = nearest_enemy(s, s->x, s->z);
    const shipclass_t *c = s->c;
    bool compact = w <= 160;
    int L = left + (compact ? 8 : 14);

    if (v->scope) draw_scope_mask(left, top, w, h);
    if (g_night) {                     /* night: the world dimmed under the HUD */
        rdpq_set_mode_standard();
        rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
        rdpq_set_prim_color(RGBA32(2, 4, 14, 120));
        rdpq_fill_rectangle(left, top, left + w, top + h);
        rdpq_set_mode_standard();
    }

    /* plates under the two text blocks (sized to the lines shown), and in
     * the full layout an icon beside each line */
    char flags[48];
    damage_flags(s, flags, sizeof(flags), compact);
    bool ev = s->ev_t > 0.0f && s->ev_text[0];
    bool torp_line = c->torp && !s->sinking;
    bool special = !s->sinking && (is_sub(s) || c->type == TYPE_CV || c->dc);
    {
        int y1 = top + (compact ? 26 : 30);
        if (ev) y1 = top + (compact ? 46 : 52);
        else if (flags[0]) y1 = top + (compact ? 36 : 40);
        gfx_panel(left + 3, top + 5, left + w - (compact ? 38 : 80), y1);
        int y0 = top + h - (special ? (compact ? 46 : 54) : torp_line ? (compact ? 36 : 42) : (compact ? 26 : 30));
        gfx_panel(left + 3, y0, left + w - 4, top + h - 3);
    }
    if (!compact) {
        static const int TYPE_ICON[NUM_TYPES] = { IC_BB, IC_CR, IC_DD, IC_CV, IC_SS };
        gfx_icons_begin();
        gfx_icon(TYPE_ICON[c->type], left + 4, top + 9);
        gfx_icon(IC_SPEED, left + 4, top + 19);
        if (flags[0]) gfx_icon(s->fire_t > 0.0f ? IC_FIRE : s->flood_t > 0.0f ? IC_FLOOD : IC_WARNING, left + 4, top + 29);
        gfx_icon(IC_BEARING, left + 4, top + h - 29);
        gfx_icon(IC_SHELL, left + 4, top + h - 19);
        if (torp_line) gfx_icon(IC_TORPEDO, left + 4, top + h - 41);
        if (special) gfx_icon(is_sub(s) ? IC_DEPTH : c->type == TYPE_CV ? IC_PLANE : IC_DC, left + 4, top + h - 53);
    }
    rdpq_set_mode_standard();

    int hull_pct = (int)(100.0f * s->hp / c->hp + 0.5f);
    int rud = (int)(fabsf(s->rudder) * 35.0f + 0.5f);
    const char *rs = rud == 0 ? "" : (s->rudder > 0.0f ? "S" : "P");
    float rng_km = range_for_elev(c->shell_speed, s->aim_elev) * 0.01f;
    float tgt_km = -1.0f;
    if (t) { float dx = t->x - s->x, dz = t->z - s->z; tgt_km = sqrtf(dx * dx + dz * dz) * 0.01f; }

    if (compact) {
        rdpq_text_printf(NULL, FONT_HUD, L, top + 12, "%s %d%%", s->sname, hull_pct);
        rdpq_text_printf(NULL, FONT_HUD, L, top + 22, "%s %2.0fkn R%d%s", TELEGRAPH_SHORT[s->telegraph], s->speed_kn, rud, rs);
        if (t) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 20, "RNG%4.1f TGT%4.1f", rng_km, tgt_km);
        else   rdpq_text_printf(NULL, FONT_HUD, L, top + h - 20, "RNG%4.1f TGT --", rng_km);
    } else {
        if (s->hid[0]) rdpq_text_printf(NULL, FONT_HUD, L, top + 16, "%s (%s)  HULL %d%%", s->name, s->hid, hull_pct);
        else               rdpq_text_printf(NULL, FONT_HUD, L, top + 16, "%s  HULL %d%%", s->name, hull_pct);
        rdpq_text_printf(NULL, FONT_HUD, L, top + 26, "%s %4.1fkn  RUD %2d%s",
                         TELEGRAPH_NAME[s->telegraph], s->speed_kn, rud, rs);
        int brg = (int)(RAD2DEG(-s->aim_rel) + 360.5f) % 360;
        if (t) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 22, "BRG %03d EL %4.1f RNG %3.1fkm TGT %3.1fkm",
                                brg, RAD2DEG(s->aim_elev), rng_km, tgt_km);
        else   rdpq_text_printf(NULL, FONT_HUD, L, top + h - 22, "BRG %03d EL %4.1f RNG %3.1fkm TGT --",
                                brg, RAD2DEG(s->aim_elev), rng_km);
    }

    /* damage: diagram, what is still burning/flooding/jammed, the latest report */
    {
        if (!compact) draw_damage_diagram(s, left + w - 76, top + 18);
        rdpq_set_mode_standard();
        if (flags[0]) rdpq_text_printf(NULL, FONT_HUD, L, top + (compact ? 32 : 36), "^02%s", flags);
        if (ev) {
            if (compact) rdpq_text_printf(NULL, FONT_HUD, L, top + 42, "%.22s", s->ev_text);
            else         rdpq_text_printf(NULL, FONT_HUD, L, top + 48, "%s", s->ev_text);
        }
        /* hit marker: our shells striking home */
        if (s->hitmark_t > 0.0f && !v->bullet) {
            const char *hm = s->hitmark == 1 ? "^01HIT" : s->hitmark == 2 ? "HIT - NO PENETRATION"
                           : s->hitmark == 4 ? "^01TORPEDO HIT" : "SEC HIT";
            int len = s->hitmark == 1 ? 3 : s->hitmark == 4 ? 11 : (int)strlen(hm);
            if (compact && s->hitmark == 2) { hm = "HIT NO PEN"; len = 10; }
            rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - len * 3, top + h / 2 + (v->scope ? 22 : 30), "%s", hm);
        }
        /* a torpedo track seen coming: its bearing, port or starboard */
        if (s->torp_warn_t > 0.0f && !s->sinking) {
            int deg = (int)(fabsf(RAD2DEG(s->torp_warn_rel)) + 0.5f);
            bool blink = ((int)(battle_time * 4.0f) & 1) == 0;
            if (compact) rdpq_text_printf(NULL, FONT_HUD, L, top + 52, "%sTORPEDO %s", blink ? "^02" : "", s->torp_warn_rel > 0.0f ? "PORT" : "STBD");
            else {
                gfx_icons_begin(); gfx_icon(IC_TORPEDO, left + w / 2 - 74, top + 55); rdpq_set_mode_standard();
                rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - 63, top + 62, "%sTORPEDO TRACK %03d %s",
                                  blink ? "^02" : "", deg, s->torp_warn_rel > 0.0f ? "PORT" : "STBD");
            }
        }
    }
    /* an enemy strike seen on its way in (within 15 km): how many, their bearing and range */
    if (!s->sinking) {
        int best = -1; float bd = 1500.0f * 1500.0f;
        for (int i = 0; i < MAX_FLIGHTS; i++) {
            const flight_t *f = &flights[i];
            if (!f->active || f->team == s->team || f->mission != MS_STRIKE || (f->state != FS_OUT && f->state != FS_ATTACK)) continue;
            float dx = f->x - s->x, dz = f->z - s->z, d = dx * dx + dz * dz;
            if (d < bd && air_seen(s->team, f)) { bd = d; best = i; }
        }
        if (best >= 0) {
            const flight_t *f = &flights[best];
            int brg = (int)(RAD2DEG(-atan2f(f->x - s->x, f->z - s->z)) + 720.5f) % 360;
            if (compact) rdpq_text_printf(NULL, FONT_HUD, L, top + 62, "^02AIR %d %03d", f->planes, brg);
            else {
                gfx_icons_begin(); gfx_icon(IC_PLANE, left + w / 2 - 77, top + 67); rdpq_set_mode_standard();
                rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - 66, top + 74, "^02AIRCRAFT %d  %03d %.1fkm",
                                 f->planes, brg, sqrtf(bd) * 0.01f);
            }
        }
    }
    /* torpedoes: tubes loaded, the speed setting and its range, reloads;
     * yellow while R is held (the torpedo shift) */
    if (c->torp && !s->sinking) {
        int set = s->tt_set < c->torp->nset ? s->tt_set : 0;
        int n = torp_loaded(s);
        char rl[20] = "";
        if (s->tt_reload_t > 0.0f) snprintf(rl, sizeof(rl), "  RELOAD %d", (int)(s->tt_reload_t + 0.99f));
        else if (s->tt_spare) snprintf(rl, sizeof(rl), "  +%d", s->tt_spare);
        const char *hl = s->r_held ? "^01" : "";
        if (compact) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 30, "%sT%d %2.0fK %.0fKM", hl, n,
                                      c->torp->kn[set], c->torp->range_m[set] * 0.001f);
        else rdpq_text_printf(NULL, FONT_HUD, L, top + h - 34, "%sTORP %d  %2.0fKN %.1fKM%s%s", hl, n, c->torp->kn[set],
                              c->torp->range_m[set] * 0.001f, rl, s->r_held ? "  C UP/DN SPEED" : "");
    }

    /* a submarine: her depth (ordered and now), the battery; an escort:
     * depth charges left, the depth setting, and her nearest sonar contact */
    if (!s->sinking && is_sub(s)) {
        static const char *DN[3] = { "SURFACED", "PERISCOPE", "DEEP" }, *DS[3] = { "SURF", "PERI", "DEEP" };
        float want = s->depth_cmd == DEPTH_SURFACE ? 0.0f : s->depth_cmd == DEPTH_PERISCOPE ? PERISCOPE_M : c->test_depth_m;
        const char *mv = fabsf(s->depth - want) < 0.5f ? "" : s->depth < want ? " DIVING" : " SURFACING";
        int bat = (int)(s->battery * 100.0f + 0.5f);
        const char *bc = s->battery < 0.2f ? "^02" : "";
        if (s->holed) {
            if (compact) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 40, "^02HOLED %s", DS[0]);
            else rdpq_text_printf(NULL, FONT_HUD, L, top + h - 46, "^02HULL HOLED: CAN'T DIVE^00  BATT %d%%", bat);
        } else if (compact) {
            rdpq_text_printf(NULL, FONT_HUD, L, top + h - 40, "%s %3.0fm %sB%d", DS[s->depth_cmd], s->depth, bc, bat);
        } else {
            rdpq_text_printf(NULL, FONT_HUD, L, top + h - 46, "%s %3.0fm%s  %sBATT %d%%^00%s",
                             DN[s->depth_cmd], s->depth, mv, bc, bat, mv[0] ? "" : "  D-PAD UP/DN DEPTH");
        }
    } else if (!s->sinking && c->type == TYPE_CV) {
        /* a carrier: her squadrons ready on deck, planes in the air; orders on the map */
        int rd[MAX_SQUADRONS] = { 0 }, up = 0;
        for (int q = 0; q < MAX_SQUADRONS; q++) { int a, re; air_counts(s, q, &rd[q], &a, &re); up += a; }
        static const char ROLE_L[NUM_ROLES] = { 'F', 'D', 'T' };
        char sq[32] = "";
        int n = 0;
        for (int q = 0; q < MAX_SQUADRONS; q++)
            if (c->air[q].ac) n += snprintf(sq + n, sizeof(sq) - n, "%c%d ", ROLE_L[c->air[q].ac->role], rd[q]);
        if (compact) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 40, "%sUP%d", sq, up);
        else rdpq_text_printf(NULL, FONT_HUD, L, top + h - 46, "AIR %s UP %d%s  L MAP: ORDERS", sq, up,
                              s->deck_t > 0.0f ? "  ^02DECK OUT^00" : s->launch_fl >= 0 ? "  LAUNCHING" : "");
    } else if (!s->sinking && c->dc) {
        float cd;
        int k = sonar_nearest(s, &cd);
        char con[24] = "";
        if (k >= 0) {
            float cx, cz;
            sonar_contact(s->team, k, &cx, &cz, NULL, NULL, NULL);
            int brg = (int)(RAD2DEG(-atan2f(cx - s->x, cz - s->z)) + 720.5f) % 360;   /* true, clockwise */
            snprintf(con, sizeof(con), compact ? " C%.1f" : "  CONTACT %.1fkm %03d", cd * 0.01f, brg);
        }
        int set = (int)(c->dc->set_m[s->dc_set < c->dc->nset ? s->dc_set : 0] + 0.5f);
        const char *busy = s->dc_queue > 0 ? " DROPPING" : "";
        if (compact) rdpq_text_printf(NULL, FONT_HUD, L, top + h - 40, "DC%d %dm%s", s->dc_left, set, con);
        else rdpq_text_printf(NULL, FONT_HUD, L, top + h - 46, "DC %d  SET %dm%s%s%s", s->dc_left, set, busy,
                              con[0] ? "^01" : "", con[0] ? con : "  D-PAD DN DROP L/R SET");
    }

    /* Gun bars: one per main turret, split into one segment per gun. Each
     * segment empties when its gun fires and refills over its reload.
     * Green = loaded and on the reticle, yellow = loaded but the turret is
     * still training (or blocked), orange = reloading. A white tick marks
     * the gun the next press of Z fires. */
    const int BAR_W = compact ? 14 : 26, BAR_H = compact ? 4 : 6, CELL = compact ? 24 : 38;
    const int BX0 = compact ? L : left + 38;
    int by0 = top + h - (compact ? 13 : 19);
    int ng = next_gun_to_fire(s), next_tur = c->gun_tur[ng], next_bar = c->gun_bar[ng];
    for (int i = 0; i < c->nturrets; i++) {
        int bx = BX0 + i * CELL + 9, nb = c->tur[i].barrels;
        int seg = (BAR_W - (nb - 1)) / nb;              /* segment width, 1-pixel gaps */
        bool on = turret_on_target(s, i);
        rdpq_set_mode_fill(RGBA32(40, 40, 48, 255));
        for (int b = 0; b < nb; b++) {
            int sx = bx + b * (seg + 1);
            rdpq_fill_rectangle(sx, by0, sx + seg, by0 + BAR_H);
        }
        if (s->tur_state[i] != TUR_OK) {
            /* out of action: dark red, filling as the crew repair it; wrecked: solid */
            float frac = s->tur_state[i] == TUR_WRECKED ? 1.0f : 1.0f - clampf(s->tur_fix[i] / TURRET_FIX_S, 0.0f, 1.0f);
            rdpq_set_mode_fill(RGBA32(150, 30, 25, 255));
            rdpq_fill_rectangle(bx, by0, bx + (int)(frac * BAR_W + 0.5f), by0 + BAR_H);
            continue;
        }
        for (int b = 0; b < nb; b++) {
            int sx = bx + b * (seg + 1);
            float rl = s->tur[i].reload[b];
            float frac = 1.0f - clampf(rl / c->main_reload, 0.0f, 1.0f);
            color_t col = rl > 0.0f ? RGBA32(230, 130, 40, 255)
                        : on        ? RGBA32(80, 220, 90, 255)
                                    : RGBA32(235, 210, 60, 255);
            int fw = (int)(frac * seg + 0.5f);
            if (fw > 0) {
                rdpq_set_mode_fill(col);
                rdpq_fill_rectangle(sx, by0, sx + fw, by0 + BAR_H);
            }
            if (i == next_tur && b == next_bar) {
                rdpq_set_mode_fill(RGBA32(255, 255, 255, 255));
                rdpq_fill_rectangle(sx, by0 + BAR_H + 1, sx + seg, by0 + BAR_H + 2);
            }
        }
    }
    rdpq_set_mode_standard();
    int ty = top + h - (compact ? 8 : 12);
    if (!compact) rdpq_text_printf(NULL, FONT_HUD, L, ty, "Z%d", s->zoom);
    for (int i = 0; i < c->nturrets; i++) {
        if (s->tur_state[i] == TUR_OK) rdpq_text_printf(NULL, FONT_HUD, BX0 + i * CELL, ty, "%c", c->turret_letters[i]);
        else rdpq_text_printf(NULL, FONT_HUD, BX0 + i * CELL, ty, "^02%c", s->tur_state[i] == TUR_WRECKED ? 'X' : c->turret_letters[i]);
    }
    if (!compact && c->nsec > 0) {
        /* secondaries: out of range, ready (some mount loaded), or the
         * seconds until the first mount is loaded again */
        int sx0 = BX0 + c->nturrets * CELL + 4;
        bool in_range = ni >= 0 && secondary_in_range(s, &ships[ni]);
        float soonest = 1e9f;
        for (int m = 0; m < c->nsec; m++) soonest = fminf(soonest, fmaxf(s->sec_reload[m], 0.0f));
        if (!in_range)             rdpq_text_printf(NULL, FONT_HUD, sx0, ty, "SEC OOR");
        else if (soonest <= 0.0f)  rdpq_text_printf(NULL, FONT_HUD, sx0, ty, "SEC RDY");
        else                       rdpq_text_printf(NULL, FONT_HUD, sx0, ty, "SEC %d", (int)(soonest + 0.99f));
    }

    /* the minimap (the whole sea, north up) and the radar scope (ship's head up) */
    if (!v->bullet) {
        if (compact)       draw_hud_maps(viewer, left + w - 34, top + 4, MM_QUARTER, left + w - 18, top + 68, RD_QUARTER, false);
        else if (h <= 120) draw_hud_maps(viewer, left + w - 46, top + 32, MM_HALF, left + w - 72, top + 52, RD_HALF, false);
        else               draw_hud_maps(viewer, left + w - 60, top + 32, MM_FULL, left + w - 33, top + 118, RD_FULL, true);
    }

    draw_collision_warning(s, left, top, w, h, v);
    rdpq_set_mode_standard();
    if (v->bullet)
        rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - 40, top + 40, "^01BULLET CAM");
    if (s->sinking)
        rdpq_text_printf(NULL, FONT_HUD, left + w / 2 - 60, top + h / 2 + 24, "^02%s SINKING", s->sname);
}

/* After the battle: a report in pages, left and right on the D-pad or L/R.
 *   RESULT   who won and why: each side's objective and how it stood, and
 *            in the campaign the ending (what happened, or might have)
 *   SHIPS    each ship's hull left, main battery and secondary hits out of
 *            rounds fired (a carrier's MAIN is her aircraft's bomb hits, and
 *            TT their torpedo hits), damage done (hit points x10), ships sunk
 *   WEAPONS  the players' ships in detail: accuracy, torpedoes, bombs, depth
 *            charges, damage done and taken; each side's totals
 *   LOG      the timeline: ships sunk, the campaign's story
 *   CREDITS  the captain's pay, item by item (only for the Dashboard's battles)
 */
int report_page;
enum { RP_RESULT, RP_SHIPS, RP_WEAPONS, RP_LOG, RP_CREDITS, NUM_RP };
static const char *const RP_NAME[NUM_RP] = { "RESULT", "SHIPS", "WEAPONS", "LOG", "CREDITS" };

void hud_report_input(int dir)
{
    report_page = (report_page + dir + NUM_RP) % NUM_RP;
}

static void ctext(int y, const char *fmt, const char *txt)
{
    int vis = 0;                                   /* width without the colour codes */
    for (const char *c = txt; *c; c++) { if (*c == '^' && c[1] && c[2]) { c += 2; continue; } vis++; }
    rdpq_text_printf(NULL, FONT_HUD, 160 - vis * 3, y, fmt, txt);
}

static int pct(unsigned hit, unsigned of) { return of ? (int)(100u * hit / of) : 0; }
static int gmin(float t) { return (int)(t * 4.0f / 60.0f); }     /* battle minutes: time runs 4x */

static void report_result(void)
{
    char line[64];
    int y = 74;
    int mins = (int)(battle_time * 4.0f / 60.0f + 0.5f);
    if (campaign_active) {
        const cbattle_t *cb = &CAMP[camp_battle];
        snprintf(line, sizeof(line), "%s, %s", cb->name, cb->date);
        ctext(y, "^01%s", line); y += 11;
        snprintf(line, sizeof(line), "%d MINUTES OF BATTLE%s", mins, camp_timeout ? ", TO THE TIME LIMIT" : "");
        ctext(y, "%s", line); y += 15;
        for (int t = 0; t < 2; t++) {
            int side = t == 0 ? camp_side : camp_side ^ 1;
            char obj[56], prog[40];
            camp_objective_text(camp_battle, side, obj, sizeof(obj));
            camp_progress_text(side, prog, sizeof(prog));
            rdpq_text_printf(NULL, FONT_HUD, 20, y, "%s%s (%s)", winner == side ? "^01" : "^04", t ? "ENEMY" : "YOU", side ? "AXIS" : "ALLIES");
            rdpq_text_printf(NULL, FONT_HUD, 128, y, "%s", winner == side ? "^01WON" : winner == 2 ? "DRAWN" : "^02LOST");
            y += 10;
            rdpq_text_printf(NULL, FONT_HUD, 28, y, "%s", obj); y += 10;
            rdpq_text_printf(NULL, FONT_HUD, 28, y, "^04AT THE END: %s", prog); y += 14;
        }
        if (winner < 2) {
            ctext(y, "^01%s", winner == cb->hist ? "AS IT HAPPENED" : "AS IT MIGHT HAVE BEEN"); y += 11;
            for (int k = 0; k < 2; k++) if (cb->epi[winner][k]) { ctext(y, "%s", cb->epi[winner][k]); y += 10; }
        } else {
            ctext(y, "%s", "NEITHER SIDE HAD ITS WAY THAT DAY."); y += 10;
        }
        y += 6;
        if (winner == camp_side) {
            const cship_t *r = &cb->reward[camp_side];
            snprintf(line, sizeof(line), "%s IS FOR SALE IN BUY SHIPS", hull_name(r->cls, r->hull));
            ctext(y, "^01%s", line);
        }
    } else {
        const char *kind = net_role != NET_OFF ? "NETCART BATTLE" : num_players >= 2 ? "SPLIT SCREEN BATTLE" : "QUICK PLAY BATTLE";
        snprintf(line, sizeof(line), "%s, %s", kind, g_map->name);
        ctext(y, "^01%s", line); y += 11;
        snprintf(line, sizeof(line), "%d MINUTES OF BATTLE", mins);
        ctext(y, "%s", line); y += 16;
        for (int t = 0; t < 2; t++) {
            int n = 0, lost = 0;
            float dealt = 0.0f;
            for (int i = 0; i < num_ships; i++) {
                if (ships[i].team != t) continue;
                n++; lost += ships[i].sinking; dealt += ships[i].st.dealt;
            }
            snprintf(line, sizeof(line), "%s: %d OF %d SHIPS LOST, %d DAMAGE DONE", t ? "AXIS" : "ALLIES", lost, n, (int)(dealt * 10.0f + 0.5f));
            ctext(y, winner == t ? "^01%s" : "%s", line); y += 12;
        }
        y += 6;
        ctext(y, "%s", winner == 2 ? "BOTH FLEETS WERE LOST" : winner == 0 ? "THE AXIS FLEET WAS SUNK" : "THE ALLIED FLEET WAS SUNK");
    }
}

static void report_ships(void)
{
    rdpq_text_printf(NULL, FONT_HUD, 14, 72, "SHIP       HULL  MAIN    SEC     TT  DMG K");
    int y = 82;
    for (int team = 0; team < 2; team++) {
        rdpq_text_printf(NULL, FONT_HUD, 14, y, "^01%s", team ? "AXIS" : "ALLIES");
        y += 10;
        for (int i = 0; i < num_ships; i++) {
            const ship_t *s = &ships[i];
            if (s->team != team) continue;
            char hull[8];
            if (s->sinking) snprintf(hull, sizeof(hull), "SUNK");
            else snprintf(hull, sizeof(hull), "%3d%%", (int)(100.0f * s->hp / s->c->hp + 0.5f));
            bool you = false;
            for (int p = 0; p < num_players; p++) if (player_ship[p] == i) you = true;
            char tt[8] = "  -  ";
            bool cv = s->c->type == TYPE_CV;          /* a carrier: her aircraft's bombs and torpedoes */
            if (s->c->torp || cv) snprintf(tt, sizeof(tt), "%2d/%-2d", s->st.torp_hits, s->st.torps);
            rdpq_text_printf(NULL, FONT_HUD, 14, y, "%s%-10.10s %4s %3d/%-4d%3d/%-4d%s%4d %d",
                             you ? "^01" : "", s->sname, hull,
                             cv ? s->st.bomb_hits : s->st.hits, cv ? s->st.bombs : s->st.shots, s->st.sec_hits, s->st.sec_shots, tt,
                             (int)(s->st.dealt * 10.0f + 0.5f), s->st.kills);
            y += 10;
        }
        y += 4;
    }
}

static void report_weapons(void)
{
    int y = 74;
    for (int p = 0; p < num_players && p < MAX_PLAYERS; p++) {
        const ship_t *s = &ships[player_ship[p]];
        const battle_stats_t *st = &s->st;
        rdpq_text_printf(NULL, FONT_HUD, 14, y, "^01P%d %s%s", p + 1, s->name, s->sinking ? "  (SUNK)" : "");
        y += 10;
        if (num_players <= 2) {
            rdpq_text_printf(NULL, FONT_HUD, 22, y, "MAIN BATTERY  %3d HITS OF %4d  %3d%%", st->hits, st->shots, pct(st->hits, st->shots)); y += 10;
            rdpq_text_printf(NULL, FONT_HUD, 22, y, "SECONDARIES   %3d HITS OF %4d  %3d%%", st->sec_hits, st->sec_shots, pct(st->sec_hits, st->sec_shots)); y += 10;
            rdpq_text_printf(NULL, FONT_HUD, 22, y, "TORPEDOES %2d/%-2d  BOMBS %2d/%-2d  DC %2d/%-2d",
                             st->torp_hits, st->torps, st->bomb_hits, st->bombs, st->dc_hits, st->dcs); y += 10;
            rdpq_text_printf(NULL, FONT_HUD, 22, y, "DAMAGE DONE %5d  TAKEN %5d  SUNK %d",
                             (int)(st->dealt * 10.0f + 0.5f), (int)(st->taken * 10.0f + 0.5f), st->kills); y += 14;
        } else {
            rdpq_text_printf(NULL, FONT_HUD, 22, y, "GUNS %d/%d %d%%  TT %d/%d  DMG %d/%d  K%d",
                             st->hits + st->sec_hits, st->shots + st->sec_shots, pct(st->hits + st->sec_hits, st->shots + st->sec_shots),
                             st->torp_hits, st->torps, (int)(st->dealt * 10.0f + 0.5f), (int)(st->taken * 10.0f + 0.5f), st->kills);
            y += 13;
        }
    }
    y += 2;
    rdpq_text_printf(NULL, FONT_HUD, 14, y, "^01EACH SIDE    SHOTS  HITS  TORP  DAMAGE  LOST"); y += 10;
    for (int t = 0; t < 2; t++) {
        unsigned shots = 0, hits = 0, torps = 0, th = 0, lost = 0;
        float dealt = 0.0f;
        for (int i = 0; i < num_ships; i++) {
            const ship_t *s = &ships[i];
            if (s->team != t) continue;
            shots += s->st.shots + s->st.sec_shots; hits += s->st.hits + s->st.sec_hits;
            torps += s->st.torps; th += s->st.torp_hits; dealt += s->st.dealt; lost += s->sinking;
        }
        rdpq_text_printf(NULL, FONT_HUD, 14, y, "%-10s %7u %5u %2u/%-2u %7d %4u", t ? "AXIS" : "ALLIES", shots, hits, th, torps,
                         (int)(dealt * 10.0f + 0.5f), lost);
        y += 10;
    }
}

static void report_log(void)
{
    int y = 74;
    if (blog_n == 0) { ctext(y + 40, "%s", "NOTHING OF NOTE: NO SHIP WAS SUNK"); return; }
    for (int k = 0; k < blog_n && y < 210; k++) {
        int m = gmin(blog[k].t);
        rdpq_text_printf(NULL, FONT_HUD, 8, y, "^04%2d MIN^00 %s", m, blog[k].text);
        y += 9;
    }
}

static void report_credits(void)
{
    char line[56];
    int y = 76;
    if (cur_profile < 0) { ctext(y + 40, "%s", "NO CAPTAIN: NOTHING ON RECORD"); return; }
    const profile_t *p = &profiles[cur_profile];
    snprintf(line, sizeof(line), "CAPTAIN %.10s", p->name);
    ctext(y, "^01%s", line); y += 16;
    if (last_pay.none) {
        ctext(y, "%s", "THIS BATTLE PAYS NO CREDITS."); y += 12;
        ctext(y, "%s", "QUICK PLAY AND SPLIT SCREEN ARE FOR"); y += 10;
        ctext(y, "%s", "PRACTICE: ONLY THE CAMPAIGN AND NETCART,"); y += 10;
        ctext(y, "%s", "FROM THE CAPTAIN'S DASHBOARD, PAY."); y += 16;
        ctext(y, "%s", "THE BATTLE IS STILL ON THE SERVICE RECORD.");
        return;
    }
    const struct { const char *what; uint32_t v; } it[] = {
        { "THE RESULT", last_pay.result }, { "DAMAGE DONE, FOR HER SIZE", last_pay.damage },
        { "SHIPS SUNK", last_pay.sunk }, { "HITS", last_pay.hits }, { "AGAINST SHIPS SAILED BY PEOPLE", last_pay.human },
        { "ONLINE: HALF AGAIN", last_pay.online }, { "FIRST WIN OF THIS BATTLE", last_pay.bonus },
    };
    for (unsigned k = 0; k < sizeof(it) / sizeof(it[0]); k++) {
        if (it[k].v == 0 && k > 0) continue;
        rdpq_text_printf(NULL, FONT_HUD, 40, y, "%-30s %6lu", it[k].what, (unsigned long)it[k].v);
        y += 10;
    }
    if (last_pay.pct != 100) {
        rdpq_text_printf(NULL, FONT_HUD, 40, y, "%-30s %5d%%", "DIFFICULTY", last_pay.pct);
        y += 10;
    }
    rdpq_set_mode_fill(RGBA32(230, 170, 60, 255));
    rdpq_fill_rectangle(40, y - 6, 280, y - 5);
    rdpq_set_mode_standard();
    y += 4;
    rdpq_text_printf(NULL, FONT_HUD, 40, y, "^01%-30s %6lu", "PAID", (unsigned long)last_pay.total); y += 10;
    rdpq_text_printf(NULL, FONT_HUD, 40, y, "%-30s %6lu", "CREDITS NOW", (unsigned long)p->credits); y += 14;
    if (last_pay.unlocked && campaign_active) {
        const cship_t *r = &CAMP[camp_battle].reward[camp_side];
        snprintf(line, sizeof(line), "UNLOCKED: %s", hull_name(r->cls, r->hull));
        ctext(y, "^01%s", line);
    }
}

static void draw_battle_report(void)
{
    if (!gfx_menu_bg()) {
        rdpq_set_mode_fill(RGBA32(8, 14, 28, 255));
        rdpq_fill_rectangle(0, 0, 320, 240);
        rdpq_set_mode_standard();
    }
    const char *msg = winner == 0 ? "VICTORY: ALLIES" : winner == 1 ? "VICTORY: AXIS" :
                      campaign_active ? "NO VICTORY: A DRAW" : "BOTH FLEETS LOST: DRAW";
    gfx_head(160, 45, msg);
    /* the page tabs */
    char tabs[64] = "";
    int n = 0;
    for (int k = 0; k < NUM_RP; k++)
        n += snprintf(tabs + n, sizeof(tabs) - n, k == report_page ? "^01%s " : "^04%s ", RP_NAME[k]);
    ctext(58, "%s", tabs);
    switch (report_page) {
    case RP_RESULT:  report_result();  break;
    case RP_SHIPS:   report_ships();   break;
    case RP_WEAPONS: report_weapons(); break;
    case RP_LOG:     report_log();     break;
    default:         report_credits(); break;
    }
    rdpq_set_mode_standard();
    if (last_payout >= 0 && cur_profile >= 0 && report_page != RP_CREDITS) {
        char line[48];
        if (last_pay.none) snprintf(line, sizeof(line), "NO CREDITS: NOT A DASHBOARD BATTLE");
        else snprintf(line, sizeof(line), "CAPTAIN %.10s: +%d CREDITS", profiles[cur_profile].name, last_payout);
        ctext(214, "^01%s", line);
    }
    const char *next = net_role == NET_CLIENT ? "< > PAGES   WAITING FOR THE HOST" :
                       net_role == NET_HOST ? "< > PAGES   START: BATTLE SETUP" : "< > PAGES   START: MENU";
    ctext(226, "%s", next);
}

/* In a campaign battle: both sides' objectives as they stand, the clock,
 * and the story's latest line. */
static void draw_campaign_strip(void)
{
    const cbattle_t *cb = &CAMP[camp_battle];
    char me[40], foe[40], clk[24];
    camp_progress_text(camp_side, me, sizeof(me));
    camp_progress_text(camp_side ^ 1, foe, sizeof(foe));
    float left = cb->limit_min * 60.0f - battle_time;
    if (left < 0.0f) left = 0.0f;
    snprintf(clk, sizeof(clk), "%d:%02d", (int)left / 60, (int)left % 60);
    /* under the ship's own text block, at the left */
    const int X = 6, Y = 52;
    gfx_panel(X, Y, X + 150, Y + 32);
    rdpq_text_printf(NULL, FONT_HUD, X + 5, Y + 10, "^01YOU^00 %s", me);
    rdpq_text_printf(NULL, FONT_HUD, X + 5, Y + 20, "^02FOE^00 %s", foe);
    rdpq_text_printf(NULL, FONT_HUD, X + 5, Y + 30, "^04TIME %s", clk);
    /* progress bars: ours and theirs */
    int w0 = (int)(clampf(camp_status[camp_side], 0.0f, 1.0f) * 60.0f), w1 = (int)(clampf(camp_status[camp_side ^ 1], 0.0f, 1.0f) * 60.0f);
    const int BX = X + 84;
    rdpq_set_mode_fill(RGBA32(40, 50, 60, 255));
    rdpq_fill_rectangle(BX, Y + 24, BX + 60, Y + 26); rdpq_fill_rectangle(BX, Y + 28, BX + 60, Y + 30);
    rdpq_set_mode_fill(RGBA32(80, 220, 90, 255));
    if (w0 > 0) rdpq_fill_rectangle(BX, Y + 24, BX + w0, Y + 26);
    rdpq_set_mode_fill(RGBA32(220, 70, 50, 255));
    if (w1 > 0) rdpq_fill_rectangle(BX, Y + 28, BX + w1, Y + 30);
    rdpq_set_mode_standard();
    if (camp_msg_t > 0.0f && camp_msg[1][0] && battle_time >= 12.0f) {
        int vis = (int)strlen(camp_msg[1]);
        gfx_panel(156 - vis * 3, 132, 164 + vis * 3, 148);
        rdpq_text_printf(NULL, FONT_HUD, 160 - vis * 3, 143, "^01%s", camp_msg[1]);
        rdpq_set_mode_standard();
    }
}

static void draw_center_text(void)
{
    net_draw_message();
    if (game_state == ST_OVER) {
        draw_battle_report();
    } else if (campaign_active && !paused) {
        if (!ships[player_ship[0]].map_open) draw_campaign_strip();
        if (battle_time < 12.0f) {
            char line[64];                   /* the campaign battle's objective, at the start */
            camp_objective_text(camp_battle, camp_side, line, sizeof(line));
            gfx_panel(30, 84, 290, 128);
            rdpq_text_printf(NULL, FONT_HUD, 160 - (int)strlen(CAMP[camp_battle].name) * 3, 96, "^01%s", CAMP[camp_battle].name);
            rdpq_text_printf(NULL, FONT_HUD, 160 - (int)strlen(line) * 3, 108, "%s", line);
            if (camp_msg[1][0]) rdpq_text_printf(NULL, FONT_HUD, 160 - (int)strlen(camp_msg[1]) * 3, 120, "^04%s", camp_msg[1]);
            rdpq_set_mode_standard();
        }
    } else if (paused) {
        gfx_panel(8, 20, 312, 220);
        gfx_head(160, 42, "PAUSED");
        rdpq_text_printf(NULL, FONT_HUD, 160 - 84, 212, "START RESUME  B QUIT  L FPS");
        draw_controls_panel(85, 54);
        rdpq_set_mode_standard();
    }
}

#ifdef TRAILER
extern volatile int trailer_hud;
#endif
void render_game(void)
{
    tacmap_prepare();                       /* the minimap and radar images, once a battle */
    surface_t *disp = display_get();
    surface_t *zbuf = display_get_zbuf();
    rdpq_attach(disp, zbuf);

    gl_context_begin();
    render_begin_3d();

    /* Viewports: 1 player full screen, 2 stacked, 3-4 in quarters.
     * GL viewports count y from the bottom; the 2D overlay from the top. */
    static view_t views[MAX_PLAYERS];
    int vl[MAX_PLAYERS], vt[MAX_PLAYERS], vw[MAX_PLAYERS], vh[MAX_PLAYERS];
    for (int p = 0; p < num_players; p++) {
        if (num_players == 1)      { vl[p] = 0; vt[p] = 0; vw[p] = 320; vh[p] = 240; }
        else if (num_players == 2) { vl[p] = 0; vt[p] = p * 120; vw[p] = 320; vh[p] = 120; }
        else                       { vl[p] = (p & 1) * 160; vt[p] = (p >> 1) * 120; vw[p] = 160; vh[p] = 120; }
        if (!ships[player_ship[p]].map_open)         /* the map covers the whole view */
            render_world_view(player_ship[p], vl[p], 240 - vt[p] - vh[p], vw[p], vh[p], &views[p]);
    }
    glDisable(GL_SCISSOR_TEST);
    gl_context_end();

    prof_begin();
    for (int p = 0; p < num_players; p++) {
        if (ships[player_ship[p]].map_open) draw_full_map(player_ship[p], vl[p], vt[p], vw[p], vh[p]);
#ifdef TRAILER
        else if (trailer_hud) continue;
#endif
        else draw_hud(player_ship[p], vl[p], vt[p], vw[p], vh[p], &views[p]);
    }
    prof_mark(PF_HUD);
    if (num_players >= 2) {
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(0, 119, 320, 121);
        if (num_players >= 3) {
            rdpq_fill_rectangle(159, 0, 161, 240);
            if (num_players == 3) rdpq_fill_rectangle(161, 121, 320, 240);   /* unused quarter */
        }
        rdpq_set_mode_standard();
    }
    if (show_perf) {
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(104, 2, 216, 12);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 106, 10, "^01%4.1f FPS %2d SHIPS", perf_fps, num_ships);
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(104, 12, 216, 22);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 106, 20, "^01SIM%4.1f GFX%5.1fms", perf_sim_ms, perf_gfx_ms);
#ifdef PERFTEST
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(40, 196, 280, 238);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 44, 206, "^01VIEWS  CHASE FPS  SCOPE FPS");
#ifdef PROFILE
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rdpq_fill_rectangle(4, 150, 316, 194);
        rdpq_set_mode_standard();
        rdpq_text_printf(NULL, FONT_HUD, 8, 160, "^01GFX/VIEW SEA%4.1f ISL%4.1f BND%4.1f", prof_ms[PF_SEA], prof_ms[PF_ISL], prof_ms[PF_BND]);
        rdpq_text_printf(NULL, FONT_HUD, 8, 170, "^01  SHIPS%5.1f FX%4.1f  HUD(ALL)%5.1f", prof_ms[PF_SHIP], prof_ms[PF_FX], prof_ms[PF_HUD]);
        rdpq_text_printf(NULL, FONT_HUD, 8, 180, "^01SIM TGT%4.1f AI%4.1f UPD%4.1f", prof_ms[PF_TGT], prof_ms[PF_AI], prof_ms[PF_UPD]);
        rdpq_text_printf(NULL, FONT_HUD, 8, 190, "^01    COL%4.1f SHELLS%4.1f", prof_ms[PF_COL], prof_ms[PF_SHL]);
#endif
        static const int VV[3] = { 1, 2, 4 };
        for (int k = 0; k < 3; k++)
            rdpq_text_printf(NULL, FONT_HUD, 44, 216 + k * 9, "^01  %d     %5.1f      %5.1f", VV[k],
                             bench_res[0][k][0], bench_res[1][k][0]);
#endif
    }
#ifdef TRAILER
    if (!trailer_hud)
#endif
    draw_center_text();
    rdpq_detach_show();
}

