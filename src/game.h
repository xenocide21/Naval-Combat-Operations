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

#define MAX_TURRETS   4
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

typedef struct {
    const char *name;
    const char *short_name;
    const char *hull_id;
    const char *turret_letters;   /* one letter per main turret, for the HUD */
    float length, beam;
    float max_knots;
    float turn_radius;
    float hp;
    int nturrets;
    turret_def_t tur[MAX_TURRETS];
    float barrel_len;
    float turret_rate;     /* main turret traverse, radians/s (game time) */
    float shell_speed;     /* main battery muzzle velocity, units/s */
    float main_reload;     /* seconds */
    float main_damage;     /* per shell */
    float sec_speed;       /* secondary battery muzzle velocity */
    float sec_reload;
    int   sec_shells;      /* shells per secondary salvo */
    float super_z0, super_z1, super_h;
    int   funnels;
    float funnel_z[2];
    rgb_t hull, deck, superstructure, turret;
    bool  dazzle;          /* Bismarck's 1941 black and white bands */
} shipclass_t;

typedef struct {
    float rel;        /* current angle relative to its facing, radians */
    float reload;     /* seconds left */
} turret_t;

typedef struct {
    const shipclass_t *c;
    int team;                  /* 0 = Royal Navy, 1 = Kriegsmarine */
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
    int   next_gun;            /* next turret in the firing rotation */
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

extern const shipclass_t CLASS_KGV;
extern const shipclass_t CLASS_BISMARCK;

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
