#ifndef NCO_GAME_H
#define NCO_GAME_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Naval Combat Operations - shared game types.
 *
 * World units: 1 unit = 10 metres. The sea is the X/Z plane, +Y is up.
 * A heading of 0 points along +Z; heading grows toward +X.
 * Ship-local space: +Z is the bow, -X is starboard.
 */

#define PI_F          3.14159265f
#define TWO_PI_F      6.28318531f
#define DEG2RAD(d)    ((d) * (PI_F / 180.0f))
#define RAD2DEG(r)    ((r) * (180.0f / PI_F))

#define MAP_HALF      (g_map->half)  /* half the side of the current map, units */
#define GRAVITY       40.0f       /* with 4x time: real maximum gun ranges, about 1/4 of real flight times */
#define KNOTS_TO_UPS  0.2f        /* knots -> units per second (4x time compression) */

#define MAX_TURRETS   5
#define MAX_BARRELS   4         /* guns per turret: King George V's quad turrets */
#define MAX_GUNS      16        /* main battery guns per ship (Belfast has 12) */
#define MAX_SHIPS     10        /* up to 5 per team */
#define MAX_PLAYERS   4
#define WAKE_POINTS   20
#define NUM_TELEGRAPH 7
#define ZOOM_LEVELS   10

typedef struct { float r, g, b; } rgb_t;

/* Maps: a square sea with islands (cones). */
typedef struct { float x, z, r, h; } island_t;
#define MAX_ISLANDS 48
typedef struct {
    const char *name;
    float half;                 /* the map spans -half..+half on x and z */
    float spawn_z;              /* fleets start at -spawn_z (Royal Navy) and +spawn_z */
    int n;
    island_t isl[MAX_ISLANDS];
} map_t;
extern const map_t *g_map;
extern const int NUM_MAPS;
const map_t *map_get(int i);

/* Rendering is relative to the camera (the RSP's 16-bit vertices only reach
 * about +/-1024 units) and scaled down for long views: render space =
 * (world - origin) * g_irs. */
extern float g_ro_x, g_ro_z, g_irs;

typedef struct {
    float z;          /* position along the hull */
    float y;          /* height above the deck (superfiring turrets are raised) */
    float facing;     /* 0 = faces the bow, PI = faces the stern */
    int   barrels;
    float w, d;       /* turret housing width and depth */
} turret_def_t;

/* Nations and ship types. A class's index in SHIPS[] is nation * 5 + type. */
enum { NAT_US, NAT_UK, NAT_DE, NAT_JP, NUM_NATIONS };
enum { TYPE_BB, TYPE_CR, TYPE_DD, TYPE_CV, TYPE_SS, NUM_TYPES };
#define NUM_CLASSES (NUM_NATIONS * NUM_TYPES)
#define SIDE_OF_NATION(n) ((n) >= NAT_DE)          /* 0 = Allies, 1 = Axis */

typedef struct {
    /* ---- identity and real-world figures (see SHIPS.md) ---- */
    const char *name;
    const char *short_name;
    const char *hull_id;          /* hull or pennant number, "" if none */
    const char *guns;             /* main battery, e.g. "9 x 16-in/50" */
    const char *notes;            /* carriers and submarines: what they carry */
    int   nation, type;
    bool  playable;               /* has a model and the systems it needs */
    float length_m, beam_m;
    float disp_t;                 /* full load displacement, tonnes */
    float max_knots;
    float range_km;               /* main battery maximum range */
    float reload_s;               /* main battery, seconds per salvo */
    float shell_kg;               /* main battery armour-piercing shell */
    float caliber_mm;
    float belt_mm;                /* main armour belt */
    float traverse_dps;           /* main turret training rate, degrees/s */
    /* ---- model layout, in game units (1 unit = 10 m) ---- */
    const char *turret_letters;   /* one letter per main turret, for the HUD */
    int nturrets;
    turret_def_t tur[MAX_TURRETS];
    float barrel_len;
    float turn_radius;            /* units, at full rudder */
    int   sec_shells;             /* secondary battery shells per salvo (0 = none) */
    float super_z0, super_z1, super_h;
    int   funnels;
    float funnel_z[2];
    rgb_t hull, deck, superstructure, turret;
    bool  dazzle;                 /* Bismarck's 1941 black and white bands */
    /* ---- game values, worked out from the figures by ships_init() ---- */
    float length, beam;           /* units */
    float hp;
    float turret_rate;            /* radians/s, game time */
    float shell_speed;            /* units/s, gives the real maximum range */
    float main_reload;            /* seconds, game time */
    float main_damage;            /* per shell */
    float pen0;                   /* belt penetration at point blank, mm */
    float maxr;                   /* maximum range, units */
    float sec_speed, sec_reload, sec_damage;
    float deck_y;                 /* freeboard, units */
    float k;                      /* model detail scale (1 = King George V) */
    /* main battery firing rotation: one entry per gun, turrets taking turns
     * (first gun of each turret, then the second of each, ...) */
    int nguns;
    uint8_t gun_tur[MAX_GUNS], gun_bar[MAX_GUNS];
} shipclass_t;

typedef struct {
    float rel;                    /* current angle relative to its facing, radians */
    float reload[MAX_BARRELS];    /* each gun's reload, seconds left */
} turret_t;

typedef struct {
    const shipclass_t *c;
    int team;                  /* 0 = Allies, 1 = Axis */
    int target;                /* index of the enemy ship being engaged, or -1 */
    int player;                /* human player 0-3 commanding this ship, or -1 */
    int cam_target;            /* bullet cam: ship the followed shell will hit */
    float x, z, h;             /* position and heading */
    float speed_kn;
    int telegraph;             /* index into the telegraph table */
    float rudder;              /* -1 (port) .. +1 (starboard) */
    float aim_rel;             /* commanded gun bearing, relative to the bow */
    float aim_elev;            /* commanded gun elevation, radians */
    float aim_range;           /* reticle range, units (player aiming) */
    float aim_vx, aim_vy;      /* smoothed reticle velocity */
    float cur_elev;            /* actual barrel elevation */
    turret_t tur[MAX_TURRETS];
    float sec_reload;
    float hp;
    bool sinking;
    float sink_t;
    float wake_x[WAKE_POINTS], wake_z[WAKE_POINTS], wake_age[WAKE_POINTS];
    int wake_head;
    float wake_timer;
    int zoom;                  /* 1..10 */
    bool ai;
    float ai_think, ai_err;
    int   next_gun;            /* next gun in the firing rotation (index into c->gun_tur) */
    /* bullet cam: follow a shell predicted to hit, then hold on the impact */
    /* collision warning: predicted contact with an island or ship */
    bool  warn;
    float warn_t;              /* seconds until contact */
    float warn_x, warn_z;      /* obstacle position */
    float rumble_heavy;        /* seconds of solid rumble left */
    bool  rumble_on;           /* current motor state */
    int   cam_shell;           /* shell index being followed, or -1 */
    float cam_hold;            /* seconds left holding on the impact */
    float hold_eye[3], hold_at[3];
} ship_t;

extern shipclass_t SHIPS[NUM_CLASSES];
#define CLASS_OF(nation, type) (&SHIPS[(nation) * NUM_TYPES + (type)])
void ships_init(void);
extern const char *const NATION_NAME[NUM_NATIONS];
extern const char *const TYPE_NAME[NUM_TYPES];

/* Sideways position of barrel b in a turret, in turret space (+X = port). */
static inline float barrel_offset(const turret_def_t *td, int b)
{
    return -td->w * 0.5f + td->w / (float)(td->barrels + 1) * (b + 1);
}

/* ships.c */
void ships_build_models(void);
void draw_ship(const ship_t *s, int lod);   /* 0 full, 1 low, 2 far */

/* helpers */
static inline float wrap_angle(float a) {
    while (a > PI_F)  a -= TWO_PI_F;
    while (a < -PI_F) a += TWO_PI_F;
    return a;
}
static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

#endif
