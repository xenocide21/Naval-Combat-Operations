/*
 * Naval Combat Operations - 3D drawing: sea, islands, ships, effects,
 * reticles, markers and the camera.
 */
#include <libdragon.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/gl_integration.h>
#include <math.h>
#include <string.h>
#include "render.h"
#include "damage.h"
#include "sim.h"
#include "torpedo.h"
#include "sub.h"
#include "air.h"
#include "perf.h"

/* Third-person zoom levels 1-3: camera distance back and height. */
static const float TP_BACK[3]   = { 60.0f, 42.0f, 30.0f };
static const float TP_UP[3]     = { 24.0f, 17.0f, 12.0f };
static const float TP_FOGEND[3] = { 480.0f, 520.0f, 560.0f };
/* Scope zoom levels 4-10: field of view in degrees. */
const float SCOPE_FOV[7] = { 32.0f, 22.0f, 15.0f, 10.0f, 7.0f, 4.8f, 3.2f };

/* render transform (see game.h) */
float g_ro_x, g_ro_z, g_irs = 1.0f;
/* A world-space vertex in render space. */
static inline void wv(float x, float y, float z)
{
    glVertex3f((x - g_ro_x) * g_irs, y * g_irs, (z - g_ro_z) * g_irs);
}
/* Place a display list drawn in local units at a world position. */
static void push_at(float x, float y, float z)
{
    glPushMatrix();
    glTranslatef((x - g_ro_x) * g_irs, y * g_irs, (z - g_ro_z) * g_irs);
    if (g_irs != 1.0f) glScalef(g_irs, g_irs, g_irs);
}
/* Markers and reticles are drawn without depth or fog at any range. One
 * beyond the view's far distance is moved in along the line of sight and
 * shrunk by the same factor, which looks identical on screen. Returns the
 * factor. */
static float g_pull_lim = 1000.0f;
/* Marker sizes are set for the 60-degree chase view; narrower views (the
 * scope) shrink them by this so they keep the same size on screen. */
static float g_mark_k = 1.0f;
static float pull_in(const float eye[3], float *x, float *y, float *z)
{
    float dx = *x - eye[0], dy = *y - eye[1], dz = *z - eye[2];
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d <= g_pull_lim) return 1.0f;
    float k = g_pull_lim / d;
    *x = eye[0] + dx * k; *y = eye[1] + dy * k; *z = eye[2] + dz * k;
    return k;
}

/* ---------------------------------------------------------------- drawing */

static void quad_y(float x0, float z0, float x1, float z1, float y)
{
    glVertex3f(x0, y, z0); glVertex3f(x1, y, z0); glVertex3f(x1, y, z1); glVertex3f(x0, y, z1);
}

static void cube(float x, float y, float z, float hw, float h, float r, float g, float b)
{
    glBegin(GL_QUADS);
    glColor3f(r, g, b);
    quad_y(x - hw, z - hw, x + hw, z + hw, y + h);
    glColor3f(r * 0.8f, g * 0.8f, b * 0.8f);
    glVertex3f(x - hw, y, z - hw); glVertex3f(x - hw, y + h, z - hw); glVertex3f(x - hw, y + h, z + hw); glVertex3f(x - hw, y, z + hw);
    glVertex3f(x + hw, y, z - hw); glVertex3f(x + hw, y, z + hw); glVertex3f(x + hw, y + h, z + hw); glVertex3f(x + hw, y + h, z - hw);
    glColor3f(r * 0.65f, g * 0.65f, b * 0.65f);
    glVertex3f(x - hw, y, z + hw); glVertex3f(x - hw, y + h, z + hw); glVertex3f(x + hw, y + h, z + hw); glVertex3f(x + hw, y, z + hw);
    glVertex3f(x - hw, y, z - hw); glVertex3f(x + hw, y, z - hw); glVertex3f(x + hw, y + h, z - hw); glVertex3f(x - hw, y + h, z - hw);
    glEnd();
}

/* World geometry recorded once into display lists (see ships.c). */
#define SEA_SEG_MAX 12
#define MAX_MAPS 16
static GLuint dl_sea[SEA_SEG_MAX], dl_island[MAX_MAPS][MAX_ISLANDS], dl_island_far[MAX_MAPS][MAX_ISLANDS], dl_island_min[MAX_MAPS][MAX_ISLANDS], dl_post;
static void emit_island(const island_t *is, int seg, int lod);

/* Sea: rings of quads around the camera. Fog is computed per vertex, so
 * rings that get wider with distance give a smooth fog gradient with few
 * vertices. All vertices stay within the RSP's +/-1024 range. */
#define SEA_SEG 12
static const float SEA_RING[] = { 0.0f, 40.0f, 110.0f, 220.0f, 380.0f, 600.0f, 990.0f };
#define SEA_RINGS (int)(sizeof(SEA_RING) / sizeof(SEA_RING[0]))
static void emit_sea(int k)
{
    glBegin(GL_QUADS);
    glColor3f(0.13f, 0.29f, 0.45f);
    for (int r = 0; r < SEA_RINGS - 1; r++) {
        float r0 = SEA_RING[r], r1 = SEA_RING[r + 1];
        {
            float a0 = TWO_PI_F * k / SEA_SEG, a1 = TWO_PI_F * (k + 1) / SEA_SEG;
            glVertex3f(sinf(a0) * r0, 0.0f, cosf(a0) * r0);
            glVertex3f(sinf(a1) * r0, 0.0f, cosf(a1) * r0);
            glVertex3f(sinf(a1) * r1, 0.0f, cosf(a1) * r1);
            glVertex3f(sinf(a0) * r1, 0.0f, cosf(a0) * r1);
        }
    }
    glEnd();
}

/* A map's islands, in island-local units (placed with push_at), at three
 * levels of detail; big islands get more sides. Built the first time the
 * map is drawn, not at boot: there are a lot of them. */
static bool land_built[MAX_MAPS];
static void land_free(int m)
{
    const map_t *mp = map_get(m);
    for (int k = 0; k < mp->n; k++) {
        glDeleteLists(dl_island[m][k], 1); glDeleteLists(dl_island_far[m][k], 1); glDeleteLists(dl_island_min[m][k], 1);
    }
    land_built[m] = false;
}
static void land_build(int m)
{
    /* one map's land at a time: the campaign's coasts are big */
    bool freed = false;
    for (int o = 0; o < MAX_MAPS && o < NUM_MAPS; o++) if (o != m && land_built[o]) { land_free(o); freed = true; }
    /* GL frees a list only once the RSP is done with it: wait, so the new
     * coast doesn't have to fit beside the old one (each can be 1 MB) */
    if (freed) rspq_wait();
    const map_t *mp = map_get(m);
    for (int k = 0; k < mp->n; k++) {
        const island_t *is = &mp->isl[k];
        int seg = is->r > 300.0f ? 20 : is->r > 120.0f ? 16 : is->r > 60.0f ? 12 : 10;
        dl_island[m][k] = glGenLists(1);
        glNewList(dl_island[m][k], GL_COMPILE); emit_island(is, seg, 0); glEndList();
        dl_island_far[m][k] = glGenLists(1);
        glNewList(dl_island_far[m][k], GL_COMPILE); emit_island(is, seg > 12 ? 10 : 8, 1); glEndList();
        dl_island_min[m][k] = glGenLists(1);
        glNewList(dl_island_min[m][k], GL_COMPILE); emit_island(is, 6, 2); glEndList();
    }
    land_built[m] = true;
}

#ifdef HEAPTEST
#include <malloc.h>
/* test build (HEAPTEST=1): the heap in use now and at its peak, read from RAM */
volatile int heap_now, heap_peak;
#endif
void world_build_lists(void)
{
    for (int k = 0; k < SEA_SEG; k++) {
        dl_sea[k] = glGenLists(1);
        glNewList(dl_sea[k], GL_COMPILE); emit_sea(k); glEndList();
    }
    dl_post = glGenLists(1);
    glNewList(dl_post, GL_COMPILE); cube(0.0f, 0.0f, 0.0f, 0.6f, 8.0f, 0.8f, 0.15f, 0.12f); glEndList();
}

/* View culling: is a circle (x, z, radius) inside the camera's horizontal
 * field of view and within its far distance? */
typedef struct { float ex, ez, fx, fz, cos_half, far, tan_half; } cull_t;
static cull_t cull_setup(const float eye[3], const float at[3], float fov_v_deg, float aspect, float zfar)
{
    cull_t c;
    c.ex = eye[0]; c.ez = eye[2];
    float dx = at[0] - eye[0], dz = at[2] - eye[2];
    float l = sqrtf(dx * dx + dz * dz) + 1e-6f;
    c.fx = dx / l; c.fz = dz / l;
    float half_h = atanf(tanf(DEG2RAD(fov_v_deg) * 0.5f) * aspect);
    c.cos_half = cosf(fminf(half_h + 0.05f, PI_F * 0.5f));
    c.far = zfar;
    c.tan_half = tanf(DEG2RAD(fov_v_deg) * 0.5f);
    return c;
}
static bool cull_visible(const cull_t *c, float x, float z, float r)
{
    float dx = x - c->ex, dz = z - c->ez;
    float d2 = dx * dx + dz * dz;
    if (d2 < r * r) return true;
    float d = sqrtf(d2);
    if (d - r > c->far) return false;
    float along = dx * c->fx + dz * c->fz;
    /* angle test, widened by the object's angular radius */
    float sin_r = r / d;
    return along / d >= c->cos_half - sin_r;
}

/* Haze for things drawn translucent, which can't use the GL fog (libdragon
 * keeps the fog amount in the vertex alpha): each is faded by hand, by its
 * distance from the eye, between this view's fog start and end. */
static float g_fx_eye_x, g_fx_eye_y, g_fx_eye_z, g_fx_fs = 400.0f, g_fx_fe = 500.0f;
static float g_haze;
static int g_fx_skip = -1;
static float g_fx_vh = 240.0f;      /* the view's height in pixels */          /* the ship whose mast the scope looks from: her own smoke would fill it */
static void set_haze(float x, float z)
{
    float dx = x - g_fx_eye_x, dz = z - g_fx_eye_z;
    g_haze = clampf((sqrtf(dx * dx + dz * dz) - g_fx_fs) / (g_fx_fe - g_fx_fs), 0.0f, 1.0f);
}
/* a translucent colour, hazed */
static void hcol(float r, float g, float b, float a)
{
    float h = g_haze;
    glColor4f(r + (SKY[0] - r) * h, g + (SKY[1] - g) * h, b + (SKY[2] - b) * h, a * (1.0f - h));
}
static void translucent_begin(void)
{
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glShadeModel(GL_SMOOTH);
}
static void translucent_end(void)
{
    glShadeModel(GL_FLAT);
    glDisable(GL_BLEND);
    glEnable(GL_FOG);
}

/* Wakes, drawn over the sea: a ribbon of foam from the stern back along the
 * ship's track, churned white at the stern and spreading and fading as it
 * ages; a bow wave, a V of foam from the stem that grows with speed; and the
 * foam thrown up along her sides. */
static void draw_wakes(const cull_t *cull)
{
    translucent_begin();
    for (int si = 0; si < num_ships; si++) {
        const ship_t *sp = &ships[si];
        if (!cull_visible(cull, sp->x, sp->z, 70.0f)) continue;
        if (is_sub(sp) && ship_submerged(sp)) continue;      /* draw_submerged gives her feather */
        set_haze(sp->x, sp->z);
        if (g_haze >= 1.0f) continue;
        float ex = sp->x - g_fx_eye_x, ez = sp->z - g_fx_eye_z;
        float spx = sp->c->length / ((sqrtf(ex * ex + ez * ez) + 1.0f) * 2.0f * cull->tan_half) * g_fx_vh;
        if (spx < 3.0f) continue;
        int step = spx > 40.0f && g_fx_vh >= 200.0f ? 2 : 4;                       /* every other recorded point, or every fourth */
        float hl = sp->c->length * 0.5f, hb = sp->c->beam * 0.5f;
        float fx = sinf(sp->h), fz = cosf(sp->h);
        float kn = fabsf(sp->speed_kn), v = fminf(kn / 30.0f, 1.0f);
        float px = sp->x - fx * hl * 0.96f, pz = sp->z - fz * hl * 0.96f;
        float dirx = fx, dirz = fz;
        glBegin(GL_TRIANGLE_STRIP);
        float w0 = hb * (0.7f + 0.3f * v);
        hcol(0.95f, 0.97f, 1.0f, 0.35f + 0.55f * v);
        wv(px - dirz * w0, 0.02f, pz + dirx * w0);
        wv(px + dirz * w0, 0.02f, pz - dirx * w0);
        for (int k = 1; k <= WAKE_POINTS; k += step) {
            int idx = (sp->wake_head - k + WAKE_POINTS * 2) % WAKE_POINTS;
            float a = sp->wake_age[idx];
            if (a > 7.0f) break;
            float wx = sp->wake_x[idx], wz = sp->wake_z[idx];
            float dx = px - wx, dz = pz - wz, l = sqrtf(dx * dx + dz * dz);
            if (l > 0.01f) { dirx = dx / l; dirz = dz / l; }
            float w = w0 + a * 0.55f, f = a / 7.0f;
            hcol(0.90f, 0.94f, 0.98f, (0.75f * (1.0f - f) * (1.0f - f)) * (0.4f + 0.6f * v));
            wv(wx - dirz * w, 0.02f, wz + dirx * w);
            wv(wx + dirz * w, 0.02f, wz - dirx * w);
            px = wx; pz = wz;
        }
        glEnd();
        if (kn < 2.0f || spx < 18.0f || g_fx_vh < 200.0f) continue;
        /* the bow wave and the foam along her sides */
        float sx = fz, sz = -fx;                              /* to starboard */
        float bx = sp->x + fx * hl, bz = sp->z + fz * hl;
        float L = hl * (0.35f + 0.5f * v), spread = 0.35f + 0.25f * v;
        glBegin(GL_TRIANGLES);
        for (int side = -1; side <= 1; side += 2) {
            float ex = bx - fx * L + sx * side * (hb + L * spread), ez = bz - fz * L + sz * side * (hb + L * spread);
            float mx = bx - fx * L * 1.2f + sx * side * hb * 0.9f, mz = bz - fz * L * 1.2f + sz * side * hb * 0.9f;
            hcol(1.0f, 1.0f, 1.0f, 0.85f * v + 0.15f);
            wv(bx, 0.03f, bz);
            hcol(0.92f, 0.95f, 1.0f, 0.0f);
            wv(ex, 0.03f, ez);
            hcol(0.95f, 0.97f, 1.0f, 0.5f * v);
            wv(mx, 0.03f, mz);
        }
        glEnd();
    }
    translucent_end();
}

static void draw_sea(float far, const cull_t *cull)
{
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);      /* the sea is drawn first: nothing to test against */
    /* libdragon's RSP vertex format is 16-bit fixed point (about +/-1024
     * units), so the sea is drawn relative to the snapped focus point with
     * every vertex kept well inside that range. Fog is per vertex, so the near
     * sea is small tiles; checker tiles also give a sense of motion. */
    /* only the sectors facing the camera's view direction */
    glPushMatrix();                /* the render origin is the camera */
    float sea_scale = fmaxf(1.0f, far / 980.0f) * g_irs;
    if (sea_scale != 1.0f) glScalef(sea_scale, 1.0f, sea_scale);
    float view_yaw = atan2f(cull->fx, cull->fz);
    float limit = acosf(clampf(cull->cos_half, -1.0f, 1.0f)) + PI_F / SEA_SEG + 0.35f;
    for (int k = 0; k < SEA_SEG; k++) {
        float mid = TWO_PI_F * (k + 0.5f) / SEA_SEG;
        if (fabsf(wrap_angle(mid - view_yaw)) <= limit) glCallList(dl_sea[k]);
    }
    glPopMatrix();

    draw_wakes(cull);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
}

/* An island: rings from the shallows up to the summit, their outlines and
 * heights wobbled by a few sine waves (seeded by the island, so each has its
 * own shape and every console draws the same one) and the summit pushed off
 * centre. The waterline stays the island's circle (what ships ground on and
 * the map shows); higher up it may wander. Colours run sand, grass, forest,
 * then bare rock on the tall ones, each vertex shaded by how its slope faces
 * the sun. Drawn with smooth shading. */
#define ISL_RINGS 6
static float isl_wobble(const float *ph, float a, float amp)
{
    return amp * (0.55f * sinf(2.0f * a + ph[0]) + 0.3f * sinf(3.0f * a + ph[1]) + 0.25f * sinf(5.0f * a + ph[2]));
}
static void emit_island(const island_t *is, int SEG, int lod)
{
    uint32_t seed = (uint32_t)(is->x * 7.0f + is->z * 13.0f) * 2654435761u;
    float ph[6];
    for (int i = 0; i < 6; i++) { seed = seed * 1664525u + 1013904223u; ph[i] = (seed >> 8) * (TWO_PI_F / 16777216.0f); }
    float H = is->h, R = is->r;
    bool tall = H > 40.0f;
    float cx = 0.18f * R * sinf(ph[3]), cz = 0.18f * R * cosf(ph[3]);   /* the summit, off centre */
    /* ring: radius fraction, height (fraction of H, or units if negative), wobble, colour */
    static const float RF[ISL_RINGS] = { 1.02f, 0.97f, 0.88f, 0.68f, 0.42f, 0.16f };
    static const float HY[ISL_RINGS] = { -0.6f, -1.5f, -2.6f, 0.30f, 0.62f, 0.88f };   /* negative: -(units + 1.1) */
    static const float WB[ISL_RINGS] = { 0.02f, 0.03f, 0.06f, 0.12f, 0.16f, 0.22f };
    float COL[ISL_RINGS][3] = {
        { 0.58f, 0.60f, 0.52f },                       /* shallows */
        { 0.80f, 0.74f, 0.54f },                       /* beach */
        { 0.42f, 0.56f, 0.30f },                       /* grass */
        { 0.27f, 0.42f, 0.21f },                       /* forest */
        { tall ? 0.30f : 0.22f, tall ? 0.36f : 0.36f, tall ? 0.24f : 0.18f },   /* forest, or scrub and rock up high */
        { tall ? 0.46f : 0.25f, tall ? 0.45f : 0.38f, tall ? 0.39f : 0.20f },
    };
    if (H < 2.0f)                                      /* a floe of pack ice (Denmark Strait): white */
        for (int r = 1; r < ISL_RINGS; r++) { COL[r][0] = 0.86f - 0.02f * r; COL[r][1] = 0.90f - 0.02f * r; COL[r][2] = 0.94f - 0.01f * r; }
    /* the rings each level of detail keeps */
    static const int LOD_RINGS[3][ISL_RINGS] = { { 0, 1, 2, 3, 4, 5 }, { 0, 2, 4, 5 }, { 1, 3, 5 } };
    static const int LOD_N[3] = { ISL_RINGS, 4, 3 };
    const int *FAR_RINGS = LOD_RINGS[lod];
    int nr = LOD_N[lod];
    bool far = lod > 0;
    float px[ISL_RINGS][24], py[ISL_RINGS][24], pz[ISL_RINGS][24], shade[24];
    for (int i = 0; i < SEG; i++) {
        float a = TWO_PI_F * i / SEG, sa = sinf(a), ca = cosf(a);
        shade[i] = 0.72f + 0.28f * cosf(a - 0.7f);    /* lit from the north-east */
        float wr = isl_wobble(ph, a, 1.0f), wh = isl_wobble(ph + 3, a, 0.08f);   /* the same for every ring */
        for (int k = 0; k < nr; k++) {
            int ring = far ? FAR_RINGS[k] : k;
            float rf = RF[ring] + wr * WB[ring];
            float y = HY[ring] < 0.0f ? -HY[ring] - 1.1f : H * (HY[ring] + wh);
            float t = (1.0f - RF[ring]) / (1.0f - RF[ISL_RINGS - 1]);   /* 0 at the shore .. 1 at the summit ring */
            if (t < 0.0f) t = 0.0f;
            px[k][i] = cx * t + sa * R * rf;
            pz[k][i] = cz * t + ca * R * rf;
            py[k][i] = y;
        }
    }
    glBegin(GL_QUADS);
    for (int k = 0; k < nr - 1; k++) {
        const float *c0 = COL[far ? FAR_RINGS[k] : k], *c1 = COL[far ? FAR_RINGS[k + 1] : k + 1];
        for (int i = 0; i < SEG; i++) {
            int j = (i + 1) % SEG;
            glColor3f(c0[0] * shade[i], c0[1] * shade[i], c0[2] * shade[i]); glVertex3f(px[k][i], py[k][i], pz[k][i]);
            glColor3f(c0[0] * shade[j], c0[1] * shade[j], c0[2] * shade[j]); glVertex3f(px[k][j], py[k][j], pz[k][j]);
            glColor3f(c1[0] * shade[j], c1[1] * shade[j], c1[2] * shade[j]); glVertex3f(px[k + 1][j], py[k + 1][j], pz[k + 1][j]);
            glColor3f(c1[0] * shade[i], c1[1] * shade[i], c1[2] * shade[i]); glVertex3f(px[k + 1][i], py[k + 1][i], pz[k + 1][i]);
        }
    }
    glEnd();
    glBegin(GL_TRIANGLES);                              /* the summit */
    const float *ct = COL[ISL_RINGS - 1];
    int top = nr - 1;
    for (int i = 0; i < SEG; i++) {
        int j = (i + 1) % SEG;
        glColor3f(ct[0] * shade[i], ct[1] * shade[i], ct[2] * shade[i]); glVertex3f(px[top][i], py[top][i], pz[top][i]);
        glColor3f(ct[0] * shade[j], ct[1] * shade[j], ct[2] * shade[j]); glVertex3f(px[top][j], py[top][j], pz[top][j]);
        glColor3f(ct[0] * 1.05f, ct[1] * 1.05f, ct[2] * 1.05f);          glVertex3f(cx, H, cz);
    }
    glEnd();
}

static void bb_quad(float cx, float cy, float cz, float rx, float rz, float x0, float x1, float y0, float y1);

/* Aircraft: each flight in formation, a V of planes behind its leader. A
 * plane is a wing, a fuselage and a fin; far off, a flight is a dark speck. */
static const float PLANE_RGB[NUM_NATIONS][3] = {
    { 0.36f, 0.43f, 0.52f },     /* US: blue-grey */
    { 0.42f, 0.44f, 0.36f },     /* UK: dark green and grey */
    { 0.50f, 0.52f, 0.56f },     /* Germany: grey */
    { 0.62f, 0.64f, 0.56f },     /* Japan: the Zero's light grey-green */
};
static void draw_flights(const float eye[3], const cull_t *cull, float rx, float rz)
{
    for (int i = 0; i < MAX_FLIGHTS; i++) {
        const flight_t *f = &flights[i];
        if (!f->active || !f->planes || !cull_visible(cull, f->x, f->z, 30.0f)) continue;
        float ex = f->x - eye[0], ey = f->y - eye[1], ez = f->z - eye[2];
        float d = sqrtf(ex * ex + ey * ey + ez * ez);
        const float *col = PLANE_RGB[ships[f->owner].c->nation];
        if (d > 600.0f) {
            /* far off: the whole flight is one speck */
            float s = d * 0.002f;
            glColor3f(col[0] * 0.6f, col[1] * 0.6f, col[2] * 0.6f);
            bb_quad(f->x, f->y, f->z, rx, rz, -s * 1.5f, s * 1.5f, -s * 0.5f, s * 0.5f);
            continue;
        }
        const aircraft_t *ac = flight_ac(f);
        float span = ac->role == AC_FIGHTER ? 1.15f : 1.5f, len = ac->role == AC_FIGHTER ? 0.9f : 1.1f;
        float fx = sinf(f->h), fz = cosf(f->h), sx = fz, sz = -fx;    /* forward, and to the left */
        /* close in, each plane is a wing, a fuselage and a fin; further
         * out, a speck a few pixels across (a plane is under 2 pixels wide
         * beyond 150 m... 1.5 km) */
        bool full = d < 150.0f;
        float sp = fmaxf(0.4f, d * 0.003f);
        glColor3f(col[0], col[1], col[2]);
        for (int k = 0; k < f->planes; k++) {
            int row = (k + 1) / 2;
            float side = (k & 1) ? -1.0f : 1.0f;
            float back = row * 2.2f, across = row * 2.6f * side;
            float px = f->x - fx * back + sx * across, pz = f->z - fz * back + sz * across;
            float py = f->y + row * 0.4f;
            if (py < 0.5f) py = 0.5f;
            /* none right by the camera: they'd fill the view, and cutting
             * them at the near plane is slow */
            float qx = px - eye[0], qy = py - eye[1], qz = pz - eye[2];
            if (qx * qx + qy * qy + qz * qz < 12.0f * 12.0f) continue;
            if (!full) { bb_quad(px, py, pz, rx, rz, -sp, sp, -sp * 0.35f, sp * 0.35f); continue; }
            glColor3f(col[0], col[1], col[2]);
            /* wing */
            float wx = sx * span * 0.5f, wz = sz * span * 0.5f, cx = fx * 0.14f, cz = fz * 0.14f;
            wv(px + wx + cx, py, pz + wz + cz); wv(px - wx + cx, py, pz - wz + cz);
            wv(px - wx - cx, py, pz - wz - cz); wv(px + wx - cx, py, pz + wz - cz);
            /* fuselage, seen from the side */
            float lx = fx * len * 0.5f, lz = fz * len * 0.5f;
            glColor3f(col[0] * 0.75f, col[1] * 0.75f, col[2] * 0.75f);
            wv(px + lx, py - 0.07f, pz + lz); wv(px - lx, py - 0.05f, pz - lz);
            wv(px - lx, py + 0.07f, pz - lz); wv(px + lx, py + 0.09f, pz + lz);
            /* fin */
            wv(px - lx, py, pz - lz); wv(px - lx * 0.6f, py, pz - lz * 0.6f);
            wv(px - lx * 0.75f, py + 0.25f, pz - lz * 0.75f); wv(px - lx, py + 0.25f, pz - lz);
        }
    }
}

/* Shells and particles are camera-facing quads, culled to the view. Shells
 * are only drawn where they'd be at least a pixel or so on screen. */
/* A puff of smoke: a quad facing the camera, square or turned to a
 * diamond (odd) so that a column of them doesn't look like stacked tiles. */
static void puff(float x, float y, float z, float rx, float rz, float r, int odd)
{
    if (!odd) { bb_quad(x, y, z, rx, rz, -r, r, -r, r); return; }
    float d = r * 1.3f;
    wv(x - rx * d, y, z - rz * d); wv(x, y - d, z); wv(x + rx * d, y, z + rz * d); wv(x, y + d, z);
}

/* The wind, which carries smoke (units a second, to the north-east). */
#define WIND_X 0.55f
#define WIND_Z 0.35f

/* A column of smoke from a point aboard ship s (lx, ly, lz in her own frame):
 * n puffs, each living life seconds, born small at the source and growing
 * from r0 to r1 as it rises, left behind as she steams on and carried off by
 * the wind. Worked out from the time alone, not stored, so it costs no
 * memory, needs no syncing and every console draws the same smoke. */
typedef struct { float r, g, b, a; } smoke_col_t;
static void smoke_column(const ship_t *s, float lx, float ly, float lz, int n, float life,
                         float r0, float r1, float rise, smoke_col_t c0, smoke_col_t c1, float seed,
                         float rx, float rz)
{
    float ch = cosf(s->h), sh = sinf(s->h);
    float ox = s->x + lx * ch + lz * sh, oz = s->z - lx * sh + lz * ch;
    float v = s->speed_kn * KNOTS_TO_UPS;
    float vx = sh * v, vz = ch * v;
    set_haze(ox, oz);
    if (g_haze >= 1.0f) return;
    float t0 = battle_time / life + seed;
    for (int k = 0; k < n; k++) {
        float f = t0 + (float)k / n;
        f -= floorf(f);                                   /* 0 at birth .. 1 gone */
        float age = f * life;
        float wob = sinf((floorf(t0 + (float)k / n) + k) * 12.9898f) * 0.4f;
        float x = ox + (WIND_X - vx) * age + rx * wob * f * r1;
        float z = oz + (WIND_Z - vz) * age + rz * wob * f * r1;
        float y = ly + rise * age * (1.0f - 0.35f * f);
        float r = r0 + (r1 - r0) * sqrtf(f);
        float a = (f < 0.08f ? f / 0.08f : 1.0f) * (1.0f - f);
        float ex = x - g_fx_eye_x, ey = y - g_fx_eye_y, ez = z - g_fx_eye_z;
        float de = sqrtf(ex * ex + ey * ey + ez * ez);
        a *= clampf((de - r * 2.0f - 6.0f) / 18.0f, 0.0f, 1.0f);   /* thins out as the camera passes through it */
        if (a <= 0.01f) continue;
        hcol(c0.r + (c1.r - c0.r) * f, c0.g + (c1.g - c0.g) * f, c0.b + (c1.b - c0.b) * f, (c0.a + (c1.a - c0.a) * f) * a);
        puff(x, y, z, rx, rz, r, k & 1);
    }
}

/* Smoke and fire aboard each ship: from her funnels, more and darker the
 * harder her boilers are driven; a thick black column over a fire with the
 * flames under it; and a thinner haze, with the odd lick of flame, over
 * each section badly knocked about, so damage shows where it is without
 * the model having to change. */
static void draw_ship_smoke(const float eye[3], const cull_t *cull, float rx, float rz)
{
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        if (!s->c->playable || s->sinking || i == g_fx_skip) continue;
        if (is_sub(s) && ship_submerged(s)) continue;
        if (!cull_visible(cull, s->x, s->z, s->c->length * 0.5f + 30.0f)) continue;
        /* how many puffs: by how big she is on screen */
        float dx = s->x - eye[0], dz = s->z - eye[2], d = sqrtf(dx * dx + dz * dz) + 1.0f;
        float px = s->c->length / (d * 2.0f * cull->tan_half) * g_fx_vh;
        if (px < 5.0f) continue;
        int big = px > 60.0f ? 2 : px > 18.0f ? 1 : 0;
        if (g_fx_vh < 200.0f && big > 1) big = 1;           /* split screen: small views, fewer puffs */
        const shipclass_t *c = s->c;
        /* funnel smoke */
        float lx, ly, lz;
        int nf = funnel_top(c, 0, &lx, &ly, &lz);
        if (nf > 0) {
            float load = fminf(fabsf(s->speed_kn) / fmaxf(ship_top_knots(s), 1.0f), 1.0f);
            float eng = s->sect_dmg[HS_MID] / (c->hp / NUM_SECTIONS);
            float dark = clampf(0.55f - load * 0.25f - eng * 0.2f, 0.18f, 0.6f);
            float kk = fmaxf(c->k, 0.45f);
            smoke_col_t c0 = { dark, dark, dark + 0.02f, 0.75f }, c1 = { dark + 0.2f, dark + 0.2f, dark + 0.23f, 0.35f + 0.25f * load };
            for (int f = 0; f < nf; f++) {
                funnel_top(c, f, &lx, &ly, &lz);
                smoke_column(s, lx, ly, lz, big == 2 ? 5 : big ? 3 : 2, 4.0f + 2.0f * load, 0.45f * kk, (1.35f + 0.5f * load) * kk,
                             0.9f + 0.5f * load, c0, c1, i * 0.37f + f * 0.21f, rx, rz);
            }
        }
        /* damaged sections: smoke, and on the worst a few flames */
        float share = c->hp / NUM_SECTIONS, hl = c->length * 0.5f;
        static const float SECT_Z[NUM_SECTIONS] = { 0.8f, 0.38f, -0.07f, -0.5f, -0.85f };
        for (int k = 0; k < NUM_SECTIONS; k++) {
            float f = s->sect_dmg[k] / share;
            if (f < 0.25f) continue;
            float lzk = SECT_Z[k] * hl, sev = fminf(f, 1.2f);
            if (s->fire_t > 0.0f && hull_section(s, s->fire_z) == k) continue;   /* the fire below has its own */
            smoke_col_t c0 = { 0.24f, 0.23f, 0.22f, 0.3f + 0.3f * sev }, c1 = { 0.42f, 0.42f, 0.44f, 0.1f + 0.15f * sev };
            if (!big) continue;
            smoke_column(s, (k & 1 ? 0.3f : -0.3f) * c->beam * 0.5f, c->deck_y + 0.4f, lzk, big == 2 ? 4 : 2, 4.5f,
                         (0.4f + 0.2f * sev) * fmaxf(c->k, 0.6f), (1.2f + 1.0f * sev) * fmaxf(c->k, 0.6f), 0.8f, c0, c1, i * 0.61f + k * 0.17f, rx, rz);
        }
        /* a fire: a column of thick black smoke */
        if (s->fire_t > 0.0f) {
            smoke_col_t c0 = { 0.10f, 0.09f, 0.08f, 0.85f }, c1 = { 0.32f, 0.31f, 0.31f, 0.35f };
            smoke_column(s, 0.0f, c->deck_y + 2.4f * fmaxf(c->k, 0.6f), s->fire_z, big == 2 ? 5 : big ? 3 : 2, 5.0f,
                         0.7f, 2.6f * fmaxf(c->k, 0.6f), 1.2f, c0, c1, i * 0.29f, rx, rz);
        }
    }
}

/* A tongue of flame: wide at its foot, tapering to a tip leaning by lean. */
static void flame(float x, float y, float z, float rx, float rz, float w, float h, float lean)
{
    wv(x - rx * w, y, z - rz * w); wv(x + rx * w, y, z + rz * w);
    wv(x + rx * (lean + w * 0.12f), y + h, z + rz * (lean + w * 0.12f));
    wv(x + rx * (lean - w * 0.12f), y + h, z + rz * (lean - w * 0.12f));
}

/* Flames, opaque and fogged: over a fire, and licking up from the worst
 * damaged sections. */
static void draw_flames(const cull_t *cull, float rx, float rz)
{
    float share_k = 1.0f / NUM_SECTIONS;
    static const float SECT_Z[NUM_SECTIONS] = { 0.8f, 0.38f, -0.07f, -0.5f, -0.85f };
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        if (s->sinking || !s->c->playable || (is_sub(s) && ship_submerged(s))) continue;
        float ch = cosf(s->h), sh = sinf(s->h);
        float y = s->c->deck_y + 0.2f, K = fmaxf(s->c->k, 0.6f);
        for (int k = -1; k < NUM_SECTIONS; k++) {
            float lz, sz;
            if (k < 0) {
                if (s->fire_t <= 0.0f) continue;
                lz = s->fire_z; sz = 1.0f;
            } else {
                float f = s->sect_dmg[k] / (s->c->hp * share_k);
                if (f < 0.6f || (s->fire_t > 0.0f && hull_section(s, s->fire_z) == k)) continue;
                lz = SECT_Z[k] * s->c->length * 0.5f; sz = 0.35f + 0.25f * fminf(f - 0.6f, 1.0f);
            }
            float fx = s->x + lz * sh, fz = s->z + lz * ch;
            if (!cull_visible(cull, fx, fz, 6.0f)) continue;
            {   /* on the side toward the camera, so they burn in front of her upperworks */
                float ex = g_fx_eye_x - fx, ez = g_fx_eye_z - fz, side = (ex * ch - ez * sh) > 0.0f ? 1.0f : -1.0f;
                float o = s->c->beam * 0.35f * side;
                fx += ch * o; fz -= sh * o;
            }
            float ph = battle_time + i * 1.7f + k * 0.9f;
            for (int j = 0; j < 3; j++) {                    /* three tongues, flickering out of step */
                float fl = 0.75f + 0.25f * sinf(ph * (19.0f + j * 7.0f)) + 0.12f * sinf(ph * 41.0f + j);
                float off = (j - 1) * 0.55f * sz * K;
                float ox = fx + ch * off, oz = fz - sh * off;
                float h = (j == 1 ? 2.6f : 1.8f) * fl * sz * K, w = 0.7f * sz * K * fl;
                float lean = 0.25f * w * sinf(ph * 13.0f + j * 2.0f);   /* tips licking about */
                glColor3f(1.0f, 0.40f + 0.12f * fl, 0.05f);
                flame(ox, y, oz, rx, rz, w, h, lean);
                glColor3f(1.0f, 0.82f, 0.30f);                 /* the hot core */
                flame(ox, y, oz, rx, rz, w * 0.5f, h * 0.55f, lean * 0.5f);
            }
        }
    }
}

static void draw_effects(const float eye[3], const cull_t *cull)
{
    float rx = cull->fz, rz = -cull->fx;              /* camera right, in x/z */
    float shell_max = 60.0f / cull->tan_half;
    /* opaque first, with the GL fog: shells, flashes, explosions, flames */
    glBegin(GL_QUADS);
    glColor3f(1.0f, 0.85f, 0.4f);
    for (int i = 0; i < MAX_SHELLS; i++) {
        const shell_t *sh = &shells[i];
        if (!sh->active) continue;
        float ex = sh->x - eye[0], ey = sh->y - eye[1], ez = sh->z - eye[2];
        float d2 = ex * ex + ey * ey + ez * ez;
        /* shells right next to the camera (bullet cam) would fill the screen */
        if (d2 < 14.0f * 14.0f || d2 > shell_max * shell_max) continue;
        if (!cull_visible(cull, sh->x, sh->z, 1.0f)) continue;
        float sz = sh->big ? 0.25f : 0.15f;
        bb_quad(sh->x, sh->y, sh->z, rx, rz, -sz, sz, -sz, sz);
    }
    for (int i = 0; i < MAX_PARTICLES; i++) {
        particle_t *p = &parts[i];
        if (!p->active || !cull_visible(cull, p->x, p->z, 4.0f)) continue;
        float f = p->t / p->life;
        switch (p->type) {
        case P_EXPLOSION: {
            if (f > 0.5f) break;                          /* then only its smoke */
            float s = 0.8f + f * 3.0f;
            glColor3f(1.0f, 0.6f - f * 0.6f, 0.12f);
            bb_quad(p->x, p->y, p->z, rx, rz, -s, s, -s * 0.5f, s);
            glColor3f(1.0f, 0.92f, 0.6f);
            bb_quad(p->x, p->y, p->z, rx, rz, -s * 0.45f, s * 0.45f, -s * 0.2f, s * 0.5f);
            break; }
        case P_FLASH:
            glColor3f(1.0f, 0.9f, 0.5f);
            bb_quad(p->x, p->y, p->z, rx, rz, -1.5f, 1.5f, -1.0f, 1.0f);
            break;
        }
    }
    /* torpedo tracks: the wake a steam torpedo leaves on the surface, a
     * pale streak behind it; a Type 93 (oxygen) leaves only a faint short one */
    for (int i = 0; i < MAX_TORPS; i++) {
        const torp_t *tp = &torps[i];
        if (!tp->active || !cull_visible(cull, tp->x, tp->z, 30.0f)) continue;
        float fx = sinf(tp->h), fz = cosf(tp->h), sx = fz, sz = -fx;
        float L = tp->wakeless ? fminf(tp->run, 4.0f) : fminf(tp->run, 30.0f);
        float w = tp->wakeless ? 0.12f : 0.22f, y = 0.06f;
        float bx = tp->x - fx * L, bz = tp->z - fz * L;
        if (tp->wakeless) glColor3f(0.55f, 0.66f, 0.76f); else glColor3f(0.86f, 0.92f, 0.96f);
        wv(tp->x - sx * w, y, tp->z - sz * w); wv(tp->x + sx * w, y, tp->z + sz * w);
        wv(bx + sx * w * 2.5f, y, bz + sz * w * 2.5f); wv(bx - sx * w * 2.5f, y, bz - sz * w * 2.5f);
    }
    draw_flights(eye, cull, rx, rz);
    draw_flames(cull, rx, rz);
    glEnd();

    /* then the translucent: spray, foam and smoke, hazed by hand, tested
     * against depth but not written to it */
    translucent_begin();
    glDepthMask(GL_FALSE);
    glBegin(GL_QUADS);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        particle_t *p = &parts[i];
        if (!p->active || !cull_visible(cull, p->x, p->z, 6.0f)) continue;
        float f = p->t / p->life;
        set_haze(p->x, p->z);
        if (g_haze >= 1.0f) continue;
        switch (p->type) {
        case P_SPLASH_BIG:
        case P_SPLASH_SMALL: {
            /* a column of water thrown up and falling back (the first 60%
             * of its life), spray blown out from its foot, and a ring of foam
             * left on the water that spreads and fades */
            bool big = p->type == P_SPLASH_BIG;
            float H = big ? 13.0f : 4.2f, W = big ? 1.1f : 0.45f;
            float fc = f / 0.6f;
            if (fc < 1.0f) {
                float h = H * sinf(fminf(fc * 1.6f, 1.0f) * PI_F * 0.5f) * (1.0f - fc * fc * 0.5f);
                float top = fc < 0.5f ? h : h * (1.0f - (fc - 0.5f) * 0.6f);
                float bot = fc < 0.55f ? 0.0f : h * (fc - 0.55f) * 1.6f;   /* collapsing from the bottom */
                float w = W * (1.0f + fc * 0.8f);
                float a = 0.95f * (1.0f - fc * fc);
                hcol(0.88f, 0.92f, 0.96f, a);
                wv(p->x - rx * w, bot, p->z - rz * w); wv(p->x + rx * w, bot, p->z + rz * w);
                hcol(1.0f, 1.0f, 1.0f, a * 0.6f);
                wv(p->x + rx * w * 0.35f, top, p->z + rz * w * 0.35f); wv(p->x - rx * w * 0.35f, top, p->z - rz * w * 0.35f);
                if (g_fx_vh >= 200.0f) {   /* side spray, not in split screen */
                    float sw = W * (1.4f + fc * 2.2f), sh2 = H * 0.32f * sinf(fminf(fc, 1.0f) * PI_F);
                    hcol(0.95f, 0.97f, 1.0f, a * 0.7f);
                    wv(p->x - rx * W * 0.5f, 0.0f, p->z - rz * W * 0.5f); wv(p->x + rx * W * 0.5f, 0.0f, p->z + rz * W * 0.5f);
                    hcol(0.95f, 0.97f, 1.0f, 0.0f);
                    wv(p->x + rx * sw, sh2, p->z + rz * sw); wv(p->x - rx * sw, sh2, p->z - rz * sw);
                }
            }
            float fr = W * (1.6f + f * 2.5f), fa = 0.7f * (1.0f - f);
            hcol(0.92f, 0.95f, 0.98f, fa);
            wv(p->x, 0.03f, p->z - fr); wv(p->x + fr, 0.03f, p->z);
            hcol(0.92f, 0.95f, 0.98f, fa * 0.5f);
            wv(p->x, 0.03f, p->z + fr); wv(p->x - fr, 0.03f, p->z);
            break; }
        case P_EXPLOSION: {          /* its smoke */
            float s = 1.0f + f * 2.6f, g = 0.15f + f * 0.2f;
            hcol(g, g, g, 0.8f * (1.0f - f));
            puff(p->x, p->y + f * 3.0f, p->z, rx, rz, s, i & 1);
            break; }
        case P_DUST: {
            float s = 0.6f + f * 1.6f;
            hcol(0.55f, 0.48f, 0.35f, 0.8f * (1.0f - f));
            puff(p->x, p->y + f * 1.2f, p->z, rx, rz, s, i & 1);
            break; }
        case P_FLAK: {      /* a shell bursting: a dark puff that spreads */
            float s = 0.7f + f * 1.6f, g = 0.12f + f * 0.25f;
            hcol(g, g, g, 0.9f * (1.0f - f * f));
            puff(p->x, p->y, p->z, rx, rz, s, i & 1);
            break; }
        }
    }
    draw_ship_smoke(eye, cull, rx, rz);
    glEnd();
    glDepthMask(GL_TRUE);
    translucent_end();
}

/* A submarine under water. Her own side sees a dark shape under the
 * surface where she is; at periscope depth anyone may see her periscope,
 * and its feather of spray when she is under way. Deep, nothing shows. */
static void draw_submerged(int viewer, const ship_t *s, const cull_t *cull)
{
    float fx = sinf(s->h), fz = cosf(s->h), sx = fz, sz = -fx;
    float hl = s->c->length * 0.5f, hb = s->c->beam * 0.5f;
    bool own = s->team == ships[viewer].team;
    glBegin(GL_QUADS);
    if (own) {
        float y = 0.03f, k = 1.0f - fminf(s->depth / 120.0f, 0.6f);   /* fainter the deeper */
        glColor3f(0.10f + 0.06f * (1.0f - k), 0.22f + 0.08f * (1.0f - k), 0.30f + 0.06f * (1.0f - k));
        float bx = s->x + fx * hl, bz = s->z + fz * hl, ax = s->x - fx * hl, az = s->z - fz * hl;
        float mx = s->x + fx * hl * 0.5f, mz = s->z + fz * hl * 0.5f, nx = s->x - fx * hl * 0.6f, nz = s->z - fz * hl * 0.6f;
        wv(bx, y, bz); wv(mx + sx * hb, y, mz + sz * hb); wv(mx - sx * hb, y, mz - sz * hb); wv(bx, y, bz);   /* bow */
        wv(mx + sx * hb, y, mz + sz * hb); wv(nx + sx * hb, y, nz + sz * hb);
        wv(nx - sx * hb, y, nz - sz * hb); wv(mx - sx * hb, y, mz - sz * hb);                               /* body */
        wv(nx + sx * hb, y, nz + sz * hb); wv(ax, y, az); wv(ax, y, az); wv(nx - sx * hb, y, nz - sz * hb);   /* stern */
    }
    if (s->depth <= PERISCOPE_M + 1.0f && cull_visible(cull, s->x, s->z, 4.0f)) {
        float px = s->x + fx * (s->c->super_z0 + s->c->super_z1) * 0.5f, pz = s->z + fz * (s->c->super_z0 + s->c->super_z1) * 0.5f;
        float rx = cull->fz, rz = -cull->fx;
        glColor3f(0.18f, 0.2f, 0.2f);
        bb_quad(px, 0.0f, pz, rx, rz, -0.05f, 0.05f, 0.0f, 0.35f);          /* the periscope */
        if (fabsf(s->speed_kn) > 3.0f) {                                       /* its feather */
            float L = 0.4f + fabsf(s->speed_kn) * 0.12f, w = 0.12f, y = 0.05f;
            glColor3f(0.86f, 0.92f, 0.96f);
            wv(px - sx * w, y, pz - sz * w); wv(px + sx * w, y, pz + sz * w);
            wv(px - fx * L + sx * w * 2.0f, y, pz - fz * L + sz * w * 2.0f); wv(px - fx * L - sx * w * 2.0f, y, pz - fz * L - sz * w * 2.0f);
        }
    }
    glEnd();
}

/* Enemy marker: a coloured triangle over each other ship, scaled with
 * distance so it stays readable across the map. Drawn without fog. */
/* A camera-facing bar: corners at (x0..x1, y0..y1) in the plane spanned by
 * the camera's right vector (rx, rz) and world up, around (cx, cy, cz). */
static void bb_quad(float cx, float cy, float cz, float rx, float rz, float x0, float x1, float y0, float y1)
{
    wv(cx + rx * x0, cy + y0, cz + rz * x0);
    wv(cx + rx * x1, cy + y0, cz + rz * x1);
    wv(cx + rx * x1, cy + y1, cz + rz * x1);
    wv(cx + rx * x0, cy + y1, cz + rz * x0);
}

/* Aim reticle (white, where shells will land) and gun marker (where the next
 * gun's turret actually points right now: green when it's on the reticle,
 * yellow while training or blocked, orange while every gun is reloading). Drawn
 * without fog or depth so they show at any range. In the scope the centre
 * crosshair is the reticle, so only the gun marker is drawn there. */
static void draw_reticles(int viewer, const float eye[3], bool scope)
{
    const ship_t *s = &ships[viewer];
    if (s->sinking) return;
    float v = s->c->shell_speed;

    float ayaw = s->h + s->aim_rel;
    float D = range_for_elev(v, s->aim_elev);
    float ax = s->x + sinf(ayaw) * D, az = s->z + cosf(ayaw) * D;

    int ng = next_gun_to_fire(s);
    int g = s->c->gun_tur[ng];
    const turret_def_t *td = &s->c->tur[g];
    float gyaw = s->h + td->facing + s->tur[g].rel;
    float gD = range_for_elev(v, s->cur_elev);
    float gx = s->x + sinf(s->h) * td->z + sinf(gyaw) * gD;
    float gz = s->z + cosf(s->h) * td->z + cosf(gyaw) * gD;

    glDisable(GL_FOG);
    glDisable(GL_DEPTH_TEST);
    glBegin(GL_QUADS);

    if (!scope) {
        float dx = ax - eye[0], dz = az - eye[2];
        float d = sqrtf(dx * dx + dz * dz);
        float sz = fmaxf(1.0f, d * 0.022f);
        float yaw = atan2f(dx, dz);
        float rx = cosf(yaw), rz = -sinf(yaw);
        float cy = sz * 0.6f;
        float k = pull_in(eye, &ax, &cy, &az);
        sz *= k;
        float t = sz * 0.12f, gap = sz * 0.3f;
        glColor3f(1.0f, 1.0f, 1.0f);
        bb_quad(ax, cy, az, rx, rz, -sz, -gap, -t, t);       /* left  */
        bb_quad(ax, cy, az, rx, rz, gap, sz, -t, t);         /* right */
        bb_quad(ax, cy, az, rx, rz, -t, t, gap, sz);         /* top   */
        bb_quad(ax, cy, az, rx, rz, -t, t, -sz, -gap);       /* bottom */
    }

    {
        float dx = gx - eye[0], dz = gz - eye[2];
        float d = sqrtf(dx * dx + dz * dz);
        float sz = fmaxf(0.5f, d * 0.008f);
        float yaw = atan2f(dx, dz);
        float rx = cosf(yaw), rz = -sinf(yaw);
        float cy = scope ? sz * 0.6f : fmaxf(1.0f, d * 0.022f) * 0.6f;
        sz *= pull_in(eye, &gx, &cy, &gz);
        bool loaded = s->tur[g].reload[s->c->gun_bar[ng]] <= 0.0f;
        if (!loaded)                       glColor3f(0.90f, 0.51f, 0.16f);
        else if (turret_on_target(s, g))   glColor3f(0.31f, 0.86f, 0.35f);
        else                               glColor3f(0.92f, 0.82f, 0.24f);
        bb_quad(gx, cy, gz, rx, rz, -sz * 0.5f, sz * 0.5f, -sz * 0.5f, sz * 0.5f);
    }
    /* R held on a ship with torpedoes: the torpedoes' run along the reticle's
     * bearing, as dots to the end of their range (yellow if a loaded launcher
     * bears, red if none does), and a diamond where they would meet the
     * target on her present course and speed */
    if (s->r_held && s->c->torp) {
        const shipclass_t *c = s->c;
        int set = s->tt_set < c->torp->nset ? s->tt_set : 0;
        float range = torp_range(c, set);
        bool ok = torp_ready_mount(s, s->aim_rel) >= 0;
        if (ok) glColor3f(0.95f, 0.85f, 0.25f); else glColor3f(0.9f, 0.25f, 0.2f);
        for (int k = 1; k <= 24; k++) {
            float d = range * k / 24.0f;
            float px = s->x + sinf(ayaw) * d, pz = s->z + cosf(ayaw) * d;
            float dx = px - eye[0], dz = pz - eye[2], dd = sqrtf(dx * dx + dz * dz);
            float sz = fmaxf(0.3f, dd * 0.007f) * g_mark_k, cy = sz;
            float yaw = atan2f(dx, dz), rx = cosf(yaw), rz = -sinf(yaw);
            sz *= pull_in(eye, &px, &cy, &pz);
            bb_quad(px, cy, pz, rx, rz, -sz * 0.5f, sz * 0.5f, -sz * 0.5f, sz * 0.5f);
        }
        const ship_t *t = target_of((ship_t *)s);
        float iy, idist;
        if (t && torp_intercept(s, t, torp_speed(c, set), &iy, &idist) && idist < range * 1.3f) {
            float px = s->x + sinf(iy) * idist, pz = s->z + cosf(iy) * idist;
            float dx = px - eye[0], dz = pz - eye[2], dd = sqrtf(dx * dx + dz * dz);
            float sz = fmaxf(0.8f, dd * 0.02f) * g_mark_k, cy = sz * 0.8f;
            float yaw = atan2f(dx, dz), rx = cosf(yaw), rz = -sinf(yaw);
            sz *= pull_in(eye, &px, &cy, &pz);
            glColor3f(1.0f, 0.95f, 0.4f);
            glEnd();
            glBegin(GL_TRIANGLES);
            wv(px, cy + sz * 0.7f, pz); wv(px - rx * sz * 0.5f, cy, pz - rz * sz * 0.5f); wv(px + rx * sz * 0.5f, cy, pz + rz * sz * 0.5f);
            wv(px, cy - sz * 0.7f, pz); wv(px + rx * sz * 0.5f, cy, pz + rz * sz * 0.5f); wv(px - rx * sz * 0.5f, cy, pz - rz * sz * 0.5f);
            glEnd();
            glBegin(GL_QUADS);
        }
    }
    glEnd();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
}

static void draw_markers(int viewer, const float eye[3])
{
    glDisable(GL_FOG);
    glDisable(GL_DEPTH_TEST);
    glBegin(GL_TRIANGLES);
    int team = ships[viewer].team;
    for (int i = 0; i < num_ships; i++) {
        if (i == viewer || (ships[i].sinking && ships[i].sink_t > 4.0f)) continue;
        if (!ship_visible(team, &ships[i])) continue;        /* a submarine under water, unseen */
        float dx = ships[i].x - eye[0], dz = ships[i].z - eye[2];
        float d = sqrtf(dx * dx + dz * dz);
        float s = fmaxf(1.5f, d * 0.018f) * g_mark_k;
        float yaw = atan2f(dx, dz);
        float rx = cosf(yaw) * s, rz = -sinf(yaw) * s;
        float y = 10.0f + s;
        bool enemy = ships[i].team != ships[viewer].team;
        if (!enemy) { s *= 0.6f; rx *= 0.6f; rz *= 0.6f; glColor3f(0.3f, 0.6f, 1.0f); }
        else if (i == ships[viewer].target) glColor3f(1.0f, 0.85f, 0.2f);   /* your target */
        else glColor3f(1.0f, 0.3f, 0.25f);
        float bx = ships[i].x, bz = ships[i].z;
        float k = pull_in(eye, &bx, &y, &bz);
        s *= k; rx *= k; rz *= k;
        wv(bx - rx, y + s * 1.4f, bz - rz);
        wv(bx + rx, y + s * 1.4f, bz + rz);
        wv(bx, y, bz);
    }
    /* sonar contacts on enemy submarines: an orange diamond low over where
     * the last ping put her, dimmer as the contact ages */
    for (int i = 0; i < num_ships; i++) {
        float cx, cz, age;
        if (!sonar_contact(team, i, &cx, &cz, NULL, NULL, &age)) continue;
        float dx = cx - eye[0], dz = cz - eye[2], d = sqrtf(dx * dx + dz * dz);
        float s = fmaxf(1.2f, d * 0.014f) * g_mark_k, yaw = atan2f(dx, dz);
        float rx = cosf(yaw) * s, rz = -sinf(yaw) * s, y = 3.0f + s;
        float k = pull_in(eye, &cx, &y, &cz);
        s *= k; rx *= k; rz *= k;
        float a = 1.0f - fminf(age / 30.0f, 0.6f);
        glColor3f(1.0f * a, 0.55f * a, 0.1f * a);
        wv(cx - rx, y, cz - rz); wv(cx, y + s, cz); wv(cx + rx, y, cz + rz);
        wv(cx - rx, y, cz - rz); wv(cx, y - s, cz); wv(cx + rx, y, cz + rz);
    }
    glEnd();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
}

bool g_showroom;
float g_show_angle;
bool g_menu_3d;
float g_menu_dt = 1.0f / 60.0f;

#ifdef TRAILER
/* Trailer capture build (TRAILER=1): the recorder sets these through RAM to
 * frame the real game's render for a trailer. trailer_cam: [0] mode (0 the
 * game's own camera; 1 framed on ship a; 2 eye fixed in the world), [1] ship a,
 * [2] ship b (-1 none), [3] yaw from a's heading (mode 1), [4] distance,
 * [5] eye height, [6] field of view, [7] look-at height, [8] look toward b
 * (0 = at a, 1 = at b), [9] yaw is world-fixed (mode 1), [10]/[11] eye x/z
 * (mode 2). trailer_hud 1 hides the HUD. trailer_tscale slows time. */
volatile float trailer_cam[12];
volatile int trailer_hud;
volatile float trailer_tscale = 1.0f;
volatile float trailer_dist_km;
volatile int trailer_manual;
volatile int trailer_fire;        /* the recorder adds this many Z presses (a broadside) */
volatile int trailer_fleet;
volatile int trailer_demo;         /* NetCart capture: the demo player drives this console */       /* ships per side for the trailer battle (0 = 1) */
volatile uint32_t trailer_pad[4];
/* filled each frame for the recorder: [0] ships, [1] shells in flight, then for
 * ships 0-5, 8 floats each from [2]: x, z, heading, hull left (0-1), main shells
 * fired, main hits, damage taken, sinking */
volatile float trailer_info[2 + 6 * 8];
void trailer_fill(void)
{
    int n = 0;
    for (int i = 0; i < MAX_SHELLS; i++) n += shells[i].active;
    trailer_info[0] = (float)num_ships; trailer_info[1] = (float)n;
    for (int i = 0; i < 6 && i < num_ships; i++) {
        const ship_t *s = &ships[i];
        volatile float *o = &trailer_info[2 + i * 8];
        o[0] = s->x; o[1] = s->z; o[2] = s->h; o[3] = s->hp / s->c->hp;
        o[4] = s->st.shots; o[5] = s->st.hits; o[6] = s->st.taken; o[7] = s->sinking;
    }
}
#endif
static const map_t SHOWROOM_SEA = { .name = "", .half = 5000.0f, .spawn_z = 0.0f, .n = 0 };

static view_t compute_view(const ship_t *s)
{
    view_t v = { .fov = 60.0f, .znear = 1.5f, .zfar = 1500.0f };
    if (g_showroom) {
        /* close up, as the SHOWCLOSE test build's orbit, pulled back a little
         * so the whole ship fits the wide ship select window */
        float a = g_show_angle, L = s->c->length, r = L * 0.85f;
        v.eye[0] = s->x + sinf(a) * r; v.eye[1] = L * 0.24f; v.eye[2] = s->z + cosf(a) * r;
        v.at[0] = s->x; v.at[1] = L * 0.03f; v.at[2] = s->z;
        v.fov = 36.0f; v.znear = 0.8f;
        v.fog_end = 900.0f; v.fog_start = 600.0f; v.zfar = 920.0f;
        return v;
    }
#ifdef TRAILER
    if (trailer_cam[0] > 0.5f) {
        const ship_t *a = &ships[(int)trailer_cam[1] % num_ships];
        int bi = (int)trailer_cam[2];
        const ship_t *b = (bi >= 0 && bi < num_ships) ? &ships[bi] : a;
        if (trailer_cam[0] < 1.5f) {
            float yaw = trailer_cam[9] > 0.5f ? trailer_cam[3] : a->h + trailer_cam[3];
            v.eye[0] = a->x + sinf(yaw) * trailer_cam[4]; v.eye[2] = a->z + cosf(yaw) * trailer_cam[4];
        } else {
            v.eye[0] = trailer_cam[10]; v.eye[2] = trailer_cam[11];
        }
        v.eye[1] = trailer_cam[5];
        float m = trailer_cam[8];
        v.at[0] = a->x + (b->x - a->x) * m; v.at[1] = trailer_cam[7]; v.at[2] = a->z + (b->z - a->z) * m;
        v.fov = trailer_cam[6] > 1.0f ? trailer_cam[6] : 50.0f;
        float far = sqrtf((b->x - v.eye[0]) * (b->x - v.eye[0]) + (b->z - v.eye[2]) * (b->z - v.eye[2]));
        v.fog_end = clampf(far + 700.0f, 1000.0f, 3900.0f);
        v.fog_start = v.fog_end * 0.75f;
        v.zfar = v.fog_end + 20.0f;
        v.znear = 1.5f;
        return v;
    }
#endif
#ifdef SHOWCASE
    {   /* orbit each ship in turn, 6 seconds each */
        static float st; st += 1.0f / 30.0f;
        const ship_t *f = &ships[(int)(st / 6.0f) % num_ships];
#ifdef SHOWCLOSE
        float a = st * 0.5f, r = f->c->length * 0.6f;      /* close up, for checking small fittings */
        v.eye[0] = f->x + sinf(a) * r; v.eye[1] = f->c->length * 0.22f; v.eye[2] = f->z + cosf(a) * r;
#else
        float a = st * 0.5f, r = f->c->length * 1.1f;
        v.eye[0] = f->x + sinf(a) * r; v.eye[1] = f->c->length * 0.3f; v.eye[2] = f->z + cosf(a) * r;
#endif
        v.at[0] = f->x; v.at[1] = 1.5f; v.at[2] = f->z;
        v.fog_end = 900.0f; v.fog_start = 600.0f; v.zfar = 920.0f;
        return v;
    }
#endif
    float yaw = s->h + s->aim_rel;
    float dx = sinf(yaw), dz = cosf(yaw);

    if (s->cam_hold > 0.0f) {
        memcpy(v.eye, s->hold_eye, sizeof(v.eye));
        memcpy(v.at, s->hold_at, sizeof(v.at));
        v.fov = 45.0f; v.fog_start = 450.0f; v.fog_end = 1000.0f; v.zfar = 1020.0f; v.bullet = true;
        return v;
    }
    if (s->cam_shell >= 0 && shells[s->cam_shell].active) {
        const shell_t *sh = &shells[s->cam_shell];
        float sp = sqrtf(sh->vx * sh->vx + sh->vy * sh->vy + sh->vz * sh->vz);
        float nx = sh->vx / sp, ny = sh->vy / sp, nz = sh->vz / sp;
        v.eye[0] = sh->x - nx * 6.0f; v.eye[1] = sh->y - ny * 6.0f + 1.5f; v.eye[2] = sh->z - nz * 6.0f;
        v.at[0] = sh->x + nx * 10.0f; v.at[1] = sh->y + ny * 10.0f; v.at[2] = sh->z + nz * 10.0f;
        v.fov = 50.0f; v.fog_start = 450.0f; v.fog_end = 1000.0f; v.zfar = 1020.0f; v.bullet = true;
        return v;
    }
    bool deep = is_sub(s) && s->depth > PERISCOPE_M + 2.0f;   /* no periscope view from deep */
    if (s->zoom <= 3 || deep) {
        int k = s->zoom <= 3 ? s->zoom - 1 : 2;
        v.eye[0] = s->x - dx * TP_BACK[k]; v.eye[1] = TP_UP[k]; v.eye[2] = s->z - dz * TP_BACK[k];
        v.at[0] = s->x + dx * 40.0f;       v.at[1] = 2.0f;      v.at[2] = s->z + dz * 40.0f;
        v.fog_end = TP_FOGEND[k];
        v.fog_start = v.fog_end * 0.35f;
        v.zfar = v.fog_end + 20.0f;
        return v;
    }
    /* Scope: look from the bridge toward where the guns will land. */
    float D = fmaxf(range_for_elev(s->c->shell_speed, s->aim_elev), 40.0f);
    v.eye[0] = s->x + sinf(s->h) * 2.0f; v.eye[1] = 9.0f; v.eye[2] = s->z + cosf(s->h) * 2.0f;
    if (is_sub(s)) {                          /* her bridge, or her periscope just clear of the water */
        float tz = (s->c->super_z0 + s->c->super_z1) * 0.5f;
        v.eye[0] = s->x + sinf(s->h) * tz; v.eye[1] = ship_submerged(s) ? 0.35f : 1.2f; v.eye[2] = s->z + cosf(s->h) * tz;
    }
    v.at[0] = s->x + dx * D;             v.at[1] = 0.0f; v.at[2] = s->z + dz * D;
    v.fov = SCOPE_FOV[s->zoom - 4];
    v.znear = 4.0f;
    /* see past the fall of shot; the render scale keeps fog in the RSP's range */
    v.fog_end = clampf(D + 800.0f, 650.0f, 3900.0f);
    v.fog_start = v.fog_end * 0.8f;          /* clear out to the fall of shot */
    v.zfar = v.fog_end + 20.0f;
    v.scope = true;
    return v;
}

GLfloat SKY[4] = { 0.67f, 0.75f, 0.83f, 1.0f };
static const GLfloat SKY_DAY[4] = { 0.67f, 0.75f, 0.83f, 1.0f }, SKY_NIGHT[4] = { 0.05f, 0.07f, 0.13f, 1.0f };

void render_begin_3d(void)
{
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, 320, 240);
    memcpy(SKY, g_night ? SKY_NIGHT : SKY_DAY, sizeof(SKY));
    glClearColor(SKY[0], SKY[1], SKY[2], SKY[3]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glEnable(GL_FOG);
    glShadeModel(GL_FLAT);
}

/* As render_begin_3d, but clearing only a window (GL coordinates, from the
 * bottom), so a 3D view can sit inside a 2D screen already drawn. */
void render_begin_3d_window(int x, int y, int w, int h)
{
    glEnable(GL_SCISSOR_TEST);
    glViewport(x, y, w, h);
    glScissor(x, y, w, h);
    memcpy(SKY, g_night ? SKY_NIGHT : SKY_DAY, sizeof(SKY));
    glClearColor(SKY[0], SKY[1], SKY[2], SKY[3]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glEnable(GL_FOG);
    glShadeModel(GL_FLAT);
}

/* Land. Islands are big enough to see far beyond the haze that hides ships,
 * so they have their own longer haze (LAND_FOG_END) and are drawn out to
 * LAND_FAR, at a render scale of their own (libdragon keeps vertices and the
 * fog distance in 16 bits, about 1000 render units). Those reaching beyond
 * the view's far distance go first, far to near, without depth, so they sit
 * on the horizon and come out of the haze as you close them. Those within it
 * are drawn after, with depth, through a projection whose near and far
 * planes are the view's own scaled by the same factor as the land: depth
 * doesn't change when everything is scaled about the eye, so they hide the
 * ships behind them exactly as if drawn in the view's own projection. */
#define LAND_FAR     3600.0f
#define LAND_FOG_END 3500.0f
static GLuint land_list(int k, float px)
{
    return px >= 110.0f ? dl_island[g_map_index][k] : px >= 22.0f ? dl_island_far[g_map_index][k] : dl_island_min[g_map_index][k];
}
static void land_projection(const view_t *v, float aspect, float irs, float znear, float zfar)
{
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(v->fov, aspect, znear * irs, zfar * irs);
    glMatrixMode(GL_MODELVIEW);
}
static void draw_land(const view_t *v, int vw, int vh, const cull_t *cull)
{
    if (NUM_ISLANDS == 0 || g_map_index < 0 || g_map_index >= MAX_MAPS) return;
    if (!land_built[g_map_index]) land_build(g_map_index);
    /* a quarter of the screen sees less far: islands there would be specks */
    float range = vh < 200 ? 0.7f : 1.0f;
    float far = v->bullet ? v->zfar : fmaxf(LAND_FAR * range, v->zfar);
    float dist[MAX_ISLANDS], px[MAX_ISLANDS];
    int order[MAX_ISLANDS], n = 0, near[MAX_ISLANDS], nn = 0;
    cull_t far_cull = *cull;
    far_cull.far = far;
    for (int k = 0; k < NUM_ISLANDS; k++) {
        float dx = ISLANDS[k].x - v->eye[0], dz = ISLANDS[k].z - v->eye[2];
        dist[k] = sqrtf(dx * dx + dz * dz);
        if (!cull_visible(&far_cull, ISLANDS[k].x, ISLANDS[k].z, ISLANDS[k].r)) continue;
        px[k] = ISLANDS[k].r * 2.0f / ((dist[k] + 1.0f) * 2.0f * cull->tan_half) * vh;
        if (px[k] < 1.5f) continue;                          /* under a couple of pixels */
        if (dist[k] - ISLANDS[k].r < v->zfar) near[nn++] = k;
        if (dist[k] + ISLANDS[k].r > v->zfar * 0.95f && !v->bullet) {
            int j = n++;                                     /* far to near */
            while (j > 0 && dist[order[j - 1]] < dist[k]) { order[j] = order[j - 1]; j--; }
            order[j] = k;
        }
    }
    if (n == 0 && nn == 0) return;

    float irs = 950.0f / far, keep_irs = g_irs, aspect = (float)vw / (float)vh;
    float fog_start = fmaxf(v->fog_start, 300.0f), fog_end = v->bullet ? v->fog_end : fmaxf(LAND_FOG_END * range, v->fog_end);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    gluLookAt(0.0f, v->eye[1] * irs, 0.0f, (v->at[0] - g_ro_x) * irs, v->at[1] * irs, (v->at[2] - g_ro_z) * irs, 0.0f, 1.0f, 0.0f);
    glFogf(GL_FOG_START, fog_start * irs);
    glFogf(GL_FOG_END, fog_end * irs);
    glShadeModel(GL_SMOOTH);
    glScalef(irs, irs, irs);                                 /* once, not for every island */
    g_irs = 1.0f;
    /* an island's far slopes face away and are hidden by its near ones: skip
     * them (the rings wind counter-clockwise seen from outside) */
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    if (n > 0) {
        /* only what lies beyond the near pass's reach: an island across the
         * boundary isn't drawn twice over (a near one fills the screen) */
        land_projection(v, aspect, irs, v->bullet ? fmaxf(v->znear, 4.0f) : v->zfar * 0.9f, far);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        for (int i = 0; i < n; i++) {
            int k = order[i];
            push_at(ISLANDS[k].x, 0.0f, ISLANDS[k].z);
            glCallList(land_list(k, px[k]));
            glPopMatrix();
        }
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
    }
    if (nn > 0) {
        land_projection(v, aspect, irs, v->znear, v->zfar);
        for (int i = 0; i < nn; i++) {
            int k = near[i];
            push_at(ISLANDS[k].x, 0.0f, ISLANDS[k].z);
            glCallList(land_list(k, px[k]));
            glPopMatrix();
        }
    }
    g_irs = keep_irs;
    glDisable(GL_CULL_FACE);
    glShadeModel(GL_FLAT);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glFogf(GL_FOG_START, v->fog_start * g_irs);
    glFogf(GL_FOG_END, v->fog_end * g_irs);
}

void render_world_view(int viewer, int vx, int vy, int vw, int vh, view_t *out)
{
    if (g_showroom) g_menu_3d = true;
    ships_trim_models();       /* free the models of classes no longer shown */
#ifdef HEAPTEST
    heap_now = mallinfo().uordblks; if (heap_now > heap_peak) heap_peak = heap_now;
#endif
    ship_t *s = &ships[viewer];
    const map_t *battle_map = g_map;
    if (g_showroom) g_map = &SHOWROOM_SEA;          /* open water, no islands */
    view_t v = compute_view(s);
    /* Wide split-screen strips: narrow the vertical field of view so the
     * horizontal one stays near 100 degrees instead of ~115. */
    if (!v.scope && !g_showroom && (float)vw / (float)vh > 1.6f) v.fov *= 0.75f;
    /* quarter-screen views (3-4 players): about 20% shorter draw distance */
    if (vw <= 160 && !v.bullet) {
        v.fog_start *= 0.8f; v.fog_end *= 0.8f;
        v.zfar = fminf(v.zfar, v.fog_end + 20.0f);
    }
    *out = v;

    glViewport(vx, vy, vw, vh);
    glScissor(vx, vy, vw, vh);

    /* Render space: origin at the camera, scaled so the far distance stays
     * under ~950 units (16-bit RSP vertices and fog). */
    g_ro_x = v.eye[0]; g_ro_z = v.eye[2];
    g_irs = v.zfar > 950.0f ? 950.0f / v.zfar : 1.0f;
    g_pull_lim = v.zfar * 0.8f;
    g_mark_k = v.scope ? tanf(DEG2RAD(v.fov) * 0.5f) / tanf(DEG2RAD(30.0f)) : 1.0f;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(v.fov, (float)vw / (float)vh, v.znear * g_irs, v.zfar * g_irs);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0.0f, v.eye[1] * g_irs, 0.0f,
              (v.at[0] - g_ro_x) * g_irs, v.at[1] * g_irs, (v.at[2] - g_ro_z) * g_irs, 0.0f, 1.0f, 0.0f);

    /* night: a dark sky, and the sea and ships fade into it some 8 km off */
    memcpy(SKY, g_night ? SKY_NIGHT : SKY_DAY, sizeof(SKY));
    if (g_night) { v.fog_end = fminf(v.fog_end, 800.0f); v.fog_start = fminf(v.fog_start, 200.0f); }
    glFogf(GL_FOG_START, v.fog_start * g_irs);
    glFogf(GL_FOG_END, v.fog_end * g_irs);
    glFogfv(GL_FOG_COLOR, SKY);

    float fx = v.scope ? v.at[0] : (v.bullet ? v.at[0] : s->x);
    float fz = v.scope ? v.at[2] : (v.bullet ? v.at[2] : s->z);
    cull_t cull = cull_setup(v.eye, v.at, v.fov, (float)vw / (float)vh, v.fog_end);
    prof_begin();
    g_fx_eye_x = v.eye[0]; g_fx_eye_y = v.eye[1]; g_fx_eye_z = v.eye[2];
    g_fx_fs = v.fog_start; g_fx_fe = v.fog_end;
    g_fx_skip = v.scope ? viewer : -1;
    g_fx_vh = (float)vh;
    draw_sea(v.zfar, &cull);
    (void)fx; (void)fz;
    prof_mark(PF_SEA);
    draw_land(&v, vw, vh, &cull);
    prof_mark(PF_ISL);
    int nposts = (int)(MAP_HALF / 400.0f);
    for (int i = -nposts; i <= nposts; i++) {   /* map-edge posts every 4 km */
        float pp = i * 400.0f;
        const float px[4] = { pp, pp, -MAP_HALF, MAP_HALF }, pz[4] = { -MAP_HALF, MAP_HALF, pp, pp };
        for (int k = 0; k < 4; k++) {
            if (!cull_visible(&cull, px[k], pz[k], 2.0f)) continue;
            push_at(px[k], 0.0f, pz[k]); glCallList(dl_post); glPopMatrix();
        }
    }
    prof_mark(PF_BND);
    for (int i = 0; i < num_ships; i++) {
        if (!ships[i].c->playable) continue;            /* no model yet */
        if (!cull_visible(&cull, ships[i].x, ships[i].z, ships[i].c->length * 0.5f + 4.0f)) continue;
        if (i == viewer && v.scope) continue;   /* don't look through our own mast */
        if (is_sub(&ships[i]) && ship_submerged(&ships[i])) {
            if (!ships[i].sinking) draw_submerged(viewer, &ships[i], &cull);
            continue;
        }
        float dx = ships[i].x - v.eye[0], dz = ships[i].z - v.eye[2];
        float dist = sqrtf(dx * dx + dz * dz) + 1.0f;
        /* fraction of the view width the ship spans; small ones get the low-detail model */
        float px = ships[i].c->length / (dist * 2.0f * cull.tan_half) * vh;
        draw_ship(&ships[i], px < 25.0f ? 2 : (px < 70.0f ? 1 : 0));   /* 0 full, 1 low, 2 far */
    }
    prof_mark(PF_SHIP);
    draw_effects(v.eye, &cull);
    if (!g_showroom) {
#ifdef TRAILER
        if (!trailer_hud)
#endif
        {
        draw_markers(viewer, v.eye);
        if (!v.bullet) draw_reticles(viewer, v.eye, v.scope);
        }
    }
    prof_mark(PF_FX);
    g_map = battle_map;
}

