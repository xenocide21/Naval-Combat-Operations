#!/usr/bin/env python3
"""Generate src/maps.c: three 100 km x 100 km seas (1 unit = 10 m).

Fleets start 45 km apart (spawn_z = 2250), out of gun range (the longest is
Bismarck's ~36.5 km), so every battle opens with an approach. Islands are
placed with a fixed random seed so the maps never change between builds."""
import math, random

HALF = 5000.0          # 100 km square
SPAWN = 2250.0         # fleets at z = -2250 (Royal Navy) and +2250
CLEAR = 350.0          # keep this much open water around the spawn lines

def spawn_clear(x, z, r):
    for sz in (-SPAWN, SPAWN):
        # spawn line: |x| <= 400 at z = sz
        dx = max(0.0, abs(x) - 400.0)
        if math.hypot(dx, z - sz) < r + CLEAR:
            return False
    return True

def fits(isl, x, z, r, gap):
    if abs(x) + r > HALF - 300 or abs(z) + r > HALF - 300:
        return False
    if not spawn_clear(x, z, r):
        return False
    return all(math.hypot(x - a, z - b) > r + c + gap for a, b, c, _ in isl)

def scatter(rng, isl, count, rmin, rmax, zone, gap, hk=0.3, tries=20000):
    n = 0
    while n < count and tries > 0:
        tries -= 1
        x, z = zone(rng)
        r = rng.uniform(rmin, rmax)
        if fits(isl, x, z, r, gap):
            isl.append((x, z, r, max(7.0, min(60.0, r * hk * rng.uniform(0.8, 1.2)))))
            n += 1
    return isl

def disc(r0, r1):
    def f(rng):
        a = rng.uniform(0, 2 * math.pi)
        d = math.sqrt(rng.uniform(r0 * r0, r1 * r1))
        return math.sin(a) * d, math.cos(a) * d
    return f

def box(rng):
    return rng.uniform(-HALF + 400, HALF - 400), rng.uniform(-HALF + 400, HALF - 400)

maps = []

# Open Atlantic: a handful of islets on 100 km of open sea.
rng = random.Random(1941)
maps.append(("OPEN ATLANTIC", scatter(rng, [], 9, 20, 55, box, 1500)))

# Archipelago: a dense group in the middle (about 40 km across) with channels
# 600 m and wider, and scattered islands farther out.
rng = random.Random(1942)
isl = [(0.0, 0.0, 170.0, 48.0)]
scatter(rng, isl, 26, 50, 160, disc(250, 2000), 60, hk=0.32)
scatter(rng, isl, 13, 30, 100, disc(2600, 4600), 400, hk=0.3)
maps.append(("ARCHIPELAGO", isl))

# Coastal Strait: a mountainous coast the whole length of the west side,
# headlands, a broken island chain to the east with gaps to open sea, and
# rocks in a channel about 43 km wide.
rng = random.Random(1943)
isl = []
z = -HALF
while z <= HALF + 1:
    isl.append((-3050.0 + rng.uniform(-80, 80), z, 600.0 + rng.uniform(-40, 40), 100.0 + rng.uniform(-15, 25)))
    z += 700.0
for hz in (-3300.0, -900.0, 1500.0, 3700.0):
    isl.append((-2350.0 + rng.uniform(-60, 60), hz, 300.0 + rng.uniform(-40, 40), 55.0))
for cz in (-4300.0, -3100.0, -1700.0, -300.0, 1100.0, 2500.0, 3900.0):
    isl.append((2200.0 + rng.uniform(-150, 150), cz + rng.uniform(-150, 150), rng.uniform(260, 380), rng.uniform(50, 70)))
isl.append((3400.0, -2400.0, 150.0, 35.0))
isl.append((3600.0, 1800.0, 130.0, 30.0))
scatter(rng, isl, 6, 25, 60, lambda r: (r.uniform(-1800, 1500), r.uniform(-4400, 4400)), 900)
maps.append(("COASTAL STRAIT", isl))


# ---------------------------------------------------------------- campaign maps
# Each a 100 km square of the real waters a battle was fought in, centred on
# the fighting. Positions are written in km east and km north of the centre
# (the game's +x is west: x = -east). Coasts are chains of cones set inland of
# a line drawn along the real coast; heights are the real land's, roughly.
# Where the real distances don't fit in 100 km (Midway, the River Plate, the
# North Cape, Samar), the land is brought in closer: CAMPAIGN.md says which.
maps = [(n, i, False) for n, i, *_ in maps]

def U(e, n):
    return -e * 100.0, n * 100.0

def cone(isl, e, n, r_km, h_m):
    x, z = U(e, n)
    isl.append((x, z, r_km * 100.0, h_m / 10.0))

def coast(isl, pts, r_km, h_m, step_km, land, rng, jitter=0.15):
    """Cones along a coast line (km points), each set r*0.8 inland: land = +1
    for land on the left of the line's direction, -1 on the right."""
    for (e0, n0), (e1, n1) in zip(pts, pts[1:]):
        d = math.hypot(e1 - e0, n1 - n0)
        k = max(1, int(round(d / step_km)))
        le, ln = -(n1 - n0) / d * land, (e1 - e0) / d * land     # left normal times land
        for i in range(k):
            t = (i + 0.5) / k
            e, n = e0 + (e1 - e0) * t, n0 + (n1 - n0) * t
            r = r_km * rng.uniform(1 - jitter, 1 + jitter)
            cone(isl, e + le * r * 0.8, n + ln * r * 0.8, r, h_m * rng.uniform(0.8, 1.15))

# River Plate, 13 December 1939: the Uruguayan shore of the estuary's mouth,
# Punta del Este and the Isla de Lobos to the north-west; open sea to the
# east where Graf Spee met the cruisers (in fact some 300 km out).
rng = random.Random(1939)
isl = []
coast(isl, [(-52, 14), (-38, 17), (-24, 19), (-18, 18)], 4.0, 60, 5.0, 1, rng)       # Montevideo to Punta del Este
coast(isl, [(-18, 18), (-8, 26), (4, 36), (16, 48), (22, 54)], 4.0, 80, 5.0, 1, rng)   # the Atlantic coast, north-east
cone(isl, -12.5, 15.5, 0.5, 26)          # Isla de Lobos
cone(isl, -19.0, 16.0, 0.4, 20)          # Isla Gorriti
maps.append(("RIVER PLATE", isl, True))

# Denmark Strait, 24 May 1941: the Greenland pack ice along the west (floes
# drawn as white low ice), open water where Hood met Bismarck.
rng = random.Random(1941524)
isl = []
n = -50.0
while n <= 50.0 and len(isl) < 40:
    e = -44.0 + 0.12 * n + rng.uniform(-3, 3)                # the ice edge runs north-east
    cone(isl, e, n, rng.uniform(1.0, 2.6), 15)
    if rng.random() < 0.5:
        cone(isl, e + rng.uniform(4, 7), n + rng.uniform(-2, 2), rng.uniform(0.3, 0.8), 12)
    n += rng.uniform(3.5, 5.0)
maps.append(("DENMARK STRAIT", isl, True))

# North Cape, 26 December 1943: Finnmark's coast across the south, the
# cliffs of Mageroeya and the North Cape plateau (307 m) in it (in fact about
# 100 km south of the final action).
rng = random.Random(1943)
isl = []
coast(isl, [(-52, -36), (-38, -38), (-26, -37), (-14, -34), (-4, -33), (6, -35), (18, -38), (32, -37), (44, -40), (54, -39)],
      4.0, 300, 4.5, -1, rng)
cone(isl, -8.0, -31.5, 2.0, 307)         # the North Cape
cone(isl, 20.0, -34.0, 1.2, 200)         # a headland east of it
maps.append(("NORTH CAPE", isl, True))

# Midway, 4 June 1942: Midway Atoll (Sand and Eastern Islands inside the
# reef) in the south-east; the carriers fought some 300 km apart, brought
# together in the square.
rng = random.Random(1942)
isl = []
cone(isl, 36.0, -36.0, 1.2, 12)          # Sand Island
cone(isl, 39.0, -36.5, 0.7, 6)           # Eastern Island (the airfield)
for a in range(0, 360, 40):              # the reef: low sand cays round the lagoon
    cone(isl, 37.5 + 5.0 * math.sin(math.radians(a)), -35.5 + 4.5 * math.cos(math.radians(a)), 0.25, 3)
maps.append(("MIDWAY", isl, True))

# Ironbottom Sound, 14-15 November 1942: Savo Island (485 m) at the centre,
# Guadalcanal's north coast from Cape Esperance to Lunga Point and beyond to
# the south, the Florida Islands to the north-east. From the real map.
rng = random.Random(19421114)
isl = []
cone(isl, 0.0, 0.0, 3.2, 485)            # Savo
coast(isl, [(-52, -30), (-38, -24), (-28, -17), (-21, -13)], 6.0, 900, 6.0, -1, rng)               # west coast to Cape Esperance
coast(isl, [(-21, -13), (-10, -19), (2, -24), (12, -27), (21, -30), (34, -34), (52, -40)], 6.5, 1200, 5.5, -1, rng)  # north coast past Lunga Point
coast(isl, [(18, 9), (28, 16), (38, 22), (52, 30)], 5.0, 400, 5.0, -1, rng)                         # Florida Islands
cone(isl, 23.5, 5.0, 1.0, 120)           # Tulagi
maps.append(("IRONBOTTOM SOUND", isl, True))

# Off Samar, 25 October 1944: Samar's east coast along the west edge, with
# Calicoan and Homonhon to the south-west (Taffy 3 was some 80 km out).
rng = random.Random(1944)
isl = []
coast(isl, [(-44, 54), (-42, 36), (-41, 18), (-42, 0), (-44, -16), (-47, -30), (-52, -38)], 6.0, 700, 5.5, 1, rng)
cone(isl, -40.0, -36.0, 2.0, 60)         # Calicoan
cone(isl, -34.0, -46.0, 3.0, 300)        # Homonhon
maps.append(("OFF SAMAR", isl, True))

# Scapa Flow, 14 October 1939: the Flow ringed by its islands, Mainland to the
# north, Hoy (Ward Hill, 479 m) to the west, Flotta and South Walls to the
# south, Burray and South Ronaldsay to the east; Holm Sound (Kirk Sound) in the
# north-east corner between Mainland and Lamb Holm, where U-47 came in past
# the blockships. Royal Oak lay at anchor off Scapa Bay. Simplified: the
# Flow's 15 km are drawn true, the islands as rounded hills.
rng = random.Random(19391014)
isl = []
coast(isl, [(-13, 9), (-5, 11), (3, 11), (10, 10.5)], 2.6, 90, 3.2, 1, rng)              # Mainland's south shore
coast(isl, [(14.5, 5.5), (14.5, -2), (14, -9), (13, -15)], 2.8, 100, 3.5, -1, rng)       # Burray and South Ronaldsay
coast(isl, [(-12, 7), (-14, -1), (-14, -8), (-12, -14)], 3.4, 400, 3.8, 1, rng)          # Hoy
cone(isl, -16.0, 2.0, 3.0, 479)          # Ward Hill
coast(isl, [(-9, -14), (-2, -15), (6, -16)], 2.6, 60, 3.6, -1, rng)                      # South Walls and the Pentland shore
cone(isl, -3.0, -8.0, 1.8, 50)           # Flotta
cone(isl, -8.0, -3.5, 1.0, 40)           # Fara
cone(isl, 0.5, -3.0, 0.6, 25)            # Cava
cone(isl, 12.9, 7.6, 0.6, 20)            # Lamb Holm
maps.append(("SCAPA FLOW", isl, True))

# West of Brest, 27 May 1941: open Atlantic, some 550 km west of Brest where
# Bismarck, her rudders jammed, was brought to battle. No land.
maps.append(("THE ATLANTIC, WEST OF BREST", [], True))

# The Barents Sea, 31 December 1942: open water south of Bear Island, in the
# Arctic winter's twilight. No land.
maps.append(("THE BARENTS SEA", [], True))

# Off Cape Blanco, 4 June 1944: the Saharan coast of Africa along the east
# (in fact some 280 km east of where U-505 was taken).
rng = random.Random(194406)
isl = []
coast(isl, [(44, 52), (42, 30), (43, 8), (44, -14), (47, -36), (50, -52)], 5.0, 60, 7.0, 1, rng)
cone(isl, 41.0, 12.0, 1.4, 40)           # Cape Blanco
maps.append(("OFF CAPE BLANCO", isl, True))

# Surigao Strait, 25 October 1944: Leyte to the west, Dinagat to the east,
# Hibuson Island in the strait, Homonhon at its northern mouth; Leyte Gulf
# opens to the north, the Mindanao Sea to the south.
rng = random.Random(19441025)
isl = []
coast(isl, [(-17, -52), (-15, -32), (-13, -12), (-14, 8), (-18, 28), (-24, 52)], 5.0, 600, 6.0, 1, rng)   # Leyte (Panaon at the south)
coast(isl, [(13, -52), (12, -32), (11, -14), (13, 4)], 5.0, 500, 6.0, -1, rng)                          # Dinagat
cone(isl, 6.0, 10.0, 1.6, 80)            # Hibuson
cone(isl, 22.0, 30.0, 3.2, 140)          # Homonhon
maps.append(("SURIGAO STRAIT", isl, True))

# The East China Sea, 7 April 1945: open sea south-west of Kyushu, the tip
# of Kyushu's Satsuma peninsula in the north (brought in: it lay some 300 km
# north of where Yamato sank). Okinawa lies far to the south.
rng = random.Random(19450407)
isl = []
coast(isl, [(10, 54), (18, 46), (28, 44), (40, 50)], 5.0, 900, 6.0, -1, rng)
cone(isl, 30.0, 36.0, 3.0, 1936)         # Yakushima
maps.append(("THE EAST CHINA SEA", isl, True))

out = ['/* Generated by tools/genmaps.py: do not edit by hand. */',
       '/*',
       ' * Naval Combat Operations - maps. 1 unit = 10 m. Each sea is 100 km square.',
       ' * With 4x time a ship at 28 knots crosses one in about 29 minutes; two fleets',
       ' * heading straight at each other close about 7 km a minute. Fleets start',
       ' * 45 km apart, out of gun range (the longest is Bismarck\'s ~36.5 km).',
       ' * Islands are cones: x, z, base radius, peak height.',
       ' */',
       '#include "game.h"', '', 'static const map_t MAPS[] = {']
for name, isl, cmp in maps:
    assert len(isl) <= 48, (name, len(isl))
    out.append('    { "%s", %.1ff, %.1ff, %d, {' % (name, HALF, SPAWN, len(isl)))
    for x, z, r, h in isl:
        out.append('        { %8.1ff, %8.1ff, %6.1ff, %5.1ff },' % (x, z, r, h))
    out.append('    }, %s },' % ('true' if cmp else 'false'))
out += ['};', '',
        'const int NUM_MAPS = (int)(sizeof(MAPS) / sizeof(MAPS[0]));',
        'const map_t *g_map = &MAPS[0];', '',
        'const map_t *map_get(int i) { return &MAPS[(i % NUM_MAPS + NUM_MAPS) % NUM_MAPS]; }', '']
open('src/maps.c', 'w').write('\n'.join(out))
for name, isl, cmp in maps:
    print(name, len(isl), 'islands')
