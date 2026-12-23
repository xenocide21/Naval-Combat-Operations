#!/usr/bin/env python3
"""Naval Combat Operations - draws the 2D art.

Every picture is drawn here in code (Pillow), so the art is our own and can
be redrawn or tweaked; the PNGs in assets/gfx/ are committed, so the build
needs no Python packages. To use your own art instead, replace a PNG with one
of the same size (title and menu pictures may be any colours: the build
converts them).

  title.png    320x240  title screen: a battleship firing at dusk
  menu_bg.png  320x240  the same sea, darker, with the name, behind the menus
  logo.png     296x56   the name in stencil letters, over the title screen
  icons.png    64x16    the HUD's 8x8 icons, in the order of enum icon_t in src/gfx.h

Needs Pillow:  python3 tools/gen_art.py
"""
import math
import os
import random
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

ROOT = os.path.join(os.path.dirname(__file__), "..")
OUT = os.path.join(ROOT, "assets/gfx")
STENCIL = os.path.join(ROOT, "assets/fonts/src/SairaStencilOne-Regular.ttf")

SS = 2                      # the scene is drawn at 2x and scaled down
W, H = 320 * SS, 240 * SS
HORIZON = 150 * SS
SILHOUETTE = (14, 16, 26)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t + 0.5) for i in range(3))


def gradient(img, y0, y1, stops):
    """Vertical gradient between (t, colour) stops over rows y0..y1."""
    d = ImageDraw.Draw(img)
    for y in range(y0, y1):
        t = (y - y0) / max(1, y1 - y0 - 1)
        for k in range(len(stops) - 1):
            if stops[k][0] <= t <= stops[k + 1][0]:
                u = (t - stops[k][0]) / (stops[k + 1][0] - stops[k][0])
                d.line([(0, y), (W, y)], fill=lerp(stops[k][1], stops[k + 1][1], u))
                break


def glow(img, cx, cy, r, colour, strength):
    """Additive round glow."""
    g = Image.new("RGB", img.size, (0, 0, 0))
    d = ImageDraw.Draw(g)
    for i in range(24, 0, -1):
        rr = r * i / 24
        a = strength * (1 - i / 24) ** 1.6
        d.ellipse([cx - rr, cy - rr * 0.8, cx + rr, cy + rr * 0.8], fill=tuple(int(c * a) for c in colour))
    return ImageChops.add(img, g.filter(ImageFilter.GaussianBlur(6 * SS)))


def clouds(img, rnd):
    d = ImageDraw.Draw(img, "RGBA")
    for layer in range(3):
        for _ in range(9):
            y = rnd.randint(20, 120) * SS
            x = rnd.randint(-60, 320) * SS
            w = rnd.randint(70, 170) * SS
            h = rnd.randint(5, 12) * SS
            near = y / (130 * SS)
            body = lerp((34, 30, 58), (90, 56, 62), near)
            d.ellipse([x, y, x + w, y + h], fill=body + (150 + layer * 30,))
            d.ellipse([x + w * 0.15, y + h * 0.55, x + w * 0.9, y + h * 1.1], fill=(235, 130, 70, int(60 * near) + 20))
    return img.filter(ImageFilter.GaussianBlur(1.5 * SS))


def sea(img, rnd, sun_x):
    gradient(img, HORIZON, H, [(0.0, (52, 58, 84)), (0.25, (26, 40, 66)), (1.0, (8, 16, 32))])
    d = ImageDraw.Draw(img, "RGBA")
    for _ in range(900):                                  # wave crests, finer toward the horizon
        y = HORIZON + int((rnd.random() ** 1.8) * (H - HORIZON))
        depth = (y - HORIZON) / (H - HORIZON)
        x = rnd.randint(0, W)
        L = int((6 + 40 * depth) * SS * rnd.uniform(0.5, 1.2))
        d.line([(x, y), (x + L, y)], fill=(120, 140, 170, int(30 + 50 * depth)), width=max(1, int(depth * 2 * SS)))
    for _ in range(260):                                  # the sun's path on the water
        y = HORIZON + int((rnd.random() ** 1.4) * (H - HORIZON))
        depth = (y - HORIZON) / (H - HORIZON)
        spread = (14 + 70 * depth) * SS
        x = sun_x + rnd.gauss(0, spread * 0.45)
        L = int((3 + 22 * depth) * SS * rnd.uniform(0.4, 1.0))
        d.line([(x - L / 2, y), (x + L / 2, y)], fill=(255, 170, 90, int(200 * (1 - depth * 0.6))), width=max(1, SS))


def battleship(d, x0, wl, L):
    """A generic battleship broadside, bow to the left: two turrets forward
    and one aft, a tower bridge, one funnel, masts. Not any one real ship.
    x0 = bow, wl = waterline, L = length. Returns the point mapper."""
    s = L / 170.0
    def P(x, y): return (x0 + x * s, wl - y * s * 0.72)
    lw = max(2, int(1.3 * s))
    # hull: a raked bow, sheer forward, a cut-down quarterdeck aft
    d.polygon([P(-3, 14), P(6, 13), P(40, 11), P(120, 11), P(124, 9), P(168, 9), P(170, 6), P(164, 0), P(14, 0)], fill=SILHOUETTE)
    def turret(x, y, w, h, fwd):
        d.polygon([P(x, y), P(x + w, y), P(x + w - 2, y + h), P(x + 2, y + h)], fill=SILHOUETTE)
        for g in (0.35, 0.7):
            gy = y + h * g
            if fwd: d.line([P(x - 18, gy + 1.0), P(x + 2, gy)], fill=SILHOUETTE, width=lw)
            else:   d.line([P(x + w - 2, gy), P(x + w + 18, gy + 1.0)], fill=SILHOUETTE, width=lw)
    turret(24, 12, 17, 6, True)
    d.rectangle([P(42, 19), P(56, 11)], fill=SILHOUETTE)    # barbette of the superfiring turret
    turret(41, 19, 16, 6, True)
    turret(132, 10, 17, 6, False)
    d.polygon([P(58, 11), P(60, 24), P(64, 28), P(66, 46), P(74, 46), P(76, 28), P(82, 24), P(86, 11)], fill=SILHOUETTE)   # tower
    d.rectangle([P(63, 50), P(77, 46)], fill=SILHOUETTE)    # director
    d.line([P(70, 50), P(70, 64)], fill=SILHOUETTE, width=lw)
    d.line([P(64, 59), P(76, 59)], fill=SILHOUETTE, width=max(1, lw - 1))
    d.polygon([P(90, 11), P(92, 36), P(104, 36), P(105, 11)], fill=SILHOUETTE)   # funnel
    d.rectangle([P(86, 18), P(124, 11)], fill=SILHOUETTE)   # after superstructure
    d.line([P(116, 18), P(116, 42)], fill=SILHOUETTE, width=lw)
    for x in (88, 108, 118):                                 # secondary mounts
        d.rectangle([P(x, 15), P(x + 5, 11)], fill=SILHOUETTE)
    return P


def destroyer(d, x0, wl, L, facing_right):
    s = L / 100.0
    def P(x, y): return (x0 + (x if facing_right else -x) * s, wl - y * s)
    d.polygon([P(0, 0), P(96, 0), P(100, 6), P(60, 5), P(0, 4)], fill=(40, 40, 58))
    d.polygon([P(58, 5), P(60, 13), P(68, 13), P(70, 5)], fill=(40, 40, 58))
    d.polygon([P(42, 5), P(43, 12), P(49, 12), P(50, 5)], fill=(40, 40, 58))
    d.line([P(64, 13), P(64, 22)], fill=(40, 40, 58), width=1)


def plane(d, x, y, sc, colour):
    d.polygon([(x - 6 * sc, y), (x + 6 * sc, y), (x + 1 * sc, y - 1 * sc), (x - 1 * sc, y - 1 * sc)], fill=colour)
    d.polygon([(x - 1 * sc, y - 3 * sc), (x + 1 * sc, y - 3 * sc), (x + 1 * sc, y + 4 * sc), (x - 1 * sc, y + 4 * sc)], fill=colour)
    d.polygon([(x - 3 * sc, y + 3.5 * sc), (x + 3 * sc, y + 3.5 * sc), (x + 3 * sc, y + 4.5 * sc), (x - 3 * sc, y + 4.5 * sc)], fill=colour)


def smoke(img, rnd, x, y, n, r, colour, drift):
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    for i in range(n):
        t = i / n
        cx = x + drift * t * SS + rnd.gauss(0, 3 * SS)
        cy = y - 18 * t * SS + rnd.gauss(0, 2 * SS)
        rr = (r + 18 * t) * SS
        d.ellipse([cx - rr, cy - rr * 0.7, cx + rr, cy + rr * 0.7], fill=colour + (int(120 * (1 - t) + 30),))
    layer = layer.filter(ImageFilter.GaussianBlur(3 * SS))
    img.paste(layer, (0, 0), layer)


def scene(seed=7):
    rnd = random.Random(seed)
    img = Image.new("RGB", (W, H))
    gradient(img, 0, HORIZON, [(0.0, (8, 12, 30)), (0.45, (34, 36, 74)), (0.8, (150, 76, 78)), (1.0, (250, 150, 80))])
    sun_x, sun_y = 92 * SS, HORIZON - 6 * SS
    img = glow(img, sun_x, sun_y, 110 * SS, (255, 150, 70), 0.9)
    d = ImageDraw.Draw(img)
    d.ellipse([sun_x - 11 * SS, sun_y - 11 * SS, sun_x + 11 * SS, sun_y + 11 * SS], fill=(255, 222, 150))
    img = clouds(img, rnd)
    sea(img, rnd, sun_x)
    d = ImageDraw.Draw(img)
    destroyer(d, 22 * SS, HORIZON + 1 * SS, 34 * SS, True)                 # far off, on the horizon
    destroyer(d, 250 * SS, HORIZON + 2 * SS, 26 * SS, False)
    smoke(img, rnd, 300 * SS, HORIZON - 4 * SS, 18, 3, (70, 60, 70), -30)
    for i, (px, py) in enumerate([(262, 86), (274, 92), (250, 92), (286, 98), (238, 98)]):
        plane(ImageDraw.Draw(img), px * SS, py * SS, 0.9 * SS, (24, 22, 38))
    # the battleship, close: her smoke, the ship, a broadside going off
    wl = 196 * SS
    smoke(img, rnd, 232 * SS, 150 * SS, 26, 4, (40, 38, 48), 70)
    d = ImageDraw.Draw(img)
    P = battleship(d, 96 * SS, wl, 214 * SS)
    smoke(img, rnd, P(-10, 22)[0], P(-10, 22)[1], 22, 5, (110, 100, 100), -50)
    for fx, fy in (P(24 - 20, 15.4), P(41 - 20, 22)):        # muzzle flashes at the forward guns
        img = glow(img, fx, fy, 14 * SS, (255, 190, 90), 1.0)
        d = ImageDraw.Draw(img)
        d.ellipse([fx - 6 * SS, fy - 2.5 * SS, fx + 1 * SS, fy + 2.5 * SS], fill=(255, 245, 200))
    d = ImageDraw.Draw(img, "RGBA")
    for i in range(50):                                   # bow wave and wake
        x = 92 * SS + rnd.gauss(0, 4 * SS)
        y = wl + rnd.uniform(-2, 3) * SS
        d.line([(x, y), (x + rnd.uniform(4, 14) * SS, y)], fill=(200, 210, 225, 150), width=SS)
    for i in range(120):
        x = rnd.uniform(100, 330) * SS
        y = wl + rnd.uniform(-1, 4 + (x / SS - 110) * 0.03) * SS
        d.line([(x, y), (x + rnd.uniform(3, 10) * SS, y)], fill=(180, 195, 215, 90), width=SS)
    img = vignette(img)
    return img.resize((320, 240), Image.LANCZOS)


def vignette(img):
    v = Image.new("L", img.size, 0)
    d = ImageDraw.Draw(v)
    for i in range(30):
        t = i / 30
        d.ellipse([-W * 0.25 + t * W * 0.2, -H * 0.3 + t * H * 0.2, W * 1.25 - t * W * 0.2, H * 1.3 - t * H * 0.2], fill=int(255 * t ** 0.5))
    v = v.filter(ImageFilter.GaussianBlur(20 * SS))
    black = Image.new("RGB", img.size, (4, 6, 12))
    return Image.composite(img, black, v)


def stencil(text, size):
    return ImageFont.truetype(STENCIL, size)


def logo(size=(296, 56)):
    """The name in stencil letters: a steel face lit from above, a dark
    outline and a drop shadow, with amber rules either side of OPERATIONS.
    Drawn large and scaled down to size (the game's is 296x56; the itch.io
    cover asks for a bigger one)."""
    S = max(3, -(-size[0] // 296) * 2)
    w, h = 296 * S, 56 * S
    big, small = stencil("", 31 * S), stencil("", 15 * S)
    mask = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(mask)
    d.text((w // 2, 30 * S), "NAVAL COMBAT", font=big, fill=255, anchor="ms")
    d.text((w // 2, 51 * S), "OPERATIONS", font=small, fill=255, anchor="ms")
    face = Image.new("RGB", (w, h))
    gd = ImageDraw.Draw(face)
    for y in range(h):                                     # steel: light at the top, darker below, a bright band
        t = (y % (30 * S)) / (30 * S) if y < 32 * S else (y - 32 * S) / (22 * S)
        c = lerp((235, 238, 240), (120, 130, 145), t)
        if 0.42 < t < 0.5: c = lerp(c, (255, 255, 255), 0.5)
        gd.line([(0, y), (w, y)], fill=c)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    shadow = mask.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(2 * S))
    out.paste((0, 0, 0, 200), (2 * S, 3 * S), shadow)
    outline = mask.filter(ImageFilter.MaxFilter(2 * S + 1))
    out.paste((10, 14, 24, 255), (0, 0), outline)
    out.paste(face, (0, 0), mask)
    d = ImageDraw.Draw(out)
    tw = d.textlength("OPERATIONS", font=small)
    for side in (-1, 1):                                   # amber rules beside OPERATIONS
        x0 = w // 2 + side * (tw / 2 + 6 * S)
        x1 = w // 2 + side * (tw / 2 + 52 * S)
        d.rectangle([min(x0, x1), 45 * S, max(x0, x1), 47 * S], fill=(10, 14, 24, 255))
        d.rectangle([min(x0, x1) + S, 45 * S + S // 2, max(x0, x1) - S, 46 * S + S // 2], fill=(240, 180, 60, 255))
    return out.resize(size, Image.LANCZOS)


def menu_background(title_scene):
    img = title_scene.filter(ImageFilter.GaussianBlur(1.2))
    img = Image.blend(img, Image.new("RGB", img.size, (6, 10, 22)), 0.55)
    d = ImageDraw.Draw(img, "RGBA")
    d.rectangle([0, 196, 320, 240], fill=(10, 18, 34, 220))       # the footer band
    lg = logo().resize((160, 30), Image.LANCZOS)                   # the name, small, at the top
    img.paste(lg, (80, 2), lg)
    return img


# 8x8 icons, one string per row. . = clear, k = outline, w = white, g = grey,
# a = amber, r = red, o = orange, b = blue, c = cyan, s = steel, y = yellow
PAL = {"k": (10, 12, 20), "w": (235, 235, 225), "g": (140, 150, 160), "a": (255, 200, 70), "r": (235, 70, 55),
       "o": (255, 140, 40), "b": (70, 130, 255), "c": (120, 220, 255), "s": (175, 185, 200), "y": (255, 235, 120),
       "G": (110, 230, 120)}
ICONS = [
    ("battleship", "...k....|..kwk...|.kkwkkk.|kwkwwkwk|kwwwwwwk|.kwwwwwk|..kkkkk.|........".split("|")),
    ("carrier",    "........|.....kk.|.....kwk|kkkkkkwk|kwwwwwwk|.kwwwwwk|..kkkkk.|........".split("|")),
    ("destroyer",  "........|........|...kk...|..kwwk..|kkkwwkkk|kwwwwwwk|.kkkkkk.|........".split("|")),
    ("cruiser",    "........|...k....|..kwk...|.kkwwkk.|kwwwwwwk|.kwwwwwk|..kkkkk.|........".split("|")),
    ("submarine",  "........|........|...kk...|..kwwk..|.kkwwkk.|kwwwwwwk|.kwwwwk.|..kkkk..".split("|")),
    ("speed",      ["..kkkk..", ".kaaaak.", "kaakkaak", "kakwwkak", "kakwwkak", "kaakkaak", ".kaaaak.", "..kkkk.."]),
    ("bearing",    ["...kk...", "...kk...", "..kwwk..", "kkkwwkkk", "kkkwwkkk", "..kwwk..", "...kk...", "...kk..."]),
    ("shell",      ["..kk....", ".kyyk...", ".kyyk...", ".kssk...", ".kssk...", ".kssk...", ".kook...", ".kkkk..."]),
    ("torpedo",    ["........", "........", "k.......", "kkkkkkk.", "kgsssswk", "kkkkkkk.", "k.......", "........"]),
    ("plane",      ["...kk...", "...kwk..", "kkkkwkkk", "kwwwwwwk", "kkkkwkkk", "...kwk..", "..kkwkk.", "..kkkkk."]),
    ("depthcharge", ["........", ".kkkkkk.", "kgsssgsk", "kgsssgsk", "kgsssgsk", "kgsssgsk", ".kkkkkk.", "........"]),
    ("fire",       "...k....|..kok...|.kooak..|.koyak.k|kooyyakk|kayyyyak|kaaaaaak|.kkkkkk.".split("|")),
    ("flood",      "...k....|..kbk...|..kbk...|.kbbbk..|kbbcbbk.|kbcbbbk.|.kbbbk..|..kkk...".split("|")),
    ("depth",      "kkkkkkkk|kbbbbbbk|kbbbbbbk|k..kk..k|...kk...|.kkwwkk.|..kwwk..|...kk...".split("|")),
    ("warning",    "...kk...|..kaak..|..karak.|.kaarak.|.kaarak.|kaaaaaak|kaaraaak|kkkkkkkk".split("|")),
    ("radar",      "..kkkk..|.kGGGGk.|kGGkkGGk|kGkGGkGk|kGkGGkGk|kGGkkGGk|.kGGGGk.|..kkkk..".split("|")),
]


def icons():
    sheet = Image.new("RGBA", (64, 16), (0, 0, 0, 0))
    for i, (name, rows) in enumerate(ICONS):
        assert len(rows) == 8 and all(len(r) == 8 for r in rows), name
        ox, oy = (i % 8) * 8, (i // 8) * 8
        for y, r in enumerate(rows):
            for x, ch in enumerate(r):
                if ch != ".":
                    sheet.putpixel((ox + x, oy + y), PAL[ch] + (255,))
    return sheet


def to_palette(img, colours=256):
    return img.convert("RGB").quantize(colours, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)


def main():
    os.makedirs(OUT, exist_ok=True)
    sc = scene()
    to_palette(sc).save(os.path.join(OUT, "title.png"))
    to_palette(menu_background(sc)).save(os.path.join(OUT, "menu_bg.png"))
    logo().save(os.path.join(OUT, "logo.png"))
    icons().save(os.path.join(OUT, "icons.png"))
    print("wrote", ", ".join(sorted(os.listdir(OUT))))


if __name__ == "__main__":
    main()
