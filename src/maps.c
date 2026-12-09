/*
 * Naval Combat Operations - maps.
 *
 * 1 unit = 10 m. Each sea is 40 km square (half = 2000). With 4x time a ship
 * at 28 knots crosses it in about 11 minutes, and two fleets closing head-on
 * gain about 7 km a minute. Fleets start 28 km apart: just inside the
 * battleships' maximum range (33-36 km), so the opening shots are long-range
 * and the battle develops as the fleets close.
 *
 * Islands are cones: x, z, base radius, peak height (all in units).
 */
#include "game.h"

static const map_t MAPS[] = {
    /* Open Atlantic: a long-range gun duel with almost nowhere to hide. */
    { "OPEN ATLANTIC", 2000.0f, 1400.0f, 5, {
        {   620.0f,   300.0f,  45.0f, 16.0f },
        {  -880.0f,  -520.0f,  35.0f, 12.0f },
        {  -320.0f,  1080.0f,  25.0f,  9.0f },
        {  1180.0f, -1020.0f,  30.0f, 10.0f },
        { -1350.0f,   700.0f,  20.0f,  7.0f },
    } },

    /* Archipelago: island groups with channels between them. Ships can hide
     * behind high ground and ambush from the passages. */
    { "ARCHIPELAGO", 2000.0f, 1400.0f, 17, {
        {     0.0f,     0.0f, 160.0f, 45.0f },
        {  -420.0f,   250.0f, 110.0f, 35.0f },
        {   380.0f,  -300.0f, 120.0f, 38.0f },
        {  -250.0f,  -480.0f,  80.0f, 25.0f },
        {   300.0f,   520.0f,  90.0f, 28.0f },
        {  -760.0f,  -150.0f,  70.0f, 22.0f },
        {   760.0f,   180.0f,  75.0f, 24.0f },
        {  -620.0f,   720.0f,  60.0f, 18.0f },
        {   640.0f,  -760.0f,  65.0f, 20.0f },
        {    90.0f,  -860.0f,  50.0f, 15.0f },
        {   -90.0f,   860.0f,  55.0f, 16.0f },
        {  1100.0f,   800.0f,  85.0f, 26.0f },
        { -1150.0f,  -850.0f,  90.0f, 28.0f },
        { -1220.0f,   480.0f,  45.0f, 14.0f },
        {  1260.0f,  -460.0f,  50.0f, 15.0f },
        {   520.0f,  1150.0f,  40.0f, 12.0f },
        {  -540.0f, -1150.0f,  40.0f, 12.0f },
    } },

    /* Coastal Strait: a mountainous coast to the west and a broken island
     * chain to the east, with a 17 km wide channel between them and a few
     * rocks in the middle. Gaps in the chain lead to open sea. */
    { "COASTAL STRAIT", 2000.0f, 1400.0f, 26, {
        /* the coast */
        { -1560.0f, -2000.0f, 320.0f, 80.0f },
        { -1520.0f, -1600.0f, 300.0f, 70.0f },
        { -1580.0f, -1200.0f, 330.0f, 90.0f },
        { -1500.0f,  -800.0f, 300.0f, 75.0f },
        { -1560.0f,  -400.0f, 320.0f, 85.0f },
        { -1520.0f,     0.0f, 310.0f, 70.0f },
        { -1580.0f,   400.0f, 330.0f, 90.0f },
        { -1500.0f,   800.0f, 300.0f, 80.0f },
        { -1560.0f,  1200.0f, 320.0f, 75.0f },
        { -1520.0f,  1600.0f, 300.0f, 85.0f },
        { -1560.0f,  2000.0f, 320.0f, 70.0f },
        /* headlands reaching into the strait */
        { -1160.0f, -1050.0f, 170.0f, 40.0f },
        { -1180.0f,   260.0f, 150.0f, 35.0f },
        { -1150.0f,  1450.0f, 160.0f, 38.0f },
        /* the eastern island chain */
        {   960.0f, -1750.0f, 190.0f, 50.0f },
        {  1050.0f, -1250.0f, 150.0f, 42.0f },
        {   930.0f,  -700.0f, 210.0f, 55.0f },
        {  1080.0f,  -120.0f, 140.0f, 40.0f },
        {   950.0f,   420.0f, 200.0f, 52.0f },
        {  1060.0f,  1000.0f, 160.0f, 45.0f },
        {   940.0f,  1580.0f, 200.0f, 50.0f },
        {  1500.0f,   700.0f,  90.0f, 25.0f },
        /* rocks in the channel */
        {  -250.0f,  -560.0f,  35.0f, 10.0f },
        {   300.0f,   180.0f,  45.0f, 14.0f },
        {  -420.0f,   760.0f,  30.0f,  9.0f },
        {   150.0f,  -1050.0f, 25.0f,  8.0f },
    } },
};

const int NUM_MAPS = (int)(sizeof(MAPS) / sizeof(MAPS[0]));
const map_t *g_map = &MAPS[0];

const map_t *map_get(int i) { return &MAPS[(i % NUM_MAPS + NUM_MAPS) % NUM_MAPS]; }
