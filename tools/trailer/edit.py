#!/usr/bin/env python3
"""Naval Combat Operations trailer: cut the recorded game footage to the score,
add titles, captions and the controls panel, mix the sound, render 1080p30.

python3 edit.py [out.mp4] [--from T --to T] [--still T ...]"""
import json, math, os, subprocess, sys, wave
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.getcwd()                      # the output folder: takes/, x/, net/, audio/
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, REPO + "/tools")
import gen_audio as G
SR = 44100
G.SR = SR
W, H, FPS = 1920, 1080, 30
TOTAL = 88.0
STENCIL = REPO + "/assets/fonts/src/SairaStencilOne-Regular.ttf"
PIXEL = REPO + "/assets/fonts/src/Silkscreen-Regular.ttf"
AMBER = (240, 180, 60)
NAVY = (6, 10, 22)
STEEL = (220, 226, 232)

_fonts = {}
def font(path, size):
    k = (path, size)
    if k not in _fonts: _fonts[k] = ImageFont.truetype(path, size)
    return _fonts[k]

# ------------------------------------------------------------------ footage
def T(name): return f"{HERE}/takes/{name}"
def X(name): return f"{HERE}/x/{name}"
def N(i): return f"{HERE}/net/c{i}"

_cache = {}
def clip_frames(base, f0, n):
    """frames f0..f0+n-1 of base.mkv (640x240 RGB)"""
    key = (base, f0, n)
    if key in _cache: return _cache[key]
    w, h = 640, 240
    cmd = ["ffmpeg", "-loglevel", "error", "-i", base + ".mkv", "-vf", f"trim=start_frame={f0}:end_frame={f0 + n},setpts=PTS-STARTPTS",
           "-f", "rawvideo", "-pix_fmt", "rgb24", "-"]
    raw = subprocess.run(cmd, capture_output=True).stdout
    k = len(raw) // (w * h * 3)
    arr = np.frombuffer(raw[: k * w * h * 3], np.uint8).reshape(k, h, w, 3)
    if k == 0: arr = np.zeros((1, h, w, 3), np.uint8)
    _cache[key] = arr
    return arr

def meta(base):
    p = base + ".json"
    return json.load(open(p))["meta"] if os.path.exists(p) else None

# ------------------------------------------------------------------ the cut
# Each shot: t (start, s), d (duration, s), src (clip base), f (first source frame, 60 fps),
# sp (source speed: 1 = real time), kind (cine | hud | demo | grid | card | title | black),
# crop (cx, cy, zoom) in source pixels for cine/hud, flash (white flash at the cut), aud (game audio gain)
BAR = 2.0
S = []
def shot(t, d, src=None, f=0, sp=1.0, kind="cine", **k):
    S.append(dict(t=t, d=d, src=src, f=f, sp=sp, kind=kind, **k))

# HOOK -----------------------------------------------------------------------------------------
shot(0.0, 3.6, T("calm"), 2, sp=0.5, push=(1.0, 1.08), fadein=1.4, aud=0.9)
shot(3.6, 1.8, T("demo_hud"), 4, kind="cine", crop=(540, 108, 2.2), push=(1.0, 1.35), aud=0.8)       # the radar scope finds her
shot(5.4, 1.4, T("tele1"), 4, sp=1.0, aud=1.0)                                                    # a flash on the horizon
shot(6.8, 1.2, None, kind="black")                                                                # the shells are in the air
# MONTAGE (bars 4-11, 8-24 s) ----------------------------------------------------------------------
shot(8.0, 1.5, T("kgv_spl2"), 80, flash=1.0, aud=1.0)                     # the first salvo lands round her
shot(9.5, 1.0, T("kgv_bs1"), 20, aud=1.0)                                 # KGV answers
shot(10.5, 1.0, T("bis_fire1"), 26, aud=1.0)                              # Bismarck fires
shot(11.5, 1.0, T("kgv_spl"), 100, aud=0.9)
shot(12.5, 1.5, T("kgv_bs3"), 24, aud=1.0)                                # the broadside, from above the stern
shot(14.0, 1.0, T("tele2"), 26, aud=0.8)
shot(15.0, 1.0, T("s5_fire"), 10, aud=1.0)                                # a destroyer's guns
shot(16.0, 2.0, T("dd_sink_w"), 30, flash=0.6, aud=1.0)
shot(18.0, 1.0, T("bis_fire2"), 8, aud=1.0)
shot(19.0, 1.0, T("kgv_hit_w"), 40, aud=1.0)
shot(20.0, 1.0, T("cv_launch"), 120, aud=0.7)                             # carriers in the fleet
shot(21.0, 1.0, T("kgv_bs2"), 22, aud=1.0)
shot(22.0, 2.0, T("kgv_hit"), 30, aud=1.0, fadeout=0.25)
# DEMO (bars 12-21, 24-44 s): the real player view, slowed down to read -----------------------
DEMO = T("demo_hud")
shot(24.0, 2.0, DEMO, 6, kind="demo", step=0)       # find the enemy
shot(26.0, 2.0, DEMO, 30, kind="demo", step=1)      # take the helm (C-up at 40, C-left held)
shot(28.0, 4.0, DEMO, 430, kind="demo", step=2)     # aim: A zooms to the scope
shot(32.0, 4.0, DEMO, 690, kind="demo", step=3)     # fire: Z, each press a gun
shot(36.0, 4.0, DEMO, 1160, kind="demo", step=4)    # react: hits and fires aboard
shot(40.0, 1.35, X("torp"), 1290, kind="demo", step=5)
shot(41.35, 1.35, X("sub"), 1700, kind="demo", step=6)
shot(42.7, 1.3, X("air"), 200, kind="demo", step=7)
# MULTIPLAYER (bars 22-30, 44-62 s) ------------------------------------------------------------
shot(44.0, 4.0, None, kind="netcart")                                # what NetCart is
NET = {}                                                             # filled from net/marks.json
shot(48.0, 4.0, "NET", 0, kind="grid", phase="lobby")
shot(52.0, 3.0, "NET", 0, kind="grid", phase="select")
shot(55.0, 7.0, "NET", 0, kind="grid", phase="battle")
# FINALE (bars 31-38, 62-78 s) ----------------------------------------------------------------
shot(62.0, 2.0, T("dd_sink"), 40, sp=0.5, flash=1.0, aud=0.0)       # slow: the destroyer is hit
shot(64.0, 1.0, T("kgv_bs2"), 30, aud=1.0)
shot(65.0, 1.0, T("bis_fire1"), 30, aud=1.0)
shot(66.0, 1.0, X("sub"), 1760, kind="cine", crop=(300, 120, 1.6), aud=1.0)   # TORPEDO HIT through the periscope
shot(67.0, 1.0, T("kgv_spl2"), 92, flash=0.5, aud=1.0)
shot(68.0, 2.0, T("kgv_hit"), 44, sp=0.5, aud=0.0)                   # slow: KGV takes a hit
shot(70.0, 0.5, T("bis_fire2"), 132, aud=1.0)
shot(70.5, 0.5, T("s5_fire"), 110, aud=1.0)
shot(71.0, 1.0, X("torp"), 1320, kind="cine", crop=(320, 110, 1.4), aud=1.0)
shot(72.0, 1.0, "NET", 0, kind="grid", phase="battle2")
shot(73.0, 1.0, T("kgv_bs3"), 40, aud=1.0)
shot(74.0, 1.0, T("dd_sink"), 100, aud=1.0)
shot(75.0, 0.5, T("tele2"), 28, aud=1.0)
shot(75.5, 0.5, T("kgv_bs1"), 22, aud=1.0)
shot(76.0, 1.98, T("kgv_bs2"), 20, sp=0.6, aud=0.6, push=(1.0, 1.15), whiteout=0.5)
# TITLE (78-88 s) -------------------------------------------------------------------------------
shot(78.0, 0.5, None, kind="black")
shot(78.5, 9.5, None, kind="title")

# ------------------------------------------------------------------ captions
# (t0, t1, text, style)  styles: loc (lower-left pixel caption), big (centre stencil), tag
CAPS = [
    (0.9, 3.4, "OPEN ATLANTIC", "loc"),
    (0.9, 3.4, "HMS KING GEORGE V", "loc2"),
    (5.6, 6.8, "BISMARCK", "loc"),
    (9.6, 10.45, "HMS KING GEORGE V  -  10 x 14-INCH GUNS", "loc"),
    (10.6, 11.45, "BISMARCK  -  8 x 15-INCH GUNS", "loc"),
    (12.6, 13.95, "HISTORICAL WARSHIPS", "big"),
    (16.1, 17.9, "BROADSIDE TO BROADSIDE", "big"),
    (19.0, 21.9, "3D NAVAL COMBAT ON NINTENDO 64", "big"),
    (40.0, 44.0, "BATTLESHIPS  -  DESTROYERS  -  SUBMARINES  -  CARRIERS", "band"),
    (56.0, 61.8, "FOUR CONSOLES.  ONE OCEAN.", "big"),
]

# ------------------------------------------------------------------ demo steps
STEPS = [
    ("01", "FIND THE ENEMY", ["RADAR AND TARGET MARKERS", "POINT THE WAY"], []),
    ("02", "TAKE THE HELM", ["C-UP / C-DOWN: ENGINE TELEGRAPH", "C-LEFT / C-RIGHT: RUDDER"], ["CU", "CL"]),
    ("03", "LINE UP THE SHOT", ["STICK MOVES THE RETICLE", "A / B ZOOM TO THE GUNSIGHT"], ["STICK", "A"]),
    ("04", "OPEN FIRE", ["Z FIRES THE NEXT GUN", "EVERY PRESS, ONE MORE SHELL"], ["Z"]),
    ("05", "TAKE THE HITS", ["DAMAGE REPORTS, FIRES", "AND KNOCKED-OUT TURRETS"], []),
    ("06", "DESTROYERS", ["R + Z LAUNCHES A", "TORPEDO SPREAD"], ["RZ"]),
    ("07", "SUBMARINES", ["PERISCOPE DEPTH,", "TORPEDOES AWAY"], ["RZ"]),
    ("08", "CARRIERS", ["L OPENS THE MAP:", "ORDER AIR STRIKES"], ["L"]),
]
CTRL = [("STICK", "AIM"), ("Z", "FIRE"), ("A", "ZOOM"), ("CU", "ENGINES"), ("CL", "RUDDER"), ("R", "SECONDARIES"), ("RZ", "TORPEDOES"), ("L", "MAP")]
CTRL_LABEL = {"STICK": "STICK", "Z": "Z", "A": "A / B", "CU": "C-UP/DN", "CL": "C-L/R", "R": "R", "RZ": "R + Z", "L": "L"}
BIT = {"A": 0x8000, "B": 0x4000, "Z": 0x2000, "START": 0x1000, "L": 0x20, "R": 0x10, "CU": 0x8, "CD": 0x4, "CL": 0x2, "CR": 0x1}

# ------------------------------------------------------------------ drawing helpers
def to_img(a): return Image.fromarray(a)

def cine(frame, crop=None, zoom=1.0):
    """640x240 (4:3 at 2:1 pixels) -> 16:9 1920x1080: a 16:9 window of the 4:3 picture"""
    cx, cy, z = crop if crop else (320, 120, 1.0)
    z *= zoom
    hh = 180 / z / 2 * 240 / 240          # rows (of 240) in a 16:9 window
    ww = 640 / z / 2
    cx = min(max(cx, ww), 640 - ww); cy = min(max(cy, hh), 240 - hh)
    box = (cx - ww, cy - hh, cx + ww, cy + hh)
    return to_img(frame).resize((W, H), Image.BICUBIC, box=box)

def grade(img, vig=0.35):
    a = np.asarray(img).astype(np.float32) / 255
    a = np.clip((a - 0.5) * 1.08 + 0.5, 0, 1)                  # a little contrast
    a = a * VIG[..., None] ** vig
    return Image.fromarray((a * 255).astype(np.uint8))

yy, xx = np.mgrid[0:H, 0:W]
VIG = np.clip(1.25 - 0.6 * (((xx - W / 2) / (W * 0.5)) ** 2 + ((yy - H / 2) / (H * 0.5)) ** 2), 0.45, 1).astype(np.float32)

def text(d, xy, s, f, fill, anchor="la", shadow=True, spacing=0):
    if spacing:
        x, y = xy
        if anchor[0] == "m": x -= textw(s, f, spacing) / 2
        elif anchor[0] == "r": x -= textw(s, f, spacing)
        for ch in s:
            if shadow: d.text((x + 3, y + 3), ch, font=f, fill=(0, 0, 0), anchor="l" + anchor[1])
            d.text((x, y), ch, font=f, fill=fill, anchor="l" + anchor[1])
            x += d.textlength(ch, font=f) + spacing
        return
    if shadow: d.text((xy[0] + 3, xy[1] + 3), s, font=f, fill=(0, 0, 0), anchor=anchor)
    d.text(xy, s, font=f, fill=fill, anchor=anchor)

def textw(s, f, spacing=0):
    return sum(f.getlength(ch) + spacing for ch in s) - spacing if spacing else f.getlength(s)

def ease(x): x = min(max(x, 0.0), 1.0); return x * x * (3 - 2 * x)

def caption(img, t):
    d = ImageDraw.Draw(img, "RGBA")
    for t0, t1, s, style in CAPS:
        if not (t0 <= t < t1): continue
        a = min(ease((t - t0) / 0.25), ease((t1 - t) / 0.2))
        if style in ("loc", "loc2"):
            f = font(PIXEL, 30 if style == "loc" else 22)
            y = H - 120 if style == "loc" else H - 80
            x = 96 - (1 - a) * 40
            if style == "loc": d.rectangle([x - 24, y - 4, x - 14, y + 30], fill=AMBER + (int(255 * a),))
            text(d, (x, y), s, f, (255, 255, 255, int(255 * a)) if style == "loc" else (200, 208, 216, int(255 * a)), spacing=2)
        elif style == "big":
            f = font(STENCIL, 88 if len(s) < 24 else 72)
            sc = 1.0 + 0.03 * (t - t0)
            lay = Image.new("RGBA", (W, 240), (0, 0, 0, 0))
            ld = ImageDraw.Draw(lay)
            text(ld, (W // 2, 120), s, f, STEEL + (255,), anchor="mm", spacing=4)
            lay = lay.resize((int(W * sc), int(240 * sc)), Image.BICUBIC)
            al = np.asarray(lay).copy(); al[..., 3] = (al[..., 3] * a).astype(np.uint8)
            img.alpha_composite(Image.fromarray(al), (int(W / 2 - W * sc / 2), int(H / 2 - 120 * sc)))
        elif style == "band":
            f = font(PIXEL, 30)
            d.rectangle([0, H - 96, W, H - 40], fill=(0, 0, 0, int(170 * a)))
            text(d, (W // 2, H - 68), s, f, AMBER + (int(255 * a),), anchor="mm", spacing=3, shadow=False)

# ------------------------------------------------------------------ demo panel (real HUD at 4:3 + controls)
def demo_frame(fr, step, t_local, pressed):
    img = Image.new("RGB", (W, H), NAVY)
    # backdrop: the same frame, blurred and dark
    bg = to_img(fr).resize((W, H), Image.BILINEAR).filter(ImageFilter.GaussianBlur(28))
    img = Image.blend(bg, Image.new("RGB", (W, H), NAVY), 0.72)
    gx, gy, gw, gh = 64, 72, 1248, 936
    img.paste(to_img(fr).resize((gw, gh), Image.LANCZOS), (gx, gy))
    d = ImageDraw.Draw(img, "RGBA")
    d.rectangle([gx - 3, gy - 3, gx + gw + 2, gy + gh + 2], outline=(40, 52, 70), width=3)
    n, title, lines, keys = STEPS[step]
    a = ease(t_local / 0.3)
    px = 1376
    text(d, (px, 150), n, font(STENCIL, 120), AMBER + (int(255 * a),), anchor="ls")
    text(d, (px, 220), title, font(STENCIL, 54 if len(title) < 15 else 46), (255, 255, 255, int(255 * a)), anchor="ls")
    for i, ln in enumerate(lines):
        text(d, (px, 272 + i * 40), ln, font(PIXEL, 23), (200, 208, 216, int(255 * a)), anchor="ls", spacing=1)
    # the controls, lit by the demo player's real presses
    y0 = 400
    text(d, (px, y0 - 20), "CONTROLS", font(PIXEL, 18), (120, 132, 150), anchor="ls", spacing=2)
    for i, (k, what) in enumerate(CTRL):
        y = y0 + 8 + i * 66
        lit = pressed.get(k, 0.0)
        focus = k in keys
        bx = [px, y, px + 168, y + 52]
        fill = (int(30 + 210 * lit), int(40 + 140 * lit), int(56 + 4 * lit), 255)
        d.rounded_rectangle(bx, 8, fill=fill, outline=AMBER if focus else (70, 84, 104), width=3 if focus else 2)
        text(d, (px + 84, y + 27), CTRL_LABEL[k], font(PIXEL, 22), (255, 255, 255) if (lit > 0.3 or focus) else (170, 180, 192), anchor="mm", shadow=False)
        text(d, (px + 190, y + 27), what, font(PIXEL, 22), (255, 255, 255) if focus else (130, 142, 158), anchor="lm", shadow=False)
    return img

def presses(m, i0, i1):
    """which controls the demo player pressed in source frames i0..i1, as glow 0..1"""
    out = {}
    if not m: return out
    for i in range(max(0, i0 - 20), min(len(m), i1 + 1)):
        x = m[i]
        if not x: continue
        pr, hd, st = x[0], x[1], x[2]
        g = max(0.0, 1.0 - (i1 - i) / 20.0)
        def lit(k, v): out[k] = max(out.get(k, 0.0), v)
        if pr & BIT["Z"] and hd & BIT["R"]: lit("RZ", g)
        elif pr & BIT["Z"]: lit("Z", g)
        if pr & (BIT["A"] | BIT["B"]): lit("A", g)
        if pr & (BIT["CU"] | BIT["CD"]): lit("CU", g)
        if (pr | hd) & (BIT["CL"] | BIT["CR"]): lit("CL", g * 0.8)
        if pr & BIT["R"] and not pr & BIT["Z"]: lit("R", g)
        if pr & BIT["L"]: lit("L", g)
        sx = (st & 255); sx = sx - 256 if sx > 127 else sx
        sy = (st >> 8) & 255; sy = sy - 256 if sy > 127 else sy
        if abs(sx) + abs(sy) > 6: lit("STICK", min(1.0, (abs(sx) + abs(sy)) / 40.0) * (1.0 if i == i1 else 0.0))
    return out

# ------------------------------------------------------------------ NetCart pieces
def netcart_card(t_local):
    img = Image.new("RGB", (W, H), NAVY)
    d = ImageDraw.Draw(img, "RGBA")
    for y in range(H):                                               # a faint gradient
        c = int(10 + 10 * (1 - abs(y - H * 0.45) / H))
        d.line([(0, y), (W, y)], fill=(c // 2, c // 2 + 2, c + 10))
    a = ease(t_local / 0.4)
    text(d, (W // 2, 200), "NETCART", font(STENCIL, 140), STEEL + (int(255 * a),), anchor="mm", spacing=6)
    text(d, (W // 2, 300), "CONSOLE-TO-CONSOLE MULTIPLAYER", font(PIXEL, 34), AMBER + (int(255 * a),), anchor="mm", spacing=3)
    # four consoles round the NetCart's own Wi-Fi
    cx, cy, r = W // 2, 640, 290
    pos = [(cx - r * 1.35, cy - 110), (cx + r * 1.35, cy - 110), (cx - r * 1.35, cy + 150), (cx + r * 1.35, cy + 150)]
    k = ease((t_local - 0.5) / 0.8)
    for i, (x, y) in enumerate(pos):                                  # links, drawn in
        for j, (x2, y2) in enumerate(pos):
            if j <= i: continue
            xe, ye = x + (x2 - x) * k, y + (y2 - y) * k
            d.line([(x, y), (xe, ye)], fill=(240, 180, 60, 90), width=3)
    for i in range(4):                                                # radio rings pulse
        ph = (t_local * 0.9 + i * 0.25) % 1.0
        for (x, y) in pos:
            rr = 30 + ph * 120
            d.ellipse([x - rr, y - rr, x + rr, y + rr], outline=(240, 180, 60, int(120 * (1 - ph) * k)), width=2)
    for i, (x, y) in enumerate(pos):                                  # a console: body, cartridge, NetCart under it
        aa = int(255 * ease((t_local - 0.2 - i * 0.12) / 0.3))
        d.rounded_rectangle([x - 110, y - 44, x + 110, y + 44], 16, fill=(52, 56, 66, aa), outline=(120, 128, 140, aa), width=3)
        d.rectangle([x - 46, y - 74, x + 46, y - 40], fill=(90, 96, 108, aa))
        d.rectangle([x - 52, y - 44, x + 52, y - 34], fill=(240, 180, 60, aa))
        text(d, (x, y + 8), f"CONSOLE {i + 1}", font(PIXEL, 20), (230, 234, 240, aa), anchor="mm", shadow=False)
    b = ease((t_local - 1.6) / 0.4)
    text(d, (W // 2, cy + 20), "UP TO 4 CONSOLES", font(STENCIL, 64), (255, 255, 255, int(255 * b)), anchor="mm", spacing=3)
    text(d, (W // 2, cy + 88), "OVER THE NETCART'S OWN WI-FI", font(PIXEL, 24), (200, 208, 216, int(255 * b)), anchor="mm", spacing=2)
    c = ease((t_local - 2.4) / 0.4)
    text(d, (W // 2, 960), "NO PC  -  NO ROUTER  -  NO INTERNET", font(PIXEL, 30), AMBER + (int(255 * c),), anchor="mm", spacing=3)
    return img

def grid_frame(frames, labels, sub=None):
    img = Image.new("RGB", (W, H), (2, 3, 8))
    tw, th, gap = 704, 528, 12
    x0 = (W - 2 * tw - gap) // 2; y0 = (H - 2 * th - gap) // 2
    d = ImageDraw.Draw(img, "RGBA")
    for i, fr in enumerate(frames):
        x = x0 + (i % 2) * (tw + gap); y = y0 + (i // 2) * (th + gap)
        img.paste(to_img(fr).resize((tw, th), Image.LANCZOS), (x, y))
        lab = labels[i]                                    # in the margin beside its screen
        left = i % 2 == 0
        mx = x - 24 if left else x + tw + 24
        d.rectangle([mx - 4 if left else mx, y + 6, mx if left else mx + 4, y + 70], fill=AMBER)
        for k, part in enumerate(lab.split("  -  ")):
            text(d, (mx - 14 if left else mx + 14, y + 22 + k * 30), part, font(PIXEL, 22 if k == 0 else 16),
                 (255, 255, 255) if k == 0 else AMBER, anchor="rm" if left else "lm", shadow=False, spacing=2)
    return img

DISCLAIMER = "NETCART HARDWARE IN DEVELOPMENT  -  MULTIPLAYER FOOTAGE: FOUR CONSOLES IN THE NETCART REFERENCE EMULATOR"

# ------------------------------------------------------------------ title
LOGO = None
def hd_logo():
    """the game's logo (tools/gen_art.py logo()), drawn at 1080p"""
    sys.path.insert(0, REPO + "/tools")
    import gen_art as A
    S_ = 5
    w, h = 296 * S_, 56 * S_
    big, small = A.stencil("", 31 * S_), A.stencil("", 15 * S_)
    mask = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(mask)
    d.text((w // 2, 30 * S_), "NAVAL COMBAT", font=big, fill=255, anchor="ms")
    d.text((w // 2, 51 * S_), "OPERATIONS", font=small, fill=255, anchor="ms")
    face = Image.new("RGB", (w, h)); gd = ImageDraw.Draw(face)
    for y in range(h):
        t = (y % (30 * S_)) / (30 * S_) if y < 32 * S_ else (y - 32 * S_) / (22 * S_)
        c = A.lerp((235, 238, 240), (120, 130, 145), t)
        if 0.42 < t < 0.5: c = A.lerp(c, (255, 255, 255), 0.5)
        gd.line([(0, y), (w, y)], fill=c)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    shadow = mask.filter(ImageFilter.MaxFilter(7)).filter(ImageFilter.GaussianBlur(2 * S_))
    out.paste((0, 0, 0, 200), (2 * S_, 3 * S_), shadow)
    outline = mask.filter(ImageFilter.MaxFilter(2 * S_ + 1))
    out.paste((10, 14, 24, 255), (0, 0), outline)
    out.paste(face, (0, 0), mask)
    d = ImageDraw.Draw(out)
    tw = d.textlength("OPERATIONS", font=small)
    for side in (-1, 1):
        x0 = w // 2 + side * (tw / 2 + 6 * S_); x1 = w // 2 + side * (tw / 2 + 52 * S_)
        d.rectangle([min(x0, x1), 45 * S_, max(x0, x1), 47 * S_], fill=(10, 14, 24, 255))
        d.rectangle([min(x0, x1) + S_, 45 * S_ + S_ // 2, max(x0, x1) - S_, 46 * S_ + S_ // 2], fill=AMBER + (255,))
    return out

TITLE_BG = None
def title_frame(tl):
    global LOGO, TITLE_BG
    if LOGO is None:
        LOGO = hd_logo()
        TITLE_BG = Image.open(REPO + "/assets/gfx/title.png").convert("RGB")
    z = 1.0 + 0.05 * tl / 9.5
    bw, bh = 320 / z, 240 / z * (180 / 240)
    box = (160 - bw / 2, 128 - bh / 2, 160 + bw / 2, 128 + bh / 2)
    img = TITLE_BG.resize((W, H), Image.BICUBIC, box=box)
    img = Image.blend(img, Image.new("RGB", (W, H), (0, 0, 0)), 0.25 + 0.2 * ease((tl - 5.0) / 1.0)).convert("RGBA")
    a = ease((tl - 0.5) / 0.6)
    if a > 0:
        sc = 1.0 + 0.25 * (1 - ease((tl - 0.5) / 1.2))
        lw, lh = int(LOGO.width * sc), int(LOGO.height * sc)
        lg = LOGO.resize((lw, lh), Image.LANCZOS)
        al = np.asarray(lg).copy(); al[..., 3] = (al[..., 3] * a).astype(np.uint8)
        img.alpha_composite(Image.fromarray(al), ((W - lw) // 2, 300 - lh // 2))
    d = ImageDraw.Draw(img, "RGBA")
    b = ease((tl - 5.4) / 0.35)
    if b > 0:
        text(d, (W // 2, 600), "YOUR SHIP.  YOUR CONSOLE.  YOUR BATTLE.", font(STENCIL, 76), (255, 255, 255, int(255 * b)), anchor="mm", spacing=3)
    c = ease((tl - 6.6) / 0.5)
    if c > 0:
        text(d, (W // 2, 700), "3D NAVAL COMBAT FOR NINTENDO 64", font(PIXEL, 30), AMBER + (int(255 * c),), anchor="mm", spacing=3)
        text(d, (W // 2, 752), "NETCART MULTIPLAYER  -  UP TO 4 CONSOLES  (IN DEVELOPMENT)", font(PIXEL, 22), (200, 208, 216, int(255 * c)), anchor="mm", spacing=2)
    return img.convert("RGB")

# ------------------------------------------------------------------ net footage
def NET_PHASES(m):
    """recording frames where each grid shot starts (set by hand from the contact sheets, in net/phases.json)"""
    return {"phase": json.load(open(f"{HERE}/net/phases.json"))}

def net_setup():
    m = json.load(open(f"{HERE}/net/marks.json"))
    m.update(NET_PHASES(m))
    return m

# ------------------------------------------------------------------ render
def shot_at(t):
    for s in S:
        if s["t"] <= t < s["t"] + s["d"]: return s
    return None

def src_index(s, t):
    return s["f"] + int((t - s["t"]) * 60 * s["sp"])

def frame_at(t):
    s = shot_at(t)
    if s is None: return Image.new("RGB", (W, H)), None
    tl = t - s["t"]
    k = s["kind"]
    if k == "black":
        img = Image.new("RGB", (W, H))
    elif k == "title":
        img = title_frame(tl)
    elif k == "netcart":
        img = netcart_card(tl)
    elif k == "grid":
        img = grid_at(s, tl)
    else:
        n = int(s["d"] * 60 * s["sp"]) + 2
        arr = clip_frames(s["src"], s["f"], n)
        i = min(int(tl * 60 * s["sp"]), len(arr) - 1)
        fr = arr[i]
        if k == "cine":
            z = 1.0
            if "push" in s: z = s["push"][0] + (s["push"][1] - s["push"][0]) * tl / s["d"]
            img = grade(cine(fr, s.get("crop"), z))
        elif k == "demo":
            m = meta(s["src"])
            pr = presses(m, s["f"] + i - 1, s["f"] + i) if m else {}
            img = demo_frame(fr, s["step"], tl, pr)
    img = img.convert("RGBA")
    caption(img, t)
    if k in ("grid",) or (k == "grid" and False):
        pass
    if s.get("kind") == "grid" and s.get("phase") != "battle2":
        d = ImageDraw.Draw(img, "RGBA")
        d.rectangle([0, H - 34, W, H], fill=(0, 0, 0, 210))
        text(d, (W // 2, H - 12), DISCLAIMER, font(PIXEL, 14), (170, 178, 190, 220), anchor="ms", shadow=False, spacing=1)
    img = img.convert("RGB")
    # cut flashes, fades
    a = np.asarray(img).astype(np.float32)
    if s.get("flash") and tl < 0.2:
        a = a + (255 - a) * s["flash"] * (1 - tl / 0.2)
    if s.get("fadein") and tl < s["fadein"]:
        a *= ease(tl / s["fadein"])
    if s.get("fadeout") and s["d"] - tl < s["fadeout"]:
        a *= ease((s["d"] - tl) / s["fadeout"])
    if s.get("whiteout") and s["d"] - tl < s["whiteout"]:
        a = a + (255 - a) * ease(1 - (s["d"] - tl) / s["whiteout"])
    if k == "title" and tl > 8.3:
        a *= 1 - ease((tl - 8.3) / 1.2)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), s

# grid shots read the four consoles
NETM = None
def grid_at(s, tl):
    global NETM
    if NETM is None: NETM = net_setup()
    ph = s["phase"]
    st = NETM["phase"][ph]                     # source frame (recording index) where this phase's shot starts
    f = st + int(tl * 60)
    frames = []
    for c in range(4):
        n = int(s["d"] * 60) + 2
        arr = clip_frames(N(c + 1), st, n)
        frames.append(arr[min(int(tl * 60), len(arr) - 1)])
    names = NETM.get("names", ["ABEL", "BECK", "CADE", "DALE"])
    labels = [f"CONSOLE {i + 1}  -  {'HOST' if i == 0 else 'GUEST'}" for i in range(4)]
    img = grid_frame(frames, labels)
    return img

# ------------------------------------------------------------------ audio
def read_wav(p):
    with wave.open(p) as w:
        a = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).astype(np.float32) / 32768
    return a

def mix_audio(out_wav):
    n = int(TOTAL * SR)
    music = read_wav(HERE + "/audio/score.wav")[:n]
    bus = np.zeros((n, 2), np.float32)
    def put(x, at, g=1.0):
        i = int(at * SR)
        if x.ndim == 1: x = np.stack([x, x], 1)
        x = x[: max(0, n - i)]
        bus[i:i + len(x)] += x * g
    for s in S:
        g = s.get("aud", 0.0)
        if not g or not s["src"] or s["src"] == "NET" or s["sp"] != 1.0: continue
        p = s["src"] + ".wav"
        if not os.path.exists(p): continue
        a = read_wav(p)
        i0 = int(s["f"] / 60 * SR); i1 = i0 + int(s["d"] * SR)
        seg = a[i0:i1].copy()
        f = min(len(seg), int(0.012 * SR))
        if f: seg[:f] *= np.linspace(0, 1, f)[:, None]; seg[-f:] *= np.linspace(1, 0, f)[:, None]
        put(seg, s["t"], g * 1.5)
    # demo: let the game's own sound carry it
    for s in S:
        if s["kind"] == "demo":
            p = s["src"] + ".wav"
            a = read_wav(p); i0 = int(s["f"] / 60 * SR); i1 = i0 + int(s["d"] * SR)
            seg = a[i0:i1].copy(); f = int(0.012 * SR)
            seg[:f] *= np.linspace(0, 1, f)[:, None]; seg[-f:] *= np.linspace(1, 0, f)[:, None]
            put(seg, s["t"], 1.8)
    # NetCart grid: console 1's sound (the host's view)
    if os.path.exists(N(1) + ".wav") and os.path.exists(f"{HERE}/net/phases.json"):
        nm = json.load(open(f"{HERE}/net/marks.json")); nm.update(NET_PHASES(nm))
        a = read_wav(N(1) + ".wav")
        for s in S:
            if s["kind"] != "grid": continue
            i0 = int(nm["phase"][s["phase"]] / 60 * SR); seg = a[i0:i0 + int(s["d"] * SR)].copy()
            f = int(0.012 * SR); seg[:f] *= np.linspace(0, 1, f)[:, None]; seg[-f:] *= np.linspace(1, 0, f)[:, None]
            put(seg, s["t"], 0.8 if s["phase"].startswith("battle") else 0.5)
    # punctuation from the game's own effects (tools/gen_audio.py)
    put(G.whistle(1.7) * 0.8, 6.35, 0.9)
    put(G.splash(1.6, 1.0) * 0.9, 8.0, 1.0)
    put(G.hit(1.4, 1.0), 62.0, 0.9)
    put(G.hit(1.4, 1.0), 68.0, 0.8)
    put(G.sink(4.5) * 0.7, 62.2, 0.6)
    # ducking: music down a little under the demo
    duck = np.ones(n, np.float32)
    for t0, t1, gdb in [(24.0, 40.0, 0.75), (44.0, 48.0, 0.85)]:
        i0, i1 = int(t0 * SR), int(t1 * SR)
        ramp = int(0.3 * SR)
        duck[i0:i1] = gdb
        duck[i0 - ramp:i0] = np.linspace(1, gdb, ramp); duck[i1:i1 + ramp] = np.linspace(gdb, 1, ramp)
    out = music * duck[:, None] * 0.85 + np.tanh(bus * 0.9) * 0.75
    out = np.tanh(out * 1.1) / np.tanh(1.1)
    peak = np.max(np.abs(out)); out = out / peak * 0.93
    with wave.open(out_wav, "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((out * 32767).astype(np.int16).tobytes())

def render(out_mp4, t0=0.0, t1=TOTAL):
    wav = HERE + "/audio/mix.wav"
    mix_audio(wav)
    ff = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
                           "-ss", str(t0), "-t", str(t1 - t0), "-i", wav,
                           "-c:v", "libx264", "-preset", "medium", "-crf", "16", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "256k",
                           "-movflags", "+faststart", "-shortest", out_mp4], stdin=subprocess.PIPE)
    n0, n1 = int(t0 * FPS), int(t1 * FPS)
    last = None
    for i in range(n0, n1):
        img, s = frame_at(i / FPS)
        if s is not last:                      # free decoded clips no longer needed
            for k in list(_cache):
                if s is None or k[0] != s.get("src"): pass
            last = s
        ff.stdin.write(np.asarray(img).tobytes())
        if i % 150 == 0: print(f"{i / FPS:5.1f}s", flush=True)
    ff.stdin.close(); ff.wait()

if __name__ == "__main__":
    args = sys.argv[1:]
    if args and args[0] == "--still":
        os.makedirs(HERE + "/stills", exist_ok=True)
        for t in args[1:]:
            img, _ = frame_at(float(t)); img.save(f"{HERE}/stills/s_{float(t):05.1f}.png")
        sys.exit(0)
    out = args[0] if args else HERE + "/trailer.mp4"
    t0 = float(args[1]) if len(args) > 1 else 0.0
    t1 = float(args[2]) if len(args) > 2 else TOTAL
    render(out, t0, t1)
