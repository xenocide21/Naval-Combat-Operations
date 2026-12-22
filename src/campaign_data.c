/*
 * Naval Combat Operations - the campaign's battles, in date order within
 * each theater. Ships, their order and where they were come from the
 * battles' Wikipedia articles and orders of battle; CAMPAIGN.md lists the
 * sources, what was left out (ten ships at most in a battle) and what is the
 * game's own. Positions are km east and north of the map's centre, headings
 * in degrees (0 = north), speeds in knots.
 *
 * Each side has its own objective. The side that won in history has what it
 * did that day; the other side's is how the day could have gone its way,
 * and its ending tells that story. Scripted events set the battle up as it
 * was (Bismarck's jammed rudders, Fuso's torpedo hits).
 */
#include <stddef.h>
#include "campaign.h"

#define KGV        (NAT_UK * 5 + TYPE_BB)
#define BELFAST    (NAT_UK * 5 + TYPE_CR)
#define TRIBAL     (NAT_UK * 5 + TYPE_DD)     /* Tartar's class */
#define ARK_ROYAL  (NAT_UK * 5 + TYPE_CV)
#define BISMARCK   (NAT_DE * 5 + TYPE_BB)
#define P_EUGEN    (NAT_DE * 5 + TYPE_CR)     /* Hipper class: Admiral Hipper is hull 1 */
#define Z1         (NAT_DE * 5 + TYPE_DD)
#define U47        (NAT_DE * 5 + TYPE_SS)     /* Type VIIB: U-48 is hull 1 */
#define FLETCHER   (NAT_US * 5 + TYPE_DD)
#define ESSEX      (NAT_US * 5 + TYPE_CV)
#define YAMATO     (NAT_JP * 5 + TYPE_BB)
#define MOGAMI     (NAT_JP * 5 + TYPE_CR)
#define KAGERO     (NAT_JP * 5 + TYPE_DD)     /* Yukikaze's class */
#define AKAGI      (NAT_JP * 5 + TYPE_CV)
#define S(c, h, e, n, hd, kn)              { (uint8_t)(c), (uint8_t)(h), e, n, hd, kn, 0, 0, 0 }
#define SO(c, h, e, n, hd, kn, o, ox, oz)  { (uint8_t)(c), (uint8_t)(h), e, n, hd, kn, (uint8_t)((o) + 1), ox, oz }
#define R(c, h)                            { (uint8_t)(c), (uint8_t)(h), 0, 0, 0, 0, 0, 0, 0 }
#define B(k) (1u << (k))
/* objectives */
#define SINK(m, nd, tx)                 { .kind = OBJ_SINK, .mask = (m), .need = (nd), .text = tx }
#define SURVIVE(m, nd, e, n, tx)        { .kind = OBJ_SURVIVE, .mask = (m), .need = (nd), .gx = e, .gz = n, .text = tx }
#define REACH(k, pr, af, e, n, r, tx)   { .kind = OBJ_REACH, .key = (k), .pre = (pr), .after_min = af, .gx = e, .gz = n, .r_km = r, .text = tx }
#define CAPTURE(m, tx)                  { .kind = OBJ_CAPTURE, .mask = (m), .text = tx }
/* events: at a time, or after a ship (side, number) is hit or sunk */
#define AT(t)            t, W_TIME, 0, 0
#define ON_HIT(t, s, k)  t, W_HIT, s, k
#define ON_SUNK(t, s, k) t, W_SUNK, s, k
#define MSG(when, side, tx)                  { when, CE_MSG, side, 0, 0, 0, 0, 0, tx }
#define EV(when, kind, s, k, ts, tk, a, b, tx) { when, kind, s, k, ts, tk, a, b, tx }

/* map indexes in src/maps.c (tools/genmaps.py) */
enum { MAP_RIVER_PLATE = 3, MAP_DENMARK, MAP_NORTH_CAPE, MAP_MIDWAY, MAP_IRONBOTTOM, MAP_SAMAR,
       MAP_SCAPA, MAP_BREST, MAP_BARENTS, MAP_BLANCO, MAP_SURIGAO, MAP_ECS };
#define NEV(a) .ev = a, .nev = (uint8_t)(sizeof(a) / sizeof(a[0]))

/* ------------------------------------------------------------ the events */

static const cevent_t EV_SCAPA[] = {
    MSG(AT(0.0f), 2, "00:55  U-47 IS INSIDE SCAPA FLOW"),
    EV(AT(0.0f), CE_SPEED, 0, 0, 0, 0, 0.0f, 0, NULL),                 /* Royal Oak had no steam up */
    /* 00:58: Prien's first salvo; one torpedo hit the bow (or the anchor cable) */
    EV(AT(0.3f), CE_TORP, 0, 0, 0, 0, 280.0f, 0.05f, "00:58  U-47'S FIRST SALVO: ONE HIT FORWARD"),
    MSG(ON_HIT(0.1f, 0, 0), 0, "AN EXPLOSION FORWARD. IS IT THE PAINT STORE?"),
    /* the game's own: no destroyers were raising steam that night (CAMPAIGN.md) */
    EV(ON_HIT(3.0f, 0, 0), CE_ORDER, 0, 1, 0, 0, AO_FIGHT, -1, "THE ALARM! DESTROYERS RAISE STEAM AT LYNESS"),
    EV(ON_HIT(3.0f, 0, 0), CE_ORDER, 0, 2, 0, 0, AO_FIGHT, -1, NULL),
    /* the game's own too: Royal Oak had no steam up and never moved. Here her
     * stokers get one boiler going, so a captain who sails her can manoeuvre
     * a little (the computer keeps her at anchor) */
    EV(ON_HIT(4.0f, 0, 0), CE_SPEED, 0, 0, 0, 0, 0.3f, 1, "ROYAL OAK HAS STEAM ON ONE BOILER"),
};
static const cevent_t EV_PLATE[] = {
    MSG(AT(0.0f), 2, "06:14  SMOKE SIGHTED TO THE NORTH-WEST"),
    MSG(AT(0.3f), 0, "EXETER TURNS AWAY TO SPLIT HER FIRE"),
};
static const cevent_t EV_DENMARK[] = {
    MSG(AT(0.0f), 2, "05:37  THE ENEMY IS SIGHTED, 17 MILES"),
    /* Hood took the leading ship for Bismarck and opened on Prinz Eugen */
    EV(AT(0.0f), CE_PRIO, 0, 0, 1, 1, 0, 1, NULL),
    MSG(AT(0.2f), 0, "HOLLAND IS CLOSING AT SPEED, BOWS ON"),
    EV(AT(0.4f), CE_TURRET, 0, 1, 0, 0, 0, 1.5f, "PRINCE OF WALES: A GUN OF A TURRET FAILS"),
    EV(AT(1.2f), CE_PRIO, 0, 0, 1, 0, 0, 1, "HOOD SHIFTS HER FIRE TO BISMARCK"),
    EV(AT(2.0f), CE_TURRET, 0, 1, 0, 0, 2, 3.0f, "PRINCE OF WALES: Y TURRET JAMS"),
};
static const cevent_t EV_BISMARCK[] = {
    /* 15 Swordfish attacked and two torpedoes hit: the scripted hit is the one that mattered */
    MSG(AT(0.0f), 2, "20:47  ARK ROYAL'S SWORDFISH ATTACK"),
    EV(AT(0.8f), CE_TORP, 1, 0, 0, 0, 176.0f, 0.97f, "A TORPEDO HITS BISMARCK RIGHT AFT"),
    EV(AT(0.8f), CE_JAM, 1, 0, 0, 0, -0.35f, 4.0f, "HER RUDDERS ARE JAMMED 12 DEGREES TO PORT"),
    EV(AT(0.8f), CE_SPEED, 1, 0, 0, 0, 0.65f, 0, NULL),
    MSG(AT(2.0f), 0, "TOVEY: KGV AND RODNEY CLOSING FROM THE NW"),
    MSG(AT(2.5f), 1, "DIVERS WORK IN THE FLOODED STEERING ROOM"),
    MSG(AT(4.0f), 2, "BISMARCK'S RUDDERS ARE FREE"),
};
static const cevent_t EV_BARENTS[] = {
    MSG(AT(0.0f), 2, "09:15  OBDURATE SIGHTS DESTROYERS ASTERN"),
    MSG(AT(0.5f), 1, "ORDERS: DO NOT RISK THE HEAVY SHIPS"),
    MSG(AT(4.0f), 0, "FORCE R IS COMING DOWN FROM THE NORTH"),
};
static const cevent_t EV_NORTH_CAPE[] = {
    MSG(AT(0.0f), 2, "16:17  DUKE OF YORK HAS HER ON RADAR"),
    MSG(AT(0.3f), 0, "BELFAST WILL ILLUMINATE WITH STAR SHELL"),
    /* Fraser held his destroyers with Duke of York until her shells had
     * slowed Scharnhorst, then sent them in with torpedoes */
    EV(ON_HIT(2.0f, 1, 0), CE_ORDER, 0, 4, 0, 0, AO_FIGHT, -1, "FRASER: DESTROYERS, ATTACK WITH TORPEDOES"),
    EV(ON_HIT(2.0f, 1, 0), CE_ORDER, 0, 5, 0, 0, AO_FIGHT, -1, NULL),
    EV(ON_HIT(2.0f, 1, 0), CE_ORDER, 0, 6, 0, 0, AO_FIGHT, -1, NULL),
};
static const cevent_t EV_U505[] = {
    MSG(AT(0.0f), 2, "11:09  CHATELAIN HAS A SONAR CONTACT"),
    MSG(AT(0.2f), 0, "GALLERY: AWAY ALL BOARDERS WHEN SHE SURFACES"),
    /* 11:21: Chatelain's depth charges caught her before she could get deep
     * and holed her. Here they hole her only if she is still shallower than
     * 100 m: at her 230 m test depth no US charge of 1944 could reach her
     * (Mark 6 to 91 m, Mark 9 to 183 m: NavWeaps) */
    EV(AT(2.5f), CE_HOLE, 1, 0, 0, 0, 100.0f, 0, "11:21  U-505 IS HOLED: SHE MUST SURFACE"),
};
static const cevent_t EV_MIDWAY[] = {
    MSG(AT(0.0f), 2, "07:00  STRIKES ARE LAUNCHING ON BOTH SIDES"),
    MSG(AT(1.0f), 1, "TONE'S SCOUT REPORTS TEN ENEMY SHIPS"),
    /* 09:20-10:20: the torpedo squadrons (Hornet's VT-8, Enterprise's VT-6,
     * Yorktown's VT-3) attacked first and were nearly wiped out, but they
     * drew the Japanese fighters down to sea level */
    EV(AT(3.0f), CE_STRIKE, 0, 2, 1, 1, AC_TORPEDO, 12, "09:20  TORPEDO EIGHT ATTACKS ALONE"),
    EV(AT(3.3f), CE_STRIKE, 0, 1, 1, 0, AC_TORPEDO, 12, NULL),
    EV(AT(3.6f), CE_STRIKE, 0, 0, 1, 3, AC_TORPEDO, 12, NULL),
    /* 10:22: the dive bombers from Enterprise and Yorktown that found the
     * carriers rearming, in five minutes; game times are shortened */
    EV(AT(4.0f), CE_STRIKE, 0, 0, 1, 0, AC_DIVE, 12, "10:22  McCLUSKY'S DAUNTLESSES DIVE"),
    EV(AT(4.2f), CE_STRIKE, 0, 1, 1, 1, AC_DIVE, 12, NULL),
    EV(AT(4.4f), CE_STRIKE, 0, 2, 1, 3, AC_DIVE, 12, NULL),             /* Soryu */
    /* Hiryu's first strike: 18 Vals, flown as two groups (a flight holds 12) */
    EV(AT(6.0f), CE_STRIKE, 1, 2, 0, 0, AC_DIVE, 12, "12:05  HIRYU'S BOMBERS FIND YORKTOWN"),
    EV(AT(6.1f), CE_STRIKE, 1, 2, 0, 0, AC_DIVE, 6, NULL),
    EV(AT(8.0f), CE_STRIKE, 1, 2, 0, 0, AC_TORPEDO, 10, "14:30  HIRYU'S TORPEDO PLANES ATTACK"),
    EV(AT(9.0f), CE_STRIKE, 0, 0, 1, 2, AC_DIVE, 12, "17:00  ENTERPRISE'S BOMBERS FIND HIRYU"),
};
static const cevent_t EV_SAVO[] = {
    MSG(AT(0.0f), 2, "01:38  CHOKAI'S LOOKOUTS SIGHT THE ALLIES"),
    EV(AT(0.0f), CE_BLIND, 0, 0, 0, 0, 3.0f, 0, NULL),       /* SC radar lost them against Savo's land echo */
    /* Condition II: half the crews at their stations; the northern group's
     * captains were asleep when the firing began */
    EV(AT(0.2f), CE_TURRET, 0, 1, 0, 0, 0, 1.75f, "CONDITION II: HALF THE GUNS ARE MANNED"),
    EV(AT(0.2f), CE_TURRET, 0, 2, 0, 0, 0, 1.75f, NULL),
    EV(AT(0.2f), CE_TURRET, 0, 3, 0, 0, 0, 1.75f, NULL),
    EV(AT(0.5f), CE_TORP, 0, 0, 0, 0, 490.0f, 0.6f, "01:44  A TORPEDO AND SHELLS HIT CANBERRA"),
    EV(AT(0.5f), CE_SPEED, 0, 0, 0, 0, 0.0f, 0, "CANBERRA IS DEAD IN THE WATER, LISTING"),
};
static const cevent_t EV_GUADALCANAL[] = {
    MSG(AT(0.0f), 2, "23:00  WASHINGTON HAS RADAR CONTACT"),
    /* Lee held his battleships' fire while the contacts merged with Savo's
     * echo; Washington opened on Kirishima at 8,400 yards */
    EV(AT(0.0f), CE_BLIND, 0, 0, 0, 0, 4.6f, 0, NULL),
    MSG(AT(0.3f), 0, "LEE: HOLD FIRE UNTIL THE TARGET IS CLEAR"),
    /* 23:33: a breaker tripped and South Dakota lost power: her radar, her
     * turrets' power, her lights. Illuminated, she took 26 hits */
    EV(AT(4.6f), CE_TURRET, 0, 1, 0, 0, 0, 2.5f, "23:33  SOUTH DAKOTA LOSES ALL POWER"),
    EV(AT(4.6f), CE_TURRET, 0, 1, 0, 0, 1, 2.5f, NULL),
    EV(AT(4.6f), CE_TURRET, 0, 1, 0, 0, 2, 2.5f, NULL),
};
static const cevent_t EV_TASSAFARONGA[] = {
    MSG(AT(0.0f), 2, "23:06  RADAR CONTACT AT 23,000 YARDS"),
    MSG(AT(0.3f), 1, "TANAKA: CANCEL THE SUPPLY DROP. ATTACK!"),
    EV(AT(2.5f), CE_TORP, 0, 0, 0, 0, 490.0f, 0.05f, "23:27  A LONG LANCE TAKES MINNEAPOLIS'S BOW"),
    EV(AT(2.7f), CE_TORP, 0, 1, 0, 0, 490.0f, 0.1f, "NEW ORLEANS IS HIT FORWARD: HER BOW IS GONE"),
};
static const cevent_t EV_SURIGAO[] = {
    MSG(AT(0.0f), 2, "03:00  THE DESTROYERS ATTACK DOWN THE STRAIT"),
    EV(AT(0.4f), CE_TORP, 1, 1, 0, 0, 224.0f, 0.55f, "03:09  MELVIN'S TORPEDO HITS FUSO"),
    EV(AT(0.5f), CE_TORP, 1, 1, 0, 0, 224.0f, 0.35f, NULL),
    EV(AT(0.5f), CE_SPEED, 1, 1, 0, 0, 0.3f, 0, "FUSO FALLS OUT OF LINE, BURNING"),
    /* Oldendorf held his battle line's fire until 03:51, at 20,800 yards */
    EV(AT(0.0f), CE_BLIND, 0, 0, 0, 0, 3.2f, 0, NULL),
    MSG(AT(1.0f), 0, "OLDENDORF'S BATTLE LINE IS CROSSING THE T"),
    /* DesRon 56 went in with torpedoes once the battle line had opened fire */
    EV(ON_HIT(1.0f, 1, 0), CE_ORDER, 0, 5, 0, 0, AO_FIGHT, -1, "DESRON 56: NEWCOMB AND LEARY ATTACK"),
    EV(ON_HIT(1.0f, 1, 0), CE_ORDER, 0, 6, 0, 0, AO_FIGHT, -1, NULL),
};
static const cevent_t EV_SAMAR[] = {
    MSG(AT(0.0f), 2, "06:59  YAMATO OPENS FIRE"),
    MSG(AT(0.3f), 0, "EVANS TAKES JOHNSTON IN ALONE"),
    /* Taffy 3's and Taffy 2's Avengers and Wildcats, from carriers off the map */
    EV(AT(1.5f), CE_STRIKE, 0, 0, 1, 3, AC_TORPEDO, 8, "TAFFY 2'S AVENGERS GO FOR THE CRUISERS"),
    EV(AT(3.0f), CE_STRIKE, 0, 1, 1, 4, AC_TORPEDO, 8, NULL),
    EV(AT(5.0f), CE_STRIKE, 0, 0, 1, 1, AC_TORPEDO, 8, "MORE AIRCRAFT: KONGO IS UNDER ATTACK"),
    EV(AT(7.0f), CE_STRIKE, 0, 1, 1, 0, AC_TORPEDO, 8, NULL),
};
static const cevent_t EV_TENGO[] = {
    EV(AT(0.0f), CE_STRIKE, 0, 0, 1, 0, AC_DIVE, 12, "12:32  THE FIRST WAVE: 280 AIRCRAFT"),
    EV(AT(0.3f), CE_STRIKE, 0, 1, 1, 0, AC_TORPEDO, 12, NULL),
    EV(AT(3.0f), CE_STRIKE, 0, 2, 1, 0, AC_TORPEDO, 12, "13:33  THE SECOND WAVE"),
    EV(AT(3.3f), CE_STRIKE, 0, 0, 1, 0, AC_TORPEDO, 12, NULL),
    EV(AT(3.5f), CE_STRIKE, 0, 1, 1, 0, AC_DIVE, 12, NULL),
    EV(AT(6.0f), CE_STRIKE, 0, 1, 1, 0, AC_TORPEDO, 12, "14:00  THE LAST WAVE: AIM FOR HER PORT SIDE"),
    EV(AT(6.3f), CE_STRIKE, 0, 2, 1, 0, AC_TORPEDO, 12, NULL),
    EV(AT(6.6f), CE_STRIKE, 0, 0, 1, 0, AC_DIVE, 4, NULL),
    MSG(AT(1.0f), 1, "YAMATO HAS FUEL FOR ONE WAY ONLY"),
};

/* ------------------------------------------------------------ the battles */

const cbattle_t CAMP[] = {
    /* ------------------------------------------------------------ Atlantic */
    { .id = 6, .name = "SCAPA FLOW", .date = "14 OCTOBER 1939", .place = "THE HOME FLEET'S ANCHORAGE, ORKNEY",
      .theater = TH_ATLANTIC, .map = MAP_SCAPA, .night = true,
      .brief = { { "ROYAL OAK LIES AT ANCHOR IN SCAPA FLOW,", "SAFE BEHIND ITS BOOMS AND BLOCKSHIPS.", "OR SO THE ADMIRALTY BELIEVES." },
                 { "PRIEN HAS TAKEN U-47 IN THROUGH KIRK", "SOUND ON THE SURFACE, PAST THE BLOCK-", "SHIPS. A BATTLESHIP LIES AHEAD." } },
      .obj = { SINK(B(0), 1, "SINK U-47, OR KEEP ROYAL OAK AFLOAT"),
               REACH(0, B(0), 0.0f, 13.6f, 8.8f, 2.0f, "SINK ROYAL OAK, THEN OUT BY KIRK SOUND") },
      .limit_min = 13.0f, .tout = 0, .hist = 1,
      .epi = { { "U-47 NEVER LEFT THE FLOW. KIRK SOUND", "WAS BLOCKED FOR GOOD." },
               { "ROYAL OAK SANK IN 13 MINUTES; 835 OF HER", "CREW DIED. PRIEN WAS FETED IN BERLIN." } },
      .n = { 3, 1 },
      .ships = { { SO(CL_REVENGE, 0, 7.0f, 7.5f, 60, 0, AO_HOLD, 0, 0), SO(TRIBAL, 1, -4.0f, -5.0f, 45, 0, AO_HOLD, 0, 0),
                   SO(TRIBAL, 2, -3.0f, -5.6f, 45, 0, AO_HOLD, 0, 0) },
                 { S(U47, 0, 7.9f, 8.4f, 250, 6) } },
      NEV(EV_SCAPA), .reward = { R(CL_REVENGE, 0), R(U47, 1) }, .bonus = 2000 },
    { .id = 0, .name = "THE RIVER PLATE", .date = "13 DECEMBER 1939", .place = "OFF THE RIVER PLATE ESTUARY",
      .theater = TH_ATLANTIC, .map = MAP_RIVER_PLATE,
      .brief = { { "COMMODORE HARWOOD'S CRUISERS HAVE", "FOUND THE RAIDER GRAF SPEE. SINK HER", "OR DRIVE HER INTO NEUTRAL PORT." },
                 { "GRAF SPEE HAS SUNK NINE MERCHANTMEN.", "THREE BRITISH CRUISERS CLOSE IN.", "BREAK OUT EAST TO THE OPEN SEA." } },
      .obj = { SINK(B(0), 1, "SINK GRAF SPEE OR HOLD HER FOR 12 MIN"),
               REACH(0, 0, 0.0f, 27.0f, 11.0f, 4.0f, "BREAK OUT EAST TO THE OPEN ATLANTIC") },
      .limit_min = 12.0f, .tout = 0, .hist = 0,
      .epi = { { "GRAF SPEE PUT INTO MONTEVIDEO. ON 17", "DECEMBER LANGSDORFF SCUTTLED HER." },
               { "GRAF SPEE SHOOK OFF THE CRUISERS AND", "RAIDED ON INTO THE SOUTH ATLANTIC." } },
      .n = { 3, 1 },
      .ships = { { S(CL_YORK, 0, -16, -15, 60, 25), S(CL_LEANDER, 0, -8, -19, 60, 25), S(CL_LEANDER, 1, -6.5f, -20, 60, 25) },
                 { S(CL_DEUTSCHLAND, 0, 0, 12, 90, 26) } },
      NEV(EV_PLATE), .reward = { R(CL_YORK, 0), R(CL_DEUTSCHLAND, 0) }, .bonus = 2000 },
    { .id = 1, .name = "THE DENMARK STRAIT", .date = "24 MAY 1941", .place = "DENMARK STRAIT, OFF THE GREENLAND ICE",
      .theater = TH_ATLANTIC, .map = MAP_DENMARK,
      .brief = { { "BISMARCK AND PRINZ EUGEN ARE BREAKING", "OUT INTO THE ATLANTIC. HOOD AND", "PRINCE OF WALES MUST STOP THEM." },
                 { "OPERATION RHEINUEBUNG. TWO BRITISH", "CAPITAL SHIPS BAR THE WAY SOUTH.", "SINK THE MIGHTY HOOD." } },
      .obj = { SINK(B(0), 1, "SINK BISMARCK BEFORE SHE BREAKS OUT"), SINK(B(0), 1, "SINK HOOD") },
      .limit_min = 30.0f, .tout = 1, .hist = 1,
      .epi = { { "BISMARCK SANK IN THE DENMARK STRAIT.", "RHEINUEBUNG WAS OVER BEFORE IT BEGAN." },
               { "HOOD BLEW UP AT 06:00. THREE OF HER", "1,418 MEN SURVIVED." } },
      .n = { 2, 2 },
      .ships = { { S(CL_HOOD, 0, 32, -31, 300, 28), S(KGV, 1, 32.5f, -32, 300, 28) },
                 { S(BISMARCK, 0, 0, 4, 220, 28), S(P_EUGEN, 0, -1.6f, 2.1f, 220, 28) } },
      NEV(EV_DENMARK), .reward = { R(KGV, 1), R(CL_HOOD, 0) }, .bonus = 3000 },
    { .id = 7, .name = "BISMARCK'S LAST BATTLE", .date = "26-27 MAY 1941", .place = "THE ATLANTIC, 550 KM WEST OF BREST",
      .theater = TH_ATLANTIC, .map = MAP_BREST,
      .brief = { { "ARK ROYAL'S SWORDFISH ARE GOING IN.", "SLOW BISMARCK DOWN AND BRING THE BATTLE", "FLEET IN BEFORE SHE REACHES FRANCE." },
                 { "TORPEDO BOMBERS OVERHEAD. IF YOUR", "RUDDERS HOLD, OR CAN BE FREED, RUN", "FOR FRANCE AND THE LUFTWAFFE'S COVER." } },
      .obj = { SINK(B(0), 1, "SINK BISMARCK"),
               REACH(0, 0, 4.0f, 18.0f, -6.0f, 6.0f, "FREE THE RUDDERS, THEN RUN FOR FRANCE") },
      .limit_min = 15.0f, .tout = 0, .hist = 0,
      .epi = { { "BISMARCK SANK AT 10:40 ON 27 MAY. 114 OF", "HER 2,200 MEN WERE SAVED." },
               { "BISMARCK REACHED ST. NAZAIRE UNDER THE", "LUFTWAFFE'S COVER, TO RAID AGAIN." } },
      .n = { 4, 1 },
      .ships = { { S(KGV, 0, -36.5f, 30, 120, 20), S(CL_NELSON, 0, -34.5f, 33, 120, 21), S(CL_COUNTY, 0, -10, 30, 150, 25),
                   S(CL_COUNTY, 1, 12, -30, 0, 25) },
                 { S(BISMARCK, 0, 0, 0, 330, 12) } },
      NEV(EV_BISMARCK), .reward = { R(CL_NELSON, 0), R(BISMARCK, 1) }, .bonus = 4000 },
    { .id = 8, .name = "THE BARENTS SEA", .date = "31 DECEMBER 1942", .place = "SOUTH OF BEAR ISLAND, ARCTIC TWILIGHT",
      .theater = TH_ATLANTIC, .map = MAP_BARENTS, .night = true,
      .brief = { { "CONVOY JW 51B IS BOUND FOR MURMANSK.", "CAPTAIN SHERBROOKE'S DESTROYERS MUST", "HOLD OFF A HEAVY CRUISER AND LUETZOW." },
                 { "OPERATION REGENBOGEN. HIPPER DRAWS THE", "ESCORT OFF; LUETZOW FALLS ON THE", "CONVOY FROM THE SOUTH. SINK IT." } },
      .obj = { SURVIVE(B(1) | B(2), 2, 46.0f, -3.0f, "BRING BOTH MERCHANTMEN THROUGH, 12 MIN"),
               SINK(B(1) | B(2), 1, "SINK A MERCHANTMAN OF THE CONVOY") },
      .limit_min = 12.0f, .tout = 0, .hist = 0,
      .epi = { { "ALL 14 MERCHANTMEN REACHED RUSSIA.", "HITLER RAGED; RAEDER RESIGNED." },
               { "JW 51B WAS SCATTERED. THE ARCTIC ROUTE", "TO RUSSIA CLOSED FOR THE WINTER." } },
      .n = { 7, 3 },
      .ships = { { S(CL_O_CLASS, 0, 5, 2, 90, 25), S(CL_LIBERTY, 0, 0, -3, 90, 9), S(CL_LIBERTY, 1, -1.5f, -4.5f, 90, 9),
                   S(CL_O_CLASS, 1, 6, -6, 90, 20), S(CL_O_CLASS, 3, -3, 3, 90, 20),
                   S(CL_SOUTHAMPTON, 0, -8, 34, 180, 31), S(CL_FIJI, 0, -6, 35, 180, 31) },
                 { S(P_EUGEN, 1, 6, 20, 180, 28), S(CL_DEUTSCHLAND, 2, 36.5f, -31.2f, 300, 24), S(Z1, 5, 8, 19, 180, 30) } },
      NEV(EV_BARENTS), .reward = { R(CL_O_CLASS, 0), R(CL_DEUTSCHLAND, 2) }, .bonus = 3500 },
    { .id = 2, .name = "THE NORTH CAPE", .date = "26 DECEMBER 1943", .place = "THE BARENTS SEA, OFF THE NORTH CAPE",
      .theater = TH_ATLANTIC, .map = MAP_NORTH_CAPE, .night = true,
      .brief = { { "SCHARNHORST IS OUT AFTER CONVOY JW 55B.", "DUKE OF YORK CLOSES FROM THE SOUTH-", "WEST IN THE ARCTIC NIGHT. SINK HER." },
                 { "THE CONVOY WAS A TRAP. A BATTLESHIP", "AND FOUR CRUISERS ARE CLOSING.", "RUN FOR ALTENFJORD." } },
      .obj = { SINK(B(0), 1, "SINK SCHARNHORST"),
               /* Altenfjord lay to the south-west, past Duke of York: Scharnhorst
                * turned away east and for a time outran her */
               REACH(0, 0, 0.0f, 26.0f, -15.5f, 6.0f, "BREAK AWAY SOUTH-EAST TO THE COAST") },
      .limit_min = 14.0f, .tout = 1, .hist = 0,
      .epi = { { "SCHARNHORST SANK AT 19:45. 36 OF HER", "1,968 MEN WERE PULLED FROM THE SEA." },
               { "SCHARNHORST REACHED ALTENFJORD. THE", "ARCTIC CONVOYS STILL HAD HER TO FEAR." } },
      .n = { 7, 1 },
      .ships = { { S(KGV, 2, -24, -18, 60, 24), S(CL_FIJI, 0, -24.5f, -19, 60, 24), S(BELFAST, 0, 12, 22, 180, 24),
                   S(CL_COUNTY, 0, 13, 23, 180, 24), SO(CL_S_CLASS, 0, -26, -16, 60, 24, AO_ESCORT, 0, 0),
                   SO(CL_S_CLASS, 1, -23, -20, 60, 24, AO_ESCORT, 0, 0), SO(CL_S_CLASS, 2, -22, -16, 60, 24, AO_ESCORT, 0, 0) },
                 { S(CL_SCHARNHORST, 0, 0, 5, 160, 26) } },
      NEV(EV_NORTH_CAPE), .reward = { R(KGV, 2), R(CL_SCHARNHORST, 0) }, .bonus = 3000 },
    { .id = 9, .name = "U-505", .date = "4 JUNE 1944", .place = "OFF CAPE BLANCO, FRENCH WEST AFRICA",
      .theater = TH_ATLANTIC, .map = MAP_BLANCO,
      .brief = { { "TASK GROUP 22.3 HAS A U-BOAT. CAPTAIN", "GALLERY WANTS HER TAKEN, NOT SUNK:", "FORCE HER UP AND BOARD HER." },
                 { "U-505 IS HOMEWARD BOUND AND HUNTED.", "AN ESCORT CARRIER AND FOUR DESTROYER", "ESCORTS ARE OVERHEAD. GET AWAY NORTH." } },
      .obj = { CAPTURE(B(0), "FORCE U-505 UP AND BOARD HER"),
               REACH(0, 0, 0.0f, 0.0f, 34.0f, 5.0f, "SLIP AWAY NORTH, HOME TO LORIENT") },
      .limit_min = 15.0f, .tout = 1, .hist = 0,
      .epi = { { "PILLSBURY'S BOARDERS TOOK U-505 WITH", "HER ENIGMA AND CODE BOOKS." },
               { "U-505 SHOOK OFF THE HUNTER-KILLER", "GROUP AND REACHED LORIENT." } },
      .n = { 5, 1 },
      .ships = { { S(CL_CASABLANCA, 6, -10, -10, 0, 15), S(CL_EDSALL, 0, -4, 8, 20, 18), S(CL_EDSALL, 1, 2, 9, 340, 18),
                   S(CL_EDSALL, 2, -8, 6, 20, 18), S(CL_EDSALL, 3, 6, 5, 340, 18) },
                 { S(CL_IXC, 0, 0, 14, 0, 6) } },
      NEV(EV_U505), .reward = { R(CL_CASABLANCA, 6), R(CL_IXC, 0) }, .bonus = 4000 },

    /* ------------------------------------------------------------- Pacific */
    { .id = 3, .name = "MIDWAY", .date = "4 JUNE 1942", .place = "NORTH OF MIDWAY ATOLL",
      .theater = TH_PACIFIC, .map = MAP_MIDWAY,
      .brief = { { "CODEBREAKERS HAVE GIVEN US THE ENEMY'S", "PLAN. FOUR CARRIERS ARE STRIKING", "MIDWAY. FIND THEM AND SINK THEM." },
                 { "THE KIDO BUTAI STRIKES MIDWAY. AMERICAN", "CARRIERS MAY BE NEAR. FIND THEM", "BEFORE THEY FIND YOU." } },
      .obj = { SINK(B(0) | B(1) | B(2) | B(3), 3, "SINK THREE OF THE FOUR CARRIERS"),
               SINK(B(0) | B(1) | B(2), 1, "SINK A CARRIER BEFORE YOU LOSE THREE") },
      .limit_min = 18.0f, .tout = 0, .hist = 0,
      .epi = { { "FOUR CARRIERS LOST IN A DAY. THE", "KIDO BUTAI NEVER RECOVERED." },
               { "THE AMERICAN CARRIERS WENT DOWN.", "MIDWAY FELL; HAWAII LAY OPEN." } },
      .n = { 3, 7 },
      .ships = { { S(CL_YORKTOWN, 0, 32, 33, 240, 25), S(CL_YORKTOWN, 1, 25, 25, 240, 25), S(CL_YORKTOWN, 2, 22, 30, 240, 25) },
                 { S(AKAGI, 0, -25, 16, 135, 24), S(CL_KAGA, 0, -23, 14, 135, 24), S(CL_HIRYU, 0, -28, 19, 135, 24),
                   S(CL_SORYU, 0, -26, 20, 135, 24), SO(KAGERO, 1, -21, 18, 135, 24, AO_ESCORT, 0, 0), SO(KAGERO, 2, -27, 12, 135, 24, AO_ESCORT, 1, 0),
                   SO(KAGERO, 3, -30, 16, 135, 24, AO_ESCORT, 2, 0) } },
      NEV(EV_MIDWAY), .reward = { R(CL_YORKTOWN, 1), R(CL_HIRYU, 0) }, .bonus = 4000 },
    { .id = 10, .name = "SAVO ISLAND", .date = "9 AUGUST 1942", .place = "OFF SAVO ISLAND, AT NIGHT",
      .theater = TH_PACIFIC, .map = MAP_IRONBOTTOM, .night = true,
      .brief = { { "THE MARINES ARE ASHORE ON GUADALCANAL.", "TWO CRUISER GROUPS GUARD THE WAY PAST", "SAVO. THE NIGHT IS QUIET. TOO QUIET." },
                 { "ADMIRAL MIKAWA'S CRUISERS COME DOWN", "THE SLOT IN THE DARK. STRIKE THE", "ALLIED CRUISERS BEFORE THEY WAKE." } },
      .obj = { SINK(B(0) | B(1) | B(2) | B(3) | B(4), 3, "SINK THREE OF MIKAWA'S CRUISERS"),
               SINK(B(0) | B(1) | B(2) | B(3), 3, "SINK THREE ALLIED CRUISERS") },
      .limit_min = 25.0f, .tout = 2, .hist = 1,
      .epi = { { "MIKAWA'S CRUISERS WERE BROKEN AT SAVO.", "THE MARINES' SUPPLY SHIPS WERE SAFE." },
               { "FOUR ALLIED CRUISERS SANK: THE WORST", "DEFEAT IN A FAIR FIGHT THE USN SUFFERED." } },
      .n = { 4, 5 },
      .ships = { { S(CL_COUNTY, 2, -8, -8, 300, 12), S(CL_NEW_ORLEANS, 3, 6, 8, 45, 10), S(CL_NEW_ORLEANS, 4, 5, 7, 45, 10),
                   S(CL_NEW_ORLEANS, 2, 4, 6, 45, 10) },
                 { S(CL_TAKAO, 3, -11, 10, 120, 26), S(CL_AOBA, 0, -12, 11, 120, 26), S(CL_AOBA, 1, -13, 12, 120, 26),
                   S(CL_FURUTAKA, 0, -14, 13, 120, 26), S(CL_FURUTAKA, 1, -15, 14, 120, 26) } },
      NEV(EV_SAVO), .reward = { R(CL_NEW_ORLEANS, 3), R(CL_TAKAO, 3) }, .bonus = 3500 },
    { .id = 4, .name = "GUADALCANAL", .date = "14-15 NOVEMBER 1942", .place = "IRONBOTTOM SOUND, OFF SAVO ISLAND",
      .theater = TH_PACIFIC, .map = MAP_IRONBOTTOM, .night = true,
      .brief = { { "KIRISHIMA IS COMING DOWN PAST SAVO TO", "SHELL HENDERSON FIELD. WASHINGTON AND", "SOUTH DAKOTA MUST STOP HER." },
                 { "ADMIRAL KONDO'S FORCE WILL BOMBARD", "HENDERSON FIELD TONIGHT. BRING", "KIRISHIMA TO LUNGA POINT." } },
      .obj = { SINK(B(0), 1, "SINK KIRISHIMA"),
               REACH(0, 0, 0.0f, 14.0f, -10.0f, 6.0f, "BRING KIRISHIMA TO LUNGA POINT") },
      .limit_min = 14.0f, .tout = 0, .hist = 0,
      .epi = { { "WASHINGTON'S 16-INCH SHELLS WRECKED", "KIRISHIMA. HENDERSON FIELD WAS SAVED." },
               { "KIRISHIMA'S SHELLS FELL ON HENDERSON", "FIELD. THE MARINES' AIRCRAFT BURNED." } },
      .n = { 2, 3 },
      .ships = { { S(CL_NORTH_CAROLINA, 1, -4, -6, 270, 23), S(CL_SOUTH_DAKOTA, 0, -3.2f, -5.6f, 270, 23) },
                 { S(CL_KONGO, 3, 9, 20, 200, 18), S(CL_TAKAO, 1, 8, 18, 200, 18), S(CL_TAKAO, 0, 8.5f, 19, 200, 18) } },
      NEV(EV_GUADALCANAL), .reward = { R(CL_NORTH_CAROLINA, 1), R(CL_KONGO, 3) }, .bonus = 3500 },
    { .id = 11, .name = "TASSAFARONGA", .date = "30 NOVEMBER 1942", .place = "OFF TASSAFARONGA POINT, AT NIGHT",
      .theater = TH_PACIFIC, .map = MAP_IRONBOTTOM, .night = true,
      .brief = { { "TANAKA'S DESTROYERS ARE RUNNING SUPPLY", "DRUMS TO GUADALCANAL. ADMIRAL WRIGHT'S", "CRUISERS HAVE THEM ON RADAR." },
                 { "THE TOKYO EXPRESS. AMERICAN CRUISERS", "ARE COMING THROUGH LENGO CHANNEL.", "TURN AND FIRE YOUR LONG LANCES." } },
      .obj = { SINK(B(0) | B(1) | B(2), 2, "SINK TWO OF TANAKA'S DESTROYERS IN 9 MIN"),
               SINK(B(0) | B(1), 1, "SINK ONE OF THE AMERICAN CRUISERS") },
      .limit_min = 9.0f, .tout = 1, .hist = 1,
      .epi = { { "WRIGHT'S CRUISERS CAUGHT THE DESTROYERS", "BEFORE THEIR TORPEDOES COULD RUN." },
               { "TANAKA'S TORPEDOES SANK NORTHAMPTON AND", "CRIPPLED THREE CRUISERS FOR ONE SHIP." } },
      .n = { 3, 3 },
      .ships = { { S(CL_NEW_ORLEANS, 0, 15, 4, 290, 20), S(CL_NEW_ORLEANS, 1, 16, 5, 290, 20), S(FLETCHER, 0, 12, 3, 290, 25) },
                 { S(KAGERO, 8, -5, -12, 110, 30), SO(KAGERO, 9, -6, -12.5f, 110, 30, AO_GOTO, -42, -16), SO(KAGERO, 10, -7, -13, 110, 30, AO_GOTO, -42, -17) } },
      NEV(EV_TASSAFARONGA), .reward = { R(CL_NEW_ORLEANS, 0), R(KAGERO, 8) }, .bonus = 3500 },
    { .id = 12, .name = "SURIGAO STRAIT", .date = "25 OCTOBER 1944", .place = "SURIGAO STRAIT, AT NIGHT",
      .theater = TH_PACIFIC, .map = MAP_SURIGAO, .night = true,
      .brief = { { "NISHIMURA IS COMING UP THE STRAIT.", "OLDENDORF'S BATTLESHIPS, RAISED FROM", "PEARL HARBOR, WAIT ACROSS ITS MOUTH." },
                 { "BREAK THROUGH TO LEYTE GULF AND THE", "LANDING BEACHES. DESTROYERS AND PT", "BOATS LURK IN THE DARK AHEAD." } },
      .obj = { SINK(B(0), 1, "SINK YAMASHIRO"),
               REACH(0, 0, 0.0f, 0.0f, 20.0f, 6.0f, "BREAK THROUGH TO LEYTE GULF") },
      .limit_min = 18.0f, .tout = 0, .hist = 0,
      .epi = { { "THE LAST BATTLESHIP DUEL: OLDENDORF", "CROSSED THE T. YAMASHIRO AND FUSO SANK." },
               { "YAMASHIRO BROKE INTO LEYTE GULF AMONG", "THE TRANSPORTS OFF THE BEACHES." } },
      .n = { 7, 3 },
      .ships = { { SO(CL_COLORADO, 0, -2, 30, 90, 15, AO_HOLD, 0, 0), SO(CL_COLORADO, 1, -5, 30, 90, 15, AO_HOLD, 0, 0),
                   SO(CL_TENNESSEE, 0, 1, 30, 90, 15, AO_HOLD, 0, 0), SO(CL_TENNESSEE, 1, 4, 30, 90, 15, AO_HOLD, 0, 0), S(CL_NEW_ORLEANS, 0, -10, 25, 90, 15), SO(FLETCHER, 6, 3, 26, 180, 30, AO_ESCORT, 0, 0),
                   SO(FLETCHER, 7, 4, 27, 180, 30, AO_ESCORT, 2, 0) },
                 { S(CL_FUSO, 1, 0, -6, 0, 18), S(CL_FUSO, 0, 0, -10, 0, 18), S(MOGAMI, 0, -1.5f, -3, 0, 18) } },
      NEV(EV_SURIGAO), .reward = { R(CL_COLORADO, 0), R(CL_FUSO, 1) }, .bonus = 4000 },
    { .id = 5, .name = "OFF SAMAR", .date = "25 OCTOBER 1944", .place = "THE PHILIPPINE SEA, EAST OF SAMAR",
      .theater = TH_PACIFIC, .map = MAP_SAMAR,
      .brief = { { "TAFFY 3: SIX ESCORT CARRIERS AND THEIR", "SCREEN. KURITA'S BATTLESHIPS ARE ON", "THE HORIZON. HOLD THEM OFF." },
                 { "CENTRE FORCE HAS COME THROUGH THE SAN", "BERNARDINO STRAIT. AMERICAN CARRIERS", "LIE AHEAD. SINK THEM." } },
      .obj = { SURVIVE(B(0) | B(1), 1, 20.0f, -45.0f, "KEEP A CARRIER AFLOAT FOR 8 MINUTES"),
               SINK(B(0) | B(1), 2, "SINK BOTH ESCORT CARRIERS") },
      .limit_min = 8.0f, .tout = 0, .hist = 0,
      .epi = { { "KURITA TURNED AWAY. GAMBIER BAY, JOHNSTON,", "HOEL AND SAMUEL B. ROBERTS WERE LOST." },
               { "CENTRE FORCE SANK TAFFY 3 AND STEAMED", "ON INTO LEYTE GULF." } },
      .n = { 5, 5 },
      .ships = { { S(CL_CASABLANCA, 0, 10, 0, 90, 17), S(CL_CASABLANCA, 1, 12, 1, 90, 17), S(FLETCHER, 1, 8, -3, 90, 25),
                   S(FLETCHER, 2, 14, 3, 90, 25), S(FLETCHER, 3, 6, 2, 90, 25) },
                 { S(YAMATO, 0, -12, 27, 140, 24), S(CL_KONGO, 0, -9, 28, 140, 24), S(CL_KONGO, 2, -15, 25, 140, 24),
                   S(CL_TAKAO, 3, -4, 30, 140, 26), S(MOGAMI, 3, -2, 29, 140, 26) } },
      NEV(EV_SAMAR), .reward = { R(FLETCHER, 1), R(CL_KONGO, 0) }, .bonus = 5000 },
    { .id = 13, .name = "OPERATION TEN-GO", .date = "7 APRIL 1945", .place = "THE EAST CHINA SEA, SW OF KYUSHU",
      .theater = TH_PACIFIC, .map = MAP_ECS,
      .brief = { { "YAMATO IS AT SEA, BOUND FOR OKINAWA.", "TASK FORCE 58'S CARRIERS ARE LAUNCHING", "EVERYTHING THEY HAVE. SINK HER." },
                 { "A ONE-WAY VOYAGE: REACH OKINAWA AND", "BEACH YAMATO AS A FORTRESS. THERE", "WILL BE NO AIR COVER." } },
      .obj = { SINK(B(0), 1, "SINK YAMATO"),
               REACH(0, 0, 0.0f, 0.0f, 0.0f, 8.0f, "REACH OKINAWA, TO THE SOUTH") },
      .limit_min = 15.0f, .tout = 0, .hist = 0,
      .epi = { { "YAMATO BLEW UP AT 14:23. ABOUT 3,000", "OF HER CREW DIED WITH HER." },
               { "YAMATO RAN HERSELF ASHORE AT OKINAWA", "AND FOUGHT ON AS A FORTRESS." } },
      .n = { 3, 4 },
      .ships = { { S(ESSEX, 0, 42, -18, 0, 25), S(ESSEX, 1, 45, -22, 0, 25), S(ESSEX, 3, 40, -25, 0, 25) },
                 { S(YAMATO, 0, -5, 38, 200, 22), S(KAGERO, 0, -3, 40, 200, 22), S(KAGERO, 1, -7, 36, 200, 22),
                   S(KAGERO, 2, -4, 35, 200, 22) } },
      NEV(EV_TENGO), .reward = { R(ESSEX, 3), R(YAMATO, 1) }, .bonus = 5000 },
};
const int CAMP_N = (int)(sizeof(CAMP) / sizeof(CAMP[0]));
