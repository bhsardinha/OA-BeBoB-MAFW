#!/usr/bin/env python3
"""OpenAudio icons. One 1024 px drawing gives every icon of a product; the outline and the shadow come from plate.png, so all products match.
  oakit/python oakit/icon.py app LOGO.(png|jpg) OUT_DIR       a drawing on a white background -> AppIcon.png (cut out, transparent) and AppIcon.icns
  oakit/python oakit/icon.py badge AppIcon.png OUT_DIR        InstallIcon.icns (arrow) and UninstallIcon.icns (steel, x)"""
import json, os, subprocess, sys, tempfile
from PIL import Image, ImageChops, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
T = json.load(open(os.path.join(HERE, "tokens.json")))["palette"]
def rgb(name): h = T[name]; return tuple(int(h[i:i + 2], 16) for i in (1, 3, 5))
PLATE = (100, 100, 924, 924)                            # the plate inside the 1024 px canvas (Apple's icon grid)

def cut(path):
    im = Image.open(path).convert("RGB")
    if im.size != (1024, 1024): sys.exit(f"{path}: 1024 x 1024 px wanted, this is {im.size}")
    # the plate's edges in the drawing: first pixels darker than the white background, on the middle lines (the shadow is below only)
    g = im.convert("L"); mid = lambda px: sum(px) / len(px)
    left = next(x for x in range(300) if mid([g.getpixel((x, y)) for y in range(480, 544)]) < 200)
    right = next(x for x in range(1023, 700, -1) if mid([g.getpixel((x, y)) for y in range(480, 544)]) < 200)
    top = next(y for y in range(300) if mid([g.getpixel((x, y)) for x in range(480, 544)]) < 236)
    side = right - left + 1; inset = 3                  # a little inside the edge: no white rim
    box = (left + inset, top + inset, left + side - inset, top + side - inset)
    if not 700 < side < 1000: sys.exit(f"{path}: no plate found ({left}..{right})")
    face = im.resize((PLATE[2] - PLATE[0],) * 2, Image.LANCZOS, box=box)
    plate = Image.open(os.path.join(HERE, "plate.png")).convert("LA"); mask, shadow = plate.split()       # L: the plate's outline, A: its shadow
    out = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0)); out.putalpha(shadow)
    full = Image.new("RGB", (1024, 1024)); full.paste(face, PLATE[:2]); full = full.convert("RGBA"); full.putalpha(mask)
    return Image.alpha_composite(out, full)

def badge(im, kind):
    n = im.width; k = 2; big = n * k                    # drawn twice as large: smooth edges
    if kind == "uninstall":
        grey = im.convert("L").point(lambda v: min(255, int(128 + (v - 128) * 1.05 + 6))); a = im.getchannel("A"); im = Image.merge("RGBA", (grey, grey, grey, a))
    d, x0, y0 = 0.36 * big, 0.61 * big, 0.61 * big; c = (x0 + d / 2, y0 + d / 2)
    sh = Image.new("L", (n, n), 0); ImageDraw.Draw(sh).ellipse([v / k for v in (x0, y0 + 0.012 * big, x0 + d, y0 + d + 0.012 * big)], fill=130)
    shade = Image.new("RGBA", (n, n), (0, 0, 0, 0)); shade.putalpha(sh.filter(ImageFilter.GaussianBlur(n * 0.012))); im = Image.alpha_composite(im, shade)
    b = Image.new("RGBA", (big, big), (0, 0, 0, 0)); q = ImageDraw.Draw(b); rim = 0.022 * big
    q.ellipse((x0, y0, x0 + d, y0 + d), fill=(255, 255, 255, 255))
    q.ellipse((x0 + rim, y0 + rim, x0 + d - rim, y0 + d - rim), fill=(rgb("primary_red") if kind == "uninstall" else (52, 58, 66)) + (255,))
    w = int(0.036 * big); r = 0.066 * big
    def line(ax, ay, bx, by):
        q.line((ax, ay, bx, by), fill=(255, 255, 255, 255), width=w)
        for x, y in ((ax, ay), (bx, by)): q.ellipse((x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill=(255, 255, 255, 255))
    if kind == "uninstall": line(c[0] - r, c[1] - r, c[0] + r, c[1] + r); line(c[0] - r, c[1] + r, c[0] + r, c[1] - r)
    else: t = c[1] + r * 1.15; line(c[0], c[1] - r * 1.15, c[0], t); line(c[0] - r, t - r, c[0], t); line(c[0] + r, t - r, c[0], t)
    return Image.alpha_composite(im, b.resize((n, n), Image.LANCZOS))

def icns(im, out):
    with tempfile.TemporaryDirectory() as t:
        s = os.path.join(t, "i.iconset"); os.mkdir(s)
        for n in (16, 32, 128, 256, 512):
            im.resize((n, n), Image.LANCZOS).save(f"{s}/icon_{n}x{n}.png"); im.resize((2 * n, 2 * n), Image.LANCZOS).save(f"{s}/icon_{n}x{n}@2x.png")
        subprocess.check_call(["iconutil", "-c", "icns", s, "-o", out])

if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] not in ("app", "badge"): sys.exit(__doc__)
    _, what, src, out = sys.argv; os.makedirs(out, exist_ok=True)
    if what == "app": im = cut(src); im.save(os.path.join(out, "AppIcon.png")); icns(im, os.path.join(out, "AppIcon.icns"))
    else:
        im = Image.open(src).convert("RGBA")
        for k in ("install", "uninstall"): icns(badge(im, k), os.path.join(out, k.capitalize() + "Icon.icns"))
