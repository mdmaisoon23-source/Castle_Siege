#!/usr/bin/env python3
"""Generates assets/ui/troops_battle.png - one cell per troop type and frame.

Why a generator: the battle units are the last procedural art in the game. Two earlier passes
(flat primitives at 64px, and lit polygons at 128px) failed because they were judged at the size
the icons are shown (44-74px), where flat vector shapes read as cartoon next to painted art.

This pass targets the size the units are actually seen at: a soldier is about 21-26px tall on the
battlefield. Everything is drawn at 4x supersample and then downsampled twice (4x -> sheet cell ->
display size), so the display sees smooth anti-aliased shading rather than hard polygon edges. The
look is deliberately "painted miniature": dark outline, three tones per surface, a rim light from
the upper left.

Layout: 9 columns (the game's UT order: sword, archer, knight, giant, catapult, king, mage,
crossbow, ram) x 6 rows (walk cycle 0-3, attack 4-5). 64px cells, so 576 x 384.

Run with --preview to also write /tmp/troop_preview.png at true display size.
"""
import sys
from PIL import Image, ImageDraw, ImageChops, ImageFilter

CELL = 64
S = 4                      # supersample factor
TYPES = ["sword", "archer", "knight", "giant", "catapult", "king", "mage", "crossbow", "ram"]
FRAMES = 6                 # 0-3 walk, 4-5 attack

SKIN = (238, 198, 158)
SKIN_D = (196, 150, 112)
LEATHER = (92, 66, 42)
DARK = (38, 34, 40)
METAL = (176, 182, 194)
STEEL = (214, 220, 232)
GOLD = (238, 198, 78)

# tunic, trim, weapon/metal, headgear
CFG = {
    "sword":    ((58, 96, 178), (208, 176, 92), METAL, "helm"),
    "archer":   ((62, 126, 76), (198, 186, 120), LEATHER, "hood"),
    "knight":   ((196, 202, 214), (176, 44, 40), STEEL, "helm"),
    "giant":    ((176, 96, 44), (96, 60, 32), (120, 84, 46), "hair"),
    "catapult": ((120, 88, 54), (78, 56, 36), METAL, None),
    "king":     ((232, 190, 60), (176, 30, 36), GOLD, "crown"),
    "mage":     ((124, 66, 196), (72, 40, 128), LEATHER, "wizard"),
    "crossbow": ((72, 82, 132), (40, 46, 74), LEATHER, "hat"),
    "ram":      ((140, 96, 52), (108, 40, 34), METAL, None),
}


def mul(c, f):
    return tuple(max(0, min(255, int(v * f))) for v in c[:3]) + ((c[3] if len(c) > 3 else 255),)


def part(d, pts, col, light=0.30, dark=0.34):
    """One surface: base, a darker rim on the lower right, a lighter patch upper left."""
    d.polygon(pts, fill=col)
    cx = sum(p[0] for p in pts) / len(pts)
    cy = sum(p[1] for p in pts) / len(pts)

    def scaled(sx, sy, ox, oy):
        return [(cx + (x - cx) * sx + ox, cy + (y - cy) * sy + oy) for (x, y) in pts]

    d.polygon(scaled(0.94, 0.94, 1.6 * S, 1.6 * S), fill=mul(col, 1 - dark))
    d.polygon(scaled(0.70, 0.70, -1.4 * S, -1.4 * S), fill=mul(col, 1 + light))


def limb(d, x0, y0, x1, y1, w, col):
    """A tapered limb with a dark edge on one side and a light edge on the other."""
    import math
    dx, dy = x1 - x0, y1 - y0
    L = math.hypot(dx, dy) or 1.0
    nx, ny = -dy / L, dx / L
    h = w / 2.0
    d.line([(x0, y0), (x1, y1)], fill=col, width=max(1, int(w)))
    d.line([(x0 + nx * h * 0.55, y0 + ny * h * 0.55), (x1 + nx * h * 0.55, y1 + ny * h * 0.55)],
           fill=mul(col, 0.70), width=max(1, int(w * 0.35)))
    d.line([(x0 - nx * h * 0.55, y0 - ny * h * 0.55), (x1 - nx * h * 0.55, y1 - ny * h * 0.55)],
           fill=mul(col, 1.22), width=max(1, int(w * 0.30)))


def headgear(d, cx, cy, r, kind, col):
    if kind == "helm":
        d.ellipse([cx - r, cy - r * 1.12, cx + r, cy + r * 0.9], fill=METAL)
        d.ellipse([cx - r * 0.62, cy - r * 1.05, cx + r * 0.30, cy - r * 0.1], fill=mul(METAL, 1.25))
        d.line([(cx, cy - r * 1.2), (cx, cy - r * 0.05)], fill=mul(METAL, 0.72), width=int(1.2 * S))
    elif kind == "hood":
        d.polygon([(cx - r * 1.25, cy + r * 0.75), (cx - r * 1.1, cy - r * 0.9),
                   (cx, cy - r * 1.55), (cx + r * 1.1, cy - r * 0.9), (cx + r * 1.2, cy + r * 0.6)],
                  fill=mul(col, 0.86))
    elif kind == "hat":
        d.ellipse([cx - r * 1.7, cy - r * 1.15, cx + r * 1.7, cy - r * 0.35], fill=mul(col, 0.78))
        d.ellipse([cx - r * 0.85, cy - r * 1.95, cx + r * 0.85, cy - r * 0.55], fill=col)
    elif kind == "crown":
        d.polygon([(cx - r, cy - r * 0.8), (cx - r * 0.55, cy - r * 1.9), (cx - r * 0.15, cy - r * 1.0),
                   (cx + r * 0.25, cy - r * 2.1), (cx + r * 0.6, cy - r * 1.0),
                   (cx + r, cy - r * 1.8), (cx + r, cy - r * 0.8)], fill=GOLD)
    elif kind == "wizard":
        d.polygon([(cx - r * 1.15, cy - r * 0.55), (cx + r * 1.15, cy - r * 0.55),
                   (cx + r * 0.15, cy - r * 3.0)], fill=mul(col, 0.8))
    elif kind == "hair":
        d.ellipse([cx - r * 1.05, cy - r * 1.15, cx + r * 1.05, cy + r * 0.55], fill=mul(col, 0.62))


def humanoid(img, cx, feet, t, frame, scale=1.0, mount=False):
    """Draws one figure. cx/feet are in cell pixels; everything else is relative to scale."""
    d = ImageDraw.Draw(img)
    scale *= S                            # geometry is authored in cell px, drawn supersampled
    tunic, trim, weapon, gear = CFG[t]
    walk = [0.0, 0.55, 0.0, -0.55, 0.25, -0.35][frame % 6]
    bob = [0.0, -0.6, 0.0, -0.6, -1.6, 0.4][frame % 6]
    atk = frame >= 4

    H = 34.0 * scale                      # body height, feet to shoulder
    hip = feet - H * 0.42 + bob
    shoulder = feet - H * 0.88 + bob
    headr = 3.6 * scale
    heady = shoulder - headr * 0.95

    if mount:
        # horse: barrel, neck, head, four legs
        mcol = (128, 86, 44)
        body_y = feet - 12 * scale
        d.ellipse([cx - 15 * scale, body_y - 7 * scale, cx + 13 * scale, body_y + 6 * scale], fill=mcol)
        d.ellipse([cx - 12 * scale, body_y - 6 * scale, cx + 9 * scale, body_y - 1 * scale], fill=mul(mcol, 1.22))
        for lx, sw in ((-11, 1), (-6, -1), (7, 1), (11, -1)):
            limb(d, cx + lx * scale, body_y + 4 * scale,
                 cx + (lx + sw * walk * 3) * scale, feet, 2.2 * scale, mul(mcol, 0.8))
        d.polygon([(cx + 8 * scale, body_y - 5 * scale), (cx + 17 * scale, body_y - 17 * scale),
                   (cx + 21 * scale, body_y - 15 * scale), (cx + 13 * scale, body_y - 2 * scale)],
                  fill=mul(mcol, 0.92))
        d.ellipse([cx + 16 * scale, body_y - 20 * scale, cx + 25 * scale, body_y - 14 * scale],
                  fill=mul(mcol, 1.05))
        d.polygon([(cx - 4 * scale, body_y - 5 * scale), (cx + 6 * scale, body_y - 5 * scale),
                   (cx + 6 * scale, body_y - 1 * scale), (cx - 4 * scale, body_y - 1 * scale)],
                  fill=(168, 34, 34))
        feet = body_y + 1 * scale
        hip = feet - 2 * scale
        shoulder = feet - H * 0.62
        heady = shoulder - headr * 0.95

    # legs
    for sgn in (-1, 1):
        limb(d, cx + sgn * 2.2 * scale, hip,
             cx + sgn * 2.2 * scale + walk * 3.2 * sgn * scale, feet - 0.5, 2.6 * scale, mul(LEATHER, 1.0))
        d.ellipse([cx + sgn * 2.2 * scale + walk * 3.2 * sgn * scale - 2.4 * scale, feet - 1.6 * scale,
                   cx + sgn * 2.2 * scale + walk * 3.2 * sgn * scale + 2.4 * scale, feet + 1.2 * scale],
                  fill=mul(LEATHER, 0.6))

    # torso: a tapered slab, wider at the shoulders
    hw = 5.4 * scale
    part(d, [(cx - hw * 0.82, hip + 1.0 * scale), (cx + hw * 0.82, hip + 1.0 * scale),
             (cx + hw, shoulder), (cx - hw, shoulder)], tunic)
    # belt
    d.polygon([(cx - hw * 0.9, hip - 1.0 * scale), (cx + hw * 0.9, hip - 1.0 * scale),
               (cx + hw * 0.9, hip + 1.2 * scale), (cx - hw * 0.9, hip + 1.2 * scale)], fill=trim)

    # arms
    swing = -walk * 0.6 if not atk else 1.1
    for sgn, ph in ((-1, swing), (1, -swing if not atk else 0.9)):
        ex = cx + sgn * (hw + 1.0 * scale) + ph * 3.0 * sgn * scale
        ey = shoulder + (10.0 if atk else 9.0) * scale
        limb(d, cx + sgn * (hw * 0.9), shoulder + 1.0 * scale, ex, ey, 2.4 * scale, mul(tunic, 0.92))
        d.ellipse([ex - 1.8 * scale, ey - 1.6 * scale, ex + 1.8 * scale, ey + 1.8 * scale], fill=SKIN)

    # head
    d.ellipse([cx - headr, heady - headr, cx + headr, heady + headr], fill=SKIN)
    d.ellipse([cx - headr * 0.9, heady - headr * 0.95, cx + headr * 0.1, heady - headr * 0.05],
              fill=mul(SKIN, 1.10))
    d.ellipse([cx - headr * 0.75, heady + headr * 0.1, cx + headr * 0.85, heady + headr * 1.0],
              fill=SKIN_D)
    if gear:
        headgear(d, cx, heady, headr, gear, tunic)

    # weapons
    wx = cx + hw + 1.5 * scale
    if t in ("sword", "king"):
        d.line([(wx - 1.5 * scale, shoulder + 6 * scale), (wx + 1.5 * scale, shoulder - 6 * scale)],
               fill=STEEL, width=int(1.5 * S * scale))
        d.line([(wx - 3 * scale, shoulder + 4 * scale), (wx + 0.5 * scale, shoulder + 4 * scale)],
               fill=GOLD if t == "king" else LEATHER, width=int(1.4 * S * scale))
    elif t == "archer":
        d.arc([wx - 5 * scale, shoulder - 4 * scale, wx + 5 * scale, shoulder + 12 * scale],
              start=-70, end=70, fill=mul(LEATHER, 0.9), width=int(1.3 * S * scale))
        d.line([(wx - 3 * scale, shoulder - 3 * scale), (wx - 3 * scale, shoulder + 11 * scale)],
               fill=(226, 226, 210), width=max(1, int(0.5 * S * scale)))
    elif t == "crossbow":
        d.line([(cx + 1 * scale, shoulder + 5 * scale), (wx + 5 * scale, shoulder + 5 * scale)],
               fill=mul(LEATHER, 1.1), width=int(1.4 * S * scale))
        d.line([(wx + 4 * scale, shoulder + 1 * scale), (wx + 4 * scale, shoulder + 9 * scale)],
               fill=METAL, width=int(1.3 * S * scale))
    elif t == "mage":
        d.line([(wx, feet), (wx, shoulder - 8 * scale)], fill=mul(LEATHER, 1.05), width=int(1.2 * S * scale))
        d.ellipse([wx - 2.6 * scale, shoulder - 11 * scale, wx + 2.6 * scale, shoulder - 5.6 * scale],
                  fill=(120, 210, 255))
    elif t == "knight":
        d.line([(cx + hw, shoulder + 8 * scale), (cx + hw + 13 * scale, shoulder - 2 * scale)],
               fill=STEEL, width=int(1.2 * S * scale))
    elif t == "giant":
        d.line([(wx, feet - 2 * scale), (wx + 1 * scale, shoulder - 3 * scale)],
               fill=(104, 72, 40), width=int(3.0 * S * scale))
        d.ellipse([wx - 3.4 * scale, shoulder - 8 * scale, wx + 5.4 * scale, shoulder + 0.6 * scale],
                  fill=(96, 66, 38))


def machine(img, cx, feet, t, frame):
    """Catapult and battering ram: no legs, a wooden engine that works on the attack frames."""
    d = ImageDraw.Draw(img)
    u = S
    tunic, trim, weapon, _ = CFG[t]
    atk = frame >= 4
    if t == "catapult":
        for wx in (-10, 10):
            d.ellipse([cx + (wx - 4) * u, feet - 7 * u, cx + (wx + 4) * u, feet + 1 * u], fill=mul(LEATHER, 0.55))
            d.ellipse([cx + (wx - 1.6) * u, feet - 5.4 * u, cx + (wx + 1.6) * u, feet - 2.2 * u],
                      fill=mul(LEATHER, 1.3))
        part(d, [(cx - 12 * u, feet - 8 * u), (cx + 12 * u, feet - 8 * u),
                 (cx + 10 * u, feet - 12 * u), (cx - 10 * u, feet - 12 * u)], tunic)
        ang = -2.4 if not atk else -1.1
        import math
        tx, ty = cx + math.cos(ang) * 15 * u, feet - 10 * u + math.sin(ang) * 15 * u
        d.line([(cx, feet - 10 * u), (tx, ty)], fill=mul(trim, 1.1), width=int(2.0 * u))
        d.ellipse([tx - 2.6 * u, ty - 2.6 * u, tx + 2.6 * u, ty + 2.6 * u], fill=(150, 146, 140))
    else:
        for wx in (-9, 0, 9):
            d.ellipse([cx + (wx - 3.4) * u, feet - 6 * u, cx + (wx + 3.4) * u, feet + 1 * u],
                      fill=mul(LEATHER, 0.55))
            d.ellipse([cx + (wx - 1.2) * u, feet - 4.6 * u, cx + (wx + 1.2) * u, feet - 2 * u],
                      fill=mul(LEATHER, 1.3))
        part(d, [(cx - 12 * u, feet - 8 * u), (cx + 12 * u, feet - 8 * u),
                 (cx + 12 * u, feet - 13 * u), (cx - 12 * u, feet - 13 * u)], tunic)
        part(d, [(cx - 9 * u, feet - 13 * u), (cx + 9 * u, feet - 13 * u),
                 (cx + 5 * u, feet - 22 * u), (cx - 5 * u, feet - 22 * u)], trim)
        lunge = 5 * u if atk else 0
        d.line([(cx - 6 * u, feet - 16 * u), (cx + 11 * u + lunge, feet - 16 * u)],
               fill=mul(tunic, 1.15), width=int(2.6 * u))
        d.ellipse([cx + 9 * u + lunge, feet - 19 * u, cx + 15 * u + lunge, feet - 13 * u], fill=METAL)
    # a crewman so the engine reads as manned
    humanoid(img, cx - 14 * u, feet, "sword", frame, scale=0.55)


def outline(img, col=DARK, w=2):
    """Dark keyline around the whole silhouette, plus a rim light from the upper left."""
    a = img.split()[3]
    grown = a.filter(ImageFilter.MaxFilter(w * 2 + 1))
    edge = ImageChops.subtract(grown, a)
    base = Image.new("RGBA", img.size, (0, 0, 0, 0))
    base.paste(Image.new("RGBA", img.size, col + (255,)), (0, 0), edge)
    out = Image.alpha_composite(base, img)

    shifted = ImageChops.offset(a, w, w)
    rim = ImageChops.subtract(a, shifted).filter(ImageFilter.GaussianBlur(0.6))
    rim = ImageChops.multiply(rim, a)
    lit = Image.new("RGBA", img.size, (255, 246, 224, 0))
    lit.putalpha(rim.point(lambda v: int(v * 0.55)))
    return Image.alpha_composite(out, lit)


def render(t, frame):
    """One cell, supersampled then reduced to CELL px."""
    big = Image.new("RGBA", (CELL * S, CELL * S), (0, 0, 0, 0))
    cx = CELL * S / 2.0
    feet = (CELL - 4) * S
    if t in ("catapult", "ram"):
        machine(big, cx, feet, t, frame)
    elif t == "knight":
        humanoid(big, cx, feet, t, frame, scale=0.72, mount=True)
    elif t == "giant":
        humanoid(big, cx, feet, t, frame, scale=1.12)
    elif t == "king":
        humanoid(big, cx, feet, t, frame, scale=1.0)
    else:
        humanoid(big, cx, feet, t, frame, scale=0.94)
    big = outline(big)
    return big.resize((CELL, CELL), Image.LANCZOS)


def main():
    sheet = Image.new("RGBA", (CELL * len(TYPES), CELL * FRAMES), (0, 0, 0, 0))
    for c, t in enumerate(TYPES):
        for r in range(FRAMES):
            sheet.paste(render(t, r), (c * CELL, r * CELL))
    sheet.save("assets/ui/troops_battle.png")
    print("wrote assets/ui/troops_battle.png", sheet.size)

    if "--preview" in sys.argv:
        # True display size: a soldier is ~22px tall in game, i.e. the 64px cell shown at ~28px.
        zoom = 0.44
        disp = sheet.resize((int(sheet.width * zoom), int(sheet.height * zoom)), Image.LANCZOS)
        bg = Image.new("RGBA", (disp.width + 8, disp.height * 3 + 24), (96, 132, 72, 255))
        bg.alpha_composite(disp, (4, 4))                       # 1x display size
        mid = sheet.resize((int(sheet.width * 0.9), int(sheet.height * 0.9)), Image.LANCZOS)
        bg.alpha_composite(mid, (4, disp.height + 12))         # ~1.8x for inspection
        bg.convert("RGB").save("/tmp/troop_preview.png")
        print("wrote /tmp/troop_preview.png", bg.size)


if __name__ == "__main__":
    main()
