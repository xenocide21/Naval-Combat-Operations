/*
 * Naval Combat Operations - the campaign's battles, in date order within
 * each theater. Ships, their order and where they were come from the
 * battles' Wikipedia articles and orders of battle; CAMPAIGN.md lists the
 * sources and what was left out (ten ships at most in a battle). Positions
 * are km east and north of the map's centre, headings in degrees (0 =
 * north), speeds in knots.
 */
#include "campaign.h"

#define KGV        (NAT_UK * 5 + TYPE_BB)
#define BELFAST    (NAT_UK * 5 + TYPE_CR)
#define BISMARCK   (NAT_DE * 5 + TYPE_BB)
#define P_EUGEN    (NAT_DE * 5 + TYPE_CR)
#define FLETCHER   (NAT_US * 5 + TYPE_DD)
#define YAMATO     (NAT_JP * 5 + TYPE_BB)
#define MOGAMI     (NAT_JP * 5 + TYPE_CR)
#define KAGERO     (NAT_JP * 5 + TYPE_DD)     /* Yukikaze's class */
#define AKAGI      (NAT_JP * 5 + TYPE_CV)
#define S(c, h, e, n, hd, kn) { (uint8_t)(c), (uint8_t)(h), e, n, hd, kn }

/* map indexes in src/maps.c (tools/genmaps.py) */
enum { MAP_RIVER_PLATE = 3, MAP_DENMARK, MAP_NORTH_CAPE, MAP_MIDWAY, MAP_IRONBOTTOM, MAP_SAMAR };

const cbattle_t CAMP[] = {
    /* ------------------------------------------------------------ Atlantic */
    { .name = "THE RIVER PLATE", .date = "13 DECEMBER 1939", .place = "OFF THE RIVER PLATE ESTUARY",
      .theater = TH_ATLANTIC, .map = MAP_RIVER_PLATE,
      .brief = { { "COMMODORE HARWOOD'S CRUISERS HAVE", "FOUND THE RAIDER GRAF SPEE. EXETER", "SPLITS AWAY TO DIVIDE HER FIRE." },
                 { "GRAF SPEE HAS SUNK NINE MERCHANTMEN.", "THREE BRITISH CRUISERS CLOSE IN.", "BREAK THROUGH OR SINK THEM." } },
      .obj = { OBJ_SINK_FLAG, OBJ_ESCAPE },
      .n = { 3, 1 },
      .ships = { { S(CL_YORK, 0, 0, -10, 60, 25), S(CL_LEANDER, 0, 5, -14, 60, 25), S(CL_LEANDER, 1, 6.5f, -15, 60, 25) },
                 { S(CL_DEUTSCHLAND, 0, 18, 5, 225, 24) } },
      .bonus = 2000 },
    { .name = "THE DENMARK STRAIT", .date = "24 MAY 1941", .place = "DENMARK STRAIT, OFF THE GREENLAND ICE",
      .theater = TH_ATLANTIC, .map = MAP_DENMARK,
      .brief = { { "BISMARCK AND PRINZ EUGEN ARE BREAKING", "OUT INTO THE ATLANTIC. HOOD AND", "PRINCE OF WALES MUST STOP THEM." },
                 { "OPERATION RHEINUEBUNG. TWO BRITISH", "CAPITAL SHIPS BAR THE WAY SOUTH.", "BRING BISMARCK THROUGH." } },
      .obj = { OBJ_SINK_FLAG, OBJ_ESCAPE },
      .n = { 2, 2 },
      .ships = { { S(CL_HOOD, 0, 18, -15, 300, 28), S(KGV, 1, 18.5f, -16, 300, 28) },
                 { S(BISMARCK, 0, 0, 4, 220, 28), S(P_EUGEN, 0, -1.6f, 2.1f, 220, 28) } },
      .bonus = 3000 },
    { .name = "THE NORTH CAPE", .date = "26 DECEMBER 1943", .place = "THE BARENTS SEA, OFF THE NORTH CAPE",
      .theater = TH_ATLANTIC, .map = MAP_NORTH_CAPE,
      .brief = { { "SCHARNHORST IS OUT AFTER CONVOY JW 55B.", "DUKE OF YORK CLOSES FROM THE SOUTH-", "WEST WHILE THE CRUISERS SHADOW HER." },
                 { "THE CONVOY WAS A TRAP. A BATTLESHIP", "AND FOUR CRUISERS ARE CLOSING.", "RUN FOR ALTENFJORD." } },
      .obj = { OBJ_SINK_FLAG, OBJ_ESCAPE },
      .n = { 7, 1 },
      .ships = { { S(KGV, 2, -8, -18, 20, 24), S(CL_FIJI, 0, -8.5f, -19, 20, 24), S(BELFAST, 0, 12, 18, 180, 24),
                   S(CL_COUNTY, 0, 13, 19, 180, 24), S(CL_S_CLASS, 0, -12, -12, 30, 30), S(CL_S_CLASS, 1, -3, -10, 30, 30),
                   S(CL_S_CLASS, 2, -2.4f, -10.5f, 30, 30) },
                 { S(CL_SCHARNHORST, 0, 0, 5, 160, 26) } },
      .bonus = 3000 },
    /* ------------------------------------------------------------- Pacific */
    { .name = "MIDWAY", .date = "4 JUNE 1942", .place = "NORTH OF MIDWAY ATOLL",
      .theater = TH_PACIFIC, .map = MAP_MIDWAY,
      .brief = { { "CODEBREAKERS HAVE GIVEN US THE ENEMY'S", "PLAN. FOUR CARRIERS ARE STRIKING", "MIDWAY. FIND THEM AND SINK THEM." },
                 { "THE KIDO BUTAI STRIKES MIDWAY. AMERICAN", "CARRIERS MAY BE NEAR. FIND THEM", "BEFORE THEY FIND YOU." } },
      .obj = { OBJ_SINK_CV, OBJ_SINK_CV },
      .n = { 3, 7 },
      .ships = { { S(CL_YORKTOWN, 0, 32, 33, 240, 25), S(CL_YORKTOWN, 1, 25, 25, 240, 25), S(CL_YORKTOWN, 2, 22, 30, 240, 25) },
                 { S(AKAGI, 0, -25, 16, 135, 24), S(CL_KAGA, 0, -23, 14, 135, 24), S(CL_HIRYU, 0, -28, 19, 135, 24),
                   S(CL_SORYU, 0, -26, 20, 135, 24), S(KAGERO, 1, -21, 18, 135, 24), S(KAGERO, 2, -27, 12, 135, 24),
                   S(KAGERO, 3, -30, 16, 135, 24) } },
      .bonus = 4000 },
    { .name = "GUADALCANAL", .date = "14-15 NOVEMBER 1942", .place = "IRONBOTTOM SOUND, OFF SAVO ISLAND",
      .theater = TH_PACIFIC, .map = MAP_IRONBOTTOM,
      .brief = { { "KIRISHIMA IS COMING DOWN PAST SAVO TO", "SHELL HENDERSON FIELD. WASHINGTON AND", "SOUTH DAKOTA MUST STOP HER." },
                 { "ADMIRAL KONDO'S FORCE WILL BOMBARD", "HENDERSON FIELD TONIGHT. BRING", "KIRISHIMA TO LUNGA POINT." } },
      .obj = { OBJ_SINK_FLAG, OBJ_REACH },
      .reach_e = 21.0f, .reach_n = -30.0f, .reach_name = "LUNGA POINT",
      .n = { 2, 3 },
      .ships = { { S(CL_NORTH_CAROLINA, 1, -4, -6, 270, 23), S(CL_SOUTH_DAKOTA, 0, -3.2f, -5.6f, 270, 23) },
                 { S(CL_KONGO, 3, 9, 14, 200, 18), S(CL_TAKAO, 1, 8, 12, 200, 18), S(CL_TAKAO, 0, 8.5f, 13, 200, 18) } },
      .bonus = 3500 },
    { .name = "OFF SAMAR", .date = "25 OCTOBER 1944", .place = "THE PHILIPPINE SEA, EAST OF SAMAR",
      .theater = TH_PACIFIC, .map = MAP_SAMAR,
      .brief = { { "TAFFY 3: SIX ESCORT CARRIERS AND THEIR", "SCREEN. KURITA'S BATTLESHIPS ARE ON", "THE HORIZON. HOLD THEM OFF." },
                 { "CENTRE FORCE HAS COME THROUGH THE SAN", "BERNARDINO STRAIT. AMERICAN CARRIERS", "LIE AHEAD. SINK THEM." } },
      .obj = { OBJ_SURVIVE, OBJ_SINK_CV }, .time_min = 25.0f,
      .n = { 5, 5 },
      .ships = { { S(CL_CASABLANCA, 0, 10, 0, 90, 17), S(CL_CASABLANCA, 1, 12, 1, 90, 17), S(FLETCHER, 1, 8, -3, 90, 25),
                   S(FLETCHER, 2, 14, 3, 90, 25), S(FLETCHER, 3, 6, 2, 90, 25) },
                 { S(YAMATO, 0, -12, 25, 140, 24), S(CL_KONGO, 0, -9, 26, 140, 24), S(CL_KONGO, 2, -15, 23, 140, 24),
                   S(CL_TAKAO, 3, -4, 28, 140, 26), S(MOGAMI, 3, -2, 27, 140, 26) } },
      .bonus = 5000 },
};
const int CAMP_N = (int)(sizeof(CAMP) / sizeof(CAMP[0]));
