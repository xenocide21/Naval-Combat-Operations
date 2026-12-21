#!/usr/bin/env python3
"""Naval Combat Operations - builds the HUD font.

The HUD and menus are laid out for a monospaced font 6 pixels wide (the
column positions, the centring and the number padding all count on it), so
the HUD face is Silkscreen (SIL Open Font License, assets/fonts/src/) redrawn
on a fixed 6 pixel grid: each glyph is drawn pixel for pixel at Silkscreen's
own 8 pixel size and centred in a 5 pixel cell, leaving a 1 pixel gap for the
outline the game adds. The result, assets/fonts/nco_hud.ttf, is a Modified
Version under the OFL, under its own name, "NCO HUD".

The heading face, Saira Stencil One, is used as it is.

Committed output, so the build needs no Python packages. Needs fonttools and
Pillow to run:  python3 tools/gen_fonts.py
"""
import os
from PIL import Image, ImageDraw, ImageFont
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

ROOT = os.path.join(os.path.dirname(__file__), "..")
SRC = os.path.join(ROOT, "assets/fonts/src/Silkscreen-Regular.ttf")
OUT = os.path.join(ROOT, "assets/fonts/nco_hud.ttf")

PX = 125            # font units per pixel: 8 pixels to the em
CELL = 6            # advance in pixels
INK = 5             # widest glyph
BASE = 12           # baseline row in the scratch image


# Glyphs redrawn for the fixed grid: Silkscreen's I is a single stroke, which
# leaves holes in monospaced words ("OPERATI ONS"). Rows top to bottom; the
# last row sits on the baseline.
OVERRIDE = {
    "I": ["###", ".#.", ".#.", ".#.", "###"],
    "i": ["###", ".#.", ".#.", ".#.", "###"],
}


def glyph_bitmap(font, ch):
    if ch in OVERRIDE:
        rows = OVERRIDE[ch]
        dx = (INK - len(rows[0])) // 2
        return [(x + dx, len(rows) - 1 - y) for y, r in enumerate(rows) for x, v in enumerate(r) if v == "#"]
    im = Image.new("1", (24, 20), 0)
    d = ImageDraw.Draw(im)
    d.fontmode = "1"
    d.text((6, BASE), ch, font=font, fill=1, anchor="ls")
    bb = im.getbbox()
    if not bb:
        return []
    w = bb[2] - bb[0]
    assert w <= INK, (ch, w)
    dx = (INK - w) // 2
    px = []
    for y in range(bb[1], bb[3]):
        for x in range(bb[0], bb[2]):
            if im.getpixel((x, y)):
                px.append((x - bb[0] + dx, BASE - 1 - y))   # row 0 sits on the baseline
    return px


def main():
    font = ImageFont.truetype(SRC, 8)
    chars = [chr(c) for c in range(32, 127)]
    names = {c: ("space" if c == " " else "uni%04X" % ord(c)) for c in chars}
    order = [".notdef"] + [names[c] for c in chars]

    glyphs, metrics = {}, {}
    pen = TTGlyphPen(None)
    glyphs[".notdef"] = pen.glyph()
    metrics[".notdef"] = (CELL * PX, 0)
    top = 0
    for c in chars:
        pen = TTGlyphPen(None)
        for x, y in glyph_bitmap(font, c):
            x0, y0, x1, y1 = x * PX, y * PX, (x + 1) * PX, (y + 1) * PX
            pen.moveTo((x0, y0)); pen.lineTo((x0, y1)); pen.lineTo((x1, y1)); pen.lineTo((x1, y0))
            pen.closePath()
            top = max(top, y + 1)
        glyphs[names[c]] = pen.glyph()
        metrics[names[c]] = (CELL * PX, 0)

    fb = FontBuilder(8 * PX, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap({ord(c): names[c] for c in chars})
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=7 * PX, descent=-2 * PX)
    fb.setupNameTable({
        "familyName": "NCO HUD", "styleName": "Regular",
        "copyright": "Copyright 2001 The Silkscreen Project Authors (https://github.com/googlefonts/silkscreen); "
                     "monospaced redraw for Naval Combat Operations",
        "licenseDescription": "This Font Software is licensed under the SIL Open Font License, Version 1.1.",
    })
    fb.setupOS2(sTypoAscender=7 * PX, sTypoDescender=-2 * PX, usWinAscent=7 * PX, usWinDescent=2 * PX,
                sCapHeight=5 * PX, sxHeight=5 * PX)
    fb.setupPost(isFixedPitch=1)
    fb.save(OUT)
    print("wrote", OUT, "top", top, "px")


if __name__ == "__main__":
    main()
