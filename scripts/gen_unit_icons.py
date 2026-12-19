#!/usr/bin/env python3
"""Adds the Crossbowman and Battering Ram cells to assets/ui/troops_packed.png.

The sheet is 128px cells in one row (Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan).
The two units added on Dec 19 get cells 7 and 8, drawn here so the sheet stays reproducible. These
are placeholders until a proper painted pass; they match the palette and the silhouette size.
"""
import colorsys
from PIL import Image, ImageDraw

SRC = "assets/ui/troops_packed.png"
CELL = 128
OUT = SRC


def outline(d, pts, fill, edge, w=3):
    d.polygon(pts, fill=edge)
    d.line(pts + [pts[0]], fill=edge, width=w)


def shade(img, box, top, bottom):
    """Vertical gradient inside box."""
    x0, y0, x1, y1 = box
    d = ImageDraw.Draw(img)
    for y in range(y0, y1):
        t = (y - y0) / max(1, (y1 - y0 - 1))
        c = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        d.line([(x0, y), (x1, y)], fill=c)


def tinted(src, mult, warm=0):
    """A copy of a painted cell with a colour shift, so the new units match the sheet's style."""
    out = src.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b = px[x, y]
            if r + g + b == 0:
                continue                                  # keep the transparent-ish black background
            r = min(255, int(r * mult[0] + warm))
            g = min(255, int(g * mult[1] + warm * 0.6))
            b = min(255, int(b * mult[2] + warm * 0.3))
            px[x, y] = (r, g, b)
    return out


def remap_hue(src, lo, hi, target, sat_mul=1.0, val_mul=1.0, sat_floor=0.15):
    """Repaint a hue band of a painted cell to another hue.

    The painted cells carry the style: texture, rim light, painted faces. Shifting the hue of one
    band (the archer's green coat, the catapult's teal trim) keeps all of that and still makes the
    unit read as a different one at the 74px the battle bar uses, which a global tint does not.
    """
    out = src.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b = px[x, y]
            if r + g + b == 0:
                continue
            h, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, b / 255.0)
            deg = h * 360.0
            if s < sat_floor or not (lo <= deg <= hi):
                continue
            t = (deg - lo) / max(1.0, (hi - lo))                  # keep the band's internal variation
            nh = (target[0] + t * (target[1] - target[0])) / 360.0
            ns = min(1.0, s * sat_mul)
            nv = min(1.0, v * val_mul)
            nr, ng, nb = colorsys.hsv_to_rgb(nh % 1.0, ns, nv)
            px[x, y] = (int(nr * 255), int(ng * 255), int(nb * 255))
    return out


def stone_to_timber(src, hue=0.078, sat=0.42):
    """Grey stone -> timber, keeping every painted highlight and shadow."""
    out = src.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b = px[x, y]
            if r + g + b == 0:
                continue
            h, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, b / 255.0)
            if s > 0.22 or v < 0.18 or v > 0.80:          # colour, shadow, and the white smoke stay
                continue
            nr, ng, nb = colorsys.hsv_to_rgb(hue, min(1.0, sat * (0.55 + 0.9 * v)), min(1.0, v * 1.02))
            px[x, y] = (int(nr * 255), int(ng * 255), int(nb * 255))
    return out


def cell(sheet, index):
    return sheet.crop((index * CELL, 0, (index + 1) * CELL, CELL))


def main():
    sheet = Image.open(SRC).convert("RGB")
    w, h = sheet.size
    assert w >= 7 * CELL and h == 2 * CELL, (w, h)
    out = Image.new("RGB", (9 * CELL, h), (0, 0, 0))
    out.paste(sheet, (0, 0))
    # The painted Archer and Catapult cells, re-tinted: a cool steel-green crossbowman and a warm
    # brown ram. Placeholders until a proper painted pass, but they sit in the sheet's style.
    # Crossbowman: the archer's green cloth and hood go steel blue, which is the wiki unit's colour.
    cross = remap_hue(cell(sheet, 1), 60, 175, (200, 232), sat_mul=0.85, val_mul=0.95)
    # Battering Ram: the catapult's grey stone becomes timber. Only the low-saturation stone is
    # remapped (and not the white smoke, which sits above it in value), so the painted shading,
    # the iron straps and the crew survive untouched.
    ram = stone_to_timber(cell(sheet, 4))
    out.paste(cross, (7 * CELL, 0))
    out.paste(ram, (8 * CELL, 0))
    # the white silhouette row keeps its shape
    out.paste(sheet.crop((1 * CELL, CELL, 2 * CELL, 2 * CELL)), (7 * CELL, CELL))
    out.paste(sheet.crop((4 * CELL, CELL, 5 * CELL, 2 * CELL)), (8 * CELL, CELL))
    out.save(OUT)
    print("wrote", OUT, out.size)


if __name__ == "__main__":
    main()
