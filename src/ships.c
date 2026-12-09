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
    .shell_speed = 80.0f, .main_reload = 12.0f, .main_damage = 7.0f,
    .sec_speed = 50.0f, .sec_reload = 4.0f, .sec_shells = 4,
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
    .shell_speed = 82.0f, .main_reload = 13.0f, .main_damage = 8.0f,
    .sec_speed = 50.0f, .sec_reload = 4.0f, .sec_shells = 4,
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

static void draw_turret(const shipclass_t *c, const turret_def_t *td, const turret_t *t, float elev)
{
    glPushMatrix();
    glTranslatef(0.0f, DECK_Y + td->y, td->z);
    glRotatef(RAD2DEG(td->facing + t->rel), 0.0f, 1.0f, 0.0f);

    /* barbette for raised turrets */
    if (td->y > 0.0f)
        box(-td->w * 0.45f, -td->y, -td->d * 0.45f, td->w * 0.45f, 0.0f, td->d * 0.45f, c->superstructure);

    box(-td->w * 0.5f, 0.0f, -td->d * 0.5f, td->w * 0.5f, 0.75f, td->d * 0.5f, c->turret);

    /* barrels, pivoting at the turret face */
    glTranslatef(0.0f, 0.4f, td->d * 0.4f);
    glRotatef(-RAD2DEG(elev), 1.0f, 0.0f, 0.0f);
    rgb_t bc = { c->turret.r * 0.8f, c->turret.g * 0.8f, c->turret.b * 0.8f };
    float spacing = td->w / (float)(td->barrels + 1);
    for (int b = 0; b < td->barrels; b++) {
        float bx = -td->w * 0.5f + spacing * (b + 1);
        box(bx - 0.09f, -0.09f, 0.0f, bx + 0.09f, 0.09f, c->barrel_len, bc);
    }
    glPopMatrix();
}

void draw_ship(const ship_t *s)
{
    const shipclass_t *c = s->c;
    float sink_y = 0.0f, roll = 0.0f;
    if (s->sinking) {
        sink_y = -s->sink_t * 0.35f;
        roll = s->sink_t * 3.0f;
        if (roll > 40.0f) roll = 40.0f;
    }

    glPushMatrix();
    glTranslatef(s->x, sink_y, s->z);
    glRotatef(RAD2DEG(s->h), 0.0f, 1.0f, 0.0f);
    glRotatef(roll, 0.0f, 0.0f, 1.0f);

    draw_hull(c, c->dazzle);

    /* Superstructure: main block, bridge tower, mast */
    float hb = c->beam * 0.5f;
    box(-hb * 0.7f, DECK_Y, c->super_z0, hb * 0.7f, DECK_Y + 1.4f, c->super_z1, c->superstructure);
    box(-hb * 0.45f, DECK_Y + 1.4f, c->super_z1 - 1.8f, hb * 0.45f, DECK_Y + c->super_h, c->super_z1 - 0.3f, c->superstructure);
    box(-0.12f, DECK_Y + c->super_h, c->super_z1 - 1.2f, 0.12f, DECK_Y + c->super_h + 3.0f, c->super_z1 - 0.95f, c->superstructure);
    box(-hb * 0.5f, DECK_Y + 1.4f, c->super_z0, hb * 0.5f, DECK_Y + 2.3f, c->super_z0 + 1.4f, c->superstructure);

    /* Funnels */
    rgb_t fc = { c->superstructure.r * 0.9f, c->superstructure.g * 0.9f, c->superstructure.b * 0.9f };
    rgb_t cap = { 0.12f, 0.12f, 0.12f };
    for (int f = 0; f < c->funnels; f++) {
        float fz = c->funnel_z[f];
        box(-0.55f, DECK_Y + 1.4f, fz - 0.6f, 0.55f, DECK_Y + 3.2f, fz + 0.6f, fc);
        box(-0.5f, DECK_Y + 3.2f, fz - 0.55f, 0.5f, DECK_Y + 3.4f, fz + 0.55f, cap);
    }

    /* Secondary battery mounts along both sides */
    for (int side = -1; side <= 1; side += 2) {
        for (int m = 0; m < 3; m++) {
            float mz = c->super_z0 + 0.8f + m * ((c->super_z1 - c->super_z0 - 1.6f) * 0.5f);
            float mx = side * (hb * 0.82f);
            box(mx - 0.3f, DECK_Y, mz - 0.3f, mx + 0.3f, DECK_Y + 0.5f, mz + 0.3f, c->turret);
            box(mx + side * 0.3f, DECK_Y + 0.25f, mz - 0.05f, mx + side * 1.1f, DECK_Y + 0.35f, mz + 0.05f, c->turret);
        }
    }

    /* Main battery */
    for (int i = 0; i < c->nturrets; i++)
        draw_turret(c, &c->tur[i], &s->tur[i], s->cur_elev);

    glPopMatrix();
}
