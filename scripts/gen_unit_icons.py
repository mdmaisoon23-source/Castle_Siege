#!/usr/bin/env python3
"""Adds the Crossbowman and Battering Ram cells to assets/ui/troops_packed.png.

The sheet is 128px cells in one row (Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan).
The two units added on Dec 19 get cells 7 and 8, drawn here so the sheet stays reproducible. These
are placeholders until a proper painted pass; they match the palette and the silhouette size.
"""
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


def cell(sheet, index):
    return sheet.crop((index * CELL, 0, (index + 1) * CELL, CELL))


def main():
    sheet = Image.open(SRC).convert("RGB")
    w, h = sheet.size
    assert w == 7 * CELL and h == 2 * CELL, (w, h)
    out = Image.new("RGB", (9 * CELL, h), (0, 0, 0))
    out.paste(sheet, (0, 0))
    # The painted Archer and Catapult cells, re-tinted: a cool steel-green crossbowman and a warm
    # brown ram. Placeholders until a proper painted pass, but they sit in the sheet's style.
    out.paste(tinted(cell(sheet, 1), (0.82, 0.95, 1.05), -6), (7 * CELL, 0))
    out.paste(tinted(cell(sheet, 4), (1.06, 0.94, 0.74), 8), (8 * CELL, 0))
    # the white silhouette row keeps its shape
    out.paste(sheet.crop((1 * CELL, CELL, 2 * CELL, 2 * CELL)), (7 * CELL, CELL))
    out.paste(sheet.crop((4 * CELL, CELL, 5 * CELL, 2 * CELL)), (8 * CELL, CELL))
    out.save(OUT)
    print("wrote", OUT, out.size)


if __name__ == "__main__":
    main()
