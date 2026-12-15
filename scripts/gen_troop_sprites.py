#!/usr/bin/env python3
"""Generates assets/ui/troops_battle.png: one 64x64 cell per troop type and walk frame.

Layout: 7 columns (Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan) x 6 rows
(walk cycle). Drawn from primitives so the sheet can be regenerated or retinted; the game
falls back to its procedural figures if the file is missing.
"""
from PIL import Image, ImageDraw

CELL = 64
TYPES = ["infantry", "archer", "cavalry", "templar", "catapult", "king", "sultan"]
FRAMES = 6
# tunic, trim, metal
PALETTE = {
    "infantry": ((58, 92, 168), (206, 176, 92), (150, 152, 160)),
    "archer":   ((60, 122, 74), (196, 186, 120), (150, 152, 160)),
    "cavalry":  ((132, 58, 44), (214, 186, 120), (168, 170, 178)),
    "templar":  ((226, 226, 222), (188, 40, 36), (188, 190, 198)),
    "catapult": ((110, 82, 52), (70, 52, 34), (128, 130, 138)),
    "king":     ((92, 48, 132), (240, 198, 74), (222, 196, 92)),
    "sultan":   ((30, 108, 112), (238, 214, 150), (214, 214, 214)),
}
SKIN = (236, 196, 158)
SKIN_D = (198, 154, 116)
LEATHER = (86, 62, 40)
DARK = (44, 40, 44)


def soldier(d, cx, base, tunic, trim, metal, frame, kind):
    """One soldier standing at (cx, base), frame 0..5 of a walk cycle."""
    swing = [0, 2, 3, 2, 0, -2][frame % 6]          # leg swing
    bob = [0, -1, 0, 1, 0, -1][frame % 6]           # body bob
    y = base + bob
    # shadow
    d.ellipse([cx - 11, base - 4, cx + 11, base + 2], fill=(20, 30, 20, 90))
    # legs
    d.line([(cx - 3, y - 18), (cx - 4 + swing, base - 1)], fill=DARK, width=4)
    d.line([(cx + 3, y - 18), (cx + 4 - swing, base - 1)], fill=DARK, width=4)
    # body
    d.polygon([(cx - 7, y - 20), (cx + 7, y - 20), (cx + 5, y - 34), (cx - 5, y - 34)], fill=tunic)
    d.line([(cx - 6, y - 25), (cx + 6, y - 25)], fill=trim, width=3)
    # head + helmet
    d.ellipse([cx - 5, y - 45, cx + 5, y - 34], fill=SKIN)
    d.ellipse([cx - 5, y - 47, cx + 5, y - 39], fill=metal)
    d.ellipse([cx - 5, y - 47, cx + 5, y - 44], fill=tuple(min(255, c + 40) for c in metal))
    if kind in ("archer", "templar", "king"):
        d.line([(cx - 3, y - 43), (cx + 3, y - 43)], fill=SKIN_D, width=2)   # visor
    # arms + weapon
    if kind == "archer":
        d.arc([cx + 4, y - 36, cx + 20, y - 14], -70, 70, fill=LEATHER, width=2)   # bow
        d.line([(cx + 12, y - 36), (cx + 12, y - 14)], fill=(230, 230, 220), width=1)
    elif kind == "catapult":
        pass
    elif kind == "king":
        d.line([(cx + 8, y - 40), (cx + 8, y - 8)], fill=metal, width=2)            # staff
        d.ellipse([cx + 6, y - 43, cx + 11, y - 38], fill=trim)
        d.polygon([(cx - 6, y - 46), (cx + 6, y - 46), (cx + 4, y - 52), (cx, y - 47), (cx - 4, y - 52)], fill=trim)
    elif kind == "sultan":
        d.polygon([(cx - 6, y - 38), (cx + 6, y - 38), (cx + 9, y - 46), (cx - 9, y - 46)], fill=trim)   # turban
        d.line([(cx + 9, y - 30), (cx + 9, y - 4)], fill=metal, width=2)
    else:
        d.line([(cx + 7, y - 34), (cx + 12, y - 6)], fill=metal, width=2)            # spear
        d.polygon([(cx + 10, y - 6), (cx + 14, y - 6), (cx + 12, y - 1)], fill=metal)
        d.ellipse([cx - 12, y - 30, cx - 4, y - 18], fill=trim)                      # shield


def main():
    sheet = Image.new("RGBA", (CELL * len(TYPES), CELL * FRAMES), (0, 0, 0, 0))
    for col, kind in enumerate(TYPES):
        tunic, trim, metal = PALETTE[kind]
        for frame in range(FRAMES):
            cell = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
            d = ImageDraw.Draw(cell)
            if kind == "catapult":
                # a siege engine: frame, wheels and a throwing arm that rocks
                rock = [-6, -2, 3, 6, 3, -2][frame]
                d.line([(10, 52), (54, 52)], fill=LEATHER, width=4)
                d.line([(16, 52), (16, 30)], fill=LEATHER, width=4)
                d.line([(48, 52), (48, 30)], fill=LEATHER, width=4)
                d.line([(16, 32), (48, 32)], fill=LEATHER, width=3)
                d.line([(32, 32), (32 + rock, 8)], fill=LEATHER, width=4)
                d.ellipse([26 + rock, 2, 38 + rock, 12], fill=metal)
                for wx in (18, 46):
                    d.ellipse([wx - 7, 46, wx + 7, 58], fill=DARK)
                    d.ellipse([wx - 3, 50, wx + 3, 56], fill=metal)
            else:
                soldier(d, CELL // 2, CELL - 6, tunic, trim, metal, frame, kind)
            sheet.paste(cell, (col * CELL, frame * CELL), cell)
    sheet.save("assets/ui/troops_battle.png")
    print("wrote assets/ui/troops_battle.png", sheet.size)


if __name__ == "__main__":
    main()
