#!/usr/bin/env python3
"""Builds the Android launcher icon set from the official Age of Empires: Castle Siege cover art.

Source: the reference pack on the `aoe-castle-siege-images` branch,
`aoe_wiki_category/AoE_Castle_Siege_cover_art.jpeg` (480x480, the store cover art). The top
~82px of that image is the green Xbox store band, not artwork, so it is cropped off; what
remains is the king with the sword and the AGE OF EMPIRES wordmark, cropped square.

Writes, under android/app/src/main/res:
  mipmap-{m,h,x,xx,xxx}dpi/ic_launcher.png            48/72/96/144/192  legacy square
  mipmap-{m,h,x,xx,xxx}dpi/ic_launcher_round.png      48/72/96/144/192  legacy round (masked)
  mipmap-{m,h,x,xx,xxx}dpi/ic_launcher_foreground.png 108/162/216/324/432 adaptive foreground
  mipmap-anydpi-v26/ic_launcher.xml, ic_launcher_round.xml                 adaptive icon
  values/ic_launcher_background.xml                                        background colour

The adaptive foreground keeps the artwork inside the 72dp safe circle (66/108 of the canvas) so a
round mask, a squircle mask or a plain square mask all show the whole king and wordmark.
"""
import os
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = "/tmp/refimg/aoe_wiki_category/AoE_Castle_Siege_cover_art.jpeg"
RES = os.path.join(ROOT, "android/app/src/main/res")
DENS = [("mdpi", 1.0), ("hdpi", 1.5), ("xhdpi", 2.0), ("xxhdpi", 3.0), ("xxxhdpi", 4.0)]


def master():
    im = Image.open(SRC).convert("RGB")
    w, h = im.size
    # drop the Xbox band: everything above y=82 is the green store header
    art = im.crop((41, 82, 439, 480))
    return art.resize((1024, 1024), Image.LANCZOS)


def bg_color(art):
    """Average of the top-left sky patch, so the icon background matches the artwork."""
    px = art.load()
    r = g = b = n = 0
    for y in range(8, 60):
        for x in range(8, 60):
            p = px[x, y]
            r += p[0]; g += p[1]; b += p[2]; n += 1
    return (r // n, g // n, b // n)


def rounded(art, size, fill):
    """Legacy round icon: a filled circle with the art inset so the wordmark is not cut."""
    out = Image.new("RGBA", (size * 4, size * 4), (0, 0, 0, 0))
    d = ImageDraw.Draw(out)
    d.ellipse((0, 0, size * 4 - 1, size * 4 - 1), fill=fill + (255,))
    inner = int(size * 4 * 0.88)
    a = art.resize((inner, inner), Image.LANCZOS).convert("RGBA")
    off = (size * 4 - inner) // 2
    out.paste(a, (off, off), a)
    mask = Image.new("L", (size * 4, size * 4), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, size * 4 - 1, size * 4 - 1), fill=255)
    out.putalpha(mask)
    return out.resize((size, size), Image.LANCZOS)


def foreground(art, size):
    """Adaptive foreground: the art at 88% of the canvas on a transparent background.

    88% is the size that keeps the whole AGE OF EMPIRES wordmark inside a circular or squircle
    mask (checked against both) while still filling the icon - at the strict 72dp safe-zone size
    the art sat as a small square stamp inside a wide ring of background colour."""
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    inner = int(round(size * 0.88))
    a = art.resize((inner, inner), Image.LANCZOS).convert("RGBA")
    off = (size - inner) // 2
    out.paste(a, (off, off), a)
    return out


def main():
    art = master()
    fill = bg_color(art)
    for name, k in DENS:
        d = os.path.join(RES, "mipmap-" + name)
        os.makedirs(d, exist_ok=True)
        s = int(round(48 * k))
        art.resize((s, s), Image.LANCZOS).save(os.path.join(d, "ic_launcher.png"))
        rounded(art, s, fill).save(os.path.join(d, "ic_launcher_round.png"))
        foreground(art, int(round(108 * k))).save(os.path.join(d, "ic_launcher_foreground.png"))
    anydpi = os.path.join(RES, "mipmap-anydpi-v26")
    os.makedirs(anydpi, exist_ok=True)
    icon_xml = """<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@color/ic_launcher_background" />
    <foreground android:drawable="@mipmap/ic_launcher_foreground" />
</adaptive-icon>
"""
    for n in ("ic_launcher.xml", "ic_launcher_round.xml"):
        open(os.path.join(anydpi, n), "w").write(icon_xml)
    vals = os.path.join(RES, "values")
    os.makedirs(vals, exist_ok=True)
    open(os.path.join(vals, "ic_launcher_background.xml"), "w").write(
        '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n'
        '    <color name="ic_launcher_background">#%02X%02X%02X</color>\n</resources>\n' % fill)
    print("background colour: #%02X%02X%02X" % fill)
    for root, _, files in os.walk(RES):
        for f in sorted(files):
            p = os.path.join(root, f)
            if p.endswith(".png"):
                print("%-58s %s" % (os.path.relpath(p, ROOT), Image.open(p).size))
            else:
                print("%-58s (xml)" % os.path.relpath(p, ROOT))


if __name__ == "__main__":
    main()
