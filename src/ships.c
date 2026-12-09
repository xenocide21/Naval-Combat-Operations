/*
 * Naval Combat Operations - ship classes and ship models.
 *
 * Models are built from simple shaded boxes and a tapered hull so they stay
 * cheap on the N64 while keeping each ship's real silhouette: turret count and
 * layout, barrels per turret, funnels and superstructure.
 */
#include <libdragon.h>
#include <GL/gl.h>
#include <math.h>
#include "game.h"

/* HMS King George V (pennant 41): 10 x 14-inch guns in A (quad), B (twin), Y (quad). */
const shipclass_t CLASS_KGV = {
    .name = "HMS KING GEORGE V", .short_name = "KGV", .hull_id = "41", .turret_letters = "ABY",
    .length = 22.7f, .beam = 3.1f,
    .max_knots = 28.0f, .turn_radius = 55.0f, .hp = 125.0f,
    .nturrets = 3,
    .tur = {
        { .z =  6.0f, .y = 0.0f, .facing = 0.0f, .barrels = 4, .w = 2.0f, .d = 2.3f },
        { .z =  3.4f, .y = 0.8f, .facing = 0.0f, .barrels = 2, .w = 1.6f, .d = 1.9f },
        { .z = -7.0f, .y = 0.0f, .facing = PI_F, .barrels = 4, .w = 2.0f, .d = 2.3f },
    },
    .barrel_len = 3.2f, .turret_rate = 0.17f,
    .shell_speed = 366.0f, .main_reload = 12.0f, .main_damage = 7.0f,
    .sec_speed = 96.5f, .sec_reload = 4.0f, .sec_shells = 4,
    .super_z0 = -3.0f, .super_z1 = 2.2f, .super_h = 3.4f,
    .funnels = 2, .funnel_z = { 0.4f, -1.8f },
    .hull = { 0.60f, 0.62f, 0.65f }, .deck = { 0.52f, 0.48f, 0.40f },
    .superstructure = { 0.68f, 0.70f, 0.72f }, .turret = { 0.58f, 0.60f, 0.63f },
    .dazzle = false,
};

/* Bismarck: 8 x 15-inch guns in four twin turrets, Anton, Bruno, Caesar, Dora. */
const shipclass_t CLASS_BISMARCK = {
    .name = "BISMARCK", .short_name = "BISMARCK", .hull_id = "", .turret_letters = "ABCD",
    .length = 25.1f, .beam = 3.6f,
    .max_knots = 30.0f, .turn_radius = 60.0f, .hp = 135.0f,
    .nturrets = 4,
    .tur = {
        { .z =  8.0f, .y = 0.0f, .facing = 0.0f, .barrels = 2, .w = 1.9f, .d = 2.2f },
        { .z =  5.4f, .y = 0.8f, .facing = 0.0f, .barrels = 2, .w = 1.9f, .d = 2.2f },
        { .z = -5.6f, .y = 0.8f, .facing = PI_F, .barrels = 2, .w = 1.9f, .d = 2.2f },
        { .z = -8.2f, .y = 0.0f, .facing = PI_F, .barrels = 2, .w = 1.9f, .d = 2.2f },
    },
    .barrel_len = 3.4f, .turret_rate = 0.19f,
    .shell_speed = 382.0f, .main_reload = 13.0f, .main_damage = 8.0f,
    .sec_speed = 96.5f, .sec_reload = 4.0f, .sec_shells = 4,
    .super_z0 = -3.8f, .super_z1 = 3.0f, .super_h = 3.6f,
    .funnels = 1, .funnel_z = { -0.4f, 0.0f },
    .hull = { 0.45f, 0.47f, 0.50f }, .deck = { 0.50f, 0.46f, 0.38f },
    .superstructure = { 0.55f, 0.57f, 0.60f }, .turret = { 0.48f, 0.50f, 0.53f },
    .dazzle = true,
};

#define DECK_Y 1.1f

/* A shaded axis-aligned box. Top full colour, sides darker for a lit look. */
static void box(float x0, float y0, float z0, float x1, float y1, float z1, rgb_t c)
{
    glBegin(GL_QUADS);
    glColor3f(c.r, c.g, c.b);
    glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1);
    glColor3f(c.r * 0.78f, c.g * 0.78f, c.b * 0.78f);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x0, y1, z1); glVertex3f(x0, y0, z1);
    glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0);
    glColor3f(c.r * 0.62f, c.g * 0.62f, c.b * 0.62f);
    glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1);
    glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x0, y1, z0);
    glEnd();
}

/* Hull plan: half-width as a fraction of the beam at points along the length. */
#define HULL_PTS 6
static const float hull_zf[HULL_PTS] = { -0.50f, -0.36f, -0.10f, 0.22f, 0.40f, 0.50f };
static const float hull_wf[HULL_PTS] = {  0.62f,  0.98f,  1.00f, 0.96f, 0.55f, 0.00f };

static void draw_hull(const shipclass_t *c, bool dazzle_band)
{
    float L = c->length, hb = c->beam * 0.5f;
    float bot = -0.4f;
    (void)dazzle_band;

    /* Hull sides: one quad strip per side, bow rises a little (sheer). */
    for (int side = -1; side <= 1; side += 2) {
        glBegin(GL_QUADS);
        for (int i = 0; i < HULL_PTS - 1; i++) {
            float za = hull_zf[i] * L, zb = hull_zf[i + 1] * L;
            float xa = side * hull_wf[i] * hb, xb = side * hull_wf[i + 1] * hb;
            float ta = DECK_Y + (hull_zf[i] > 0.3f ? (hull_zf[i] - 0.3f) * 3.0f : 0.0f);
            float tb = DECK_Y + (hull_zf[i + 1] > 0.3f ? (hull_zf[i + 1] - 0.3f) * 3.0f : 0.0f);
            rgb_t col = c->hull;
            /* Bismarck's 1941 scheme: dark bands near bow and stern. */
            if (c->dazzle && ((hull_zf[i] >= 0.22f && hull_zf[i] < 0.40f) || (hull_zf[i] <= -0.36f)))
                col = (rgb_t){ 0.18f, 0.18f, 0.20f };
            float s = side > 0 ? 0.85f : 0.70f;
            glColor3f(col.r * s, col.g * s, col.b * s);
            glVertex3f(xa, bot, za); glVertex3f(xb, bot, zb);
            glVertex3f(xb, tb, zb);  glVertex3f(xa, ta, za);
        }
        glEnd();
    }
    /* Transom */
    box(-hull_wf[0] * hb, bot, -0.5f * L - 0.01f, hull_wf[0] * hb, DECK_Y, -0.5f * L, c->hull);

    /* Deck: fan of quads across the hull plan. */
    glBegin(GL_QUADS);
    glColor3f(c->deck.r, c->deck.g, c->deck.b);
    for (int i = 0; i < HULL_PTS - 1; i++) {
        float za = hull_zf[i] * L, zb = hull_zf[i + 1] * L;
        float xa = hull_wf[i] * hb, xb = hull_wf[i + 1] * hb;
        float ta = DECK_Y + (hull_zf[i] > 0.3f ? (hull_zf[i] - 0.3f) * 3.0f : 0.0f);
        float tb = DECK_Y + (hull_zf[i + 1] > 0.3f ? (hull_zf[i + 1] - 0.3f) * 3.0f : 0.0f);
        glVertex3f(-xa, ta, za); glVertex3f(xa, ta, za);
        glVertex3f(xb, tb, zb);  glVertex3f(-xb, tb, zb);
    }
    glEnd();
}

/* ---- Display lists ------------------------------------------------------
 * Ship geometry is recorded once into GL display lists, which the RSP replays
 * without the CPU resending every vertex each frame. Each class has a full
 * hull list, a low-detail list for distant ships, and per-turret housing and
 * barrel lists (turrets rotate and barrels elevate, so those stay separate). */
typedef struct {
    const shipclass_t *c;
    GLuint full, low, far, housing[MAX_TURRETS], barrels[MAX_TURRETS];
} ship_model_t;
static ship_model_t models[4];
static int num_models;

static void emit_superstructure(const shipclass_t *c, bool detail)
{
    float hb = c->beam * 0.5f;
    box(-hb * 0.7f, DECK_Y, c->super_z0, hb * 0.7f, DECK_Y + 1.4f, c->super_z1, c->superstructure);
    box(-hb * 0.45f, DECK_Y + 1.4f, c->super_z1 - 1.8f, hb * 0.45f, DECK_Y + c->super_h, c->super_z1 - 0.3f, c->superstructure);
    rgb_t fc = { c->superstructure.r * 0.9f, c->superstructure.g * 0.9f, c->superstructure.b * 0.9f };
    rgb_t cap = { 0.12f, 0.12f, 0.12f };
    for (int f = 0; f < c->funnels; f++) {
        float fz = c->funnel_z[f];
        box(-0.55f, DECK_Y + 1.4f, fz - 0.6f, 0.55f, DECK_Y + 3.2f, fz + 0.6f, fc);
        if (detail) box(-0.5f, DECK_Y + 3.2f, fz - 0.55f, 0.5f, DECK_Y + 3.4f, fz + 0.55f, cap);
    }
    if (!detail) return;
    box(-0.12f, DECK_Y + c->super_h, c->super_z1 - 1.2f, 0.12f, DECK_Y + c->super_h + 3.0f, c->super_z1 - 0.95f, c->superstructure);
    box(-hb * 0.5f, DECK_Y + 1.4f, c->super_z0, hb * 0.5f, DECK_Y + 2.3f, c->super_z0 + 1.4f, c->superstructure);
    /* Secondary battery mounts along both sides (one block each) */
    for (int side = -1; side <= 1; side += 2) {
        for (int m = 0; m < 3; m++) {
            float mz = c->super_z0 + 0.8f + m * ((c->super_z1 - c->super_z0 - 1.6f) * 0.5f);
            float mx = side * (hb * 0.82f);
            box(fminf(mx - 0.3f, mx + side * 0.9f), DECK_Y, mz - 0.3f, fmaxf(mx + 0.3f, mx + side * 0.9f), DECK_Y + 0.45f, mz + 0.3f, c->turret);
        }
    }
}

static void build_model(const shipclass_t *c)
{
    ship_model_t *m = &models[num_models++];
    m->c = c;
    m->full = glGenLists(1);
    glNewList(m->full, GL_COMPILE);
    draw_hull(c, c->dazzle);
    emit_superstructure(c, true);
    glEndList();

    m->low = glGenLists(1);
    glNewList(m->low, GL_COMPILE);
    draw_hull(c, c->dazzle);
    emit_superstructure(c, false);
    /* fixed turret blocks so the silhouette still reads at range */
    for (int i = 0; i < c->nturrets; i++) {
        const turret_def_t *td = &c->tur[i];
        box(-td->w * 0.5f, DECK_Y, td->z - td->d * 0.5f, td->w * 0.5f, DECK_Y + td->y + 0.75f, td->z + td->d * 0.5f, c->turret);
    }
    glEndList();

    /* far: hull sides and deck as single quads plus one superstructure block */
    m->far = glGenLists(1);
    glNewList(m->far, GL_COMPILE);
    {
        float L = c->length, hb = c->beam * 0.5f;
        glBegin(GL_TRIANGLES);
        glColor3f(c->hull.r * 0.8f, c->hull.g * 0.8f, c->hull.b * 0.8f);
        /* each side: stern-low, stern-high, bow point */
        glVertex3f(-hb, -0.4f, -0.5f * L); glVertex3f(-hb, DECK_Y, -0.5f * L); glVertex3f(0.0f, DECK_Y, 0.5f * L);
        glVertex3f(-hb, -0.4f, -0.5f * L); glVertex3f(0.0f, DECK_Y, 0.5f * L); glVertex3f(0.0f, -0.4f, 0.5f * L);
        glVertex3f(hb, -0.4f, -0.5f * L); glVertex3f(0.0f, DECK_Y, 0.5f * L); glVertex3f(hb, DECK_Y, -0.5f * L);
        glVertex3f(hb, -0.4f, -0.5f * L); glVertex3f(0.0f, -0.4f, 0.5f * L); glVertex3f(0.0f, DECK_Y, 0.5f * L);
        glColor3f(c->deck.r, c->deck.g, c->deck.b);
        glVertex3f(-hb, DECK_Y, -0.5f * L); glVertex3f(hb, DECK_Y, -0.5f * L); glVertex3f(0.0f, DECK_Y, 0.5f * L);
        glEnd();
        box(-hb * 0.6f, DECK_Y, c->super_z0, hb * 0.6f, DECK_Y + c->super_h, c->super_z1, c->superstructure);
    }
    glEndList();

    rgb_t bc = { c->turret.r * 0.8f, c->turret.g * 0.8f, c->turret.b * 0.8f };
    for (int i = 0; i < c->nturrets; i++) {
        const turret_def_t *td = &c->tur[i];
        m->housing[i] = glGenLists(1);
        glNewList(m->housing[i], GL_COMPILE);
        if (td->y > 0.0f)   /* barbette for raised turrets */
            box(-td->w * 0.45f, -td->y, -td->d * 0.45f, td->w * 0.45f, 0.0f, td->d * 0.45f, c->superstructure);
        box(-td->w * 0.5f, 0.0f, -td->d * 0.5f, td->w * 0.5f, 0.75f, td->d * 0.5f, c->turret);
        glEndList();

        m->barrels[i] = glGenLists(1);
        glNewList(m->barrels[i], GL_COMPILE);
        float spacing = td->w / (float)(td->barrels + 1);
        glBegin(GL_QUADS);
        for (int b = 0; b < td->barrels; b++) {
            float bx = -td->w * 0.5f + spacing * (b + 1), L = c->barrel_len, r = 0.09f;
            glColor3f(bc.r, bc.g, bc.b);                               /* top */
            glVertex3f(bx - r, r, 0.0f); glVertex3f(bx + r, r, 0.0f); glVertex3f(bx + r, r, L); glVertex3f(bx - r, r, L);
            glColor3f(bc.r * 0.75f, bc.g * 0.75f, bc.b * 0.75f);       /* sides */
            glVertex3f(bx - r, -r, 0.0f); glVertex3f(bx - r, r, 0.0f); glVertex3f(bx - r, r, L); glVertex3f(bx - r, -r, L);
            glVertex3f(bx + r, -r, 0.0f); glVertex3f(bx + r, -r, L); glVertex3f(bx + r, r, L); glVertex3f(bx + r, r, 0.0f);
        }
        glEnd();
        glEndList();
    }
}

void ships_build_models(void)
{
    num_models = 0;
    build_model(&CLASS_KGV);
    build_model(&CLASS_BISMARCK);
}

static const ship_model_t *model_for(const shipclass_t *c)
{
    for (int i = 0; i < num_models; i++) if (models[i].c == c) return &models[i];
    return &models[0];
}

void draw_ship(const ship_t *s, int lod)
{
    const shipclass_t *c = s->c;
    const ship_model_t *m = model_for(c);
    float sink_y = 0.0f, roll = 0.0f;
    if (s->sinking) {
        sink_y = -s->sink_t * 0.35f;
        roll = s->sink_t * 3.0f;
        if (roll > 40.0f) roll = 40.0f;
    }

    glPushMatrix();
    glTranslatef((s->x - g_ro_x) * g_irs, sink_y * g_irs, (s->z - g_ro_z) * g_irs);
    if (g_irs != 1.0f) glScalef(g_irs, g_irs, g_irs);
    glRotatef(RAD2DEG(s->h), 0.0f, 1.0f, 0.0f);
    if (roll > 0.0f) glRotatef(roll, 0.0f, 0.0f, 1.0f);

    if (lod == 2) {
        glCallList(m->far);
    } else if (lod == 1) {
        glCallList(m->low);
    } else {
        glCallList(m->full);
        for (int i = 0; i < c->nturrets; i++) {
            const turret_def_t *td = &c->tur[i];
            glPushMatrix();
            glTranslatef(0.0f, DECK_Y + td->y, td->z);
            glRotatef(RAD2DEG(td->facing + s->tur[i].rel), 0.0f, 1.0f, 0.0f);
            glCallList(m->housing[i]);
            glTranslatef(0.0f, 0.4f, td->d * 0.4f);
            glRotatef(-RAD2DEG(s->cur_elev), 1.0f, 0.0f, 0.0f);
            glCallList(m->barrels[i]);
            glPopMatrix();
        }
    }
    glPopMatrix();
}
