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
#include "air.h"

/* ---------------------------------------------------------------------------
 * The ship data table: 4 nations x 5 types, in SHIPS[nation * 5 + type].
 * Real figures (length, displacement, speed, gun range, reload, shell weight,
 * belt armour) are as built or as refitted for the war; SHIPS.md lists them
 * with sources. ships_init() turns them into game values. Turn radii and
 * turret training rates are approximate. Carriers fly their real air groups
 * (air.c).
 * ------------------------------------------------------------------------- */
#define GREY(v)  { v, v + 0.02f, v + 0.04f }
#define TUR(zz, yy, ff, bb, ww, dd) { .z = zz, .y = yy, .facing = ff, .barrels = bb, .w = ww, .d = dd }
#define FWD 0.0f
#define AFT PI_F
/* secondary guns, mounts, AA groups (see secgun_t, secmount_def_t, aagroup_t) */
#define SECGUN(nm, cal, kg, km, r, a) { .name = nm, .caliber_mm = cal, .shell_kg = kg, .range_km = km, .rpm = r, .aa = a }
#define PAIR(zz, xx, yy, g, b)       { .z = zz, .x = xx, .y = yy, .gun = g, .barrels = b, .kind = SEC_PAIR }
#define SIDE(zz, xx, yy, g, b)       { .z = zz, .x = xx, .y = yy, .gun = g, .barrels = b, .kind = SEC_SIDE }
#define TRAIN(zz, xx, yy, ff, g, b)  { .z = zz, .x = xx, .y = yy, .facing = ff, .gun = g, .barrels = b, .kind = SEC_TRAIN }
#define AAG(n, per, cal, nm)         { .guns = n, .per_mount = per, .caliber_mm = cal, .name = nm }
/* the guns, from their real figures: shell, range at 45 degrees (or maximum
 * elevation), sustained rounds per minute per gun, and whether it was a
 * dual-purpose (anti-aircraft) gun: the 15 cm, 15.5 cm and 20 cm were not */
#define G_US_5IN38   SECGUN("5-in/38 Mk 12", 127.0f, 25.0f, 15.9f, 15.0f, true)
#define G_UK_525     SECGUN("5.25-in QF Mk I", 133.0f, 36.3f, 22.0f, 7.5f, true)
#define G_UK_4IN     SECGUN("4-in QF Mk XVI", 102.0f, 15.9f, 18.15f, 15.0f, true)
#define G_UK_45IN    SECGUN("4.5-in QF Mk I", 114.0f, 24.9f, 18.97f, 12.0f, true)
#define G_DE_15CM    SECGUN("15 cm SK C/28", 149.1f, 45.3f, 23.0f, 7.5f, false)
#define G_DE_105     SECGUN("10.5 cm SK C/33", 105.0f, 15.1f, 17.6f, 15.0f, true)
#define G_JP_155     SECGUN("15.5 cm/60 3rd Year Type", 155.0f, 55.87f, 27.4f, 5.0f, false)
#define G_JP_127HA   SECGUN("12.7 cm/40 Type 89", 127.0f, 23.0f, 14.8f, 12.0f, true)
#define G_JP_12CM    SECGUN("12 cm/45 10th Year Type", 120.0f, 20.6f, 16.0f, 11.0f, true)
#define G_JP_20CM    SECGUN("20 cm/50 3rd Year Type No. 1", 200.0f, 110.0f, 22.6f, 4.0f, false)
#define G_UK_4INV    SECGUN("4-in QF Mk V", 102.0f, 14.06f, 14.9f, 12.0f, true)
#define G_JP_15CM41  SECGUN("15 cm/50 41st Year Type", 152.0f, 45.36f, 18.0f, 6.0f, false)
#define G_UK_6IN12   SECGUN("6-in/45 BL Mk XII", 152.0f, 45.4f, 12.6f, 5.0f, false)
#define G_UK_6IN22   SECGUN("6-in/50 BL Mk XXII", 152.0f, 50.8f, 23.6f, 5.0f, false)
#define G_UK_47AA    SECGUN("4.7-in/43 QF Mk VIII", 120.0f, 22.7f, 14.9f, 10.0f, true)
#define G_US_5IN25   SECGUN("5-in/25 Mk 10", 127.0f, 24.5f, 13.3f, 15.0f, true)

/* Torpedoes, from NavWeaps (speed settings, fastest first, with their ranges;
 * warhead). See SHIPS.md. */
#define TT(zz, xx, yy, n)  { .z = zz, .x = xx, .y = yy, .tubes = n }
static const torptype_t T_US_MK15 = { "Mark 15 Mod 0", 224.0f, 3, { 45.0f, 33.5f, 26.5f }, { 5500.0f, 9150.0f, 13700.0f }, false };
static const torptype_t T_UK_MK9 = { "Mark IX", 340.0f, 2, { 36.0f, 30.0f }, { 9600.0f, 12350.0f }, false };
/* Mark VII (Exeter, Ajax, Jamaica, Sheffield): no figures could be read, so
 * an estimate, two grades below the Mark IX: 4 knots slower at each
 * setting, a fifth less range and a fifth less warhead */
static const torptype_t T_UK_MK7 = { "Mark VII (est.)", 272.0f, 2, { 32.0f, 26.0f }, { 7680.0f, 9880.0f }, false };
/* Nelson class's 24.5-in Mark I (NavWeaps, unverified here: see SHIPS.md) */
static const torptype_t T_UK_245 = { "24.5-in Mark I", 337.0f, 2, { 35.0f, 30.0f }, { 13700.0f, 18300.0f }, false };
static const torptype_t T_UK_MK9SS = { "Mark IX**", 327.0f, 2, { 41.0f, 35.0f }, { 10050.0f, 13700.0f }, false };
/* G7a: the 44-knot setting overloaded the engine and was not used early in the war */
static const torptype_t T_DE_G7A = { "G7a (T1)", 280.0f, 2, { 40.0f, 30.0f }, { 8000.0f, 14000.0f }, false };
static const torptype_t T_JP_T93 = { "Type 93 Mod 1", 490.0f, 3, { 49.0f, 41.0f, 37.0f }, { 20000.0f, 32000.0f, 40000.0f }, true };
/* submarine torpedoes: the G7e ran on batteries and the Type 95 on oxygen,
 * so neither left a wake to speak of */
static const torptype_t T_US_MK14 = { "Mark 14 Mod 0", 230.0f, 2, { 46.0f, 31.0f }, { 4100.0f, 8200.0f }, false };
static const torptype_t T_UK_MK8SS = { "Mark VIII**", 327.0f, 2, { 45.5f, 41.0f }, { 4570.0f, 6400.0f }, false };
static const torptype_t T_DE_G7E = { "G7e (T2)", 280.0f, 1, { 30.0f }, { 5000.0f }, true };
static const torptype_t T_JP_T95 = { "Type 95 Mod 2", 550.0f, 2, { 50.0f, 46.0f }, { 5500.0f, 7500.0f }, true };
#define BOWTT(zz, n)   { .z = zz, .tubes = n, .fixed = 1 }
#define STERNTT(zz, n) { .z = zz, .tubes = n, .fixed = -1 }

/* Depth charges, from NavWeaps: charge, sink rate, depth settings (metres),
 * and the distance at which one splits a pressure hull. Mark VII: 6 m
 * (Wikipedia); WBD: 8 m (NavWeaps); the Mark 6, much the same charge as the
 * Mark VII, is given the same; the Type 95's smaller charge 5 m (a game
 * figure). See SHIPS.md. */
static const dctype_t DC_US_MK6 = { "Mark 6", 136.0f, 2.4f, 4, { 15.0f, 30.0f, 60.0f, 91.0f }, 6.0f };
static const dctype_t DC_UK_MK7 = { "Mark VII", 132.0f, 3.0f, 4, { 15.0f, 30.0f, 60.0f, 91.0f }, 6.0f };
static const dctype_t DC_DE_WBD = { "WBD", 125.0f, 3.5f, 4, { 20.0f, 40.0f, 80.0f, 120.0f }, 8.0f };
static const dctype_t DC_JP_T95 = { "Type 95", 100.0f, 1.9f, 2, { 30.0f, 60.0f }, 5.0f };
#define SONAR_KM 2.3f     /* US WWII sonar's typical greatest range (2,500 yards); used for all */

/* Aircraft, from Wikipedia (see SHIPS.md): role, crew, cruise and top speed
 * (knots), bomb or torpedo, firepower forward and aft (rifle-calibre gun
 * equivalents). Speeds marked "game" weren't found and are game figures.
 * Aerial torpedoes: Mark 13 (33.5 kn, 6,300 yd, 400 lb Torpex), Mark XII
 * (40 kn for 1,500 yd or 37 kn for 3,500 yd, 388 lb TNT), Type 91 (42 kn,
 * 2,000 m, 235 kg). */
static const torptype_t T_US_MK13 = { "Mark 13", 181.0f, 1, { 33.5f }, { 5760.0f }, false };
static const torptype_t T_UK_MK12 = { "Mark XII", 176.0f, 2, { 40.0f, 37.0f }, { 1372.0f, 3200.0f }, false };
static const torptype_t T_JP_T91 = { "Type 91", 235.0f, 1, { 42.0f }, { 2000.0f }, false };
static const aircraft_t AC_F6F    = { "F6F Hellcat", "HELLCAT", AC_FIGHTER, 1, 205.0f, 340.0f, 0.0f, NULL, 15.0f, 0.0f };      /* cruise: game */
static const aircraft_t AC_SB2C   = { "SB2C Helldiver", "HELLDIVER", AC_DIVE, 2, 137.0f, 256.0f, 454.0f, NULL, 10.0f, 2.0f };
static const aircraft_t AC_TBF    = { "TBF Avenger", "AVENGER", AC_TORPEDO, 3, 187.0f, 242.0f, 0.0f, &T_US_MK13, 6.0f, 3.5f };
static const aircraft_t AC_FULMAR = { "Fairey Fulmar", "FULMAR", AC_FIGHTER, 2, 204.0f, 236.0f, 0.0f, NULL, 8.0f, 0.0f };
static const aircraft_t AC_SWORD  = { "Fairey Swordfish", "SWORDFISH", AC_TORPEDO, 3, 93.0f, 124.0f, 0.0f, &T_UK_MK12, 1.0f, 1.0f }; /* cruise: game */
static const aircraft_t AC_BF109T = { "Bf 109T", "BF 109T", AC_FIGHTER, 1, 180.0f, 300.0f, 0.0f, NULL, 12.0f, 0.0f };         /* speeds: game */
static const aircraft_t AC_JU87C  = { "Ju 87C", "JU 87C", AC_DIVE, 2, 150.0f, 210.0f, 500.0f, NULL, 2.0f, 1.0f };            /* speeds: game */
static const aircraft_t AC_ZERO   = { "A6M2 Zero", "ZERO", AC_FIGHTER, 1, 180.0f, 288.0f, 0.0f, NULL, 12.0f, 0.0f };
static const aircraft_t AC_D3A    = { "D3A1 Val", "VAL", AC_DIVE, 2, 160.0f, 235.0f, 250.0f, NULL, 2.0f, 1.0f };
static const aircraft_t AC_B5N    = { "B5N2 Kate", "KATE", AC_TORPEDO, 3, 140.0f, 204.0f, 0.0f, &T_JP_T91, 0.0f, 1.0f };
/* Midway and Samar: speeds from each aircraft's article (mph to knots); the
 * F4F's cruise is a game figure. Guns: F4F-4 six .50s, FM-2 four; SBD two
 * .50s forward, .30s aft; TBD one forward gun and one aft. */
static const aircraft_t AC_F4F    = { "F4F-4 Wildcat", "WILDCAT", AC_FIGHTER, 1, 135.0f, 288.0f, 0.0f, NULL, 15.0f, 0.0f };
static const aircraft_t AC_FM2    = { "FM-2 Wildcat", "WILDCAT", AC_FIGHTER, 1, 140.0f, 288.0f, 0.0f, NULL, 10.0f, 0.0f };
static const aircraft_t AC_SBD    = { "SBD-3 Dauntless", "DAUNTLESS", AC_DIVE, 2, 161.0f, 222.0f, 454.0f, NULL, 5.0f, 2.0f };
static const aircraft_t AC_TBD    = { "TBD-1 Devastator", "DEVASTATOR", AC_TORPEDO, 3, 111.0f, 179.0f, 0.0f, &T_US_MK13, 1.0f, 1.0f };

const char *const NATION_NAME[NUM_NATIONS] = { "UNITED STATES", "UNITED KINGDOM", "GERMANY", "JAPAN" };
const char *const TYPE_NAME[NUM_TYPES] = { "BATTLESHIP", "CRUISER", "DESTROYER", "CARRIER", "SUBMARINE" };

/* US Navy: Measure 21 navy blue / haze grey */
#define US_HULL  { 0.38f, 0.43f, 0.50f }
#define US_DECK  { 0.33f, 0.36f, 0.42f }
#define US_SUP   { 0.52f, 0.56f, 0.61f }
#define US_TUR   { 0.45f, 0.49f, 0.55f }
/* Royal Navy: light Admiralty grey */
#define UK_HULL  GREY(0.60f)
#define UK_DECK  { 0.52f, 0.48f, 0.40f }
#define UK_SUP   GREY(0.68f)
#define UK_TUR   GREY(0.58f)
/* Kriegsmarine: dark and light grey */
#define DE_HULL  GREY(0.45f)
#define DE_DECK  { 0.50f, 0.46f, 0.38f }
#define DE_SUP   GREY(0.55f)
#define DE_TUR   GREY(0.48f)
/* Imperial Japanese Navy: Kure grey, wooden decks */
#define JP_HULL  { 0.48f, 0.50f, 0.51f }
#define JP_DECK  { 0.60f, 0.53f, 0.40f }
#define JP_SUP   { 0.55f, 0.57f, 0.58f }
#define JP_TUR   { 0.50f, 0.52f, 0.53f }

shipclass_t SHIPS[NUM_CLASSES] = {
    /* ======================== United States ======================== */
    [NAT_US * 5 + TYPE_BB] = {
        .name = "USS IOWA", .short_name = "IOWA", .radar = "SG", .radar_km = 28.0f, .hull_id = "BB-61", .guns = "9 x 16-in/50 Mark 7",
        .nation = NAT_US, .type = TYPE_BB, .playable = true,
        .length_m = 270.4f, .beam_m = 33.0f, .disp_t = 57540.0f, .max_knots = 33.0f,
        .range_km = 38.7f, .reload_s = 30.0f, .shell_kg = 1225.0f, .caliber_mm = 406.0f, .belt_mm = 307.0f, .traverse_dps = 4.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(8.2f, 0.0f, FWD, 3, 2.6f, 2.8f), TUR(5.6f, 1.0f, FWD, 3, 2.6f, 2.8f), TUR(-7.6f, 0.0f, AFT, 3, 2.6f, 2.8f) },
        .barrel_len = 3.6f, .turn_radius = 70.0f,
        .super_z0 = -3.4f, .super_z1 = 3.6f, .super_h = 4.4f, .funnels = 2, .funnel_z = { 0.8f, -1.6f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Battle of Leyte Gulf, October 1944",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 5,
        .sec_def = { PAIR(3.0f, 0.95f, 1.47f, 0, 2), PAIR(1.6f, 0.95f, 1.47f, 0, 2), PAIR(0.1f, 0.95f, 1.47f, 0, 2),
                     PAIR(-1.4f, 0.95f, 1.47f, 0, 2), PAIR(-2.9f, 0.95f, 1.47f, 0, 2) },
        .aa = { AAG(76, 4, 40.0f, "40 mm Bofors"), AAG(52, 1, 20.0f, "20 mm Oerlikon") },
    },
    [NAT_US * 5 + TYPE_CR] = {
        .name = "USS BALTIMORE", .short_name = "BALTIMORE", .radar = "SG", .radar_km = 28.0f, .hull_id = "CA-68", .guns = "9 x 8-in/55 Mark 12",
        .nation = NAT_US, .type = TYPE_CR, .playable = true,
        .length_m = 205.3f, .beam_m = 21.6f, .disp_t = 17030.0f, .max_knots = 33.0f,
        .range_km = 27.5f, .reload_s = 17.0f, .shell_kg = 152.0f, .caliber_mm = 203.0f, .belt_mm = 152.0f, .traverse_dps = 5.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(5.8f, 0.0f, FWD, 3, 1.7f, 1.9f), TUR(4.0f, 0.7f, FWD, 3, 1.7f, 1.9f), TUR(-5.6f, 0.0f, AFT, 3, 1.7f, 1.9f) },
        .barrel_len = 2.2f, .turn_radius = 50.0f,
        .super_z0 = -2.6f, .super_z1 = 2.6f, .super_h = 3.4f, .funnels = 2, .funnel_z = { 0.8f, -1.2f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "1944",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 4,
        .sec_def = { TRAIN(2.8f, 0.0f, 0.97f, FWD, 0, 2), PAIR(1.4f, 0.6f, 0.97f, 0, 2), PAIR(-1.2f, 0.6f, 0.97f, 0, 2),
                     TRAIN(-2.9f, 0.0f, 0.97f, AFT, 0, 2) },
        .aa = { AAG(48, 4, 40.0f, "40 mm Bofors"), AAG(24, 1, 20.0f, "20 mm Oerlikon") },
    },
    [NAT_US * 5 + TYPE_DD] = {
        .name = "USS FLETCHER", .short_name = "FLETCHER", .radar = "SG", .radar_km = 28.0f, .hull_id = "DD-445", .guns = "5 x 5-in/38 Mark 12",
        .nation = NAT_US, .type = TYPE_DD, .playable = true, .main_aa = true,
        .length_m = 114.8f, .beam_m = 12.0f, .disp_t = 2924.0f, .max_knots = 36.5f,
        .range_km = 15.9f, .reload_s = 4.0f, .shell_kg = 25.0f, .caliber_mm = 127.0f, .belt_mm = 10.0f, .traverse_dps = 25.0f,
        .turret_letters = "12345", .nturrets = 5,
        .tur = { TUR(3.7f, 0.0f, FWD, 1, 0.6f, 0.8f), TUR(2.8f, 0.4f, FWD, 1, 0.6f, 0.8f), TUR(-1.8f, 0.5f, AFT, 1, 0.6f, 0.8f),
                 TUR(-3.0f, 0.3f, AFT, 1, 0.6f, 0.8f), TUR(-4.2f, 0.0f, AFT, 1, 0.6f, 0.8f) },
        .barrel_len = 1.0f, .turn_radius = 40.0f,
        .super_z0 = -0.6f, .super_z1 = 2.2f, .super_h = 2.2f, .funnels = 2, .funnel_z = { 1.0f, -0.2f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Naval Battle of Guadalcanal, 13 November 1942",
        .aa = { AAG(2, 2, 40.0f, "40 mm Bofors"), AAG(6, 1, 20.0f, "20 mm Oerlikon") },
        .tt_tubes = 10, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_US_MK15, .tt = { TT(0.4f, 0.0f, 0.53f, 5), TT(-1.05f, 0.0f, 0.0f, 5) },
        .sonar_km = SONAR_KM, .dc = &DC_US_MK6, .dc_load = 28, .dc_racks = 2, .dc_per_rack = 2,
        .dc_throwers = 6, .dc_throw_m = 100.0f,
    },
    [NAT_US * 5 + TYPE_CV] = {
        .name = "USS ESSEX", .short_name = "ESSEX", .radar = "SG", .radar_km = 28.0f, .hull_id = "CV-9", .guns = "12 x 5-in/38",
        .notes = "36 F6F Hellcat, 36 SB2C Helldiver, 18 TBF Avenger (the class's design air group)",
        .nation = NAT_US, .type = TYPE_CV, .playable = true,
        .turn_radius = 60.0f, .super_z0 = 1.0f, .super_z1 = 4.0f, .super_h = 2.6f, .funnels = 1, .funnel_z = { 2.0f },
        .fd_z0 = -12.6f, .fd_z1 = 12.4f, .fd_h = 0.75f, .island_side = -1,
        .air = { { &AC_F6F, 36 }, { &AC_SB2C, 36 }, { &AC_TBF, 18 } },
        .length_m = 267.0f, .beam_m = 28.3f, .disp_t = 36380.0f, .max_knots = 33.0f,
        .range_km = 15.9f, .reload_s = 4.0f, .shell_kg = 25.0f, .caliber_mm = 127.0f, .belt_mm = 102.0f,
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Battle of the Philippine Sea, June 1944",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 8,
        .sec_def = { TRAIN(3.4f, -1.0f, 1.2f, FWD, 0, 2), TRAIN(2.6f, -1.0f, 1.6f, FWD, 0, 2),
                     TRAIN(-1.4f, -1.0f, 1.6f, AFT, 0, 2), TRAIN(-2.2f, -1.0f, 1.2f, AFT, 0, 2),
                     SIDE(9.0f, 1.5f, 0.8f, 0, 1), SIDE(8.4f, 1.5f, 0.8f, 0, 1),
                     SIDE(-9.0f, 1.5f, 0.8f, 0, 1), SIDE(-9.6f, 1.5f, 0.8f, 0, 1) },
        .aa = { AAG(32, 4, 40.0f, "40 mm Bofors"), AAG(46, 1, 20.0f, "20 mm Oerlikon") },
    },
    [NAT_US * 5 + TYPE_SS] = {
        .name = "USS GATO", .short_name = "GATO", .radar = "SJ", .radar_km = 20.0f, .hull_id = "SS-212", .guns = "1 x 3-in/50 deck gun",
        .notes = "10 x 21-in tubes (6 bow, 4 stern), 24 Mark 14 torpedoes; 21 kn surfaced, 9 submerged; 90 m test depth",
        .nation = NAT_US, .type = TYPE_SS, .playable = true,
        .length_m = 95.0f, .beam_m = 8.3f, .disp_t = 2463.0f, .max_knots = 21.0f,
        .range_km = 13.0f, .reload_s = 4.0f, .shell_kg = 6.0f, .caliber_mm = 76.0f, .belt_mm = 0.0f, .traverse_dps = 20.0f,
        .turret_letters = "G", .nturrets = 1,
        .tur = { TUR(-1.35f, 0.0f, FWD, 1, 0.24f, 0.3f) },
        .barrel_len = 0.45f, .turn_radius = 25.0f,
        .super_z0 = 0.1f, .super_z1 = 1.5f, .super_h = 0.6f,
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "War patrols, 1942-43",
        .aa = { AAG(1, 1, 20.0f, "20 mm Oerlikon") },
        .tt_tubes = 10, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_US_MK14, .tt = { BOWTT(4.4f, 6), STERNTT(-4.4f, 4) }, .tt_spare = 14, .tt_reload_min = 10.0f,
        .sub_knots = 9.0f, .dive_s = 45.0f, .test_depth_m = 90.0f, .batt_kn = 2.0f, .batt_h = 48.0f,
    },

    /* ======================== United Kingdom ======================== */
    [NAT_UK * 5 + TYPE_BB] = {
        .name = "HMS KING GEORGE V", .short_name = "KGV", .radar = "TYPE 284", .radar_km = 20.0f, .hull_id = "41", .guns = "10 x 14-in/45 Mark VII",
        .nation = NAT_UK, .type = TYPE_BB, .playable = true,
        .length_m = 227.1f, .beam_m = 31.4f, .disp_t = 42245.0f, .max_knots = 28.0f,
        .range_km = 35.3f, .reload_s = 30.0f, .shell_kg = 721.0f, .caliber_mm = 356.0f, .belt_mm = 374.0f, .traverse_dps = 2.0f,
        .turret_letters = "ABY", .nturrets = 3,
        .tur = { TUR(6.0f, 0.0f, FWD, 4, 2.0f, 2.3f), TUR(3.4f, 0.8f, FWD, 2, 1.6f, 1.9f), TUR(-7.0f, 0.0f, AFT, 4, 2.0f, 2.3f) },
        .barrel_len = 3.2f, .turn_radius = 55.0f,
        .super_z0 = -3.0f, .super_z1 = 2.2f, .super_h = 3.4f, .funnels = 2, .funnel_z = { 0.4f, -1.8f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Sinking of Bismarck, 27 May 1941",
        .sec_gun = { G_UK_525 }, .nsec_defs = 4,
        .sec_def = { PAIR(2.8f, 1.15f, 0.0f, 0, 2), PAIR(1.9f, 0.95f, 1.4f, 0, 2),
                     PAIR(-2.6f, 0.95f, 1.4f, 0, 2), PAIR(-3.6f, 1.15f, 0.0f, 0, 2) },
        .aa = { AAG(32, 8, 40.0f, "2-pdr pom-pom"), AAG(80, 20, 178.0f, "UP 7-in rocket") },
    },
    [NAT_UK * 5 + TYPE_CR] = {
        .name = "HMS BELFAST", .short_name = "BELFAST", .radar = "TYPE 273", .radar_km = 41.6f, .hull_id = "C35", .guns = "12 x 6-in/50 Mark XXIII",
        .nation = NAT_UK, .type = TYPE_CR, .playable = true,
        .length_m = 187.0f, .beam_m = 19.3f, .disp_t = 11550.0f, .max_knots = 32.0f,
        .range_km = 23.3f, .reload_s = 8.0f, .shell_kg = 51.0f, .caliber_mm = 152.0f, .belt_mm = 114.0f, .traverse_dps = 10.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(5.6f, 0.0f, FWD, 3, 1.4f, 1.6f), TUR(4.1f, 0.6f, FWD, 3, 1.4f, 1.6f), TUR(-4.2f, 0.6f, AFT, 3, 1.4f, 1.6f),
                 TUR(-5.7f, 0.0f, AFT, 3, 1.4f, 1.6f) },
        .barrel_len = 1.7f, .turn_radius = 45.0f,
        .super_z0 = -2.6f, .super_z1 = 2.6f, .super_h = 3.0f, .funnels = 2, .funnel_z = { 1.0f, -1.4f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the North Cape, 26 December 1943",
        .sec_gun = { G_UK_4IN }, .nsec_defs = 3,
        .sec_def = { PAIR(0.3f, 0.5f, 0.86f, 0, 2), PAIR(-0.4f, 0.5f, 0.86f, 0, 2), PAIR(-2.1f, 0.5f, 0.86f, 0, 2) },
        .aa = { AAG(16, 8, 40.0f, "2-pdr pom-pom"), AAG(10, 2, 20.0f, "20 mm Oerlikon twin"), AAG(8, 1, 20.0f, "20 mm Oerlikon") },
        .tt_tubes = 6, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK9SS, .tt = { TT(-1.4f, 0.82f, 0.0f, 3), TT(-1.4f, -0.82f, 0.0f, 3) },
        .sonar_km = SONAR_KM, .dc = &DC_UK_MK7, .dc_load = 15, .dc_racks = 1, .dc_per_rack = 3,
    },
    [NAT_UK * 5 + TYPE_DD] = {
        .name = "HMS TARTAR", .short_name = "TARTAR", .hull_id = "F43", .guns = "6 x 4.7-in/45 QF Mark XII",
        .nation = NAT_UK, .type = TYPE_DD, .playable = true,
        .length_m = 115.1f, .beam_m = 11.1f, .disp_t = 2520.0f, .max_knots = 36.0f,
        .range_km = 15.5f, .reload_s = 5.0f, .shell_kg = 23.0f, .caliber_mm = 120.0f, .belt_mm = 10.0f, .traverse_dps = 20.0f,
        .turret_letters = "ABY", .nturrets = 3,
        .tur = { TUR(3.8f, 0.0f, FWD, 2, 0.8f, 0.9f), TUR(2.8f, 0.4f, FWD, 2, 0.8f, 0.9f), TUR(-3.8f, 0.0f, AFT, 2, 0.8f, 0.9f) },
        .barrel_len = 0.9f, .turn_radius = 40.0f,
        .super_z0 = -0.8f, .super_z1 = 2.2f, .super_h = 2.2f, .funnels = 2, .funnel_z = { 0.9f, -0.3f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Pursuit of Bismarck, May 1941",
        .sec_gun = { G_UK_4IN }, .nsec_defs = 1,
        .sec_def = { TRAIN(-2.6f, 0.0f, 0.4f, AFT, 0, 2) },
        .aa = { AAG(4, 4, 40.0f, "2-pdr pom-pom"), AAG(8, 4, 12.7f, "0.5-in Vickers MG") },
        .tt_tubes = 4, .tt_mounts = 1, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK9, .tt = { TT(-1.5f, 0.0f, 0.0f, 4) },
        .sonar_km = SONAR_KM, .dc = &DC_UK_MK7, .dc_load = 20, .dc_racks = 1, .dc_per_rack = 3,
        .dc_throwers = 2, .dc_throw_m = 61.0f,
    },
    [NAT_UK * 5 + TYPE_CV] = {
        .name = "HMS ARK ROYAL", .short_name = "ARK ROYAL", .hull_id = "91", .guns = "16 x 4.5-in",
        .notes = "36 Swordfish torpedo bombers, 18 Fulmar fighters (1941)",
        .nation = NAT_UK, .type = TYPE_CV, .playable = true,
        .turn_radius = 55.0f, .super_z0 = 0.5f, .super_z1 = 3.5f, .super_h = 2.4f, .funnels = 1, .funnel_z = { 1.6f },
        .fd_z0 = -12.0f, .fd_z1 = 11.6f, .fd_h = 0.85f, .island_side = -1,
        .air = { { &AC_FULMAR, 18 }, { NULL, 0 }, { &AC_SWORD, 36 } },
        .length_m = 243.8f, .beam_m = 28.9f, .disp_t = 27720.0f, .max_knots = 31.0f,
        .range_km = 19.0f, .reload_s = 5.0f, .shell_kg = 25.0f, .caliber_mm = 114.0f, .belt_mm = 114.0f,
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Pursuit of Bismarck, May 1941",
        .sec_gun = { G_UK_45IN }, .nsec_defs = 4,
        .sec_def = { PAIR(8.0f, 1.45f, 0.4f, 0, 2), PAIR(7.0f, 1.45f, 0.4f, 0, 2),
                     PAIR(-7.0f, 1.45f, 0.4f, 0, 2), PAIR(-8.0f, 1.45f, 0.4f, 0, 2) },
        .aa = { AAG(48, 8, 40.0f, "2-pdr pom-pom"), AAG(32, 4, 12.7f, "0.5-in Vickers MG") },
    },
    [NAT_UK * 5 + TYPE_SS] = {
        .name = "HMS UPHOLDER", .short_name = "UPHOLDER", .hull_id = "P37", .guns = "1 x 12-pdr deck gun",
        .notes = "6 x 21-in bow tubes (4 internal, 2 external), 10 Mark VIII** torpedoes; 11.25 kn surfaced, 10 submerged",
        .nation = NAT_UK, .type = TYPE_SS, .playable = true,
        .length_m = 58.2f, .beam_m = 4.9f, .disp_t = 740.0f, .max_knots = 11.25f,
        .range_km = 10.0f, .reload_s = 4.0f, .shell_kg = 5.7f, .caliber_mm = 76.0f, .belt_mm = 0.0f, .traverse_dps = 20.0f,
        .turret_letters = "G", .nturrets = 1,
        .tur = { TUR(1.2f, 0.0f, FWD, 1, 0.2f, 0.25f) },
        .barrel_len = 0.35f, .turn_radius = 18.0f,
        .super_z0 = 0.0f, .super_z1 = 0.8f, .super_h = 0.45f,
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Malta, 1941",
        .tt_tubes = 6, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        /* the four internal tubes take the four reloads; the external pair can't be reloaded at sea */
        .torp = &T_UK_MK8SS, .tt = { BOWTT(2.7f, 4), BOWTT(2.5f, 2) }, .tt_spare = 4, .tt_reload_min = 10.0f,
        .sub_knots = 10.0f, .dive_s = 30.0f, .test_depth_m = 61.0f, .batt_kn = 4.0f, .batt_h = 20.0f,
    },

    /* ======================== Germany ======================== */
    [NAT_DE * 5 + TYPE_BB] = {
        .name = "BISMARCK", .short_name = "BISMARCK", .radar = "FUMO 23", .radar_km = 19.0f, .hull_id = "", .guns = "8 x 38 cm SK C/34",
        .nation = NAT_DE, .type = TYPE_BB, .playable = true,
        .length_m = 251.0f, .beam_m = 36.0f, .disp_t = 50300.0f, .max_knots = 30.0f,
        .range_km = 36.5f, .reload_s = 26.0f, .shell_kg = 800.0f, .caliber_mm = 380.0f, .belt_mm = 320.0f, .traverse_dps = 5.4f,
        .turret_letters = "ABCD", .nturrets = 4,
        .tur = { TUR(8.0f, 0.0f, FWD, 2, 1.9f, 2.2f), TUR(5.4f, 0.8f, FWD, 2, 1.9f, 2.2f), TUR(-5.6f, 0.8f, AFT, 2, 1.9f, 2.2f),
                 TUR(-8.2f, 0.0f, AFT, 2, 1.9f, 2.2f) },
        .barrel_len = 3.4f, .turn_radius = 60.0f,
        .super_z0 = -3.8f, .super_z1 = 3.0f, .super_h = 3.6f, .funnels = 1, .funnel_z = { -0.4f, 0.0f },
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "Battle of the Denmark Strait, 24 May 1941",
        .sec_gun = { G_DE_15CM, G_DE_105 }, .nsec_defs = 7,
        .sec_def = { PAIR(3.6f, 1.45f, 0.0f, 0, 2), PAIR(0.3f, 1.45f, 0.0f, 0, 2), PAIR(-3.3f, 1.45f, 0.0f, 0, 2),
                     PAIR(2.0f, 1.0f, 1.6f, 1, 2), PAIR(0.6f, 1.0f, 1.6f, 1, 2), PAIR(-1.2f, 1.0f, 1.6f, 1, 2),
                     PAIR(-2.6f, 1.0f, 1.6f, 1, 2) },
        .aa = { AAG(16, 2, 37.0f, "3.7 cm SK C/30"), AAG(12, 1, 20.0f, "2 cm C/30"), AAG(8, 4, 20.0f, "2 cm Flakvierling") },
        .dazzle = true,
    },
    [NAT_DE * 5 + TYPE_CR] = {
        .name = "PRINZ EUGEN", .short_name = "P.EUGEN", .radar = "FUMO", .radar_km = 19.0f, .hull_id = "", .guns = "8 x 20.3 cm SK C/34",
        .nation = NAT_DE, .type = TYPE_CR, .playable = true,
        .length_m = 212.5f, .beam_m = 21.7f, .disp_t = 18750.0f, .max_knots = 32.0f,
        .range_km = 33.5f, .reload_s = 13.0f, .shell_kg = 122.0f, .caliber_mm = 203.0f, .belt_mm = 80.0f, .traverse_dps = 8.0f,
        .turret_letters = "ABCD", .nturrets = 4,
        .tur = { TUR(6.2f, 0.0f, FWD, 2, 1.5f, 1.7f), TUR(4.6f, 0.6f, FWD, 2, 1.5f, 1.7f), TUR(-4.6f, 0.6f, AFT, 2, 1.5f, 1.7f),
                 TUR(-6.2f, 0.0f, AFT, 2, 1.5f, 1.7f) },
        .barrel_len = 2.2f, .turn_radius = 50.0f,
        .super_z0 = -2.2f, .super_z1 = 2.8f, .super_h = 3.6f, .funnels = 1, .funnel_z = { -0.4f, 0.0f },
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "Battle of the Denmark Strait, 24 May 1941",
        .sec_gun = { G_DE_105 }, .nsec_defs = 3,
        .sec_def = { PAIR(1.1f, 0.6f, 0.97f, 0, 2), PAIR(-0.4f, 0.6f, 0.97f, 0, 2), PAIR(-1.6f, 0.6f, 0.97f, 0, 2) },
        .aa = { AAG(12, 2, 37.0f, "3.7 cm SK C/30"), AAG(8, 1, 20.0f, "2 cm C/30") },
        .tt_tubes = 12, .tt_mounts = 4, .tt_caliber_mm = 533.0f,
        .torp = &T_DE_G7A, .tt = { TT(-1.0f, 0.92f, 0.0f, 3), TT(-1.0f, -0.92f, 0.0f, 3), TT(-2.6f, 0.92f, 0.0f, 3), TT(-2.6f, -0.92f, 0.0f, 3) },
    },
    [NAT_DE * 5 + TYPE_DD] = {
        .name = "Z1 LEBERECHT MAASS", .short_name = "Z1 MAASS", .hull_id = "", .guns = "5 x 12.7 cm SK C/34",
        .nation = NAT_DE, .type = TYPE_DD, .playable = true,
        .length_m = 119.0f, .beam_m = 11.3f, .disp_t = 3156.0f, .max_knots = 38.0f,
        .range_km = 17.4f, .reload_s = 6.0f, .shell_kg = 28.0f, .caliber_mm = 127.0f, .belt_mm = 10.0f, .traverse_dps = 20.0f,
        .turret_letters = "12345", .nturrets = 5,
        .tur = { TUR(4.0f, 0.0f, FWD, 1, 0.6f, 0.8f), TUR(3.1f, 0.4f, FWD, 1, 0.6f, 0.8f), TUR(-2.4f, 0.5f, AFT, 1, 0.6f, 0.8f),
                 TUR(-3.4f, 0.3f, AFT, 1, 0.6f, 0.8f), TUR(-4.4f, 0.0f, AFT, 1, 0.6f, 0.8f) },
        .barrel_len = 1.0f, .turn_radius = 42.0f,
        .super_z0 = -1.2f, .super_z1 = 2.4f, .super_h = 2.2f, .funnels = 2, .funnel_z = { 0.8f, -0.6f },
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "Operation Wikinger, February 1940",
        .aa = { AAG(4, 2, 37.0f, "3.7 cm SK C/30"), AAG(6, 1, 20.0f, "2 cm C/30") },
        .tt_tubes = 8, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_DE_G7A, .tt = { TT(0.1f, 0.0f, 0.5f, 4), TT(-1.55f, 0.0f, 0.0f, 4) },
        .sonar_km = SONAR_KM, .dc = &DC_DE_WBD, .dc_load = 32, .dc_racks = 6, .dc_per_rack = 1,
        .dc_throwers = 4, .dc_throw_m = 60.0f,
        .tt_spare = 4, .tt_reload_min = 18.0f,        /* a pair of reloads per mount */
    },
    [NAT_DE * 5 + TYPE_CV] = {
        .name = "GRAF ZEPPELIN", .short_name = "G.ZEPPELIN", .hull_id = "", .guns = "16 x 15 cm SK C/28",
        .notes = "As planned: 12 Bf 109T fighters, 30 Ju 87C dive bombers (the Fi 167s were dropped)",
        .nation = NAT_DE, .type = TYPE_CV, .playable = true,
        .turn_radius = 60.0f, .super_z0 = 0.5f, .super_z1 = 3.5f, .super_h = 2.6f, .funnels = 1, .funnel_z = { 1.8f },
        .fd_z0 = -12.6f, .fd_z1 = 11.8f, .fd_h = 0.8f, .island_side = -1,
        .air = { { &AC_BF109T, 12 }, { &AC_JU87C, 30 }, { NULL, 0 } },
        .length_m = 262.5f, .beam_m = 31.5f, .disp_t = 33550.0f, .max_knots = 33.8f,
        .range_km = 23.0f, .reload_s = 7.5f, .shell_kg = 45.3f, .caliber_mm = 150.0f, .belt_mm = 100.0f,
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "As planned for completion",
        .sec_gun = { G_DE_15CM, G_DE_105 }, .nsec_defs = 10,
        .sec_def = { PAIR(9.0f, 1.5f, 0.0f, 0, 2), PAIR(8.2f, 1.5f, 0.0f, 0, 2), PAIR(-8.2f, 1.5f, 0.0f, 0, 2),
                     PAIR(-9.0f, 1.5f, 0.0f, 0, 2),
                     TRAIN(4.0f, -1.2f, 1.6f, FWD, 1, 2), TRAIN(3.2f, -1.2f, 1.6f, FWD, 1, 2), TRAIN(2.4f, -1.2f, 1.6f, FWD, 1, 2),
                     TRAIN(-1.6f, -1.2f, 1.6f, AFT, 1, 2), TRAIN(-2.4f, -1.2f, 1.6f, AFT, 1, 2), TRAIN(-3.2f, -1.2f, 1.6f, AFT, 1, 2) },
        .aa = { AAG(22, 2, 37.0f, "3.7 cm SK C/30"), AAG(28, 4, 20.0f, "2 cm Flakvierling") },
    },
    [NAT_DE * 5 + TYPE_SS] = {
        .name = "U-47", .short_name = "U-47", .hull_id = "", .guns = "1 x 8.8 cm SK C/35 deck gun",
        .notes = "Type VIIB: 5 x 53.3 cm tubes (4 bow, 1 stern), 14 G7e torpedoes; 17.9 kn surfaced, 8 submerged",
        .nation = NAT_DE, .type = TYPE_SS, .playable = true,
        .length_m = 66.5f, .beam_m = 6.2f, .disp_t = 1040.0f, .max_knots = 17.9f,
        .range_km = 11.5f, .reload_s = 4.0f, .shell_kg = 9.0f, .caliber_mm = 88.0f, .belt_mm = 0.0f, .traverse_dps = 20.0f,
        .turret_letters = "G", .nturrets = 1,
        .tur = { TUR(1.3f, 0.0f, FWD, 1, 0.22f, 0.28f) },
        .barrel_len = 0.45f, .turn_radius = 20.0f,
        .super_z0 = -0.2f, .super_z1 = 0.7f, .super_h = 0.5f,
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "Scapa Flow, 14 October 1939",
        .aa = { AAG(1, 1, 20.0f, "2 cm C/30") },
        .tt_tubes = 5, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        /* 14 torpedoes: 5 in the tubes, 7 reloads inside, 2 in external canisters (not reachable under attack) */
        .torp = &T_DE_G7E, .tt = { BOWTT(3.1f, 4), STERNTT(-3.1f, 1) }, .tt_spare = 7, .tt_reload_min = 10.0f,
        /* test depth 150 m: the Type VII class table (Moeller & Brack); U-47's own article gives 230 */
        .sub_knots = 8.0f, .dive_s = 30.0f, .test_depth_m = 150.0f, .batt_kn = 4.0f, .batt_h = 22.5f,
    },

    /* ======================== Japan ======================== */
    [NAT_JP * 5 + TYPE_BB] = {
        .name = "YAMATO", .short_name = "YAMATO", .radar = "TYPE 22", .radar_km = 25.0f, .hull_id = "", .guns = "9 x 46 cm/45 Type 94",
        .nation = NAT_JP, .type = TYPE_BB, .playable = true,
        .length_m = 263.0f, .beam_m = 38.9f, .disp_t = 72800.0f, .max_knots = 27.0f,
        .range_km = 42.0f, .reload_s = 40.0f, .shell_kg = 1460.0f, .caliber_mm = 460.0f, .belt_mm = 410.0f, .traverse_dps = 2.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(6.6f, 0.0f, FWD, 3, 3.0f, 3.2f), TUR(4.0f, 1.1f, FWD, 3, 3.0f, 3.2f), TUR(-6.6f, 0.0f, AFT, 3, 3.0f, 3.2f) },
        .barrel_len = 3.6f, .turn_radius = 40.0f,
        .super_z0 = -2.4f, .super_z1 = 2.6f, .super_h = 5.4f, .funnels = 1, .funnel_z = { -1.4f, 0.0f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Battle off Samar, 25 October 1944",
        .sec_gun = { G_JP_155, G_JP_127HA }, .nsec_defs = 8,
        .sec_def = { TRAIN(2.45f, 0.0f, 2.1f, FWD, 0, 3), TRAIN(-3.0f, 0.0f, 0.9f, AFT, 0, 3),
                     PAIR(2.2f, 1.15f, 1.73f, 1, 2), PAIR(1.35f, 1.15f, 1.73f, 1, 2), PAIR(0.5f, 1.15f, 1.73f, 1, 2),
                     PAIR(-0.35f, 1.15f, 1.73f, 1, 2), PAIR(-1.2f, 1.15f, 1.73f, 1, 2), PAIR(-2.05f, 1.15f, 1.73f, 1, 2) },
        .aa = { AAG(98, 0, 25.0f, "25 mm Type 96 (approx.)") },
    },
    [NAT_JP * 5 + TYPE_CR] = {
        .name = "MOGAMI", .short_name = "MOGAMI", .hull_id = "", .guns = "10 x 20 cm/50 3rd Year Type No. 2",
        .nation = NAT_JP, .type = TYPE_CR, .playable = true,
        .length_m = 200.6f, .beam_m = 20.6f, .disp_t = 15057.0f, .max_knots = 35.0f,
        .range_km = 29.0f, .reload_s = 15.0f, .shell_kg = 126.0f, .caliber_mm = 203.0f, .belt_mm = 100.0f, .traverse_dps = 6.0f,
        .turret_letters = "12345", .nturrets = 5,
        .tur = { TUR(7.0f, 0.0f, FWD, 2, 1.3f, 1.5f), TUR(5.6f, 0.4f, FWD, 2, 1.3f, 1.5f), TUR(4.1f, 0.9f, FWD, 2, 1.3f, 1.5f),
                 TUR(-4.8f, 0.4f, AFT, 2, 1.3f, 1.5f), TUR(-6.2f, 0.0f, AFT, 2, 1.3f, 1.5f) },
        .barrel_len = 2.0f, .turn_radius = 45.0f,
        .super_z0 = -1.6f, .super_z1 = 2.8f, .super_h = 3.6f, .funnels = 1, .funnel_z = { -0.8f, 0.0f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Battle of Midway, June 1942",
        .sec_gun = { G_JP_127HA }, .nsec_defs = 2,
        .sec_def = { PAIR(0.6f, 0.62f, 0.92f, 0, 2), PAIR(-1.3f, 0.62f, 0.92f, 0, 2) },
        .aa = { AAG(8, 2, 25.0f, "25 mm Type 96"), AAG(4, 2, 13.2f, "13.2 mm Type 93") },
        .tt_tubes = 12, .tt_mounts = 4, .tt_caliber_mm = 610.0f,
        .torp = &T_JP_T93, .tt = { TT(-2.4f, 0.85f, 0.0f, 3), TT(-2.4f, -0.85f, 0.0f, 3), TT(-3.2f, 0.85f, 0.0f, 3), TT(-3.2f, -0.85f, 0.0f, 3) },
        .tt_spare = 12, .tt_reload_min = 18.0f,
    },
    [NAT_JP * 5 + TYPE_DD] = {
        .name = "YUKIKAZE", .short_name = "YUKIKAZE", .hull_id = "", .guns = "6 x 12.7 cm/50 Type 3",
        .nation = NAT_JP, .type = TYPE_DD, .playable = true,
        .length_m = 118.5f, .beam_m = 10.8f, .disp_t = 2490.0f, .max_knots = 35.0f,
        .range_km = 18.4f, .reload_s = 7.0f, .shell_kg = 23.0f, .caliber_mm = 127.0f, .belt_mm = 10.0f, .traverse_dps = 12.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(3.8f, 0.0f, FWD, 2, 0.8f, 0.9f), TUR(-2.8f, 0.4f, AFT, 2, 0.8f, 0.9f), TUR(-3.9f, 0.0f, AFT, 2, 0.8f, 0.9f) },
        .barrel_len = 1.0f, .turn_radius = 38.0f,
        .super_z0 = -1.4f, .super_z1 = 2.8f, .super_h = 2.2f, .funnels = 2, .funnel_z = { 0.9f, -0.4f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Naval Battle of Guadalcanal, November 1942",
        .aa = { AAG(4, 2, 25.0f, "25 mm Type 96") },
        .tt_tubes = 8, .tt_mounts = 2, .tt_caliber_mm = 610.0f,
        .torp = &T_JP_T93, .tt = { TT(0.25f, 0.0f, 0.49f, 4), TT(-1.05f, 0.0f, 0.49f, 4) },
        .sonar_km = SONAR_KM, .dc = &DC_JP_T95, .dc_load = 36, .dc_racks = 2, .dc_per_rack = 3,
        .tt_spare = 8, .tt_reload_min = 18.0f,        /* one reload per tube; 18 minutes at Guadalcanal */
    },
    [NAT_JP * 5 + TYPE_CV] = {
        .name = "AKAGI", .short_name = "AKAGI", .hull_id = "", .guns = "6 x 20 cm/50, 12 x 12 cm/45",
        .notes = "Midway: 24 A6M2 Zero, 18 D3A1 Val, 18 B5N2 Kate",
        .nation = NAT_JP, .type = TYPE_CV, .playable = true,
        .turn_radius = 60.0f, .super_z0 = 1.6f, .super_z1 = 3.4f, .super_h = 2.2f, .funnels = -1, .funnel_z = { 0.5f },
        .fd_z0 = -12.4f, .fd_z1 = 12.0f, .fd_h = 0.8f, .island_side = 1,
        .air = { { &AC_ZERO, 24 }, { &AC_D3A, 18 }, { &AC_B5N, 18 } },
        .length_m = 260.7f, .beam_m = 31.3f, .disp_t = 41300.0f, .max_knots = 31.2f,
        .range_km = 29.0f, .reload_s = 15.0f, .shell_kg = 110.0f, .caliber_mm = 200.0f, .belt_mm = 152.0f,
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Pearl Harbor and Midway, 1941-42",
        .sec_gun = { G_JP_20CM, G_JP_12CM }, .nsec_defs = 6,
        .sec_def = { PAIR(-6.0f, 1.5f, 0.0f, 0, 1), PAIR(-7.0f, 1.5f, 0.0f, 0, 1), PAIR(-8.0f, 1.5f, 0.0f, 0, 1),
                     PAIR(4.0f, 1.5f, 1.0f, 1, 2), PAIR(-1.0f, 1.5f, 1.0f, 1, 2), PAIR(-3.0f, 1.5f, 1.0f, 1, 2) },
        .aa = { AAG(28, 2, 25.0f, "25 mm Type 96") },
    },
    [NAT_JP * 5 + TYPE_SS] = {
        .name = "I-58", .short_name = "I-58", .radar = "TYPE 3", .radar_km = 20.0f, .hull_id = "", .guns = "None (deck gun landed for kaiten)",
        .notes = "Type B3: 6 x 53.3 cm bow tubes, 19 Type 95 torpedoes; 17.75 kn surfaced, 6.5 submerged",
        .nation = NAT_JP, .type = TYPE_SS, .playable = true,
        .length_m = 108.7f, .beam_m = 9.3f, .disp_t = 3688.0f, .max_knots = 17.75f,
        .range_km = 0.0f, .reload_s = 0.0f, .shell_kg = 0.0f, .caliber_mm = 0.0f, .belt_mm = 0.0f,
        .turret_letters = "", .nturrets = 0,
        .turn_radius = 30.0f,
        .super_z0 = 0.6f, .super_z1 = 2.4f, .super_h = 0.65f,
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Sinking of USS Indianapolis, 30 July 1945",
        .aa = { AAG(2, 2, 25.0f, "25 mm Type 96") },
        .tt_tubes = 6, .tt_mounts = 1, .tt_caliber_mm = 533.0f,
        .torp = &T_JP_T95, .tt = { BOWTT(5.0f, 6) }, .tt_spare = 13, .tt_reload_min = 10.0f,
        .sub_knots = 6.5f, .dive_s = 60.0f, .test_depth_m = 100.0f, .batt_kn = 3.0f, .batt_h = 35.0f,
    },

    /* ===================== the campaign's classes ====================== *
     * Each as she fought in her campaign battle (`fit`). Figures from each
     * ship's and gun's Wikipedia article, rates of fire from NavWeaps where
     * Wikipedia gives none; SHIPS.md lists them with the gaps flagged. */
    [CL_DEUTSCHLAND] = {
        .name = "ADMIRAL GRAF SPEE", .short_name = "GRAF SPEE", .radar = "FMG 39 G", .radar_km = 14.0f, .hull_id = "", .guns = "6 x 28 cm SK C/28",
        .nation = NAT_DE, .type = TYPE_CR, .playable = true,
        .length_m = 186.0f, .beam_m = 21.65f, .disp_t = 16277.0f, .max_knots = 28.5f,
        .range_km = 36.5f, .reload_s = 24.0f, .shell_kg = 300.0f, .caliber_mm = 283.0f, .belt_mm = 100.0f, .traverse_dps = 6.0f,
        .turret_letters = "AB", .nturrets = 2,
        .tur = { TUR(5.0f, 0.0f, FWD, 3, 1.6f, 1.8f), TUR(-5.2f, 0.0f, AFT, 3, 1.6f, 1.8f) },
        .barrel_len = 2.6f, .turn_radius = 50.0f,
        .super_z0 = -2.0f, .super_z1 = 3.4f, .super_h = 3.8f, .funnels = 1, .funnel_z = { -0.4f },
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "Battle of the River Plate, 13 December 1939",
        .sec_gun = { G_DE_15CM, G_DE_105 }, .nsec_defs = 6,
        .sec_def = { PAIR(2.4f, 0.95f, 0.45f, 0, 1), PAIR(1.4f, 0.95f, 0.45f, 0, 1), PAIR(0.4f, 0.95f, 0.45f, 0, 1),
                     PAIR(-0.6f, 0.95f, 0.45f, 0, 1), PAIR(-1.8f, 0.7f, 1.0f, 1, 2), TRAIN(-3.2f, 0.0f, 1.0f, AFT, 1, 2) },
        .aa = { AAG(8, 2, 37.0f, "3.7 cm SK C/30"), AAG(10, 1, 20.0f, "2 cm C/30") },
        .tt_tubes = 8, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_DE_G7A, .tt = { TT(-7.4f, 0.7f, 0.0f, 4), TT(-7.4f, -0.7f, 0.0f, 4) },
    },
    [CL_SCHARNHORST] = {
        .name = "SCHARNHORST", .short_name = "SCHARNHST", .radar = "FUMO 27", .radar_km = 19.0f, .hull_id = "", .guns = "9 x 28 cm SK C/34",
        .nation = NAT_DE, .type = TYPE_BB, .playable = true,
        .length_m = 234.9f, .beam_m = 30.0f, .disp_t = 38712.0f, .max_knots = 31.0f,
        .range_km = 40.9f, .reload_s = 17.0f, .shell_kg = 330.0f, .caliber_mm = 283.0f, .belt_mm = 320.0f, .traverse_dps = 6.0f,
        .turret_letters = "ABC", .nturrets = 3,
        .tur = { TUR(7.4f, 0.0f, FWD, 3, 1.7f, 2.0f), TUR(5.0f, 0.9f, FWD, 3, 1.7f, 2.0f), TUR(-6.8f, 0.0f, AFT, 3, 1.7f, 2.0f) },
        .barrel_len = 3.0f, .turn_radius = 55.0f,
        .super_z0 = -3.6f, .super_z1 = 3.2f, .super_h = 3.6f, .funnels = 1, .funnel_z = { -0.6f },
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "Battle of the North Cape, 26 December 1943",
        .sec_gun = { G_DE_15CM, G_DE_105 }, .nsec_defs = 8,
        .sec_def = { PAIR(2.4f, 1.2f, 0.5f, 0, 2), PAIR(-3.0f, 1.2f, 0.5f, 0, 2), PAIR(1.0f, 1.35f, 0.0f, 0, 1), PAIR(-1.4f, 1.35f, 0.0f, 0, 1),
                     PAIR(1.6f, 1.0f, 1.4f, 1, 2), PAIR(0.2f, 1.0f, 1.4f, 1, 2), PAIR(-1.2f, 1.0f, 1.4f, 1, 2), TRAIN(-4.6f, 0.0f, 1.0f, AFT, 1, 2) },
        .aa = { AAG(16, 2, 37.0f, "3.7 cm SK C/30"), AAG(16, 1, 20.0f, "2 cm C/30 or C/38") },
        .tt_tubes = 6, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_DE_G7A, .tt = { TT(-4.0f, 1.2f, 0.0f, 3), TT(-4.0f, -1.2f, 0.0f, 3) },
    },
    [CL_HOOD] = {
        .name = "HMS HOOD", .short_name = "HOOD", .radar = "TYPE 284", .radar_km = 20.0f, .hull_id = "51", .guns = "8 x 15-in/42 Mark I",
        .nation = NAT_UK, .type = TYPE_BB, .playable = true,
        .length_m = 262.3f, .beam_m = 31.75f, .disp_t = 47430.0f, .max_knots = 30.0f,
        .range_km = 30.7f, .reload_s = 30.0f, .shell_kg = 871.0f, .caliber_mm = 381.0f, .belt_mm = 305.0f, .traverse_dps = 2.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(8.2f, 0.0f, FWD, 2, 1.8f, 2.1f), TUR(6.0f, 0.9f, FWD, 2, 1.8f, 2.1f), TUR(-6.2f, 0.9f, AFT, 2, 1.8f, 2.1f),
                 TUR(-8.4f, 0.0f, AFT, 2, 1.8f, 2.1f) },
        .barrel_len = 3.2f, .turn_radius = 75.0f,
        .super_z0 = -2.4f, .super_z1 = 4.2f, .super_h = 3.8f, .funnels = 2, .funnel_z = { 1.2f, -1.4f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the Denmark Strait, 24 May 1941",
        .sec_gun = { G_UK_4IN }, .nsec_defs = 4,
        .sec_def = { PAIR(1.8f, 1.1f, 1.0f, 0, 2), PAIR(0.2f, 1.1f, 1.0f, 0, 2), PAIR(-1.6f, 1.1f, 1.0f, 0, 2), TRAIN(-3.6f, 0.0f, 1.0f, AFT, 0, 2) },
        .aa = { AAG(24, 8, 40.0f, "2-pdr pom-pom"), AAG(16, 4, 12.7f, "0.5-in Vickers MG"), AAG(100, 20, 178.0f, "UP 7-in rocket") },
    },
    [CL_YORK] = {
        .name = "HMS EXETER", .short_name = "EXETER", .hull_id = "68", .guns = "6 x 8-in/50 Mark VIII",
        .nation = NAT_UK, .type = TYPE_CR, .playable = true,
        .length_m = 175.3f, .beam_m = 17.7f, .disp_t = 10790.0f, .max_knots = 32.0f,
        .range_km = 28.0f, .reload_s = 15.0f, .shell_kg = 116.0f, .caliber_mm = 203.0f, .belt_mm = 76.0f, .traverse_dps = 6.0f,
        .turret_letters = "ABY", .nturrets = 3,
        .tur = { TUR(4.8f, 0.0f, FWD, 2, 1.2f, 1.4f), TUR(3.5f, 0.6f, FWD, 2, 1.2f, 1.4f), TUR(-4.9f, 0.0f, AFT, 2, 1.2f, 1.4f) },
        .barrel_len = 1.8f, .turn_radius = 45.0f,
        .super_z0 = -0.8f, .super_z1 = 2.6f, .super_h = 3.0f, .funnels = 2, .funnel_z = { 0.8f, -0.4f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the River Plate, 13 December 1939",
        .sec_gun = { G_UK_4INV }, .nsec_defs = 2,
        .sec_def = { PAIR(0.0f, 0.6f, 0.9f, 0, 1), PAIR(-1.0f, 0.6f, 0.9f, 0, 1) },
        .aa = { AAG(2, 1, 40.0f, "2-pdr pom-pom") },
        .tt_tubes = 6, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK7, .tt = { TT(-0.8f, 0.75f, 0.0f, 3), TT(-0.8f, -0.75f, 0.0f, 3) },
    },
    [CL_LEANDER] = {
        .name = "HMS AJAX", .short_name = "AJAX", .hull_id = "22", .guns = "8 x 6-in/50 Mark XXIII",
        .nation = NAT_UK, .type = TYPE_CR, .playable = true,
        .length_m = 169.1f, .beam_m = 17.1f, .disp_t = 9896.0f, .max_knots = 32.5f,
        .range_km = 23.3f, .reload_s = 8.0f, .shell_kg = 51.0f, .caliber_mm = 152.0f, .belt_mm = 102.0f, .traverse_dps = 10.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(4.7f, 0.0f, FWD, 2, 1.1f, 1.3f), TUR(3.4f, 0.6f, FWD, 2, 1.1f, 1.3f), TUR(-3.5f, 0.6f, AFT, 2, 1.1f, 1.3f),
                 TUR(-4.8f, 0.0f, AFT, 2, 1.1f, 1.3f) },
        .barrel_len = 1.6f, .turn_radius = 42.0f,
        .super_z0 = -1.0f, .super_z1 = 2.4f, .super_h = 2.8f, .funnels = 1, .funnel_z = { 0.0f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the River Plate, 13 December 1939",
        .sec_gun = { G_UK_4INV }, .nsec_defs = 2,
        .sec_def = { PAIR(0.8f, 0.6f, 0.86f, 0, 1), PAIR(-0.4f, 0.6f, 0.86f, 0, 1) },
        .aa = { AAG(12, 4, 12.7f, "0.5-in Vickers MG") },
        .tt_tubes = 8, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK7, .tt = { TT(-1.6f, 0.75f, 0.0f, 4), TT(-1.6f, -0.75f, 0.0f, 4) },
    },
    [CL_FIJI] = {
        .name = "HMS JAMAICA", .short_name = "JAMAICA", .radar = "TYPE 273", .radar_km = 41.6f, .hull_id = "44", .guns = "12 x 6-in/50 Mark XXIII",
        .nation = NAT_UK, .type = TYPE_CR, .playable = true,
        .length_m = 169.3f, .beam_m = 18.9f, .disp_t = 10618.0f, .max_knots = 32.25f,
        .range_km = 23.3f, .reload_s = 8.0f, .shell_kg = 51.0f, .caliber_mm = 152.0f, .belt_mm = 83.0f, .traverse_dps = 10.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(4.8f, 0.0f, FWD, 3, 1.3f, 1.5f), TUR(3.4f, 0.6f, FWD, 3, 1.3f, 1.5f), TUR(-3.5f, 0.6f, AFT, 3, 1.3f, 1.5f),
                 TUR(-4.9f, 0.0f, AFT, 3, 1.3f, 1.5f) },
        .barrel_len = 1.6f, .turn_radius = 42.0f,
        .super_z0 = -1.8f, .super_z1 = 2.4f, .super_h = 3.0f, .funnels = 2, .funnel_z = { 0.6f, -0.9f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the North Cape, 26 December 1943",
        .sec_gun = { G_UK_4IN }, .nsec_defs = 2,
        .sec_def = { PAIR(0.0f, 0.6f, 0.86f, 0, 2), PAIR(-1.2f, 0.6f, 0.86f, 0, 2) },
        .aa = { AAG(8, 4, 40.0f, "2-pdr pom-pom"), AAG(10, 1, 20.0f, "20 mm Oerlikon") },
        .tt_tubes = 6, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK7, .tt = { TT(-1.4f, 0.8f, 0.0f, 3), TT(-1.4f, -0.8f, 0.0f, 3) },
    },
    [CL_COUNTY] = {
        .name = "HMS NORFOLK", .short_name = "NORFOLK", .radar = "TYPE 273", .radar_km = 41.6f, .hull_id = "78", .guns = "8 x 8-in/50 Mark VIII",
        .nation = NAT_UK, .type = TYPE_CR, .playable = true,
        .length_m = 192.8f, .beam_m = 20.1f, .disp_t = 13666.0f, .max_knots = 32.25f,
        .range_km = 28.0f, .reload_s = 15.0f, .shell_kg = 116.0f, .caliber_mm = 203.0f, .belt_mm = 25.0f, .traverse_dps = 6.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(5.3f, 0.0f, FWD, 2, 1.2f, 1.4f), TUR(4.0f, 0.6f, FWD, 2, 1.2f, 1.4f), TUR(-4.1f, 0.6f, AFT, 2, 1.2f, 1.4f),
                 TUR(-5.4f, 0.0f, AFT, 2, 1.2f, 1.4f) },
        .barrel_len = 1.8f, .turn_radius = 48.0f,
        .super_z0 = -1.6f, .super_z1 = 2.8f, .super_h = 3.2f, .funnels = 3, .funnel_z = { 1.1f, 0.1f, -0.9f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the North Cape, 26 December 1943",
        .sec_gun = { G_UK_4IN }, .nsec_defs = 2,
        .sec_def = { PAIR(-0.2f, 0.7f, 0.97f, 0, 2), PAIR(-1.4f, 0.7f, 0.97f, 0, 2) },
        .aa = { AAG(16, 8, 40.0f, "2-pdr pom-pom") },
    },
    [CL_S_CLASS] = {
        .name = "HMS SAUMAREZ", .short_name = "SAUMAREZ", .hull_id = "G12", .guns = "4 x 4.7-in/45 QF Mark IX",
        .nation = NAT_UK, .type = TYPE_DD, .playable = true,
        .length_m = 110.6f, .beam_m = 10.7f, .disp_t = 2571.0f, .max_knots = 36.75f,
        .range_km = 15.5f, .reload_s = 4.0f, .shell_kg = 22.7f, .caliber_mm = 120.0f, .belt_mm = 10.0f, .traverse_dps = 20.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(3.6f, 0.0f, FWD, 1, 0.6f, 0.8f), TUR(2.7f, 0.4f, FWD, 1, 0.6f, 0.8f), TUR(-2.6f, 0.3f, AFT, 1, 0.6f, 0.8f),
                 TUR(-3.6f, 0.0f, AFT, 1, 0.6f, 0.8f) },
        .barrel_len = 0.9f, .turn_radius = 38.0f,
        .super_z0 = -0.4f, .super_z1 = 2.2f, .super_h = 2.2f, .funnels = 1, .funnel_z = { 0.4f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the North Cape, 26 December 1943",
        .aa = { AAG(2, 2, 40.0f, "40 mm Bofors twin"), AAG(8, 1, 20.0f, "20 mm Oerlikon") },
        .tt_tubes = 8, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK9SS, .tt = { TT(-0.5f, 0.0f, 0.0f, 4), TT(-1.6f, 0.0f, 0.0f, 4) },
        .sonar_km = SONAR_KM, .dc = &DC_UK_MK7, .dc_load = 20, .dc_racks = 1, .dc_per_rack = 3,
        .dc_throwers = 2, .dc_throw_m = 61.0f,
    },
    [CL_NORTH_CAROLINA] = {
        .name = "USS NORTH CAROLINA", .short_name = "N.CAROLINA", .radar = "SG", .radar_km = 28.0f, .hull_id = "BB-55", .guns = "9 x 16-in/45 Mark 6",
        .nation = NAT_US, .type = TYPE_BB, .playable = true,
        .length_m = 222.1f, .beam_m = 33.0f, .disp_t = 45518.0f, .max_knots = 28.0f,
        .range_km = 33.7f, .reload_s = 30.0f, .shell_kg = 1225.0f, .caliber_mm = 406.0f, .belt_mm = 305.0f, .traverse_dps = 4.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(6.8f, 0.0f, FWD, 3, 2.4f, 2.6f), TUR(4.5f, 0.9f, FWD, 3, 2.4f, 2.6f), TUR(-6.4f, 0.0f, AFT, 3, 2.4f, 2.6f) },
        .barrel_len = 3.2f, .turn_radius = 60.0f,
        .super_z0 = -2.6f, .super_z1 = 3.0f, .super_h = 4.2f, .funnels = 2, .funnel_z = { 0.6f, -1.4f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Naval Battle of Guadalcanal, 14-15 November 1942",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 5,
        .sec_def = { PAIR(2.4f, 1.0f, 1.4f, 0, 2), PAIR(1.2f, 1.1f, 1.0f, 0, 2), PAIR(0.0f, 1.1f, 1.0f, 0, 2),
                     PAIR(-1.2f, 1.1f, 1.0f, 0, 2), PAIR(-2.4f, 1.0f, 1.4f, 0, 2) },
        .aa = { AAG(16, 4, 28.0f, "1.1-in/75"), AAG(18, 1, 12.7f, "0.50-cal MG") },
    },
    [CL_SOUTH_DAKOTA] = {
        .name = "USS SOUTH DAKOTA", .short_name = "S.DAKOTA", .radar = "SG", .radar_km = 28.0f, .hull_id = "BB-57", .guns = "9 x 16-in/45 Mark 6",
        .nation = NAT_US, .type = TYPE_BB, .playable = true,
        .length_m = 207.3f, .beam_m = 33.0f, .disp_t = 45233.0f, .max_knots = 27.5f,
        .range_km = 33.7f, .reload_s = 30.0f, .shell_kg = 1225.0f, .caliber_mm = 406.0f, .belt_mm = 310.0f, .traverse_dps = 4.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(6.2f, 0.0f, FWD, 3, 2.4f, 2.6f), TUR(4.0f, 0.9f, FWD, 3, 2.4f, 2.6f), TUR(-5.9f, 0.0f, AFT, 3, 2.4f, 2.6f) },
        .barrel_len = 3.2f, .turn_radius = 55.0f,
        .super_z0 = -2.0f, .super_z1 = 2.6f, .super_h = 4.4f, .funnels = 1, .funnel_z = { 0.0f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Naval Battle of Guadalcanal, 14-15 November 1942",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 4,
        .sec_def = { PAIR(1.8f, 1.1f, 1.0f, 0, 2), PAIR(0.6f, 1.1f, 1.4f, 0, 2), PAIR(-0.6f, 1.1f, 1.4f, 0, 2), PAIR(-1.8f, 1.1f, 1.0f, 0, 2) },
        .aa = { AAG(28, 4, 28.0f, "1.1-in/75"), AAG(34, 1, 20.0f, "20 mm Oerlikon") },
    },
    [CL_YORKTOWN] = {
        .name = "USS YORKTOWN", .short_name = "YORKTOWN", .hull_id = "CV-5", .guns = "8 x 5-in/38",
        .notes = "Midway: 25 F4F-4 Wildcat, 37 SBD-3 Dauntless, 13 TBD-1 Devastator",
        .nation = NAT_US, .type = TYPE_CV, .playable = true,
        .turn_radius = 55.0f, .super_z0 = 1.0f, .super_z1 = 3.6f, .super_h = 2.4f, .funnels = 1, .funnel_z = { 2.0f },
        .fd_z0 = -11.8f, .fd_z1 = 11.6f, .fd_h = 0.8f, .island_side = -1,
        .air = { { &AC_F4F, 25 }, { &AC_SBD, 37 }, { &AC_TBD, 13 } },
        .length_m = 246.7f, .beam_m = 25.4f, .disp_t = 25909.0f, .max_knots = 32.5f,
        .range_km = 15.9f, .reload_s = 4.0f, .shell_kg = 25.0f, .caliber_mm = 127.0f, .belt_mm = 102.0f,
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Battle of Midway, 4 June 1942",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 4,
        .sec_def = { PAIR(8.8f, 1.35f, 0.8f, 0, 1), PAIR(8.2f, 1.35f, 0.8f, 0, 1), PAIR(-8.4f, 1.35f, 0.8f, 0, 1), PAIR(-9.0f, 1.35f, 0.8f, 0, 1) },
        .aa = { AAG(16, 4, 28.0f, "1.1-in/75"), AAG(30, 1, 20.0f, "20 mm Oerlikon") },
    },
    [CL_CASABLANCA] = {
        .name = "USS GAMBIER BAY", .short_name = "GAMBIER B", .hull_id = "CVE-73", .guns = "1 x 5-in/38",
        .notes = "Samar: 13 FM-2 Wildcat, 13 TBM Avenger (12 to 14 of each, per the battle's article)",
        .nation = NAT_US, .type = TYPE_CV, .playable = true,
        .turn_radius = 40.0f, .super_z0 = 1.0f, .super_z1 = 2.2f, .super_h = 1.6f, .funnels = 0,
        .fd_z0 = -7.4f, .fd_z1 = 7.0f, .fd_h = 0.8f, .island_side = -1,
        .air = { { &AC_FM2, 13 }, { NULL, 0 }, { &AC_TBF, 13 } },
        .length_m = 156.1f, .beam_m = 19.9f, .disp_t = 11077.0f, .max_knots = 19.0f,
        .range_km = 15.9f, .reload_s = 4.0f, .shell_kg = 25.0f, .caliber_mm = 127.0f, .belt_mm = 10.0f,
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Battle off Samar, 25 October 1944",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 1,
        .sec_def = { TRAIN(-7.6f, 0.0f, 0.6f, AFT, 0, 1) },
        .aa = { AAG(16, 2, 40.0f, "40 mm Bofors twin"), AAG(20, 1, 20.0f, "20 mm Oerlikon") },
    },
    [CL_KONGO] = {
        .name = "KONGO", .short_name = "KONGO", .hull_id = "", .guns = "8 x 36 cm/45 41st Year Type",
        .nation = NAT_JP, .type = TYPE_BB, .playable = true,
        .length_m = 222.65f, .beam_m = 31.0f, .disp_t = 32156.0f, .max_knots = 29.8f,
        .range_km = 35.45f, .reload_s = 30.0f, .shell_kg = 673.5f, .caliber_mm = 356.0f, .belt_mm = 203.0f, .traverse_dps = 3.0f,
        .turret_letters = "1234", .nturrets = 4,
        .tur = { TUR(7.4f, 0.0f, FWD, 2, 1.9f, 2.2f), TUR(5.4f, 0.9f, FWD, 2, 1.9f, 2.2f), TUR(-3.0f, 0.4f, AFT, 2, 1.9f, 2.2f),
                 TUR(-7.0f, 0.0f, AFT, 2, 1.9f, 2.2f) },
        .barrel_len = 3.0f, .turn_radius = 55.0f,
        .super_z0 = -0.8f, .super_z1 = 4.0f, .super_h = 5.0f, .funnels = 2, .funnel_z = { 0.8f, -0.8f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Naval Battle of Guadalcanal, November 1942",
        .sec_gun = { G_JP_15CM41, G_JP_127HA }, .nsec_defs = 9,
        .sec_def = { PAIR(4.4f, 1.4f, 0.2f, 0, 1), PAIR(3.4f, 1.45f, 0.2f, 0, 1), PAIR(2.4f, 1.5f, 0.2f, 0, 1), PAIR(1.4f, 1.5f, 0.2f, 0, 1),
                     PAIR(0.4f, 1.5f, 0.2f, 0, 1), PAIR(-0.6f, 1.5f, 0.2f, 0, 1), PAIR(-4.8f, 1.4f, 0.2f, 0, 1),
                     PAIR(1.0f, 1.1f, 1.6f, 1, 2), PAIR(-0.4f, 1.1f, 1.6f, 1, 2) },
        .aa = { AAG(20, 2, 25.0f, "25 mm Type 96") },
    },
    [CL_TAKAO] = {
        .name = "TAKAO", .short_name = "TAKAO", .hull_id = "", .guns = "10 x 20 cm/50 3rd Year Type No. 2",
        .nation = NAT_JP, .type = TYPE_CR, .playable = true,
        .length_m = 203.76f, .beam_m = 20.4f, .disp_t = 14851.0f, .max_knots = 34.25f,
        .range_km = 29.0f, .reload_s = 15.0f, .shell_kg = 126.0f, .caliber_mm = 203.0f, .belt_mm = 127.0f, .traverse_dps = 6.0f,
        .turret_letters = "12345", .nturrets = 5,
        .tur = { TUR(7.0f, 0.0f, FWD, 2, 1.3f, 1.5f), TUR(5.6f, 0.4f, FWD, 2, 1.3f, 1.5f), TUR(4.1f, 0.9f, FWD, 2, 1.3f, 1.5f),
                 TUR(-4.8f, 0.4f, AFT, 2, 1.3f, 1.5f), TUR(-6.2f, 0.0f, AFT, 2, 1.3f, 1.5f) },
        .barrel_len = 2.0f, .turn_radius = 45.0f,
        .super_z0 = -1.8f, .super_z1 = 3.0f, .super_h = 4.4f, .funnels = 2, .funnel_z = { 0.4f, -1.2f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Naval Battle of Guadalcanal, November 1942",
        .sec_gun = { G_JP_127HA }, .nsec_defs = 2,
        .sec_def = { PAIR(0.2f, 0.65f, 0.92f, 0, 2), PAIR(-1.4f, 0.65f, 0.92f, 0, 2) },
        .aa = { AAG(8, 2, 25.0f, "25 mm Type 96"), AAG(4, 2, 13.2f, "13.2 mm Type 93") },
        .tt_tubes = 16, .tt_mounts = 4, .tt_caliber_mm = 610.0f,
        .torp = &T_JP_T93, .tt = { TT(-2.2f, 0.9f, 0.0f, 4), TT(-2.2f, -0.9f, 0.0f, 4), TT(-3.0f, 0.9f, 0.0f, 4), TT(-3.0f, -0.9f, 0.0f, 4) },
        .tt_spare = 8, .tt_reload_min = 18.0f,
    },
    [CL_KAGA] = {
        .name = "KAGA", .short_name = "KAGA", .hull_id = "", .guns = "10 x 20 cm/50, 16 x 12.7 cm/40",
        .notes = "Midway: 18 A6M2 Zero, 18 D3A1 Val, 27 B5N2 Kate",
        .nation = NAT_JP, .type = TYPE_CV, .playable = true,
        .turn_radius = 60.0f, .super_z0 = 2.0f, .super_z1 = 3.4f, .super_h = 2.0f, .funnels = -1, .funnel_z = { -0.5f },
        .fd_z0 = -12.2f, .fd_z1 = 11.0f, .fd_h = 0.9f, .island_side = -1,
        .air = { { &AC_ZERO, 18 }, { &AC_D3A, 18 }, { &AC_B5N, 27 } },
        .length_m = 247.65f, .beam_m = 32.5f, .disp_t = 38813.0f, .max_knots = 28.0f,
        .range_km = 29.0f, .reload_s = 15.0f, .shell_kg = 110.0f, .caliber_mm = 200.0f, .belt_mm = 152.0f,
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Pearl Harbor and Midway, 1941-42",
        .sec_gun = { G_JP_20CM, G_JP_127HA }, .nsec_defs = 9,
        .sec_def = { PAIR(-5.6f, 1.6f, 0.0f, 0, 1), PAIR(-6.6f, 1.6f, 0.0f, 0, 1), PAIR(-7.6f, 1.6f, 0.0f, 0, 1), PAIR(-8.6f, 1.6f, 0.0f, 0, 1),
                     PAIR(-9.6f, 1.6f, 0.0f, 0, 1),
                     PAIR(5.0f, 1.6f, 1.0f, 1, 2), PAIR(3.0f, 1.6f, 1.0f, 1, 2), PAIR(-2.0f, 1.6f, 1.0f, 1, 2), PAIR(-4.0f, 1.6f, 1.0f, 1, 2) },
        .aa = { AAG(22, 2, 25.0f, "25 mm Type 96") },
    },
    [CL_SORYU] = {
        .name = "SORYU", .short_name = "SORYU", .hull_id = "", .guns = "12 x 12.7 cm/40 Type 89",
        .notes = "Midway: 18 A6M2 Zero, 16 D3A1 Val, 18 B5N2 Kate",
        .nation = NAT_JP, .type = TYPE_CV, .playable = true,
        .turn_radius = 50.0f, .super_z0 = 2.4f, .super_z1 = 3.4f, .super_h = 1.8f, .funnels = -1, .funnel_z = { 0.0f },
        .fd_z0 = -11.2f, .fd_z1 = 10.4f, .fd_h = 0.85f, .island_side = -1,
        .air = { { &AC_ZERO, 18 }, { &AC_D3A, 16 }, { &AC_B5N, 18 } },
        .length_m = 227.5f, .beam_m = 21.3f, .disp_t = 19100.0f, .max_knots = 34.0f,
        .range_km = 14.8f, .reload_s = 5.0f, .shell_kg = 23.0f, .caliber_mm = 127.0f, .belt_mm = 25.0f,
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Battle of Midway, 4 June 1942",
        .sec_gun = { G_JP_127HA }, .nsec_defs = 3,
        .sec_def = { PAIR(5.0f, 1.15f, 0.9f, 0, 2), PAIR(-3.0f, 1.15f, 0.9f, 0, 2), PAIR(-5.0f, 1.15f, 0.9f, 0, 2) },
        .aa = { AAG(28, 2, 25.0f, "25 mm Type 96") },
    },
    [CL_HIRYU] = {
        .name = "HIRYU", .short_name = "HIRYU", .hull_id = "", .guns = "12 x 12.7 cm/40 Type 89",
        .notes = "Midway: 18 A6M2 Zero, 18 D3A1 Val, 18 B5N2 Kate",
        .nation = NAT_JP, .type = TYPE_CV, .playable = true,
        .turn_radius = 50.0f, .super_z0 = -0.4f, .super_z1 = 0.8f, .super_h = 1.8f, .funnels = -1, .funnel_z = { 0.0f },
        .fd_z0 = -11.2f, .fd_z1 = 10.4f, .fd_h = 0.85f, .island_side = 1,
        .air = { { &AC_ZERO, 18 }, { &AC_D3A, 18 }, { &AC_B5N, 18 } },
        .length_m = 227.4f, .beam_m = 22.3f, .disp_t = 20575.0f, .max_knots = 34.0f,
        .range_km = 14.8f, .reload_s = 5.0f, .shell_kg = 23.0f, .caliber_mm = 127.0f, .belt_mm = 90.0f,
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Battle of Midway, 4 June 1942",
        .sec_gun = { G_JP_127HA }, .nsec_defs = 3,
        .sec_def = { PAIR(5.0f, 1.2f, 0.9f, 0, 2), PAIR(-3.0f, 1.2f, 0.9f, 0, 2), PAIR(-5.0f, 1.2f, 0.9f, 0, 2) },
        .aa = { AAG(21, 3, 25.0f, "25 mm Type 96 triple"), AAG(10, 2, 25.0f, "25 mm Type 96 twin") },
    },
    /* ============== the campaign's classes, round 2 (SHIPS.md) ============== */
    [CL_REVENGE] = {
        .name = "HMS ROYAL OAK", .short_name = "ROYAL OAK", .hull_id = "08", .guns = "8 x 15-in/42 Mark I",
        .nation = NAT_UK, .type = TYPE_BB, .playable = true,
        /* 20 degrees' elevation, as her turrets were never modified: 23,734 yd */
        .length_m = 189.2f, .beam_m = 27.0f, .disp_t = 31630.0f, .max_knots = 22.0f,
        .range_km = 21.7f, .reload_s = 36.0f, .shell_kg = 871.0f, .caliber_mm = 381.0f, .belt_mm = 330.0f, .traverse_dps = 2.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(6.2f, 0.0f, FWD, 2, 1.8f, 2.1f), TUR(4.5f, 0.9f, FWD, 2, 1.8f, 2.1f), TUR(-4.3f, 0.9f, AFT, 2, 1.8f, 2.1f),
                 TUR(-6.0f, 0.0f, AFT, 2, 1.8f, 2.1f) },
        .barrel_len = 3.1f, .turn_radius = 60.0f,
        .super_z0 = -2.6f, .super_z1 = 3.2f, .super_h = 4.4f, .funnels = 1, .funnel_z = { 0.0f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Scapa Flow, 14 October 1939",
        .sec_gun = { G_UK_6IN12, G_UK_4IN }, .nsec_defs = 8,
        .sec_def = { PAIR(3.4f, 1.3f, 0.1f, 0, 1), PAIR(2.6f, 1.35f, 0.1f, 0, 1), PAIR(1.8f, 1.35f, 0.1f, 0, 1), PAIR(1.0f, 1.35f, 0.1f, 0, 1),
                     PAIR(0.2f, 1.35f, 0.1f, 0, 1), PAIR(-0.6f, 1.35f, 0.1f, 0, 1),
                     PAIR(-1.4f, 1.0f, 1.0f, 1, 2), PAIR(-2.2f, 1.0f, 1.0f, 1, 2) },
        .aa = { AAG(16, 8, 40.0f, "2-pdr pom-pom"), AAG(8, 4, 12.7f, "0.5-in Vickers MG") },
    },
    [CL_NELSON] = {
        .name = "HMS RODNEY", .short_name = "RODNEY", .radar = "TYPE 279", .radar_km = 13.0f, .hull_id = "29", .guns = "9 x 16-in/45 Mark I",
        .nation = NAT_UK, .type = TYPE_BB, .playable = true,
        .length_m = 216.5f, .beam_m = 32.3f, .disp_t = 38000.0f, .max_knots = 23.0f,
        .range_km = 34.7f, .reload_s = 35.0f, .shell_kg = 929.0f, .caliber_mm = 406.0f, .belt_mm = 356.0f, .traverse_dps = 2.0f,
        /* all three turrets forward of the bridge: X, behind B and lower, can't fire dead ahead */
        .turret_letters = "ABX", .nturrets = 3,
        .tur = { TUR(7.6f, 0.0f, FWD, 3, 2.4f, 2.6f), TUR(5.7f, 0.9f, FWD, 3, 2.4f, 2.6f), TUR(3.6f, 0.2f, AFT, 3, 2.4f, 2.6f) },
        .barrel_len = 3.3f, .turn_radius = 70.0f,
        .super_z0 = -3.4f, .super_z1 = 2.0f, .super_h = 5.0f, .funnels = 1, .funnel_z = { -2.2f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "The last battle of Bismarck, 27 May 1941",
        .sec_gun = { G_UK_6IN22, G_UK_47AA }, .nsec_defs = 6,
        .sec_def = { PAIR(-4.0f, 1.2f, 0.6f, 0, 2), PAIR(-5.6f, 1.2f, 0.6f, 0, 2), PAIR(-7.2f, 1.1f, 0.3f, 0, 2),
                     PAIR(-1.0f, 1.2f, 1.2f, 1, 1), PAIR(-2.0f, 1.2f, 1.2f, 1, 1), PAIR(-3.0f, 1.2f, 1.2f, 1, 1) },
        .aa = { AAG(16, 8, 40.0f, "2-pdr pom-pom"), AAG(16, 4, 12.7f, "0.5-in Vickers MG") },
        /* two submerged 24.5-in bow tubes: she torpedoed Bismarck */
        .tt_tubes = 2, .tt_mounts = 1, .tt_caliber_mm = 622.0f,
        .torp = &T_UK_245, .tt = { BOWTT(9.0f, 2) }, .tt_spare = 10, .tt_reload_min = 3.0f,
    },
    [CL_O_CLASS] = {
        .name = "HMS ONSLOW", .short_name = "ONSLOW", .hull_id = "G17", .guns = "4 x 4.7-in/45 QF Mark IX",
        .nation = NAT_UK, .type = TYPE_DD, .playable = true,
        .length_m = 105.2f, .beam_m = 10.7f, .disp_t = 2270.0f, .max_knots = 37.0f,
        .range_km = 15.5f, .reload_s = 4.0f, .shell_kg = 22.7f, .caliber_mm = 120.0f, .belt_mm = 10.0f, .traverse_dps = 20.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(3.4f, 0.0f, FWD, 1, 0.6f, 0.8f), TUR(2.6f, 0.4f, FWD, 1, 0.6f, 0.8f), TUR(-2.4f, 0.3f, AFT, 1, 0.6f, 0.8f),
                 TUR(-3.4f, 0.0f, AFT, 1, 0.6f, 0.8f) },
        .barrel_len = 0.9f, .turn_radius = 36.0f,
        .super_z0 = -0.4f, .super_z1 = 2.0f, .super_h = 2.1f, .funnels = 1, .funnel_z = { 0.4f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the Barents Sea, 31 December 1942",
        .sec_gun = { G_UK_4INV }, .nsec_defs = 1,
        .sec_def = { TRAIN(-1.3f, 0.0f, 0.6f, AFT, 0, 1) },
        .aa = { AAG(4, 4, 40.0f, "2-pdr pom-pom"), AAG(4, 1, 20.0f, "20 mm Oerlikon") },
        .tt_tubes = 4, .tt_mounts = 1, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK9, .tt = { TT(-0.6f, 0.0f, 0.0f, 4) },
        .sonar_km = SONAR_KM, .dc = &DC_UK_MK7, .dc_load = 70, .dc_racks = 2, .dc_per_rack = 3,
        .dc_throwers = 4, .dc_throw_m = 61.0f,
    },
    [CL_SOUTHAMPTON] = {
        .name = "HMS SHEFFIELD", .short_name = "SHEFFIELD", .radar = "TYPE 273", .radar_km = 41.6f, .hull_id = "C24", .guns = "12 x 6-in/50 Mark XXIII",
        .nation = NAT_UK, .type = TYPE_CR, .playable = true,
        .length_m = 180.3f, .beam_m = 19.0f, .disp_t = 11532.0f, .max_knots = 32.0f,
        .range_km = 23.3f, .reload_s = 8.0f, .shell_kg = 51.0f, .caliber_mm = 152.0f, .belt_mm = 114.0f, .traverse_dps = 10.0f,
        .turret_letters = "ABXY", .nturrets = 4,
        .tur = { TUR(5.1f, 0.0f, FWD, 3, 1.3f, 1.5f), TUR(3.7f, 0.6f, FWD, 3, 1.3f, 1.5f), TUR(-3.8f, 0.6f, AFT, 3, 1.3f, 1.5f),
                 TUR(-5.2f, 0.0f, AFT, 3, 1.3f, 1.5f) },
        .barrel_len = 1.6f, .turn_radius = 44.0f,
        .super_z0 = -2.0f, .super_z1 = 2.6f, .super_h = 3.0f, .funnels = 2, .funnel_z = { 0.7f, -1.0f },
        .hull = UK_HULL, .deck = UK_DECK, .superstructure = UK_SUP, .turret = UK_TUR,
        .fit = "Battle of the Barents Sea, 31 December 1942",
        .sec_gun = { G_UK_4IN }, .nsec_defs = 2,
        .sec_def = { PAIR(0.0f, 0.6f, 0.9f, 0, 2), PAIR(-1.2f, 0.6f, 0.9f, 0, 2) },
        .aa = { AAG(8, 4, 40.0f, "2-pdr pom-pom"), AAG(8, 4, 12.7f, "0.5-in Vickers MG") },
        .tt_tubes = 6, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_UK_MK7, .tt = { TT(-1.5f, 0.8f, 0.0f, 3), TT(-1.5f, -0.8f, 0.0f, 3) },
    },
    [CL_LIBERTY] = {
        .name = "SS JOHN H. B. LATROBE", .short_name = "LATROBE", .hull_id = "", .guns = "1 x 4-in/50 stern gun",
        .notes = "Liberty ship of convoy JW 51B: 10,000 tons of war supplies; 11 kn",
        .nation = NAT_US, .type = TYPE_DD, .playable = true, .merchant = true,
        .length_m = 134.6f, .beam_m = 17.3f, .disp_t = 14474.0f, .max_knots = 11.0f,
        .range_km = 14.5f, .reload_s = 7.0f, .shell_kg = 15.0f, .caliber_mm = 102.0f, .belt_mm = 0.0f, .traverse_dps = 10.0f,
        .turret_letters = "S", .nturrets = 1,
        .tur = { TUR(-6.0f, 0.2f, AFT, 1, 0.5f, 0.6f) },
        .barrel_len = 0.8f, .turn_radius = 50.0f,
        .super_z0 = -1.2f, .super_z1 = 1.2f, .super_h = 2.0f, .funnels = 1, .funnel_z = { 0.0f },
        .hull = { 0.30f, 0.30f, 0.32f }, .deck = { 0.40f, 0.36f, 0.30f }, .superstructure = { 0.62f, 0.62f, 0.60f }, .turret = { 0.40f, 0.42f, 0.45f },
        .fit = "Convoy JW 51B, December 1942",
        .aa = { AAG(8, 1, 20.0f, "20 mm Oerlikon") },
    },
    [CL_EDSALL] = {
        .name = "USS PILLSBURY", .short_name = "PILLSBURY", .radar = "SC", .radar_km = 18.0f, .hull_id = "DE-133", .guns = "3 x 3-in/50",
        .nation = NAT_US, .type = TYPE_DD, .playable = true, .main_aa = true,
        .length_m = 93.3f, .beam_m = 11.2f, .disp_t = 1615.0f, .max_knots = 21.0f,
        .range_km = 13.3f, .reload_s = 3.0f, .shell_kg = 5.9f, .caliber_mm = 76.2f, .belt_mm = 10.0f, .traverse_dps = 25.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(3.2f, 0.0f, FWD, 1, 0.45f, 0.55f), TUR(2.4f, 0.4f, FWD, 1, 0.45f, 0.55f), TUR(-3.4f, 0.0f, AFT, 1, 0.45f, 0.55f) },
        .barrel_len = 0.7f, .turn_radius = 34.0f,
        .super_z0 = -0.4f, .super_z1 = 1.8f, .super_h = 1.8f, .funnels = 1, .funnel_z = { 0.2f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Capture of U-505, 4 June 1944",
        .aa = { AAG(2, 2, 40.0f, "40 mm Bofors"), AAG(8, 1, 20.0f, "20 mm Oerlikon") },
        .tt_tubes = 3, .tt_mounts = 1, .tt_caliber_mm = 533.0f,
        .torp = &T_US_MK15, .tt = { TT(-1.0f, 0.0f, 0.0f, 3) },
        /* 8 K-gun projectors and 2 racks (the Hedgehog is not modelled) */
        .sonar_km = SONAR_KM, .dc = &DC_US_MK6, .dc_load = 40, .dc_racks = 2, .dc_per_rack = 2,
        .dc_throwers = 8, .dc_throw_m = 100.0f,
    },
    [CL_IXC] = {
        .name = "U-505", .short_name = "U-505", .hull_id = "", .guns = "None (deck gun removed in 1943)",
        .notes = "Type IXC: 6 x 53.3 cm tubes (4 bow, 2 stern), 22 torpedoes; 18.2 kn surfaced, 7.3 submerged",
        .nation = NAT_DE, .type = TYPE_SS, .playable = true,
        .length_m = 76.76f, .beam_m = 6.76f, .disp_t = 1232.0f, .max_knots = 18.2f,
        .range_km = 0.0f, .reload_s = 0.0f, .shell_kg = 0.0f, .caliber_mm = 0.0f, .belt_mm = 0.0f,
        .turret_letters = "", .nturrets = 0,
        .turn_radius = 22.0f,
        .super_z0 = -0.2f, .super_z1 = 0.8f, .super_h = 0.5f,
        .hull = DE_HULL, .deck = DE_DECK, .superstructure = DE_SUP, .turret = DE_TUR,
        .fit = "Capture of U-505, 4 June 1944",
        .aa = { AAG(1, 1, 37.0f, "3.7 cm SK C/30"), AAG(4, 2, 20.0f, "2 cm C/38 twin") },
        .tt_tubes = 6, .tt_mounts = 2, .tt_caliber_mm = 533.0f,
        .torp = &T_DE_G7E, .tt = { BOWTT(3.6f, 4), STERNTT(-3.6f, 2) }, .tt_spare = 16, .tt_reload_min = 10.0f,
        .sub_knots = 7.3f, .dive_s = 35.0f, .test_depth_m = 230.0f, .batt_kn = 4.0f, .batt_h = 16.0f,
    },
    [CL_AOBA] = {
        .name = "AOBA", .short_name = "AOBA", .hull_id = "", .guns = "6 x 20.3 cm/50 3rd Year Type No. 2",
        .nation = NAT_JP, .type = TYPE_CR, .playable = true,
        .length_m = 185.17f, .beam_m = 17.56f, .disp_t = 9000.0f, .max_knots = 33.43f,
        .range_km = 29.0f, .reload_s = 15.0f, .shell_kg = 126.0f, .caliber_mm = 203.0f, .belt_mm = 76.0f, .traverse_dps = 6.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(5.8f, 0.0f, FWD, 2, 1.2f, 1.4f), TUR(4.5f, 0.5f, FWD, 2, 1.2f, 1.4f), TUR(-5.4f, 0.0f, AFT, 2, 1.2f, 1.4f) },
        .barrel_len = 1.9f, .turn_radius = 44.0f,
        .super_z0 = -1.0f, .super_z1 = 3.4f, .super_h = 3.8f, .funnels = 2, .funnel_z = { 0.8f, -0.4f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Battle of Savo Island, 9 August 1942",
        .sec_gun = { G_JP_12CM }, .nsec_defs = 2,
        .sec_def = { PAIR(0.0f, 0.7f, 0.9f, 0, 1), PAIR(-1.0f, 0.7f, 0.9f, 0, 1) },
        .aa = { AAG(8, 2, 25.0f, "25 mm Type 96"), AAG(2, 2, 13.2f, "13.2 mm Type 93") },
        .tt_tubes = 8, .tt_mounts = 2, .tt_caliber_mm = 610.0f,
        .torp = &T_JP_T93, .tt = { TT(-2.4f, 0.8f, 0.0f, 4), TT(-2.4f, -0.8f, 0.0f, 4) }, .tt_spare = 8, .tt_reload_min = 18.0f,
    },
    [CL_FURUTAKA] = {
        .name = "FURUTAKA", .short_name = "FURUTAKA", .hull_id = "", .guns = "6 x 20.3 cm/50 3rd Year Type No. 2",
        .nation = NAT_JP, .type = TYPE_CR, .playable = true,
        .length_m = 185.1f, .beam_m = 16.55f, .disp_t = 9297.0f, .max_knots = 33.0f,
        .range_km = 29.0f, .reload_s = 15.0f, .shell_kg = 126.0f, .caliber_mm = 203.0f, .belt_mm = 76.0f, .traverse_dps = 6.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(5.8f, 0.0f, FWD, 2, 1.2f, 1.4f), TUR(4.5f, 0.5f, FWD, 2, 1.2f, 1.4f), TUR(-5.4f, 0.0f, AFT, 2, 1.2f, 1.4f) },
        .barrel_len = 1.9f, .turn_radius = 44.0f,
        .super_z0 = -1.0f, .super_z1 = 3.2f, .super_h = 3.6f, .funnels = 2, .funnel_z = { 0.8f, -0.4f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Battle of Savo Island, 9 August 1942",
        .sec_gun = { G_JP_12CM }, .nsec_defs = 2,
        .sec_def = { PAIR(0.0f, 0.7f, 0.9f, 0, 1), PAIR(-1.0f, 0.7f, 0.9f, 0, 1) },
        .aa = { AAG(8, 2, 25.0f, "25 mm Type 96") },
        .tt_tubes = 8, .tt_mounts = 2, .tt_caliber_mm = 610.0f,
        .torp = &T_JP_T93, .tt = { TT(-2.4f, 0.8f, 0.0f, 4), TT(-2.4f, -0.8f, 0.0f, 4) }, .tt_spare = 8, .tt_reload_min = 18.0f,
    },
    [CL_NEW_ORLEANS] = {
        .name = "USS MINNEAPOLIS", .short_name = "MINNEAPLS", .radar = "SC", .radar_km = 18.0f, .hull_id = "CA-36", .guns = "9 x 8-in/55",
        .nation = NAT_US, .type = TYPE_CR, .playable = true,
        .length_m = 179.2f, .beam_m = 18.8f, .disp_t = 12663.0f, .max_knots = 32.7f,
        .range_km = 29.1f, .reload_s = 18.0f, .shell_kg = 118.0f, .caliber_mm = 203.0f, .belt_mm = 127.0f, .traverse_dps = 5.0f,
        .turret_letters = "123", .nturrets = 3,
        .tur = { TUR(5.4f, 0.0f, FWD, 3, 1.3f, 1.5f), TUR(3.9f, 0.6f, FWD, 3, 1.3f, 1.5f), TUR(-5.0f, 0.0f, AFT, 3, 1.3f, 1.5f) },
        .barrel_len = 1.9f, .turn_radius = 46.0f,
        .super_z0 = -1.8f, .super_z1 = 2.8f, .super_h = 3.4f, .funnels = 2, .funnel_z = { 0.6f, -0.8f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Battle of Tassafaronga, 30 November 1942",
        .sec_gun = { G_US_5IN25 }, .nsec_defs = 4,
        .sec_def = { PAIR(1.4f, 0.8f, 0.9f, 0, 1), PAIR(0.6f, 0.8f, 0.9f, 0, 1), PAIR(-0.2f, 0.8f, 0.9f, 0, 1), PAIR(-1.0f, 0.8f, 0.9f, 0, 1) },
        .aa = { AAG(16, 4, 28.0f, "1.1-in/75"), AAG(8, 1, 12.7f, "0.50-cal MG") },
    },
    [CL_FUSO] = {
        .name = "FUSO", .short_name = "FUSO", .radar = "TYPE 21", .radar_km = 15.0f, .hull_id = "", .guns = "12 x 35.6 cm/45 41st Year Type",
        .nation = NAT_JP, .type = TYPE_BB, .playable = true,
        .length_m = 212.75f, .beam_m = 33.1f, .disp_t = 39154.0f, .max_knots = 24.7f,
        .range_km = 35.45f, .reload_s = 30.0f, .shell_kg = 673.5f, .caliber_mm = 356.0f, .belt_mm = 305.0f, .traverse_dps = 3.0f,
        /* six twin turrets: two forward, two amidships either side of the funnel, two aft */
        .turret_letters = "123456", .nturrets = 6,
        .tur = { TUR(7.6f, 0.0f, FWD, 2, 1.8f, 2.1f), TUR(6.0f, 0.9f, FWD, 2, 1.8f, 2.1f), TUR(0.4f, 0.5f, FWD, 2, 1.8f, 2.1f),
                 TUR(-2.2f, 0.5f, AFT, 2, 1.8f, 2.1f), TUR(-6.0f, 0.9f, AFT, 2, 1.8f, 2.1f), TUR(-7.6f, 0.0f, AFT, 2, 1.8f, 2.1f) },
        .barrel_len = 3.0f, .turn_radius = 60.0f,
        .super_z0 = 2.0f, .super_z1 = 4.6f, .super_h = 7.0f, .funnels = 1, .funnel_z = { -0.9f },
        .hull = JP_HULL, .deck = JP_DECK, .superstructure = JP_SUP, .turret = JP_TUR,
        .fit = "Battle of Surigao Strait, 25 October 1944",
        .sec_gun = { G_JP_15CM41, G_JP_127HA }, .nsec_defs = 9,
        .sec_def = { PAIR(5.0f, 1.5f, 0.2f, 0, 1), PAIR(4.2f, 1.6f, 0.2f, 0, 1), PAIR(3.4f, 1.6f, 0.2f, 0, 1), PAIR(2.6f, 1.6f, 0.2f, 0, 1),
                     PAIR(1.8f, 1.6f, 0.2f, 0, 1), PAIR(-3.6f, 1.6f, 0.2f, 0, 1), PAIR(-4.4f, 1.5f, 0.2f, 0, 1),
                     PAIR(3.0f, 1.2f, 1.6f, 1, 2), PAIR(-3.8f, 1.2f, 1.6f, 1, 2) },
        .aa = { AAG(95, 3, 25.0f, "25 mm Type 96") },
    },
    [CL_TENNESSEE] = {
        .name = "USS TENNESSEE", .short_name = "TENNESSEE", .radar = "SG", .radar_km = 28.0f, .hull_id = "BB-43", .guns = "12 x 14-in/50 Mark 11",
        .nation = NAT_US, .type = TYPE_BB, .playable = true,
        .length_m = 190.2f, .beam_m = 34.7f, .disp_t = 41000.0f, .max_knots = 20.6f,
        .range_km = 31.4f, .reload_s = 40.0f, .shell_kg = 680.0f, .caliber_mm = 356.0f, .belt_mm = 343.0f, .traverse_dps = 4.0f,
        .turret_letters = "1234", .nturrets = 4,
        .tur = { TUR(6.2f, 0.0f, FWD, 3, 2.0f, 2.3f), TUR(4.5f, 0.9f, FWD, 3, 2.0f, 2.3f), TUR(-4.3f, 0.9f, AFT, 3, 2.0f, 2.3f),
                 TUR(-6.0f, 0.0f, AFT, 3, 2.0f, 2.3f) },
        .barrel_len = 3.0f, .turn_radius = 58.0f,
        .super_z0 = -2.4f, .super_z1 = 3.0f, .super_h = 4.6f, .funnels = 1, .funnel_z = { 0.0f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Battle of Surigao Strait, 25 October 1944 (after her 1942-43 rebuild)",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 4,
        .sec_def = { PAIR(2.0f, 1.3f, 1.2f, 0, 2), PAIR(0.8f, 1.4f, 1.2f, 0, 2), PAIR(-0.4f, 1.4f, 1.2f, 0, 2), PAIR(-1.6f, 1.3f, 1.2f, 0, 2) },
        .aa = { AAG(40, 4, 40.0f, "40 mm Bofors"), AAG(43, 1, 20.0f, "20 mm Oerlikon") },
    },
    [CL_COLORADO] = {
        .name = "USS WEST VIRGINIA", .short_name = "W.VIRGINIA", .radar = "SG", .radar_km = 28.0f, .hull_id = "BB-48", .guns = "8 x 16-in/45 Mark 5",
        .nation = NAT_US, .type = TYPE_BB, .playable = true,
        .length_m = 190.2f, .beam_m = 34.7f, .disp_t = 41000.0f, .max_knots = 21.0f,
        .range_km = 31.4f, .reload_s = 40.0f, .shell_kg = 1016.0f, .caliber_mm = 406.0f, .belt_mm = 343.0f, .traverse_dps = 4.0f,
        .turret_letters = "1234", .nturrets = 4,
        .tur = { TUR(6.2f, 0.0f, FWD, 2, 2.0f, 2.3f), TUR(4.5f, 0.9f, FWD, 2, 2.0f, 2.3f), TUR(-4.3f, 0.9f, AFT, 2, 2.0f, 2.3f),
                 TUR(-6.0f, 0.0f, AFT, 2, 2.0f, 2.3f) },
        .barrel_len = 3.1f, .turn_radius = 58.0f,
        .super_z0 = -2.4f, .super_z1 = 3.0f, .super_h = 4.6f, .funnels = 1, .funnel_z = { 0.0f },
        .hull = US_HULL, .deck = US_DECK, .superstructure = US_SUP, .turret = US_TUR,
        .fit = "Battle of Surigao Strait, 25 October 1944 (after her 1943-44 rebuild)",
        .sec_gun = { G_US_5IN38 }, .nsec_defs = 4,
        .sec_def = { PAIR(2.0f, 1.3f, 1.2f, 0, 2), PAIR(0.8f, 1.4f, 1.2f, 0, 2), PAIR(-0.4f, 1.4f, 1.2f, 0, 2), PAIR(-1.6f, 1.3f, 1.2f, 0, 2) },
        .aa = { AAG(40, 4, 40.0f, "40 mm Bofors"), AAG(50, 1, 20.0f, "20 mm Oerlikon") },
    },
};


/* ---------------------------------------------------------------------------
 * Sister ships: the other ships of each class, built to the same design, and
 * in the game sharing their class's figures (SHIPS.md notes where a sister
 * differed). Each list holds at most MAX_HULLS - 1.
 * ------------------------------------------------------------------------- */
#define H(n, s, id) { n, s, id }
static const hull_t SIS_IOWA[]   = { H("USS NEW JERSEY", "NEW JERSEY", "BB-62"), H("USS MISSOURI", "MISSOURI", "BB-63"), H("USS WISCONSIN", "WISCONSIN", "BB-64") };
static const hull_t SIS_BALT[]   = { H("USS BOSTON", "BOSTON", "CA-69"), H("USS CANBERRA", "CANBERRA", "CA-70"), H("USS QUINCY", "QUINCY", "CA-71") };
static const hull_t SIS_FLET[]   = { H("USS JOHNSTON", "JOHNSTON", "DD-557"), H("USS HOEL", "HOEL", "DD-533"), H("USS HEERMANN", "HEERMANN", "DD-532"),
                                     H("USS O'BANNON", "O'BANNON", "DD-450"), H("USS NICHOLAS", "NICHOLAS", "DD-449"),
                                     H("USS NEWCOMB", "NEWCOMB", "DD-586"), H("USS RICHARD P. LEARY", "R.P.LEARY", "DD-664"),
                                     H("USS ALBERT W. GRANT", "A.W.GRANT", "DD-649") };
static const hull_t SIS_ESSEX[]  = { H("USS YORKTOWN", "YORKTOWN", "CV-10"), H("USS INTREPID", "INTREPID", "CV-11"), H("USS HORNET", "HORNET", "CV-12"),
                                     H("USS LEXINGTON", "LEXINGTON", "CV-16") };
static const hull_t SIS_GATO[]   = { H("USS WAHOO", "WAHOO", "SS-238"), H("USS FLASHER", "FLASHER", "SS-249"), H("USS BARB", "BARB", "SS-220") };
static const hull_t SIS_KGV[]    = { H("HMS PRINCE OF WALES", "P.OF WALES", "53"), H("HMS DUKE OF YORK", "DUKE OF YORK", "17"),
                                     H("HMS ANSON", "ANSON", "79"), H("HMS HOWE", "HOWE", "32") };
static const hull_t SIS_BELF[]   = { H("HMS EDINBURGH", "EDINBURGH", "16") };
static const hull_t SIS_TRIBAL[] = { H("HMS COSSACK", "COSSACK", "F03"), H("HMS ESKIMO", "ESKIMO", "F75"), H("HMS ASHANTI", "ASHANTI", "F51") };
static const hull_t SIS_UCLASS[] = { H("HMS URGE", "URGE", "N17"), H("HMS UNBEATEN", "UNBEATEN", "N93"), H("HMS UTMOST", "UTMOST", "N19") };
static const hull_t SIS_BISM[]   = { H("TIRPITZ", "TIRPITZ", "") };
static const hull_t SIS_HIPPER[] = { H("ADMIRAL HIPPER", "HIPPER", ""), H("BLUECHER", "BLUECHER", "") };
/* Z6 and Z16 were of the 1934A type, slightly longer: built to the same plan */
static const hull_t SIS_Z1[]     = { H("Z2 GEORG THIELE", "Z2 THIELE", ""), H("Z3 MAX SCHULTZ", "Z3 SCHULTZ", ""), H("Z4 RICHARD BEITZEN", "Z4 BEITZEN", ""),
                                     H("Z6 THEODOR RIEDEL", "Z6 RIEDEL", ""), H("Z16 FRIEDRICH ECKOLDT", "Z16 ECKOLDT", "") };
/* Flugzeugtraeger B: Graf Zeppelin's sister, laid down in 1938 at Kiel and
 * broken up on the slip in 1940; never named. Built to the same design. */
static const hull_t SIS_GZ[]     = { H("FLUGZEUGTRAEGER B", "FLZ.TR. B", "") };
static const hull_t SIS_VIIB[]   = { H("U-48", "U-48", ""), H("U-99", "U-99", ""), H("U-100", "U-100", "") };
static const hull_t SIS_YAMATO[] = { H("MUSASHI", "MUSASHI", "") };
static const hull_t SIS_MOGAMI[] = { H("MIKUMA", "MIKUMA", ""), H("SUZUYA", "SUZUYA", ""), H("KUMANO", "KUMANO", "") };
static const hull_t SIS_KAGERO[] = { H("ISOKAZE", "ISOKAZE", ""), H("HAMAKAZE", "HAMAKAZE", ""), H("TANIKAZE", "TANIKAZE", ""),
                                     H("URAKAZE", "URAKAZE", ""), H("NOWAKI", "NOWAKI", ""), H("ARASHI", "ARASHI", ""), H("HAGIKAZE", "HAGIKAZE", ""),
                                     H("KAGERO", "KAGERO", ""), H("KUROSHIO", "KUROSHIO", ""), H("OYASHIO", "OYASHIO", "") };
static const hull_t SIS_B3[]     = { H("I-54", "I-54", ""), H("I-56", "I-56", "") };
static const hull_t SIS_DEUT[]   = { H("ADMIRAL SCHEER", "A. SCHEER", ""), H("LUETZOW", "LUETZOW", "") };
static const hull_t SIS_SCHARN[] = { H("GNEISENAU", "GNEISENAU", "") };
static const hull_t SIS_YORK[]   = { H("HMS YORK", "YORK", "90") };
static const hull_t SIS_LEANDER[]= { H("HMS ACHILLES", "ACHILLES", "70"), H("HMS LEANDER", "LEANDER", "75"), H("HMS ORION", "ORION", "85"),
                                     H("HMS NEPTUNE", "NEPTUNE", "20") };
static const hull_t SIS_FIJI[]   = { H("HMS FIJI", "FIJI", "58"), H("HMS KENYA", "KENYA", "14"), H("HMS NIGERIA", "NIGERIA", "60"),
                                     H("HMS MAURITIUS", "MAURITIUS", "80"), H("HMS TRINIDAD", "TRINIDAD", "46") };
static const hull_t SIS_NELSON[] = { H("HMS NELSON", "NELSON", "28") };
static const hull_t SIS_OCLASS[] = { H("HMS OBEDIENT", "OBEDIENT", "G48"), H("HMS OBDURATE", "OBDURATE", "G39"), H("HMS ORWELL", "ORWELL", "G98") };
static const hull_t SIS_LIBERTY[]= { H("SS RALPH WALDO EMERSON", "R.W.EMERSON", "") };
static const hull_t SIS_EDSALL[] = { H("USS CHATELAIN", "CHATELAIN", "DE-149"), H("USS POPE", "POPE", "DE-134"), H("USS FLAHERTY", "FLAHERTY", "DE-135") };
static const hull_t SIS_AOBA[]   = { H("KINUGASA", "KINUGASA", "") };
static const hull_t SIS_FURU[]   = { H("KAKO", "KAKO", "") };
static const hull_t SIS_NORL[]   = { H("USS NEW ORLEANS", "N.ORLEANS", "CA-32"), H("USS ASTORIA", "ASTORIA", "CA-34"), H("USS VINCENNES", "VINCENNES", "CA-44"),
                                     H("USS QUINCY", "QUINCY", "CA-39") };
static const hull_t SIS_FUSO[]   = { H("YAMASHIRO", "YAMASHIRO", "") };
static const hull_t SIS_TENN[]   = { H("USS CALIFORNIA", "CALIFORNIA", "BB-44") };
/* Maryland was not rebuilt as West Virginia was: in 1944 she still had her
 * 5-in/51s and 5-in/25s (SHIPS.md) */
static const hull_t SIS_COLO[]   = { H("USS MARYLAND", "MARYLAND", "BB-46") };
/* Canberra was of the first (Kent) group: 1 m narrower, the same guns */
static const hull_t SIS_NORF[]   = { H("HMS DORSETSHIRE", "DORSETSHRE", "40"), H("HMAS CANBERRA", "CANBERRA", "D33") };
static const hull_t SIS_SCLASS[] = { H("HMS SCORPION", "SCORPION", "G72"), H("HNOMS STORD", "STORD", "G26"), H("HMS SERAPIS", "SERAPIS", "G94"),
                                     H("HMS SWIFT", "SWIFT", "G46") };
static const hull_t SIS_NC[]     = { H("USS WASHINGTON", "WASHINGTON", "BB-56") };
static const hull_t SIS_SD[]     = { H("USS INDIANA", "INDIANA", "BB-58"), H("USS MASSACHUSETTS", "MASS.", "BB-59"), H("USS ALABAMA", "ALABAMA", "BB-60") };
static const hull_t SIS_YKTN[]   = { H("USS ENTERPRISE", "ENTERPRISE", "CV-6"), H("USS HORNET", "HORNET", "CV-8") };
static const hull_t SIS_CASA[]   = { H("USS ST. LO", "ST. LO", "CVE-63"), H("USS FANSHAW BAY", "FANSHAW B", "CVE-70"),
                                     H("USS KALININ BAY", "KALININ B", "CVE-68"), H("USS KITKUN BAY", "KITKUN B", "CVE-71"),
                                     H("USS WHITE PLAINS", "WHITE PLNS", "CVE-66"), H("USS GUADALCANAL", "GUADALCNL", "CVE-60") };
static const hull_t SIS_KONGO[]  = { H("HIEI", "HIEI", ""), H("HARUNA", "HARUNA", ""), H("KIRISHIMA", "KIRISHIMA", "") };
static const hull_t SIS_TAKAO[]  = { H("ATAGO", "ATAGO", ""), H("MAYA", "MAYA", ""), H("CHOKAI", "CHOKAI", "") };
#undef H
#define SIS(cls, list) { cls, list, (int)(sizeof(list) / sizeof(list[0])) }
static const struct { int cls; const hull_t *h; int n; } SISTERS[] = {
    SIS(NAT_US * 5 + TYPE_BB, SIS_IOWA), SIS(NAT_US * 5 + TYPE_CR, SIS_BALT), SIS(NAT_US * 5 + TYPE_DD, SIS_FLET),
    SIS(NAT_US * 5 + TYPE_CV, SIS_ESSEX), SIS(NAT_US * 5 + TYPE_SS, SIS_GATO),
    SIS(NAT_UK * 5 + TYPE_BB, SIS_KGV), SIS(NAT_UK * 5 + TYPE_CR, SIS_BELF), SIS(NAT_UK * 5 + TYPE_DD, SIS_TRIBAL),
    SIS(NAT_UK * 5 + TYPE_SS, SIS_UCLASS),
    SIS(NAT_DE * 5 + TYPE_BB, SIS_BISM), SIS(NAT_DE * 5 + TYPE_CR, SIS_HIPPER), SIS(NAT_DE * 5 + TYPE_DD, SIS_Z1),
    SIS(NAT_DE * 5 + TYPE_CV, SIS_GZ), SIS(NAT_DE * 5 + TYPE_SS, SIS_VIIB),
    SIS(NAT_JP * 5 + TYPE_BB, SIS_YAMATO), SIS(NAT_JP * 5 + TYPE_CR, SIS_MOGAMI), SIS(NAT_JP * 5 + TYPE_DD, SIS_KAGERO),
    SIS(NAT_JP * 5 + TYPE_SS, SIS_B3),
    SIS(CL_DEUTSCHLAND, SIS_DEUT), SIS(CL_SCHARNHORST, SIS_SCHARN), SIS(CL_YORK, SIS_YORK), SIS(CL_LEANDER, SIS_LEANDER),
    SIS(CL_FIJI, SIS_FIJI), SIS(CL_COUNTY, SIS_NORF), SIS(CL_S_CLASS, SIS_SCLASS), SIS(CL_NORTH_CAROLINA, SIS_NC),
    SIS(CL_SOUTH_DAKOTA, SIS_SD), SIS(CL_YORKTOWN, SIS_YKTN), SIS(CL_CASABLANCA, SIS_CASA), SIS(CL_KONGO, SIS_KONGO),
    SIS(CL_TAKAO, SIS_TAKAO), SIS(CL_NELSON, SIS_NELSON), SIS(CL_O_CLASS, SIS_OCLASS), SIS(CL_LIBERTY, SIS_LIBERTY),
    SIS(CL_EDSALL, SIS_EDSALL), SIS(CL_AOBA, SIS_AOBA), SIS(CL_FURUTAKA, SIS_FURU), SIS(CL_NEW_ORLEANS, SIS_NORL),
    SIS(CL_FUSO, SIS_FUSO), SIS(CL_TENNESSEE, SIS_TENN), SIS(CL_COLORADO, SIS_COLO),
};
#undef SIS

/* A class's named ships: hull 0 is the class's own, then her sisters. */
const char *hull_name(int cls, int hull)
{
    const shipclass_t *c = &SHIPS[cls];
    return hull > 0 && hull <= c->nsisters ? c->sisters[hull - 1].name : c->name;
}
const char *hull_short(int cls, int hull)
{
    const shipclass_t *c = &SHIPS[cls];
    return hull > 0 && hull <= c->nsisters ? c->sisters[hull - 1].short_name : c->short_name;
}
const char *hull_id(int cls, int hull)
{
    const shipclass_t *c = &SHIPS[cls];
    const char *h = hull > 0 && hull <= c->nsisters ? c->sisters[hull - 1].hull_id : c->hull_id;
    return h ? h : "";
}

/* ---------------------------------------------------------------- refits
 * Each class's real later refit, where she had one: what changed from her
 * `fit` (radar, light AA, gunnery radar, and anything removed to make room),
 * and nothing she never had. Sources in SHIPS.md ("Refits"). A ship that was
 * sunk, never finished, or whose fit is already her last wartime one has none. */
shipclass_t REFIT[NUM_CLASSES];
bool has_refit[NUM_CLASSES];
const char *const REFIT_TEXT[NUM_CLASSES] = {
    [NAT_US * 5 + TYPE_DD] = "10 X 40 MM BOFORS, 7 X 20 MM",
    [NAT_UK * 5 + TYPE_BB] = "TYPE 274 + 277 RADAR, 64 POM-POMS, 10 BOFORS",
    [NAT_UK * 5 + TYPE_CR] = "TYPE 274 + 277 RADAR, 36 POM-POMS, AFT 4-IN OFF",
    [NAT_UK * 5 + TYPE_DD] = "TYPE 285 GUNNERY RADAR",
    [NAT_DE * 5 + TYPE_CR] = "20 X 4 CM FLAK 28 (BOFORS), 18 X 2 CM",
    [NAT_JP * 5 + TYPE_BB] = "162 X 25 MM, 4 X 13.2 MM",
    [NAT_JP * 5 + TYPE_DD] = "TYPE 22 RADAR, 28 X 25 MM; X TURRET REMOVED",
};

/* fire control: a gunnery radar tightens the fall of shot 10% (a game figure) */
#define FC_RADAR 0.9f

static void set_aa(shipclass_t *c, aagroup_t a0, aagroup_t a1, aagroup_t a2, aagroup_t a3)
{
    c->aa[0] = a0; c->aa[1] = a1; c->aa[2] = a2; c->aa[3] = a3;
}
static const aagroup_t NO_AA = { 0 };

static void drop_turret(shipclass_t *c, int t, const char *letters)
{
    for (int i = t; i + 1 < c->nturrets; i++) c->tur[i] = c->tur[i + 1];
    c->nturrets--;
    c->turret_letters = letters;
}

static void drop_sec_def(shipclass_t *c, int d)
{
    for (int i = d; i + 1 < c->nsec_defs; i++) c->sec_def[i] = c->sec_def[i + 1];
    c->nsec_defs--;
}

static void make_refits(void)
{
    for (int i = 0; i < NUM_CLASSES; i++) { REFIT[i] = SHIPS[i]; REFIT[i].refit = true; }
    shipclass_t *c;

    /* Fletcher: the class's mid-1943 light AA, after her Stateside overhaul
     * (19 June - 27 September 1943) */
    c = &REFIT[NAT_US * 5 + TYPE_DD]; has_refit[NAT_US * 5 + TYPE_DD] = true;
    c->fit = "After her Stateside overhaul, September 1943";
    set_aa(c, (aagroup_t)AAG(10, 2, 40.0f, "40 mm Bofors"), (aagroup_t)AAG(7, 1, 20.0f, "20 mm Oerlikon"), NO_AA, NO_AA);

    /* King George V: her refits to 1945 (Liverpool, February-July 1944, and 1945) */
    c = &REFIT[NAT_UK * 5 + TYPE_BB]; has_refit[NAT_UK * 5 + TYPE_BB] = true;
    c->fit = "British Pacific Fleet, 1945";
    c->radar = "TYPE 277"; c->radar_km = 20.4f; c->fc = FC_RADAR;          /* Type 274 for the main battery */
    set_aa(c, (aagroup_t)AAG(64, 8, 40.0f, "2-pdr pom-pom"), (aagroup_t)AAG(10, 4, 40.0f, "40 mm Bofors"),
           (aagroup_t)AAG(24, 1, 20.0f, "20 mm Oerlikon"), (aagroup_t)AAG(12, 2, 20.0f, "20 mm Oerlikon twin"));

    /* Belfast: her refit of July 1944 - April 1945, as in May 1945 */
    c = &REFIT[NAT_UK * 5 + TYPE_CR]; has_refit[NAT_UK * 5 + TYPE_CR] = true;
    c->fit = "Refitted for the Pacific, May 1945";
    c->radar = "TYPE 277"; c->radar_km = 20.4f; c->fc = FC_RADAR;          /* Type 274 */
    drop_sec_def(c, 2);                                                     /* the two aftmost 4-inch mounts */
    set_aa(c, (aagroup_t)AAG(36, 4, 40.0f, "2-pdr pom-pom"), (aagroup_t)AAG(14, 1, 20.0f, "20 mm Oerlikon"), NO_AA, NO_AA);

    /* Tartar: the Type 285 gunnery radar on her director, autumn 1941 */
    c = &REFIT[NAT_UK * 5 + TYPE_DD]; has_refit[NAT_UK * 5 + TYPE_DD] = true;
    c->fit = "Home Fleet, autumn 1941 (Type 285 fitted)";
    c->fc = FC_RADAR;

    /* Prinz Eugen: her light AA by 1945 */
    c = &REFIT[NAT_DE * 5 + TYPE_CR]; has_refit[NAT_DE * 5 + TYPE_CR] = true;
    c->fit = "Baltic, 1945";
    set_aa(c, (aagroup_t)AAG(20, 2, 40.0f, "40 mm Bofors (4 cm Flak 28)"), (aagroup_t)AAG(18, 1, 20.0f, "2 cm C/30"), NO_AA, NO_AA);

    /* Yamato: as in 1945 */
    c = &REFIT[NAT_JP * 5 + TYPE_BB]; has_refit[NAT_JP * 5 + TYPE_BB] = true;
    c->fit = "Operation Ten-Go, 7 April 1945";
    set_aa(c, (aagroup_t)AAG(162, 0, 25.0f, "25 mm Type 96"), (aagroup_t)AAG(4, 1, 13.2f, "13.2 mm Type 93"), NO_AA, NO_AA);

    /* Yukikaze: the superfiring X turret landed for 25 mm mounts (1943-44),
     * radar, and the late-1944 additions */
    c = &REFIT[NAT_JP * 5 + TYPE_DD]; has_refit[NAT_JP * 5 + TYPE_DD] = true;
    c->fit = "Operation Ten-Go, April 1945";
    c->guns = "4 x 12.7 cm/50 Type 3";
    c->radar = "TYPE 22"; c->radar_km = 25.0f;
    drop_turret(c, 1, "13");
    set_aa(c, (aagroup_t)AAG(28, 0, 25.0f, "25 mm Type 96"), (aagroup_t)AAG(4, 1, 13.2f, "13.2 mm Type 93"), NO_AA, NO_AA);
}

static void derive(shipclass_t *c, int i);

/* Game values from the real figures. Time runs 4x, so reloads and turret
 * training take a quarter as long in game seconds. */
void ships_init(void)
{
    for (int i = 0; i < NUM_CLASSES; i++) SHIPS[i].fc = 1.0f;
    for (unsigned k = 0; k < sizeof(SISTERS) / sizeof(SISTERS[0]); k++) {
        SHIPS[SISTERS[k].cls].sisters = SISTERS[k].h;
        SHIPS[SISTERS[k].cls].nsisters = SISTERS[k].n < MAX_HULLS - 1 ? SISTERS[k].n : MAX_HULLS - 1;
    }
    make_refits();
    for (int i = 0; i < NUM_CLASSES; i++) { derive(&SHIPS[i], i); derive(&REFIT[i], i); }
}

static void derive(shipclass_t *c, int i)
{
    {
        c->idx = (uint8_t)i;
        c->length = c->length_m * 0.1f;
        c->beam = c->beam_m * 0.1f;
        c->hp = c->disp_t / 340.0f;                         /* KGV about 124, Fletcher about 9 */
        c->maxr = c->range_km * 100.0f;
        c->shell_speed = sqrtf(GRAVITY * c->maxr);          /* 45-degree range = v^2 / g */
        c->main_reload = c->reload_s / 4.0f;
        c->main_damage = c->shell_kg / 100.0f;              /* KGV's 721 kg shell: about 7 */
        c->pen0 = c->caliber_mm * 1.25f;                    /* falls to 60% at maximum range */
        c->turret_rate = DEG2RAD(c->traverse_dps) * 4.0f;
        /* secondary guns, from their real figures the same way as the main battery */
        for (int g = 0; g < MAX_SEC_GUNS; g++) {
            secgun_t *sg = &c->sec_gun[g];
            if (sg->range_km <= 0.0f) continue;
            sg->maxr = sg->range_km * 100.0f;
            sg->speed = sqrtf(GRAVITY * sg->maxr);
            sg->reload = 60.0f / sg->rpm / 4.0f;
            sg->damage = sg->shell_kg / 100.0f;
            sg->pen0 = sg->caliber_mm * 1.25f;
        }
        /* secondary mounts: a pair entry becomes a port and a starboard mount */
        c->nsec = 0;
        for (int d = 0; d < c->nsec_defs; d++) {
            const secmount_def_t *sd = &c->sec_def[d];
            int n = sd->kind == SEC_PAIR ? 2 : 1;
            for (int i = 0; i < n && c->nsec < MAX_SEC_MOUNTS; i++) {
                float x = i ? -sd->x : sd->x;
                int8_t arc = sd->kind == SEC_TRAIN ? 0 : (x > 0.0f ? 1 : -1);
                c->sec[c->nsec++] = (secmount_t){ .z = sd->z, .x = x, .y = sd->y,
                    .facing = arc ? arc * PI_F * 0.5f : sd->facing, .gun = sd->gun, .barrels = sd->barrels, .arc = arc };
            }
        }
        if (!c->fit) c->fit = "";
        /* firing rotation: A1 B1 X1 A2 B2 X2 ..., so turrets take turns */
        c->nguns = 0;
        for (int b = 0; b < MAX_BARRELS; b++)
            for (int t = 0; t < c->nturrets; t++)
                if (b < c->tur[t].barrels && c->nguns < MAX_GUNS) {
                    c->gun_tur[c->nguns] = t; c->gun_bar[c->nguns] = b; c->nguns++;
                }
        c->k = fminf(fmaxf(c->beam / 3.14f, 0.35f), 1.25f);
        c->deck_y = 0.45f + 0.65f * c->k;
        if (c->type == TYPE_SS) c->deck_y = 0.22f;          /* a submarine's casing sits low: about 2 m */
        if (c->maxr <= 0.0f) c->shell_speed = sqrtf(GRAVITY * 1000.0f);   /* no guns (I-58): a nominal value for the reticle */
        if (!c->hull_id) c->hull_id = "";
        if (!c->notes) c->notes = "";
        air_class_init(c);
    }
}

#define DECK_Y (c->deck_y)   /* freeboard of the class being built or drawn */
#define K      (c->k)        /* detail scale: 1 for King George V, about 0.35 for destroyers */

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
    float bot = -0.4f * K;
    (void)dazzle_band;

    /* Hull sides: one quad strip per side, bow rises a little (sheer). */
    for (int side = -1; side <= 1; side += 2) {
        glBegin(GL_QUADS);
        for (int i = 0; i < HULL_PTS - 1; i++) {
            float za = hull_zf[i] * L, zb = hull_zf[i + 1] * L;
            float xa = side * hull_wf[i] * hb, xb = side * hull_wf[i + 1] * hb;
            float ta = DECK_Y + (hull_zf[i] > 0.3f ? (hull_zf[i] - 0.3f) * 3.0f * K : 0.0f);
            float tb = DECK_Y + (hull_zf[i + 1] > 0.3f ? (hull_zf[i + 1] - 0.3f) * 3.0f * K : 0.0f);
            rgb_t col = c->hull;
            /* Bismarck's 1941 scheme: dark bands near bow and stern. */
            if (c->dazzle && ((hull_zf[i] >= 0.22f && hull_zf[i] < 0.40f) || (hull_zf[i] <= -0.36f)))
                col = (rgb_t){ 0.18f, 0.18f, 0.20f };
            float s = side > 0 ? 0.85f : 0.70f;
            /* the sides flare out a little from the waterline to the deck
             * edge, and carry a dark boot-topping band at the waterline */
            float boot = 0.18f * K, ya = boot, fl = 0.90f;
            glColor3f(0.16f * s + 0.02f, 0.16f * s + 0.02f, 0.17f * s + 0.02f);
            glVertex3f(xa * fl, bot, za); glVertex3f(xb * fl, bot, zb);
            glVertex3f(xb * (fl + (1.0f - fl) * (ya - bot) / (tb - bot)), ya, zb);
            glVertex3f(xa * (fl + (1.0f - fl) * (ya - bot) / (ta - bot)), ya, za);
            glColor3f(col.r * s, col.g * s, col.b * s);
            glVertex3f(xa * (fl + (1.0f - fl) * (ya - bot) / (ta - bot)), ya, za);
            glVertex3f(xb * (fl + (1.0f - fl) * (ya - bot) / (tb - bot)), ya, zb);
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
        float ta = DECK_Y + (hull_zf[i] > 0.3f ? (hull_zf[i] - 0.3f) * 3.0f * K : 0.0f);
        float tb = DECK_Y + (hull_zf[i + 1] > 0.3f ? (hull_zf[i + 1] - 0.3f) * 3.0f * K : 0.0f);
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
    const shipclass_t *c;           /* NULL: not built */
    GLuint full, low, far, housing[MAX_TURRETS], barrels[MAX_TURRETS];
} ship_model_t;
static ship_model_t models[NUM_CLASSES];   /* by class index */

static void emit_superstructure(const shipclass_t *c, bool detail)
{
    float hb = c->beam * 0.5f;
    float h1 = 1.4f * K;                         /* deckhouse height */
    box(-hb * 0.7f, DECK_Y, c->super_z0, hb * 0.7f, DECK_Y + h1, c->super_z1, c->superstructure);
    box(-hb * 0.45f, DECK_Y + h1, c->super_z1 - 1.8f * K, hb * 0.45f, DECK_Y + c->super_h, c->super_z1 - 0.3f * K, c->superstructure);
    rgb_t fc = { c->superstructure.r * 0.9f, c->superstructure.g * 0.9f, c->superstructure.b * 0.9f };
    rgb_t cap = { 0.12f, 0.12f, 0.12f };
    for (int f = 0; f < c->funnels; f++) {
        float fz = c->funnel_z[f], fw = 0.55f * fmaxf(K, 0.6f), fd = 0.6f * fmaxf(K, 0.6f);
        box(-fw, DECK_Y + h1, fz - fd, fw, DECK_Y + 3.2f * K, fz + fd, fc);
        if (detail) box(-fw * 0.9f, DECK_Y + 3.2f * K, fz - fd * 0.9f, fw * 0.9f, DECK_Y + 3.4f * K, fz + fd * 0.9f, cap);
    }
    if (!detail) return;
    /* the bridge: a dark band of windows across its face */
    rgb_t glass = { 0.10f, 0.12f, 0.14f };
    float wy = DECK_Y + c->super_h - 0.35f * K;
    box(-hb * 0.43f, wy - 0.18f * K, c->super_z1 - 0.3f * K, hb * 0.43f, wy, c->super_z1 - 0.28f * K, glass);
    float mw = 0.12f * fmaxf(K, 0.5f);
    box(-mw, DECK_Y + c->super_h, c->super_z1 - 1.2f * K, mw, DECK_Y + c->super_h + 3.0f * K, c->super_z1 - 0.95f * K, c->superstructure);
    /* a yard across the mast */
    box(-hb * 0.45f, DECK_Y + c->super_h + 2.3f * K, c->super_z1 - 1.12f * K, hb * 0.45f, DECK_Y + c->super_h + 2.3f * K + mw * 0.8f,
        c->super_z1 - 1.03f * K, c->superstructure);
    box(-hb * 0.5f, DECK_Y + h1, c->super_z0, hb * 0.5f, DECK_Y + 2.3f * K, c->super_z0 + 1.4f * K, c->superstructure);
}

/* Secondary mounts at their real positions: a housing and its barrels, fixed
 * (they train only in the simulation), sized by calibre. Side mounts point
 * outboard, centreline mounts along their facing. */
static void emit_secondaries(const shipclass_t *c, bool barrels)
{
    for (int m = 0; m < c->nsec; m++) {
        const secmount_t *mt = &c->sec[m];
        const secgun_t *g = &c->sec_gun[mt->gun];
        float k = fminf(fmaxf(g->caliber_mm / 127.0f, 0.7f), 1.3f);
        float hw = (0.10f + 0.08f * mt->barrels) * k, hd = 0.30f * k, hh = 0.26f * k;
        float y0 = DECK_Y + mt->y;
        if (mt->arc == 0 && mt->y > 0.0f)   /* raised centreline mount: its barbette */
            box(mt->x - hw * 0.7f, DECK_Y, mt->z - hd * 0.7f, mt->x + hw * 0.7f, y0, mt->z + hd * 0.7f, c->superstructure);
        box(mt->x - hw, y0, mt->z - hd, mt->x + hw, y0 + hh, mt->z + hd, c->turret);
        if (!barrels) continue;
        rgb_t bc = { c->turret.r * 0.8f, c->turret.g * 0.8f, c->turret.b * 0.8f };
        float fx = sinf(mt->facing), fz = cosf(mt->facing), L = 0.6f * k, r = 0.03f * k;
        for (int b = 0; b < mt->barrels; b++) {
            float off = -hw + 2.0f * hw / (mt->barrels + 1) * (b + 1);     /* across the mount */
            float bx = mt->x + fz * off, bz = mt->z - fx * off;
            float x0 = bx + fx * hd * 0.8f, z0 = bz + fz * hd * 0.8f;     /* from the front face */
            box(fminf(x0, x0 + fx * L) - r, y0 + hh * 0.5f - r, fminf(z0, z0 + fz * L) - r,
                fmaxf(x0, x0 + fx * L) + r, y0 + hh * 0.5f + r, fmaxf(z0, z0 + fz * L) + r, bc);
        }
    }
}

/* Torpedo launchers: a turntable and its tubes, stowed fore and aft. */
static void emit_torpedo_mounts(const shipclass_t *c)
{
    if (!c->torp) return;
    float r = 0.035f * (c->tt_caliber_mm / 533.0f), L = 0.33f;
    rgb_t base = { c->turret.r * 0.85f, c->turret.g * 0.85f, c->turret.b * 0.85f };
    rgb_t tc = { c->turret.r * 1.05f, c->turret.g * 1.05f, c->turret.b * 1.05f };
    for (int m = 0; m < c->tt_mounts; m++) {
        const ttmount_t *t = &c->tt[m];
        if (t->fixed) continue;                  /* a submarine's tubes are inside the hull */
        float w = t->tubes * r * 2.6f * 0.5f, y0 = DECK_Y + t->y;
        box(t->x - w, y0, t->z - 0.14f, t->x + w, y0 + 0.06f, t->z + 0.14f, base);
        for (int k = 0; k < t->tubes; k++) {
            float tx = t->x - w + w * 2.0f / t->tubes * (k + 0.5f);
            box(tx - r, y0 + 0.06f, t->z - L, tx + r, y0 + 0.06f + r * 2.0f, t->z + L, tc);
        }
    }
}

/* A submarine's fairwater (conning tower) and, in detail, its periscope
 * standards. */
static void emit_conning_tower(const shipclass_t *c, bool detail)
{
    float hb = c->beam * 0.5f, z0 = c->super_z0, z1 = c->super_z1, h = c->super_h;
    box(-hb * 0.38f, DECK_Y, z0, hb * 0.38f, DECK_Y + h, z1, c->superstructure);
    box(-hb * 0.30f, DECK_Y + h, z0 + (z1 - z0) * 0.35f, hb * 0.30f, DECK_Y + h + 0.08f, z1 - (z1 - z0) * 0.08f, c->superstructure);
    if (!detail) return;
    rgb_t pc = { c->superstructure.r * 0.7f, c->superstructure.g * 0.7f, c->superstructure.b * 0.7f };
    float pz = z0 + (z1 - z0) * 0.6f;
    box(-0.03f, DECK_Y + h, pz - 0.03f, 0.03f, DECK_Y + h + 0.55f, pz + 0.03f, pc);
    box(-0.03f, DECK_Y + h, pz - 0.18f, 0.03f, DECK_Y + h + 0.45f, pz - 0.12f, pc);
}

/* A carrier: the hangar's sides up from the hull, the flight deck over the
 * top, and the island (bridge, funnel and mast) on its side. */
#define FD_Y (DECK_Y + c->fd_h)
static void emit_carrier(const shipclass_t *c, bool detail)
{
    float hb = c->beam * 0.5f, z0 = c->fd_z0, z1 = c->fd_z1;
    rgb_t side = { c->hull.r * 1.05f, c->hull.g * 1.05f, c->hull.b * 1.05f };
    box(-hb * 0.86f, DECK_Y, z0 * 0.9f, hb * 0.86f, FD_Y - 0.08f, z1 * 0.82f, side);          /* hangar */
    box(-hb * 0.98f, FD_Y - 0.08f, z0, hb * 0.98f, FD_Y, z1, c->deck);                       /* flight deck */
    if (detail) {                                                                               /* deck markings: the centreline */
        rgb_t ln = { 0.85f, 0.85f, 0.80f };
        box(-0.04f, FD_Y, z0 + 0.5f, 0.04f, FD_Y + 0.01f, z1 - 0.5f, ln);
    }
    float ix = c->island_side * hb * 0.80f, iw = hb * 0.16f;
    float ih = c->super_h, iz0 = c->super_z0, iz1 = c->super_z1;
    box(ix - iw, FD_Y, iz0, ix + iw, FD_Y + ih * 0.55f, iz1, c->superstructure);              /* island */
    box(ix - iw * 0.8f, FD_Y + ih * 0.55f, iz1 - (iz1 - iz0) * 0.45f, ix + iw * 0.8f, FD_Y + ih * 0.8f, iz1 - (iz1 - iz0) * 0.1f, c->superstructure);
    rgb_t fc = { c->superstructure.r * 0.85f, c->superstructure.g * 0.85f, c->superstructure.b * 0.85f };
    if (c->funnels) {                                                                           /* the funnel */
        float fz = c->funnel_z[0];
        if (c->funnels < 0)   /* Akagi: trunked out over the starboard side, below the flight deck */
            box(-hb * 1.12f, DECK_Y + 0.2f, fz - 0.7f, -hb * 0.86f, FD_Y - 0.2f, fz + 0.7f, fc);
        else
            box(ix - iw * 0.7f, FD_Y + ih * 0.4f, fz - 0.55f, ix + iw * 0.7f, FD_Y + ih * 0.95f, fz + 0.55f, fc);
    }
    if (detail) {                                                                               /* the mast */
        float mz = (iz0 + iz1) * 0.5f;
        box(ix - 0.05f, FD_Y + ih * 0.8f, mz - 0.05f, ix + 0.05f, FD_Y + ih * 1.35f, mz + 0.05f, c->superstructure);
    }
}

static void build_model(const shipclass_t *c)
{
    bool sub = c->type == TYPE_SS;
    ship_model_t *m = &models[c->idx];
    m->c = c;
    m->full = glGenLists(1);
    glNewList(m->full, GL_COMPILE);
    draw_hull(c, c->dazzle);
    if (sub) emit_conning_tower(c, true); else if (c->type == TYPE_CV) emit_carrier(c, true); else emit_superstructure(c, true);
    emit_secondaries(c, true);
    emit_torpedo_mounts(c);
    glEndList();

    m->low = glGenLists(1);
    glNewList(m->low, GL_COMPILE);
    draw_hull(c, c->dazzle);
    if (sub) emit_conning_tower(c, false); else if (c->type == TYPE_CV) emit_carrier(c, false); else emit_superstructure(c, false);
    emit_secondaries(c, false);
    /* fixed turret blocks so the silhouette still reads at range */
    for (int i = 0; i < c->nturrets; i++) {
        const turret_def_t *td = &c->tur[i];
        box(-td->w * 0.5f, DECK_Y, td->z - td->d * 0.5f, td->w * 0.5f, DECK_Y + td->y + 0.75f * fmaxf(K, 0.5f), td->z + td->d * 0.5f, c->turret);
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
        if (c->type == TYPE_CV) {
            box(-hb * 0.95f, DECK_Y, c->fd_z0, hb * 0.95f, DECK_Y + c->fd_h, c->fd_z1, c->deck);
            box(c->island_side * hb * 0.8f - 0.3f, DECK_Y + c->fd_h, c->super_z0, c->island_side * hb * 0.8f + 0.3f,
                DECK_Y + c->fd_h + c->super_h * 0.8f, c->super_z1, c->superstructure);
        } else
            box(-hb * (sub ? 0.38f : 0.6f), DECK_Y, c->super_z0, hb * (sub ? 0.38f : 0.6f), DECK_Y + c->super_h, c->super_z1, c->superstructure);
    }
    glEndList();

    rgb_t bc = { c->turret.r * 0.8f, c->turret.g * 0.8f, c->turret.b * 0.8f };
    for (int i = 0; i < c->nturrets; i++) {
        const turret_def_t *td = &c->tur[i];
        m->housing[i] = glGenLists(1);
        glNewList(m->housing[i], GL_COMPILE);
        if (td->y > 0.0f)   /* barbette for raised turrets */
            box(-td->w * 0.45f, -td->y, -td->d * 0.45f, td->w * 0.45f, 0.0f, td->d * 0.45f, c->superstructure);
        box(-td->w * 0.5f, 0.0f, -td->d * 0.5f, td->w * 0.5f, 0.75f * fmaxf(K, 0.5f), td->d * 0.5f, c->turret);
        glEndList();

        m->barrels[i] = glGenLists(1);
        glNewList(m->barrels[i], GL_COMPILE);
        glBegin(GL_QUADS);
        for (int b = 0; b < td->barrels; b++) {
            float bx = barrel_offset(td, b), L = c->barrel_len, r = fmaxf(0.09f * c->caliber_mm / 356.0f, 0.035f);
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

int funnel_top(const shipclass_t *c, int f, float *x, float *y, float *z)
{
    if (c->type == TYPE_SS) return 0;
    float hb = c->beam * 0.5f;
    *z = c->funnel_z[f < 3 ? f : 0];
    if (c->type == TYPE_CV) {
        if (c->funnels == 0) return 0;
        if (c->funnels < 0) { *x = -hb * 1.16f; *y = DECK_Y + 0.6f; return 1; }   /* Akagi's, over the side */
        *x = c->island_side * hb * 0.80f; *y = FD_Y + c->super_h * 0.95f;
        return 1;
    }
    *x = 0.0f; *y = DECK_Y + 3.4f * K;
    return c->funnels;
}

/* A class's models are built the first time one of her ships is drawn and
 * freed once no ship of her class is left in the battle: all of them at once
 * would take over 4 MB, more than half the memory. */
static void free_model(ship_model_t *m)
{
    glDeleteLists(m->full, 1); glDeleteLists(m->low, 1); glDeleteLists(m->far, 1);
    for (int i = 0; i < m->c->nturrets; i++) { glDeleteLists(m->housing[i], 1); glDeleteLists(m->barrels[i], 1); }
    m->c = NULL;
}

void ships_trim_models(void)
{
    bool used[NUM_CLASSES] = { false }, freed = false;
    for (int i = 0; i < num_ships; i++) if (ships[i].c) used[ships[i].c->idx] = true;
    for (int k = 0; k < NUM_CLASSES; k++)
        if (models[k].c && !used[k]) { free_model(&models[k]); freed = true; }
    /* GL frees a list only once the RSP is done with it: wait for that, so a
     * new battle's models don't have to fit beside the last one's */
    if (freed) rspq_wait();
}

/* a refit shares her class's hull and turrets (only her guns' fit differs) */
static const ship_model_t *model_for(const shipclass_t *c)
{
    ship_model_t *m = &models[c->idx];
    if (!m->c) build_model(&SHIPS[c->idx]);
    return m;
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
    } else if (c->type == TYPE_SS) {
        sink_y = -fminf(s->depth, 4.0f) * 0.1f;     /* diving: going under, until awash (render.c draws her below that) */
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
            glTranslatef(0.0f, 0.4f * fmaxf(K, 0.5f), td->d * 0.4f);
            glRotatef(-RAD2DEG(s->cur_elev), 1.0f, 0.0f, 0.0f);
            glCallList(m->barrels[i]);
            glPopMatrix();
        }
    }
    glPopMatrix();
}
