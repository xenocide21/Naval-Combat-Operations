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
#define MAX_MAPS 8
static GLuint dl_sea[SEA_SEG_MAX], dl_island[MAX_MAPS][MAX_ISLANDS], dl_island_far[MAX_MAPS][MAX_ISLANDS], dl_post;
static void emit_island(const island_t *is, int seg);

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

void world_build_lists(void)
{
    for (int k = 0; k < SEA_SEG; k++) {
        dl_sea[k] = glGenLists(1);
        glNewList(dl_sea[k], GL_COMPILE); emit_sea(k); glEndList();
    }
    /* islands of every map, in island-local units (placed with push_at);
     * big islands get more sides */
    for (int m = 0; m < NUM_MAPS && m < MAX_MAPS; m++) {
        const map_t *mp = map_get(m);
        for (int k = 0; k < mp->n; k++) {
            const island_t *is = &mp->isl[k];
            int seg = is->r > 120.0f ? 14 : (is->r > 60.0f ? 10 : 8);
            dl_island[m][k] = glGenLists(1);
            glNewList(dl_island[m][k], GL_COMPILE); emit_island(is, seg); glEndList();
            dl_island_far[m][k] = glGenLists(1);
            glNewList(dl_island_far[m][k], GL_COMPILE); emit_island(is, seg > 8 ? 7 : 5); glEndList();
        }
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

    /* Wakes: one tapering ribbon per ship from the stern back through
     * every other recorded point, only for ships whose trail can be seen. */
    glColor3f(0.85f, 0.90f, 0.95f);
    for (int si = 0; si < num_ships; si++) {
        const ship_t *sp = &ships[si];
        if (!cull_visible(cull, sp->x, sp->z, 70.0f)) continue;
        float px = sp->x - sinf(sp->h) * sp->c->length * 0.5f;
        float pz = sp->z - cosf(sp->h) * sp->c->length * 0.5f;
        float dirx = sinf(sp->h), dirz = cosf(sp->h);
        int n = 0;
        glBegin(GL_TRIANGLE_STRIP);
        wv(px - dirz * 0.8f, 0.0f, pz + dirx * 0.8f);
        wv(px + dirz * 0.8f, 0.0f, pz - dirx * 0.8f);
        for (int k = 1; k <= WAKE_POINTS; k += 2) {
            int idx = (sp->wake_head - k + WAKE_POINTS * 2) % WAKE_POINTS;
            float a = sp->wake_age[idx];
            if (a > 7.0f) break;
            float wx = sp->wake_x[idx], wz = sp->wake_z[idx];
            float dx = px - wx, dz = pz - wz, l = sqrtf(dx * dx + dz * dz);
            if (l > 0.01f) { dirx = dx / l; dirz = dz / l; }
            float w = 0.8f + a * 0.6f;
            wv(wx - dirz * w, 0.0f, wz + dirx * w);
            wv(wx + dirz * w, 0.0f, wz - dirx * w);
            px = wx; pz = wz; n++;
        }
        glEnd();
        (void)n;
    }
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
}

static void emit_island(const island_t *is, int SEG)
{
    {
        float rr[3] = { is->r, is->r * 0.85f, is->r * 0.45f };
        float yy[3] = { -0.5f, 1.2f, is->h * 0.7f };
        glBegin(GL_QUADS);
        for (int ring = 0; ring < 2; ring++) {
            if (ring == 0) glColor3f(0.70f, 0.64f, 0.45f);
            else           glColor3f(0.28f, 0.45f, 0.22f);
            for (int i = 0; i < SEG; i++) {
                float a0 = TWO_PI_F * i / SEG, a1 = TWO_PI_F * (i + 1) / SEG;
                glVertex3f(sinf(a0) * rr[ring], yy[ring], cosf(a0) * rr[ring]);
                glVertex3f(sinf(a1) * rr[ring], yy[ring], cosf(a1) * rr[ring]);
                glVertex3f(sinf(a1) * rr[ring + 1], yy[ring + 1], cosf(a1) * rr[ring + 1]);
                glVertex3f(sinf(a0) * rr[ring + 1], yy[ring + 1], cosf(a0) * rr[ring + 1]);
            }
        }
        glEnd();
        glBegin(GL_TRIANGLES);
        glColor3f(0.22f, 0.36f, 0.18f);
        for (int i = 0; i < SEG; i++) {
            float a0 = TWO_PI_F * i / SEG, a1 = TWO_PI_F * (i + 1) / SEG;
            glVertex3f(sinf(a0) * rr[2], yy[2], cosf(a0) * rr[2]);
            glVertex3f(sinf(a1) * rr[2], yy[2], cosf(a1) * rr[2]);
            glVertex3f(0.0f, is->h, 0.0f);
        }
        glEnd();
    }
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
static void draw_effects(const float eye[3], const cull_t *cull)
{
    float rx = cull->fz, rz = -cull->fx;              /* camera right, in x/z */
    float shell_max = 60.0f / cull->tan_half;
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
        case P_SPLASH_BIG:
            glColor3f(0.92f, 0.95f, 1.0f);
            bb_quad(p->x, 0.0f, p->z, rx, rz, -1.3f, 1.3f, 0.0f, 12.0f * sinf(f * PI_F));
            break;
        case P_SPLASH_SMALL:
            glColor3f(0.92f, 0.95f, 1.0f);
            bb_quad(p->x, 0.0f, p->z, rx, rz, -0.5f, 0.5f, 0.0f, 4.0f * sinf(f * PI_F));
            break;
        case P_EXPLOSION: {
            float s = 0.8f + f * 1.6f;
            glColor3f(1.0f, 0.55f - f * 0.4f, 0.1f);
            bb_quad(p->x, p->y, p->z, rx, rz, -s, s, -s * 0.5f, s);
            break; }
        case P_FLASH:
            glColor3f(1.0f, 0.9f, 0.5f);
            bb_quad(p->x, p->y, p->z, rx, rz, -1.5f, 1.5f, -1.0f, 1.0f);
            break;
        case P_DUST: {
            float s = 0.6f + f * 1.0f;
            glColor3f(0.55f, 0.48f, 0.35f);
            bb_quad(p->x, p->y, p->z, rx, rz, -s, s, -0.5f, 1.5f);
            break; }
        case P_FLAK: {      /* a shell bursting: a dark puff that spreads */
            float s = 0.7f + f * 1.6f, g = 0.12f + f * 0.25f;
            glColor3f(g, g, g);
            bb_quad(p->x, p->y, p->z, rx, rz, -s, s, -s, s);
            break; }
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
    /* fires aboard: flickering flames and a column of smoke leaning downwind */
    for (int i = 0; i < num_ships; i++) {
        const ship_t *s = &ships[i];
        if (s->fire_t <= 0.0f || s->sinking) continue;
        float fx = s->x + sinf(s->h) * s->fire_z, fz = s->z + cosf(s->h) * s->fire_z;
        if (!cull_visible(cull, fx, fz, 12.0f)) continue;
        float y = s->c->deck_y + 0.3f;
        float fl = 0.8f + 0.25f * sinf(battle_time * 23.0f + i) + 0.15f * sinf(battle_time * 37.0f);
        glColor3f(1.0f, 0.45f + 0.2f * fl, 0.08f);
        bb_quad(fx, y, fz, rx, rz, -0.9f * fl, 0.9f * fl, 0.0f, 1.6f * fl);
        for (int k = 0; k < 4; k++) {
            float g = 0.16f + 0.05f * k;
            glColor3f(g, g, g * 1.05f);
            float sy = y + 1.2f + k * 2.2f, w = 0.9f + 0.45f * k, drift = k * 1.1f;
            bb_quad(fx + drift, sy, fz + drift * 0.4f, rx, rz, -w, w, 0.0f, 2.4f);
        }
    }
    glEnd();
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

const GLfloat SKY[4] = { 0.67f, 0.75f, 0.83f, 1.0f };

void render_begin_3d(void)
{
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, 320, 240);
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

void render_world_view(int viewer, int vx, int vy, int vw, int vh, view_t *out)
{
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

    glFogf(GL_FOG_START, v.fog_start * g_irs);
    glFogf(GL_FOG_END, v.fog_end * g_irs);
    glFogfv(GL_FOG_COLOR, SKY);

    float fx = v.scope ? v.at[0] : (v.bullet ? v.at[0] : s->x);
    float fz = v.scope ? v.at[2] : (v.bullet ? v.at[2] : s->z);
    cull_t cull = cull_setup(v.eye, v.at, v.fov, (float)vw / (float)vh, v.fog_end);
    prof_begin();
    draw_sea(v.zfar, &cull);
    (void)fx; (void)fz;
    prof_mark(PF_SEA);
    for (int k = 0; k < NUM_ISLANDS; k++) {
        if (!cull_visible(&cull, ISLANDS[k].x, ISLANDS[k].z, ISLANDS[k].r)) continue;
        float dx = ISLANDS[k].x - v.eye[0], dz = ISLANDS[k].z - v.eye[2];
        float px = ISLANDS[k].r * 2.0f / ((sqrtf(dx * dx + dz * dz) + 1.0f) * 2.0f * cull.tan_half) * vh;
        push_at(ISLANDS[k].x, 0.0f, ISLANDS[k].z);
        glCallList(px < 50.0f ? dl_island_far[g_map_index][k] : dl_island[g_map_index][k]);
        glPopMatrix();
    }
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
        draw_markers(viewer, v.eye);
        if (!v.bullet) draw_reticles(viewer, v.eye, v.scope);
    }
    prof_mark(PF_FX);
    g_map = battle_map;
}

