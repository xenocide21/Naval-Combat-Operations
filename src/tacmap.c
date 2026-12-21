/*
 * Naval Combat Operations - the full map, the HUD minimap and the HUD radar.
 *
 * Map orientation: +Z (where the Axis fleet starts) is up, and the world's
 * -X is to the right, as it is when you look along +Z. Bearings are true,
 * clockwise from up. The radar is ship's-head up.
 */
#include <libdragon.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "tacmap.h"
#include "gfx.h"
#include "hud.h"
#include "sim.h"
#include "sub.h"
#include "damage.h"
#include "air.h"
#include "netplay.h"

#define SWEEP_S   1.5f          /* a radar aerial's turn, game seconds (about 10 rpm real) */
#define LEADER_S  45.0f         /* course leaders on the map: where she'll be in 3 real minutes */

/* ---------------------------------------------------------------- input */

void tacmap_input(ship_t *s, joypad_buttons_t *pr, joypad_inputs_t *in, float dt)
{
    if (pr->l) {
        s->map_open = !s->map_open;
        if (s->map_open) {
            if (s->map_zoom < 1) s->map_zoom = 1;
            s->cur_x = s->x; s->cur_z = s->z;
            s->map_cx = s->map_zoom > 1 ? s->x : 0.0f;
            s->map_cz = s->map_zoom > 1 ? s->z : 0.0f;
        }
    }
    if (!s->map_open) return;

    float half = MAP_HALF / s->map_zoom;           /* half the side of the view */
    if (pr->a && s->map_zoom < 4) { s->map_zoom *= 2; s->map_cx = s->cur_x; s->map_cz = s->cur_z; }
    if (pr->b && s->map_zoom > 1) { s->map_zoom /= 2; }
    half = MAP_HALF / s->map_zoom;

    /* the stick moves the cursor about a third of the view's width a second
     * at full tilt (real time: the map is the same at any time scale) */
    float sx = in->stick_x, sy = in->stick_y;
    if (fabsf(sx) < 6.0f) sx = 0.0f;
    if (fabsf(sy) < 6.0f) sy = 0.0f;
    float ax = clampf(sx / 80.0f, -1.0f, 1.0f), ay = clampf(sy / 80.0f, -1.0f, 1.0f);
    ax *= 0.3f + 0.7f * fabsf(ax);
    ay *= 0.3f + 0.7f * fabsf(ay);
    float v = half * 0.66f;                        /* units per second */
    s->cur_x = clampf(s->cur_x - ax * v * dt, -MAP_HALF, MAP_HALF);   /* right on screen is -X */
    s->cur_z = clampf(s->cur_z + ay * v * dt, -MAP_HALF, MAP_HALF);

    /* zoomed in: the view follows the cursor near its edges, inside the map */
    if (s->map_zoom == 1) { s->map_cx = s->map_cz = 0.0f; }
    else {
        float m = half * 0.75f;
        if (s->cur_x > s->map_cx + m) s->map_cx = s->cur_x - m;
        if (s->cur_x < s->map_cx - m) s->map_cx = s->cur_x + m;
        if (s->cur_z > s->map_cz + m) s->map_cz = s->cur_z - m;
        if (s->cur_z < s->map_cz - m) s->map_cz = s->cur_z + m;
        s->map_cx = clampf(s->map_cx, -MAP_HALF + half, MAP_HALF - half);
        s->map_cz = clampf(s->map_cz, -MAP_HALF + half, MAP_HALF - half);
    }

    /* a carrier's air orders: the D-pad picks one, Z gives it at the cursor */
    if (s->c->type == TYPE_CV) {
        if (pr->d_left)  s->order = (uint8_t)((s->order + NUM_ORDERS - 1) % NUM_ORDERS);
        if (pr->d_right) s->order = (uint8_t)((s->order + 1) % NUM_ORDERS);
        if (pr->z) {
            if (net_role == NET_CLIENT) {
                net_air_count++;                        /* the host gives it */
                snprintf(s->ev_text, sizeof(s->ev_text), "ORDER SENT: %s", ORDER_NAME[s->order]);
                s->ev_t = 2.0f;
            } else {
                air_order((int)(s - ships), s->order, s->cur_x, s->cur_z);
            }
        }
        pr->d_left = pr->d_right = 0;
    }

    /* the stick, A / B and Z belong to the map while it is open */
    in->stick_x = in->stick_y = 0;
    pr->a = pr->b = pr->z = 0;
}

/* ---------------------------------------------------------------- radar */

/* A radar's range is set against a battleship or cruiser. It falls off as
 * the fourth root of the target's radar cross-section: a destroyer is seen
 * at about 70% of it, a surfaced submarine at about 45%. Under water she
 * gives no echo. */
float radar_range_on(const ship_t *s, const ship_t *t)
{
    if (!s->c->radar_km) return 0.0f;
    if (is_sub(s) && ship_submerged(s)) return 0.0f;             /* the aerial is under water */
    if (is_sub(t) && t->depth > 1.0f) return 0.0f;
    float k = t->c->type == TYPE_DD ? 0.7f : t->c->type == TYPE_SS ? 0.45f : 1.0f;
    return s->c->radar_km * 100.0f * k;
}

/* Lookouts: a surface ship (or a submarine's periscope) inside LOOKOUT_KM. */
static bool lookout_sees(const ship_t *s, const ship_t *t, float d2)
{
    if (!ship_visible(s->team, t)) return false;
    if (is_sub(s) && s->depth > PERISCOPE_M + 1.0f) return false;  /* deep: blind */
    float r = LOOKOUT_KM * 100.0f;
    return d2 < r * r;
}

/* ---------------------------------------------------------------- drawing helpers */

static void rect(int x0, int y0, int x1, int y1)
{
    if (x1 > x0 && y1 > y0) rdpq_fill_rectangle(x0, y0, x1, y1);
}

static void disc(int cx, int cy, int r)
{
    if (r <= 0) { rect(cx, cy, cx + 1, cy + 1); return; }
    for (int y = -r; y <= r; y++) {
        int half = (int)sqrtf((float)(r * r - y * y) + 0.5f);
        rect(cx - half, cy + y, cx + half + 1, cy + y + 1);
    }
}

/* A circle's outline, one pixel wide, without gaps. */
static void ring(int cx, int cy, int r)
{
    for (int y = -r; y <= r; y++) {
        int ay = y < 0 ? -y : y;
        int h = (int)sqrtf((float)(r * r - ay * ay) + 0.5f);
        int hn = ay + 1 <= r ? (int)sqrtf((float)(r * r - (ay + 1) * (ay + 1)) + 0.5f) : 0;
        if (hn >= h) hn = h - 1;
        rect(cx - h, cy + y, cx - hn, cy + y + 1);
        rect(cx + hn + 1, cy + y, cx + h + 1, cy + y + 1);
    }
}

/* A dotted line, one dot every `gap` pixels. */
static void dots(float x0, float y0, float x1, float y1, float gap)
{
    float dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy);
    int n = (int)(L / gap);
    for (int i = 0; i <= n; i++) {
        float t = n ? (float)i / n : 0.0f;
        int x = (int)(x0 + dx * t), y = (int)(y0 + dy * t);
        rect(x, y, x + 1, y + 1);
    }
}

static void tri_mode(void)
{
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
}

/* A ship's arrow, its tip `len` pixels ahead of (x, y) along (fx, fy). */
static void arrow(float x, float y, float fx, float fy, float len, float wid, color_t c)
{
    rdpq_set_prim_color(c);
    float tip[2] = { x + fx * len, y + fy * len };
    float b1[2]  = { x - fx * len * 0.6f - fy * wid, y - fy * len * 0.6f + fx * wid };
    float b2[2]  = { x - fx * len * 0.6f + fy * wid, y - fy * len * 0.6f - fx * wid };
    rdpq_triangle(&TRIFMT_FILL, tip, b1, b2);
}

static int compass(float dx, float dz)          /* true bearing of (dx, dz), degrees */
{
    return (int)(RAD2DEG(-atan2f(dx, dz)) + 720.5f) % 360;
}

static const color_t C_SEA = { 14, 34, 58, 255 }, C_GRID = { 26, 54, 84, 255 }, C_LAND = { 104, 118, 78, 255 },
                     C_FRIEND = { 80, 160, 255, 255 }, C_ENEMY = { 255, 70, 60, 255 }, C_YOU = { 255, 230, 90, 255 },
                     C_SONAR = { 255, 150, 30, 255 }, C_DEAD = { 90, 90, 96, 255 };

/* Can viewer's side see ship t on the map? Every surface ship; her own
 * side's submarines; an enemy submarine only while her periscope is seen. */
static bool map_shows(const ship_t *v, const ship_t *t)
{
    if (t->sinking && t->sink_t > 8.0f) return false;
    return ship_visible(v->team, t);
}

/* ---------------------------------------------------------------- a chart (map and minimap) */

typedef struct { int x0, y0, size; float cx, cz, k; } chart_t;   /* k: pixels per unit */

static inline float ch_x(const chart_t *c, float wx) { return c->x0 + c->size * 0.5f - (wx - c->cx) * c->k; }
static inline float ch_y(const chart_t *c, float wz) { return c->y0 + c->size * 0.5f - (wz - c->cz) * c->k; }

static void chart_sea(const chart_t *c, bool grid)
{
    rdpq_set_mode_fill(C_SEA);
    rect(c->x0, c->y0, c->x0 + c->size, c->y0 + c->size);
    if (grid) {                                 /* a line every 10 km */
        rdpq_set_mode_fill(C_GRID);
        for (float g = -MAP_HALF + 1000.0f; g < MAP_HALF; g += 1000.0f) {
            int gx = (int)ch_x(c, g), gy = (int)ch_y(c, g);
            if (gx > c->x0 && gx < c->x0 + c->size) rect(gx, c->y0, gx + 1, c->y0 + c->size);
            if (gy > c->y0 && gy < c->y0 + c->size) rect(c->x0, gy, c->x0 + c->size, gy + 1);
        }
    }
    rdpq_set_mode_fill(C_LAND);
    for (int k = 0; k < NUM_ISLANDS; k++) {
        const island_t *is = &ISLANDS[k];
        int r = (int)(is->r * c->k + 0.5f);
        int x = (int)ch_x(c, is->x), y = (int)ch_y(c, is->z);
        if (x + r < c->x0 || x - r > c->x0 + c->size || y + r < c->y0 || y - r > c->y0 + c->size) continue;
        disc(x, y, r);
    }
}

/* The parts that don't move (the minimap's sea and islands, the radar
 * scope's face) are drawn once per battle into small images, one for each
 * HUD layout, and copied to the screen each frame: much cheaper than
 * hundreds of rectangles a frame. */
typedef struct { surface_t s; int size; bool ok; } cache_t;
static cache_t mm_cache[3], rd_cache[3];
static const int MM_SIZES[3] = { MM_FULL, MM_HALF, MM_QUARTER }, RD_SIZES[3] = { RD_FULL, RD_HALF, RD_QUARTER };
static int cached_map = -1;

static void radar_face(int cx, int cy, int r)
{
    rdpq_set_mode_fill(RGBA32(4, 22, 10, 255));
    disc(cx, cy, r);
    rdpq_set_mode_fill(RGBA32(20, 70, 36, 255));
    ring(cx, cy, r / 2);
    rect(cx, cy - r, cx + 1, cy - 2);                            /* ship's head */
    rdpq_set_mode_fill(RGBA32(70, 140, 90, 255));
    ring(cx, cy, r);
}

void tacmap_prepare(void)
{
    if (cached_map == g_map_index && mm_cache[0].ok) return;
    for (int i = 0; i < 3; i++) {
        cache_t *m = &mm_cache[i], *r = &rd_cache[i];
        if (!m->ok) { m->size = MM_SIZES[i] + 2; m->s = surface_alloc(FMT_RGBA16, m->size, m->size); m->ok = true; }
        if (!r->ok) {
            r->size = RD_SIZES[i] * 2 + 1; r->s = surface_alloc(FMT_RGBA16, r->size, r->size); r->ok = true;
            rdpq_attach_clear(&r->s, NULL);                      /* transparent round the scope */
            radar_face(RD_SIZES[i], RD_SIZES[i], RD_SIZES[i]);
            rdpq_detach_wait();
        }
        int size = MM_SIZES[i];
        chart_t c = { 1, 1, size, 0.0f, 0.0f, size / (2.0f * MAP_HALF) };
        rdpq_attach(&m->s, NULL);
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rect(0, 0, size + 2, size + 2);
        chart_sea(&c, false);
        rdpq_detach_wait();
    }
    cached_map = g_map_index;
}

static const cache_t *find(cache_t *list, int size)
{
    for (int i = 0; i < 3; i++) if (list[i].ok && list[i].size == size) return &list[i];
    return NULL;
}

/* ---------------------------------------------------------------- the HUD: minimap and radar */

/* One drawing pass, kept to two render modes (copy for the images, fill for
 * the rest): mode changes cost time on the RSP that the 3D views share. */

static inline void fillc(color_t c) { rdpq_set_fill_color(c); }

static void minimap_marks(int viewer, int x, int y, int size)
{
    const ship_t *v = &ships[viewer];
    chart_t c = { x, y, size, 0.0f, 0.0f, size / (2.0f * MAP_HALF) };
    fillc(C_SONAR);
    for (int i = 0; i < num_ships; i++) {                     /* sonar contacts */
        float cx, cz;
        if (!sonar_contact(v->team, i, &cx, &cz, NULL, NULL, NULL)) continue;
        int sx = (int)ch_x(&c, cx), sy = (int)ch_y(&c, cz);
        rect(sx - 1, sy - 1, sx + 1, sy + 1);
    }
    for (int team = 0; team < 2; team++) {                    /* two colours: two passes */
        fillc(team == v->team ? C_FRIEND : C_ENEMY);
        for (int i = 0; i < num_ships; i++) {
            const ship_t *t = &ships[i];
            if (i == viewer || t->team != team || t->sinking || !map_shows(v, t)) continue;
            int sx = (int)ch_x(&c, t->x), sy = (int)ch_y(&c, t->z);
            rect(sx - 1, sy - 1, sx + 1, sy + 1);
        }
        for (int i = 0; i < MAX_FLIGHTS; i++) {               /* aircraft: single dots */
            const flight_t *f = &flights[i];
            if (!f->active || f->team != team || !air_seen(v->team, f)) continue;
            int sx = (int)ch_x(&c, f->x), sy = (int)ch_y(&c, f->z);
            rect(sx, sy, sx + 1, sy + 1);
        }
    }
    /* you: a yellow square with a tick toward your heading */
    fillc(C_YOU);
    int sx = (int)ch_x(&c, v->x), sy = (int)ch_y(&c, v->z);
    rect(sx - 1, sy - 1, sx + 2, sy + 2);
    int hx = sx + (int)lrintf(-sinf(v->h) * 3.0f), hy = sy + (int)lrintf(-cosf(v->h) * 3.0f);
    rect(hx, hy, hx + 1, hy + 1);
}

static void radar_marks(int viewer, int cx, int cy, int r)
{
    const ship_t *v = &ships[viewer];
    bool has = v->c->radar_km > 0.0f;
    bool dead = has && is_sub(v) && ship_submerged(v);           /* aerial under water */
    float scope_u = (has ? fmaxf(v->c->radar_km, LOOKOUT_KM) : LOOKOUT_KM) * 100.0f;
    float k = r / scope_u;
    float fx = sinf(v->h), fz = cosf(v->h), rx = -fz, rz = fx;     /* ahead, and to starboard */
    float sweep = fmodf(battle_time / SWEEP_S, 1.0f) * TWO_PI_F;  /* clockwise from ahead */

    if (has && !dead) {
        /* islands: land echoes (small ones as a square: one rectangle) */
        fillc(RGBA32(30, 110, 50, 255));
        for (int i = 0; i < NUM_ISLANDS; i++) {
            const island_t *is = &ISLANDS[i];
            float dx = is->x - v->x, dz = is->z - v->z;
            float d2 = dx * dx + dz * dz, lim = scope_u * 0.98f - is->r;
            if (lim <= 0.0f || d2 > lim * lim) continue;          /* keep inside the scope */
            int px = cx + (int)((dx * rx + dz * rz) * k), py = cy - (int)((dx * fx + dz * fz) * k);
            int ir = (int)(is->r * k + 0.5f);
            if (ir <= 2) rect(px - ir, py - ir, px + ir + 1, py + ir + 1);
            else disc(px, py, ir);
        }
        /* the sweep: a line of dots */
        fillc(RGBA32(110, 230, 140, 255));
        float sx = sinf(sweep), sy = -cosf(sweep);
        for (int d = 3; d < r; d += 2) {
            int px = cx + (int)(sx * d), py = cy + (int)(sy * d);
            rect(px, py, px + 1, py + 1);
        }
    }

    /* contacts: radar echoes fade as the sweep moves on; what the lookouts
     * see stays steady */
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (i == viewer || (t->sinking && t->sink_t > 8.0f)) continue;
        float dx = t->x - v->x, dz = t->z - v->z, d2 = dx * dx + dz * dz;
        if (d2 > scope_u * scope_u) continue;
        float rr = dead ? 0.0f : radar_range_on(v, t);
        bool echo = d2 < rr * rr, seen = lookout_sees(v, t, d2);
        if (!echo && !seen) continue;
        float px = (dx * rx + dz * rz) * k, py = -(dx * fx + dz * fz) * k;
        float a = 1.0f;
        if (echo && !seen) {
            float ang = atan2f(px, -py);
            float since = fmodf(sweep - ang + 2.0f * TWO_PI_F, TWO_PI_F) / TWO_PI_F;
            a = 1.0f - 0.75f * since;
        }
        bool foe = t->team != v->team;
        fillc(foe ? RGBA32((int)(150 * a), (int)(255 * a), (int)(150 * a), 255)
                  : RGBA32((int)(60 * a), (int)(140 * a), (int)(220 * a), 255));
        int bx = cx + (int)px, by = cy + (int)py, bs = t->c->type == TYPE_BB || t->c->type == TYPE_CV ? 2 : 1;
        rect(bx - bs, by - 1, bx + bs, by + 1);
    }
    /* sonar contacts, orange */
    if (v->c->sonar_km > 0.0f) {
        fillc(C_SONAR);
        for (int i = 0; i < num_ships; i++) {
            float sx, sz;
            if (!sonar_contact(v->team, i, &sx, &sz, NULL, NULL, NULL)) continue;
            float dx = sx - v->x, dz = sz - v->z;
            if (dx * dx + dz * dz > scope_u * scope_u) continue;
            int bx = cx + (int)((dx * rx + dz * rz) * k), by = cy - (int)((dx * fx + dz * fz) * k);
            rect(bx - 1, by - 1, bx + 1, by + 1);
        }
    }
    fillc(RGBA32(255, 255, 255, 255));
    rect(cx - 1, cy - 1, cx + 1, cy + 1);
}

void draw_hud_maps(int viewer, int mx, int my, int msize, int rcx, int rcy, int r, bool label)
{
    const ship_t *v = &ships[viewer];
    const cache_t *mc = find(mm_cache, msize + 2), *rc = find(rd_cache, r * 2 + 1);
    if (mc && rc) {
        rdpq_set_mode_copy(true);                    /* transparent round the scope */
        rdpq_tex_blit(&mc->s, mx - 1, my - 1, NULL);
        rdpq_tex_blit(&rc->s, rcx - r, rcy - r, NULL);
        rdpq_set_mode_fill(C_SEA);
    } else {                                         /* not prepared: draw them (slower) */
        chart_t c = { mx, my, msize, 0.0f, 0.0f, msize / (2.0f * MAP_HALF) };
        rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
        rect(mx - 1, my - 1, mx + msize + 1, my + msize + 1);
        chart_sea(&c, false);
        radar_face(rcx, rcy, r);
    }
    minimap_marks(viewer, mx, my, msize);
    radar_marks(viewer, rcx, rcy, r);
    if (msize >= MM_HALF) gfx_brackets(mx - 3, my - 3, mx + msize + 3, my + msize + 3);
    rdpq_set_mode_standard();

    if (label) {
        bool has = v->c->radar_km > 0.0f, dead = has && is_sub(v) && ship_submerged(v);
        float scope_km = has ? fmaxf(v->c->radar_km, LOOKOUT_KM) : LOOKOUT_KM;
        char buf[20];
        if (!has) snprintf(buf, sizeof(buf), "NO RADAR");
        else if (dead) snprintf(buf, sizeof(buf), "RADAR DOWN");
        else snprintf(buf, sizeof(buf), "%s %dKM", v->c->radar, (int)(scope_km + 0.5f));
        int len = (int)strlen(buf);
        rdpq_text_printf(NULL, FONT_HUD, rcx + r + 4 - len * 6, rcy + r + 9, "%s%s", has && !dead ? "" : "^02", buf);
    }
}

/* ---------------------------------------------------------------- the full map */

void draw_full_map(int viewer, int left, int top, int w, int h)
{
    ship_t *v = &ships[viewer];
    bool compact = w <= 160;
    int size = h - (compact ? 4 : 8);
    if (size > w) size = w;
    int mx = compact ? left + (w - size) / 2 : left + 4, my = top + (h - size) / 2;
    float half = MAP_HALF / (v->map_zoom ? v->map_zoom : 1);
    chart_t c = { mx, my, size, v->map_cx, v->map_cz, size / (2.0f * half) };

    /* the background around the chart, and the chart */
    rdpq_set_mode_fill(RGBA32(8, 14, 28, 255));
    rect(left, top, left + w, top + h);
    rdpq_set_scissor(mx, my, mx + size, my + size);
    chart_sea(&c, true);

    /* your guns' reach: a dotted ring */
    rdpq_set_mode_fill(RGBA32(200, 190, 120, 255));
    {
        float R = v->c->maxr * c.k, ox = ch_x(&c, v->x), oy = ch_y(&c, v->z);
        int n = (int)fminf(fmaxf(R * 0.8f, 24.0f), 160.0f);
        for (int i = 0; i < n; i++) {
            float a = TWO_PI_F * i / n;
            int px = (int)(ox + sinf(a) * R), py = (int)(oy + cosf(a) * R);
            rect(px, py, px + 1, py + 1);
        }
    }

    /* torpedoes running: your side's all, the enemy's by their wakes */
    for (int i = 0; i < MAX_TORPS; i++) {
        const torp_t *t = &torps[i];
        if (!t->active) continue;
        bool ours = ships[t->owner].team == v->team;
        if (!ours && t->wakeless) continue;
        rdpq_set_mode_fill(ours ? RGBA32(200, 230, 255, 255) : RGBA32(255, 160, 150, 255));
        int px = (int)ch_x(&c, t->x), py = (int)ch_y(&c, t->z);
        rect(px, py, px + 1, py + 1);
    }

    /* sonar contacts: an orange box at the last fix, with its estimated run */
    for (int i = 0; i < num_ships; i++) {
        float sx, sz, vx, vz, age;
        if (!sonar_contact(v->team, i, &sx, &sz, &vx, &vz, &age)) continue;
        int px = (int)ch_x(&c, sx), py = (int)ch_y(&c, sz);
        rdpq_set_mode_fill(C_SONAR);
        rect(px - 2, py - 2, px + 2, py - 1); rect(px - 2, py + 1, px + 2, py + 2);
        rect(px - 2, py - 1, px - 1, py + 1); rect(px + 1, py - 1, px + 2, py + 1);
    }

    /* course leaders: where each ship will be in 3 minutes on her present course */
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (!map_shows(v, t) || t->sinking || fabsf(t->speed_kn) < 1.0f) continue;
        float d = ship_speed_ups(t) * LEADER_S;
        rdpq_set_mode_fill(t->team == v->team ? RGBA32(60, 110, 170, 255) : RGBA32(170, 60, 55, 255));
        dots(ch_x(&c, t->x), ch_y(&c, t->z), ch_x(&c, t->x + sinf(t->h) * d), ch_y(&c, t->z + cosf(t->h) * d), 2.0f);
    }

    /* the ships, as arrows; your own side's submarines under water hollow-looking (dim) */
    tri_mode();
    float al = compact ? 3.5f : 4.5f, aw = compact ? 2.2f : 2.8f;
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (!map_shows(v, t)) continue;
        color_t col = t->sinking ? C_DEAD : i == viewer ? C_YOU : t->team == v->team ? C_FRIEND : C_ENEMY;
        if (is_sub(t) && ship_submerged(t) && !t->sinking) { col.r /= 2; col.g /= 2; col.b /= 2; }
        float big = t->c->type == TYPE_BB || t->c->type == TYPE_CV ? 1.3f : t->c->type == TYPE_SS ? 0.8f : 1.0f;
        arrow(ch_x(&c, t->x), ch_y(&c, t->z), -sinf(t->h), -cosf(t->h), al * big, aw * big, col);
    }

    /* aircraft: a small plane for each flight seen, your side's with a
     * dotted line to where it was sent (or the ship it is after) */
    rdpq_set_mode_fill(RGBA32(255, 255, 255, 255));
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *f = &flights[i];
        if (!f->active || !air_seen(v->team, f)) continue;
        bool ours = f->team == v->team;
        float fx = ch_x(&c, f->x), fy = ch_y(&c, f->z);
        if (ours && (f->state == FS_OUT || f->state == FS_ATTACK || f->state == FS_LAUNCH) && f->mission != MS_ESCORT) {
            float gx = f->target >= 0 ? ships[f->target].x : f->tx, gz = f->target >= 0 ? ships[f->target].z : f->tz;
            rdpq_set_fill_color(f->mission == MS_CAP ? RGBA32(70, 150, 120, 255) : RGBA32(150, 170, 200, 255));
            dots(fx, fy, ch_x(&c, gx), ch_y(&c, gz), 3.0f);
        }
        const aircraft_t *ac = flight_ac(f);
        color_t col = ours ? (ac->role == AC_FIGHTER ? RGBA32(120, 255, 190, 255) : RGBA32(200, 235, 255, 255))
                           : (ac->role == AC_FIGHTER ? RGBA32(255, 170, 60, 255) : RGBA32(255, 110, 90, 255));
        rdpq_set_fill_color(col);
        /* a plane seen from above, nose along its heading */
        float hx = -sinf(f->h), hy = -cosf(f->h);
        for (int k = -2; k <= 2; k++) {
            int px = (int)lrintf(fx + hx * k * 0.8f), py = (int)lrintf(fy + hy * k * 0.8f);
            rect(px, py, px + 1, py + 1);                         /* fuselage */
            int wx = (int)lrintf(fx + hx * 0.8f - hy * k), wy = (int)lrintf(fy + hy * 0.8f + hx * k);
            rect(wx, wy, wx + 1, wy + 1);                         /* wing */
        }
    }

    /* the cursor */
    rdpq_set_mode_fill(RGBA32(255, 255, 255, 255));
    int ux = (int)ch_x(&c, v->cur_x), uy = (int)ch_y(&c, v->cur_z);
    rect(ux - 5, uy, ux - 1, uy + 1); rect(ux + 2, uy, ux + 6, uy + 1);
    rect(ux, uy - 5, ux + 1, uy - 1); rect(ux, uy + 2, ux + 1, uy + 6);
    rdpq_set_mode_standard();

    /* names beside the ships, zoomed in */
    int hover = -1;
    float best = (6.0f / c.k) * (6.0f / c.k);
    for (int i = 0; i < num_ships; i++) {
        const ship_t *t = &ships[i];
        if (!map_shows(v, t)) continue;
        float dx = t->x - v->cur_x, dz = t->z - v->cur_z, d2 = dx * dx + dz * dz;
        if (d2 < best) { best = d2; hover = i; }
        if (v->map_zoom >= 2 && !compact)
            rdpq_text_printf(NULL, FONT_HUD, (int)ch_x(&c, t->x) + 6, (int)ch_y(&c, t->z) + 3, "%s%s",
                             t->team == v->team ? "" : "^02", t->c->short_name);
    }
    /* zoomed in: each flight's planes, and what they are */
    if (v->map_zoom >= 2 && !compact)
        for (int i = 0; i < MAX_FLIGHTS; i++) {
            const flight_t *f = &flights[i];
            if (!f->active || !air_seen(v->team, f)) continue;
            rdpq_text_printf(NULL, FONT_HUD, (int)ch_x(&c, f->x) + 5, (int)ch_y(&c, f->z) - 2, "%s%d %.4s",
                             f->team == v->team ? "" : "^02", f->planes, flight_ac(f)->short_name);
        }
    rdpq_set_scissor(0, 0, 320, 240);

    /* the cursor's range and bearing from you, and the ship under it */
    float dx = v->cur_x - v->x, dz = v->cur_z - v->z;
    float km = sqrtf(dx * dx + dz * dz) * 0.01f;
    int brg = compass(dx, dz);
    if (compact) {
        rdpq_text_printf(NULL, FONT_HUD, mx + 2, my + 9, "%4.1fKM %03d", km, brg);
        if (hover >= 0) rdpq_text_printf(NULL, FONT_HUD, mx + 2, my + size - 3, "%s%.12s",
                                         ships[hover].team == v->team ? "" : "^02", ships[hover].c->short_name);
        else rdpq_text_printf(NULL, FONT_HUD, mx + 2, my + size - 3, "X%d", v->map_zoom);
        return;
    }
    int px = mx + size + 8, py = top + (h > 130 ? 16 : 12), lh = h > 130 ? 10 : 9;
    rdpq_text_printf(NULL, FONT_HUD, px, py, "^01%.13s", g_map->name); py += lh;
    rdpq_text_printf(NULL, FONT_HUD, px, py, "MAP X%d", v->map_zoom); py += lh + (h > 130 ? 4 : 0);
    rdpq_text_printf(NULL, FONT_HUD, px, py, "CURSOR"); py += lh;
    rdpq_text_printf(NULL, FONT_HUD, px, py, " %.1fKM", km); py += lh;
    rdpq_text_printf(NULL, FONT_HUD, px, py, " BRG %03d", brg); py += lh;
    if (hover >= 0) {
        const ship_t *t = &ships[hover];
        rdpq_text_printf(NULL, FONT_HUD, px, py, "%s%.13s", t->team == v->team ? "" : "^02", t->c->short_name); py += lh;
        if (t->sinking) rdpq_text_printf(NULL, FONT_HUD, px, py, " SINKING");
        else rdpq_text_printf(NULL, FONT_HUD, px, py, " %2.0fKN %03d", fabsf(t->speed_kn), compass(sinf(t->h), cosf(t->h)));
        py += lh;
    } else py += 2 * lh;
    if (v->c->type == TYPE_CV) {
        /* the air group: each squadron ready on deck / in the air / rearming,
         * and the order Z will give */
        py += h > 130 ? 4 : 0;
        rdpq_text_printf(NULL, FONT_HUD, px, py, "^01SQ RDY UP RE"); py += lh;
        static const char ROLE_L[NUM_ROLES] = { 'F', 'D', 'T' };
        for (int q = 0; q < MAX_SQUADRONS; q++) {
            if (!v->c->air[q].ac) continue;
            int rd, up, re;
            air_counts(v, q, &rd, &up, &re);
            rdpq_text_printf(NULL, FONT_HUD, px, py, "%c  %3d%3d%3d", ROLE_L[v->c->air[q].ac->role], rd, up, re); py += lh;
        }
        if (v->deck_t > 0.0f) { rdpq_text_printf(NULL, FONT_HUD, px, py, "^02DECK OUT %ds", (int)v->deck_t); py += lh; }
        else if (v->launch_fl >= 0) { rdpq_text_printf(NULL, FONT_HUD, px, py, "LAUNCHING %d", v->launch_left); py += lh; }
        else py += lh;
        rdpq_text_printf(NULL, FONT_HUD, px, py, "^01< %s >", ORDER_NAME[v->order]); py += lh;
        if (v->ev_t > 0.0f && h > 130) { rdpq_text_printf(NULL, FONT_HUD, px, py, "%.13s", v->ev_text); py += lh; }
        if (h > 130) {
            rdpq_text_printf(NULL, FONT_HUD, px, top + h - 40, "D-PAD ORDER");
            rdpq_text_printf(NULL, FONT_HUD, px, top + h - 30, "Z GIVE IT");
            rdpq_text_printf(NULL, FONT_HUD, px, top + h - 20, "STICK A/B");
            rdpq_text_printf(NULL, FONT_HUD, px, top + h - 10, "L CLOSE");
        } else {
            rdpq_text_printf(NULL, FONT_HUD, px + 100, top + 12, "YOU %d%% %2.0fKN", (int)(100.0f * v->hp / v->c->hp + 0.5f), v->speed_kn);
            rdpq_text_printf(NULL, FONT_HUD, px, top + h - 8, "D-PAD ORDER  Z GIVE  L CLOSE");
        }
    } else if (h > 130) {
        py += 4;
        rdpq_text_printf(NULL, FONT_HUD, px, py, "YOU %d%%", (int)(100.0f * v->hp / v->c->hp + 0.5f)); py += lh;
        rdpq_text_printf(NULL, FONT_HUD, px, py, " %2.0fKN %03d", v->speed_kn, compass(sinf(v->h), cosf(v->h))); py += lh;
        rdpq_text_printf(NULL, FONT_HUD, px, py, " GUNS %.0fKM", v->c->range_km); py += lh;
        if (v->torp_warn_t > 0.0f) { rdpq_text_printf(NULL, FONT_HUD, px, py, "^02TORPEDO!"); }
        py += lh;
        if (v->warn) { rdpq_text_printf(NULL, FONT_HUD, px, py, "^02COLL %.1fs", v->warn_t); }
        rdpq_text_printf(NULL, FONT_HUD, px, top + h - 30, "STICK CURSOR");
        rdpq_text_printf(NULL, FONT_HUD, px, top + h - 20, "A/B ZOOM");
        rdpq_text_printf(NULL, FONT_HUD, px, top + h - 10, "L CLOSE");
    } else {
        rdpq_text_printf(NULL, FONT_HUD, px + 100, top + 12, "YOU %d%% %2.0fKN", (int)(100.0f * v->hp / v->c->hp + 0.5f), v->speed_kn);
        if (v->torp_warn_t > 0.0f) rdpq_text_printf(NULL, FONT_HUD, px + 100, top + 22, "^02TORPEDO!");
        if (v->warn) rdpq_text_printf(NULL, FONT_HUD, px + 100, top + 32, "^02COLL %.1fs", v->warn_t);
        rdpq_text_printf(NULL, FONT_HUD, px, top + h - 8, "STICK CURSOR  A/B ZOOM  L CLOSE");
    }
}
