#!/usr/bin/env python3
"""由 assets/AppIcon1024.png 生成自适应启动图标资源。 | Build the adaptive launcher icon resources from assets/AppIcon1024.png.

The artwork is a centred emblem on a flat near-black background. The foreground layer keeps it inside the adaptive
icon's safe zone and fades the outer area to transparent, so it blends into the solid background colour; the
monochrome layer (Android 13 themed icons) is the emblem's brightness as transparency.
Usage: make_icon.py   (run from anywhere; writes into dm/android/app/src/main/res)
"""
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parent / "assets" / "AppIcon1024.png"
RES = HERE.parent / "app" / "src" / "main" / "res"
SIZE = 432          # 108 dp at xxxhdpi
ZOOM = 1.15         # the emblem fills about 54 % of the artwork; enlarge it so it uses the launcher's 66 dp safe zone
SOLID, FADE = 0.36, 0.47   # fully opaque out to 36 % of the width, transparent from 47 %


def disc_mask(size):
    """Opaque inside the safe disc, fading to transparent towards the layer's edge."""
    mask = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(mask)
    draw.ellipse([size * (0.5 - FADE), size * (0.5 - FADE), size * (0.5 + FADE), size * (0.5 + FADE)], fill=255)
    inner = size * (FADE - SOLID)
    return mask.filter(ImageFilter.GaussianBlur(inner / 2))


def background_colour(image):
    """Median colour of the four corners: the flat background the foreground fades into."""
    patch = 48
    corners = [image.crop(box) for box in ((0, 0, patch, patch), (image.width - patch, 0, image.width, patch),
                                           (0, image.height - patch, patch, image.height),
                                           (image.width - patch, image.height - patch, image.width, image.height))]
    channels = [sorted(p[i] for c in corners for p in c.getdata()) for i in range(3)]
    return tuple(ch[len(ch) // 2] for ch in channels)


def main():
    art = Image.open(SOURCE).convert("RGB")
    colour = background_colour(art)
    half = art.width / (2 * ZOOM)
    centre = art.width / 2
    layer = art.crop((round(centre - half), round(centre - half), round(centre + half), round(centre + half))).resize((SIZE, SIZE), Image.LANCZOS)

    foreground = layer.convert("RGBA")
    foreground.putalpha(disc_mask(SIZE))

    grey = layer.convert("L")
    floor = sum(colour) / 3 + 12
    alpha = grey.point(lambda v: 0 if v <= floor else min(255, int((v - floor) * 3.2)))
    alpha = ImageChops.multiply(alpha, disc_mask(SIZE))
    mono = Image.new("RGBA", (SIZE, SIZE), (255, 255, 255, 0))
    mono.putalpha(alpha)

    (RES / "drawable-nodpi").mkdir(parents=True, exist_ok=True)
    foreground.save(RES / "drawable-nodpi" / "ic_launcher_foreground.png", optimize=True)
    mono.save(RES / "drawable-nodpi" / "ic_launcher_monochrome.png", optimize=True)
    hexcolour = "#%02X%02X%02X" % colour
    (RES / "values").mkdir(parents=True, exist_ok=True)
    (RES / "values" / "ic_launcher_background.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n    <color name="ic_launcher_background">%s</color>\n</resources>\n' % hexcolour,
        encoding="utf-8")
    (RES / "mipmap-anydpi-v26").mkdir(parents=True, exist_ok=True)
    (RES / "mipmap-anydpi-v26" / "ic_launcher.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
        '    <background android:drawable="@color/ic_launcher_background" />\n'
        '    <foreground android:drawable="@drawable/ic_launcher_foreground" />\n'
        '    <monochrome android:drawable="@drawable/ic_launcher_monochrome" />\n'
        '</adaptive-icon>\n', encoding="utf-8")
    print("background", hexcolour, "| wrote foreground, monochrome, ic_launcher.xml under", RES)


if __name__ == "__main__":
    main()
