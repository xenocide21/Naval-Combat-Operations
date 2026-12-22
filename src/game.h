#ifndef NCO_GAME_H
#define NCO_GAME_H

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t upg_t;   /* a ship's upgrades (see class_fit below) */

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

#define MAX_TURRETS   6         /* Fuso and Yamashiro have six */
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
    bool camp;                  /* a campaign battle's map: not offered for quick battles */
} map_t;
extern const map_t *g_map;
extern const int NUM_MAPS;
const map_t *map_get(int i);
int next_quick_map(int i, int dir);
int next_any_map(int i, int dir);     /* every map, the campaign's real seas included (NetCart) */   /* the next map for quick battles, skipping the campaign's */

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

/* Secondary battery: up to two gun types (Bismarck: 15 cm and 10.5 cm). */
#define MAX_SEC_GUNS   2
#define MAX_SEC_DEFS   10         /* mount entries in the table (a pair entry is two mounts) */
#define MAX_SEC_MOUNTS 16         /* mounts on the ship (Yamato, October 1944: 14) */
typedef struct {
    const char *name;             /* e.g. "5-in/38 Mk 12" */
    float caliber_mm, shell_kg;
    float range_km;               /* maximum range */
    float rpm;                    /* sustained rounds per minute per gun */
    /* game values, worked out by ships_init() */
    float speed, reload, damage, pen0, maxr;
    bool aa;                      /* dual-purpose: fires at aircraft too */
} secgun_t;
/* One secondary mount entry, in ship units (z along the hull, +x to port,
 * y above the deck). SEC_PAIR: one mount each side at +x and -x, each firing
 * to its own side. SEC_SIDE: one mount at x, firing to the side x is on.
 * SEC_TRAIN: one mount at x that trains round from `facing`, like a turret. */
enum { SEC_PAIR, SEC_SIDE, SEC_TRAIN };
typedef struct { float z, x, y; float facing; uint8_t gun, barrels, kind; } secmount_def_t;
/* A mount on the ship. arc: +1 fires to port, -1 to starboard, 0 trains. */
typedef struct { float z, x, y, facing; uint8_t gun, barrels; int8_t arc; } secmount_t;

/* Torpedoes (src/torpedo.c). A torpedo type: its speed settings and the
 * range at each, from NavWeaps, and its warhead. Type 93 burned oxygen and
 * left almost no wake. */
#define MAX_TT_SETS   3
#define MAX_TT_MOUNTS 4
typedef struct {
    const char *name;             /* e.g. "Mark 15 Mod 0" */
    float warhead_kg;
    int   nset;
    float kn[MAX_TT_SETS], range_m[MAX_TT_SETS];   /* fastest setting first */
    bool  wakeless;
} torptype_t;
/* A launcher, in ship units (z along the hull, +x to port, y above the deck).
 * x = 0: on the centreline, trains to either beam; otherwise on the beam,
 * firing to its own side. */
typedef struct { float z, x, y; uint8_t tubes; int8_t fixed; } ttmount_t;
/* A submarine's tubes are fixed in the hull: fixed = +1 bow tubes, -1 stern
 * tubes (the torpedo's gyro turns it onto the bearing after launch). */

/* Depth charges (src/sub.c). A type: its charge, how fast it sinks, and
 * the depths its pistol could be set to. */
#define MAX_DC_SETS 4
typedef struct {
    const char *name;             /* e.g. "Mark 6" */
    float charge_kg;
    float sink_mps;               /* metres per second, real */
    int   nset;
    float set_m[MAX_DC_SETS];     /* depth settings, shallowest first, metres */
    float lethal_m;               /* splits a pressure hull within this distance */
} dctype_t;

/* Aircraft (src/air.c): a type's role, speeds and weapon, and a carrier's
 * squadrons. Firepower is in rifle-calibre gun equivalents (a 7.7 mm or
 * .303 = 1, a .50 or 13 mm = 2.5, a 20 mm cannon = 5): a game figure for
 * air combat. */
enum { AC_FIGHTER, AC_DIVE, AC_TORPEDO, NUM_ROLES };
typedef struct {
    const char *name;             /* e.g. "F6F-3 Hellcat" */
    const char *short_name;       /* e.g. "HELLCAT" */
    uint8_t role, crew;
    float cruise_kn, max_kn;
    float bomb_kg;                /* a dive bomber's bomb */
    const torptype_t *torp;       /* a torpedo bomber's torpedo (its first setting is the one dropped) */
    float guns, rear;             /* forward and rear firepower */
} aircraft_t;
#define MAX_SQUADRONS 3
typedef struct { const aircraft_t *ac; uint8_t n; } squadron_t;

/* Submarine depths (src/sub.c), on the D-pad. */
enum { DEPTH_SURFACE, DEPTH_PERISCOPE, DEPTH_DEEP };

/* Light anti-aircraft guns (not yet in action: they need aircraft). */
#define MAX_AA_GROUPS 4
typedef struct { uint16_t guns; uint8_t per_mount; float caliber_mm; const char *name; } aagroup_t;

/* Nations and ship types. The first 20 classes in SHIPS[] are the ones every
 * captain starts with, one of each nation and type, at nation * 5 + type;
 * the classes after them are unlocked in the campaign. Their numbers are
 * kept in saves and sent online, so a class keeps its number for good. */
enum { NAT_US, NAT_UK, NAT_DE, NAT_JP, NUM_NATIONS };
enum { TYPE_BB, TYPE_CR, TYPE_DD, TYPE_CV, TYPE_SS, NUM_TYPES };
#define NUM_BASE_CLASSES (NUM_NATIONS * NUM_TYPES)
enum {
    CL_DEUTSCHLAND = NUM_BASE_CLASSES,   /* Admiral Graf Spee */
    CL_SCHARNHORST,
    CL_HOOD,
    CL_YORK,                             /* Exeter */
    CL_LEANDER,                          /* Ajax, Achilles */
    CL_FIJI,                             /* Jamaica */
    CL_COUNTY,                           /* Norfolk */
    CL_S_CLASS,                          /* Saumarez, Savage, Scorpion, Stord */
    CL_NORTH_CAROLINA,                   /* Washington */
    CL_SOUTH_DAKOTA,
    CL_YORKTOWN,                         /* Yorktown, Enterprise, Hornet */
    CL_CASABLANCA,                       /* Gambier Bay, St. Lo */
    CL_KONGO,                            /* Kirishima, Haruna */
    CL_TAKAO,                            /* Atago, Chokai */
    CL_KAGA,
    CL_SORYU,
    CL_HIRYU,
    CL_REVENGE,                          /* Royal Oak */
    CL_NELSON,                           /* Rodney, Nelson */
    CL_O_CLASS,                          /* Onslow, Obedient, Obdurate, Orwell */
    CL_SOUTHAMPTON,                      /* Sheffield */
    CL_LIBERTY,                          /* a merchantman of convoy JW 51B */
    CL_EDSALL,                           /* Pillsbury, Chatelain, Pope, Flaherty */
    CL_IXC,                              /* U-505 */
    CL_AOBA,                             /* Aoba, Kinugasa */
    CL_FURUTAKA,                         /* Furutaka, Kako */
    CL_NEW_ORLEANS,                      /* Minneapolis, New Orleans, Astoria, Vincennes, Quincy */
    CL_FUSO,                             /* Fuso, Yamashiro */
    CL_TENNESSEE,                        /* Tennessee, California */
    CL_COLORADO,                         /* West Virginia, Maryland */
    NUM_CLASSES
};
#define MAX_CLASSES 64                   /* room in the save */

/* One named ship of a class: hull 0 is the class's own (name, short_name,
 * hull_id); hulls 1.. are her sisters, in shipclass_t.sisters. */
typedef struct {
    const char *name, *short_name, *hull_id;
} hull_t;
#define MAX_HULLS 16
#define SIDE_OF_NATION(n) ((n) >= NAT_DE)          /* 0 = Allies, 1 = Axis */

typedef struct {
    /* ---- identity and real-world figures (see SHIPS.md) ---- */
    const char *name;
    const char *short_name;
    const char *hull_id;          /* hull or pennant number, "" if none */
    const char *guns;             /* main battery, e.g. "9 x 16-in/50" */
    const char *notes;            /* carriers and submarines: what they carry */
    const char *fit;              /* the date and battle the armament is taken from */
    const hull_t *sisters;        /* her sister ships, hulls 1.. (NULL = none) */
    int   nsisters;
    int   nation, type;
    bool  playable;               /* has a model and the systems it needs */
    bool  merchant;               /* a merchantman (a convoy's), not a warship: she runs, never closes */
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
    /* secondary battery, light AA and torpedo tubes, as fitted on `fit` */
    secgun_t sec_gun[MAX_SEC_GUNS];
    int nsec_defs;
    secmount_def_t sec_def[MAX_SEC_DEFS];
    aagroup_t aa[MAX_AA_GROUPS];
    int   tt_tubes, tt_mounts;    /* torpedo tubes, and the launchers they are in */
    float tt_caliber_mm;
    const torptype_t *torp;       /* surface ships' torpedoes, NULL if none */
    ttmount_t tt[MAX_TT_MOUNTS];  /* the launchers, tt_mounts of them */
    int   tt_spare;               /* reload torpedoes carried */
    float tt_reload_min;          /* minutes (real) to reload the launchers, 0 = no reloads */
    /* submarines: submerged speed, diving, depth and battery */
    float sub_knots;              /* submerged maximum */
    float dive_s;                 /* seconds (real) from surfaced to periscope depth */
    float test_depth_m;           /* how deep she goes to evade */
    float batt_kn, batt_h;        /* battery: hours submerged at batt_kn */
    /* anti-submarine: sonar (or hydrophones) and depth charges */
    float sonar_km;               /* 0 = none */
    bool  main_aa;                /* the main battery is dual-purpose (Fletcher's 5-in/38) */
    const dctype_t *dc;           /* NULL = no depth charges */
    /* radar on `fit`: the set searching for ships, and its range against a
     * battleship or cruiser (NULL / 0 = none; see SHIPS.md) */
    const char *radar;
    float radar_km;
    uint8_t dc_load;              /* depth charges carried */
    uint8_t dc_racks, dc_per_rack;   /* stern racks, and charges each rolls in one pattern */
    uint8_t dc_throwers;          /* throwers (K-guns), half each side */
    float dc_throw_m;             /* how far abeam a thrower's charge lands, metres */
    float super_z0, super_z1, super_h;   /* superstructure (a carrier's island) along the hull, and its height */
    /* carriers: flight deck from fd_z0 to fd_z1 along the hull, fd_h above
     * the hull's deck (the hangar); the island to port (+1) or starboard (-1) */
    float fd_z0, fd_z1, fd_h;
    int8_t island_side;
    squadron_t air[MAX_SQUADRONS];     /* her air group on `fit`, by role (fighters, dive bombers, torpedo bombers) */
    int   funnels;
    float funnel_z[3];
    rgb_t hull, deck, superstructure, turret;
    bool  dazzle;                 /* Bismarck's 1941 black and white bands */
    /* ---- game values, worked out from the figures by ships_init() ---- */
    uint8_t idx;                  /* her index in SHIPS[] (and REFIT[]) */
    bool  refit;                  /* this is her refitted fit (REFIT[]), not the one in SHIPS[] */
    float fc;                     /* main battery dispersion factor from her fire control (1 = as at `fit`) */
    float length, beam;           /* units */
    float hp;
    float turret_rate;            /* radians/s, game time */
    float shell_speed;            /* units/s, gives the real maximum range */
    float main_reload;            /* seconds, game time */
    float main_damage;            /* per shell */
    float pen0;                   /* belt penetration at point blank, mm */
    float maxr;                   /* maximum range, units */
    int nsec;                     /* secondary mounts on the ship */
    secmount_t sec[MAX_SEC_MOUNTS];
    float deck_y;                 /* freeboard, units */
    float k;                      /* model detail scale (1 = King George V) */
    /* main battery firing rotation: one entry per gun, turrets taking turns
     * (first gun of each turret, then the second of each, ...) */
    int nguns;
    uint8_t gun_tur[MAX_GUNS], gun_bar[MAX_GUNS];
    /* anti-aircraft fire (air.c): each gun type's reach (units) and the
     * planes it would bring down a second with every gun firing */
    int aa_n;
    float aa_r[MAX_AA_GROUPS + 2], aa_k[MAX_AA_GROUPS + 2];
} shipclass_t;

typedef struct {
    float rel;                    /* current angle relative to its facing, radians */
    float reload[MAX_BARRELS];    /* each gun's reload, seconds left */
} turret_t;

/* Damage (src/damage.c). Hull sections, bow to stern. */
enum { HS_BOW, HS_FORE, HS_MID, HS_AFT, HS_STERN, NUM_SECTIONS };
enum { TUR_OK, TUR_OUT, TUR_WRECKED };    /* a main turret: in action, knocked out (being repaired), wrecked */
typedef struct {
    uint16_t shots, hits;          /* main battery shells fired, and hits */
    uint16_t sec_shots, sec_hits;  /* secondary rounds fired, and hits */
    uint8_t torps, torp_hits;      /* torpedoes launched, and hits */
    uint8_t dcs, dc_hits;          /* depth charges dropped, and ones that did damage */
    uint8_t bombs, bomb_hits;      /* a carrier's: bombs dropped, and hits */
    uint8_t planes_lost, planes_down;   /* her aircraft lost; enemy aircraft her guns and fighters shot down */
    float dealt, taken;            /* damage done to enemies, and taken */
    uint8_t kills;                 /* enemy ships sunk (the last ship to hit her) */
    float dealt_h;                 /* of dealt, to ships commanded by people (credits pay more for it) */
    uint8_t kills_h;               /* of kills, ships commanded by people */
} battle_stats_t;

/* A computer-controlled ship's state (src/ai.c). */
typedef struct {
    float think;               /* seconds to the next navigation check */
    float retarget;            /* seconds to the next choice of target */
    float course;              /* heading chosen by the last navigation check */
    float want_range;          /* engagement range for the current target, units */
    int   side;                /* +1 keeps the target to port, -1 to starboard */
    float sol;                 /* fire-control solution, 0 (none) .. 1 (ranged in) */
    float bias_r, bias_b;      /* the solution's error in range and bearing, -1..1 */
    float jit;                 /* this salvo's own scatter in range, -1..1 */
    int   last_target;
    float t_h, t_kn, own_h;    /* target's course and speed, own course, at the last check */
    float salvo_wait;          /* seconds some guns have been ready while waiting for the rest */
    float weave, weave_t;      /* zigzag: course offset and seconds left on this leg */
    float under_fire;          /* seconds since enemy heavy shells last fell close */
    float stuck, backing;      /* seconds stopped against something, seconds left going astern */
    float sec_t;               /* seconds to the next secondary battery check */
    float aim_t, aim_yaw;      /* seconds to the next firing solution; its bearing (world) */
    float tt_t;                /* seconds to the next torpedo check */
    float evade_t, evade_h;    /* combing a torpedo's track: seconds left, and the heading */
    float deep_t;              /* submarine: seconds left deep, evading */
    float hunt_t;              /* anti-submarine: seconds to the next hunting check */
    int   hunt;                /* the submarine contact being hunted, plus 1 (0 = none) */
    float srch_x, srch_z, srch_t;   /* searching for a submarine: where (her rough position), seconds to the next report */
    uint8_t want_tele;         /* telegraph the captain wants (0 = full ahead) */
    uint8_t dc_try;            /* patterns dropped on this contact (their depth settings alternate) */
    bool  aim_ok;              /* the target is in range */
    /* campaign orders (campaign.c); all zero in any other battle */
    uint8_t ord;               /* AO_*: AO_FIGHT fights as usual */
    int8_t  guard;             /* AO_ESCORT: the ship she screens */
    uint16_t prio;             /* ships to go for first, a bit per ship index */
    float   ord_x, ord_z;      /* AO_GOTO: where she is making for (units) */
} ai_state_t;
/* Campaign orders for a computer ship: fight as usual; make for a place
 * (fighting on the way: guns and torpedoes still fire); lie stopped (at
 * anchor); screen another ship (fight what comes near her, else keep station). */
enum { AO_FIGHT, AO_GOTO, AO_HOLD, AO_ESCORT };

typedef struct {
    const shipclass_t *c;
    const char *name, *sname, *hid;   /* her own name, short name and hull number (her class's, or a sister's) */
    uint8_t hull;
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
    float sec_reload[MAX_SEC_MOUNTS];   /* each secondary mount, seconds left */
    /* torpedoes (torpedo.c) */
    uint8_t tt_n[MAX_TT_MOUNTS];        /* torpedoes in each launcher's tubes */
    float tt_reload_t;                  /* seconds until the empty launchers are reloaded, 0 = not reloading */
    uint8_t tt_spare;                   /* reload torpedoes left */
    uint8_t tt_set;                     /* speed setting chosen (index into torp->kn) */
    bool  r_held, r_used;               /* R: held now; used with Z or the C buttons while held */
    float torp_warn_t;                  /* a torpedo track seen heading for her: seconds it shows */
    float torp_warn_rel;                /* its bearing from the bow */
    float steady_t, steady_h;           /* seconds she has held her course (within 5 degrees), and that course */
    /* submarines (sub.c) */
    float depth;                        /* metres below the surface, 0 = surfaced */
    uint8_t depth_cmd;                  /* DEPTH_SURFACE, DEPTH_PERISCOPE or DEPTH_DEEP */
    bool  holed;                        /* pressure hull holed by gunfire: can't dive */
    float battery;                      /* 0 .. 1 */
    float seen_t;                       /* seconds since the enemy last saw her (periscope or surfaced) */
    /* depth charges */
    uint8_t dc_left, dc_set;            /* charges aboard, depth setting (index into dc->set_m) */
    uint8_t dc_queue;                   /* rack charges still to roll in this pattern */
    float dc_queue_t, dc_reload_t;      /* seconds to the next rack charge; throwers reloading */
    float hp;
    bool sinking;
    float sink_t;
    float wake_x[WAKE_POINTS], wake_z[WAKE_POINTS], wake_age[WAKE_POINTS];
    int wake_head;
    float wake_timer;
    int zoom;                  /* 1..10 */
    bool ai;
    ai_state_t brain;
    /* damage (damage.c) */
    float flash_t;                    /* seconds her gun flashes still give her away at night */
    bool  lit[2];                     /* night: each side can see her (lookouts, radar, flashes, fire) */
    float blind_t;                    /* campaign: seconds her radar sees nothing (land echoes, a fault) */
    float hp_floor;                   /* campaign (OBJ_CAPTURE): damage stops here; 0 elsewhere */
    uint8_t tur_state[MAX_TURRETS];   /* TUR_OK, TUR_OUT, TUR_WRECKED */
    float tur_fix[MAX_TURRETS];       /* seconds until a knocked-out turret is back in action */
    float sect_dmg[NUM_SECTIONS];     /* damage taken in each section */
    float speed_max;                  /* fraction of full speed the engines can still make */
    float fire_t, fire_z;             /* seconds the fire still burns, and where (along the hull, units) */
    float flood_t;                    /* seconds until the flooding is under control */
    float jam_t, jam_rudder;          /* steering gear: seconds jammed, and the rudder it is stuck at */
    int   last_hit_by;                /* the last enemy ship to hit her, or -1 */
    battle_stats_t st;
    /* feedback for the player commanding this ship (HUD) */
    float hitmark_t;                  /* seconds the hit marker still shows */
    uint8_t hitmark;                  /* main battery hit: 1 = through her armour, 2 = not; 3 = secondary hit */
    char  ev_text[36];                /* the latest damage report */
    float ev_t;                       /* seconds it still shows */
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
    /* the full map (tacmap.c): open, zoom 1/2/4, its centre, the cursor */
    bool  map_open;
    uint8_t map_zoom;
    float map_cx, map_cz, cur_x, cur_z;
    /* a carrier's air group (air.c): planes ready, and being refuelled and
     * rearmed (and when they'll be ready), in each squadron; a launch in
     * progress; the flight deck busy (seconds); the map's order choice */
    uint8_t sq_ready[MAX_SQUADRONS], sq_rearm[MAX_SQUADRONS];
    float sq_rearm_t[MAX_SQUADRONS];
    int8_t launch_fl;
    uint8_t launch_left;
    float deck_t;
    uint8_t order;
    /* AA: damage her guns have done toward the next plane down, per enemy flight */
    float aa_t;                         /* seconds to her next AA check */
    /* her crew's training (upgrades): gunnery, loading, damage control,
     * engineering, 0-3 each, as factors (1 = untrained, as every ship was before) */
    upg_t upg;
    float k_disp, k_reload, k_repair, k_engine;
    /* and the dockyard tiers' (1 = none) */
    float k_rf, k_main_reload, k_sec_reload, k_turret, k_speed, k_turn, k_dmg, k_pen, k_taken, k_flood;
} ship_t;

extern shipclass_t SHIPS[NUM_CLASSES];
_Static_assert(NUM_CLASSES <= MAX_CLASSES, "more classes than the save has room for");
/* A class's named ships: 1 + its sisters. */
static inline int class_hulls(int cls) { return 1 + SHIPS[cls].nsisters; }
const char *hull_name(int cls, int hull);
const char *hull_short(int cls, int hull);
const char *hull_id(int cls, int hull);
/* Each class's real later refit, where she had one (has_refit): a copy of
 * SHIPS[] with the refit applied (ships.c; sources in SHIPS.md). */
extern shipclass_t REFIT[NUM_CLASSES];
extern bool has_refit[NUM_CLASSES];
extern const char *const REFIT_TEXT[NUM_CLASSES];   /* what the refit changed, for the menus */

/* Upgrades of one ship, as saved and sent online (24 bits):
 *   bits 0-7   crew training, 2 bits a track (gunnery, loading, damage control, engineering), levels 0-3
 *   bit  8     her real refit (REFIT[]), where she had one
 *   bits 9-16  the dockyard tiers, 2 bits each: 0 = none, else the choice taken (1-3)
 * Crew training and the tiers are game inventions; the refit is history (SHIPS.md). */
enum { CREW_GUN, CREW_LOAD, CREW_DC, CREW_ENG, NUM_CREW };
enum { TIER_PROP, TIER_FIRE, TIER_PROT, TIER_ARM, NUM_TIERS };   /* bought in this order */
#define UPG_REFIT 0x100u
#define UPG_BITS  0xFFFFFFu
static inline int upg_crew(upg_t u, int track) { return (int)((u >> (track * 2)) & 3u); }
static inline upg_t upg_set_crew(upg_t u, int track, int lv) { return (u & ~(3u << (track * 2))) | ((upg_t)(lv & 3) << (track * 2)); }
static inline int upg_tier(upg_t u, int tier) { return (int)((u >> (9 + tier * 2)) & 3u); }
static inline upg_t upg_set_tier(upg_t u, int tier, int ch) { return (u & ~(3u << (9 + tier * 2))) | ((upg_t)(ch & 3) << (9 + tier * 2)); }
/* The dockyard: four tiers, each a choice of two or three fits for the
 * captain's way of fighting. Game inventions, not history (README, SHIPS.md). */
#define MAX_TIER_CHOICES 3
typedef struct {
    const char *name, *text;
} tier_choice_t;
extern const char *const TIER_NAME[NUM_TIERS];
extern const tier_choice_t TIER_CHOICE[NUM_TIERS][MAX_TIER_CHOICES];
extern const uint32_t TIER_COST[NUM_TIERS];
/* A ship's rating, from her refit, crew and dockyard tiers: 100 when stock. */
int upg_rating(int cls, upg_t u);
static inline const shipclass_t *class_fit(int cls, upg_t u) { return ((u & UPG_REFIT) && has_refit[cls]) ? &REFIT[cls] : &SHIPS[cls]; }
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
void ships_trim_models(void);     /* free the models of classes not in the battle */
void draw_ship(const ship_t *s, int lod);   /* 0 full, 1 low, 2 far */
/* Where funnel f's smoke leaves it, in the ship's own frame (x to port,
 * z forward), matching the model. Returns the class's number of funnels. */
int funnel_top(const shipclass_t *c, int f, float *x, float *y, float *z);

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
