#!/usr/bin/env python3
"""The itch.io cover: the game's title scene (assets/gfx/title.png, scaled up
in whole pixels), the logo drawn large by tools/gen_art.py, and two lines in
the game's HUD font.

    python3 itch/cover.py [out dir]     ->  cover.png (1260x1000) and cover-630x500.png

itch.io shows covers at 315x250 and asks for 630x500; the 1260x1000 one is
for sharp screens.
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_art  # noqa: E402

W, H = 1260, 1000
PIXEL = os.path.join(ROOT, "assets/fonts/src/Silkscreen-Regular.ttf")
AMBER, PALE = (240, 180, 60), (226, 232, 240)


def text_line(img, y, text, size, colour):
    """A line of the HUD font, centred, with a dark outline so it reads over the art."""
    font = ImageFont.truetype(PIXEL, size)
    d = ImageDraw.Draw(img)
    w = d.textlength(text, font=font)
    x = (W - w) / 2
    for dx in (-3, 0, 3):
        for dy in (-3, 0, 3):
            d.text((x + dx, y + dy), text, font=font, fill=(6, 8, 16))
    d.text((x, y), text, font=font, fill=colour)


def cover():
    # the title scene at 5x in whole pixels: 1600x1200, cropped to keep the
    # battleship, the sun and the aircraft
    art = Image.open(os.path.join(ROOT, "assets/gfx/title.png")).convert("RGB")
    big = art.resize((art.width * 5, art.height * 5), Image.NEAREST)
    x0, y0 = 270, 120
    img = big.crop((x0, y0, x0 + W, y0 + H))
    # darken the sky behind the logo a little
    shade = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(shade)
    for y in range(0, 420):
        d.line([(0, y), (W, y)], fill=int(150 * (1 - y / 420) ** 1.5))
    img = Image.composite(Image.new("RGB", (W, H), (4, 6, 14)), img, shade)

    lg = gen_art.logo((1120, 212))
    img.paste(lg, ((W - lg.width) // 2, 52), lg)
    text_line(img, 290, "WWII NAVAL BATTLES", 48, PALE)
    text_line(img, 350, "FOR THE NINTENDO 64", 48, PALE)

    # a band along the bottom for the NetCart line
    band = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(band)
    for y in range(H - 190, H):
        d.line([(0, y), (W, y)], fill=int(200 * min(1, (y - (H - 190)) / 90)))
    img = Image.composite(Image.new("RGB", (W, H), (4, 6, 14)), img, band)
    text_line(img, H - 102, "ONLINE PLAY WITH NETCART", 48, AMBER)
    return img


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "out")
    os.makedirs(out, exist_ok=True)
    img = cover()
    img.save(os.path.join(out, "cover.png"))
    img.resize((630, 500), Image.LANCZOS).save(os.path.join(out, "cover-630x500.png"))
    print("wrote", os.path.join(out, "cover.png"), "and cover-630x500.png")


if __name__ == "__main__":
    main()
