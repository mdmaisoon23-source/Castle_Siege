#!/usr/bin/env python3
"""Builds the Android launcher icon set from the reference art in the aoe-castle-siege-images pack.

Two sources, both from the pack:
  aoe_wiki_category/AoE_Castle_Siege_cover_art.jpeg   480x480 store cover (king + wordmark). The top
                                                     ~82px is the green Xbox band, and the bottom
                                                     edge cuts the wordmark off, so it is used only
                                                     for its colour and for the legacy fallback.
  aoe_wiki_category/Age_of_Empires_Castle_Siege_logo.png  the game's own title art with alpha
                                                     (353x296): AGE OF EMPIRES over the Castle
                                                     Siege banner, complete, nothing cut.

The icon is the whole title art fitted (never cropped) on a background sampled from the cover art's
own edge, so it reads as one image. The art is fitted to the smaller dimension and padded, and for
the adaptive foreground it is kept inside the 72dp safe circle, so a circle mask, a squircle and a
plain square all show the complete wordmark.

Writes, under android/app/src/main/res:
  mipmap-{m,h,x,xx,xxx}dpi/ic_launcher.png            48/72/96/144/192  legacy square
  mipmap-{m,h,x,xx,xxx}dpi/ic_launcher_round.png      48/72/96/144/192  legacy round (masked)
  mipmap-{m,h,x,xx,xxx}dpi/ic_launcher_foreground.png 108/162/216/324/432 adaptive foreground
  mipmap-anydpi-v26/ic_launcher.xml, ic_launcher_round.xml                 adaptive icon
  values/ic_launcher_background.xml                                        background colour
"""
import os
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REF = "/tmp/refimg/aoe_wiki_category"
COVER = os.path.join(REF, "AoE_Castle_Siege_cover_art.jpeg")
LOGO = os.path.join(REF, "Age_of_Empires_Castle_Siege_logo.png")
RES = os.path.join(ROOT, "android/app/src/main/res")
DENS = [("mdpi", 1.0), ("hdpi", 1.5), ("xhdpi", 2.0), ("xxhdpi", 3.0), ("xxxhdpi", 4.0)]


def bg_color():
    """Average of the cover art's own top edge, the strip of sky directly below the Xbox band."""
    im = Image.open(COVER).convert("RGB")
    px = im.load()
    r = g = b = n = 0
    for y in range(88, 104):
        for x in range(0, 480):
            p = px[x, y]
            r += p[0]; g += p[1]; b += p[2]; n += 1
    return (r // n, g // n, b // n)


def logo():
    im = Image.open(LOGO).convert("RGBA")
    bbox = im.getbbox()                     # trim the transparent margin so fitting is exact
    return im.crop(bbox)


def fit_in_circle(art, canvas, radius_fraction, cap=0.98):
    """Largest scale at which every visible pixel of the art stays inside a circle of
    radius_fraction * canvas, so no mask can cut any part of the mark. Nothing is cropped."""
    w, h = art.size
    a = art.split()[3].load()
    cx, cy = w / 2.0, h / 2.0
    far = 0.0
    for y in range(h):
        for x in range(w):
            if a[x, y] > 40:
                d = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5
                if d > far:
                    far = d
    if far <= 0:
        return cap
    k = (radius_fraction * canvas) / far      # art px -> canvas px
    return min(cap, (w * k) / canvas)


def fitted(art, canvas, width_fraction):
    """The whole art, scaled so its larger side is width_fraction of the canvas, centred, never cropped."""
    w, h = art.size
    target = canvas * width_fraction
    k = target / max(w, h)
    return art.resize((max(1, round(w * k)), max(1, round(h * k))), Image.LANCZOS)


def square_icon(size, fill, width_fraction=0.86, circle=False):
    out = Image.new("RGBA", (size, size), fill + (255,))
    a = fitted(logo(), size, width_fraction)
    out.paste(a, ((size - a.size[0]) // 2, (size - a.size[1]) // 2), a)
    if circle:
        mask = Image.new("L", (size, size), 0)
        ImageDraw.Draw(mask).ellipse((0, 0, size - 1, size - 1), fill=255)
        out.putalpha(mask)
    return out


def foreground(size, width_fraction=0.70):
    """Adaptive foreground: transparent, the whole title art inside the 72dp safe circle."""
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    a = fitted(logo(), size, width_fraction)
    out.paste(a, ((size - a.size[0]) // 2, (size - a.size[1]) // 2), a)
    return out


def main():
    fill = bg_color()
    art = logo()
    round_fit = fit_in_circle(art, 100.0, 0.49)      # legacy round: launcher masks it to a circle
    fg_fit = fit_in_circle(art, 108.0, 33.0 / 108.0)  # adaptive: the 66dp safe circle
    print("round_fit %.3f fg_fit %.3f" % (round_fit, fg_fit))
    for name, k in DENS:
        d = os.path.join(RES, "mipmap-" + name)
        os.makedirs(d, exist_ok=True)
        legacy = int(round(48 * k))
        fg = int(round(108 * k))
        square_icon(legacy, fill, 0.90).save(os.path.join(d, "ic_launcher.png"))
        square_icon(legacy, fill, round_fit, circle=True).save(os.path.join(d, "ic_launcher_round.png"))
        foreground(fg, fg_fit).save(os.path.join(d, "ic_launcher_foreground.png"))
    v = os.path.join(RES, "values")
    os.makedirs(v, exist_ok=True)
    with open(os.path.join(v, "ic_launcher_background.xml"), "w") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?>\n<resources>\n')
        f.write('    <color name="ic_launcher_background">#%02X%02X%02X</color>\n' % fill)
        f.write('</resources>\n')
    for fname in ("ic_launcher.xml", "ic_launcher_round.xml"):
        p = os.path.join(RES, "mipmap-anydpi-v26", fname)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as f:
            f.write('<?xml version="1.0" encoding="utf-8"?>\n')
            f.write('<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n')
            f.write('    <background android:drawable="@color/ic_launcher_background" />\n')
            f.write('    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n')
            f.write('</adaptive-icon>\n')
    print("background", "#%02X%02X%02X" % fill)


if __name__ == "__main__":
    main()
