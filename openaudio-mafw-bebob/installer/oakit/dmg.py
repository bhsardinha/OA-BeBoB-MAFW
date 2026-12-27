#!/usr/bin/env python3
"""The OpenAudio disk image. Every product has the same window; what changes is its dmg.json.
  oakit/python oakit/dmg.py DMG.JSON --version V --icon AppIcon.png --out X.dmg --pkg FILE.pkg --uninstaller "Uninstall X.app"
  oakit/python oakit/dmg.py DMG.JSON --version V --icon AppIcon.png --out X.dmg --app "X.app"                (dragged to Applications)
  oakit/python oakit/dmg.py DMG.JSON --version V --icon AppIcon.png --preview X.png [--app x]               (a picture of the window only)
dmg.json: name, subtitle, step (one line under the plates, may be ""), requirements [[label, value], ...] (up to 4)."""
import argparse, json, os, shutil, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont
import icon as oaicon
W, H, BAR = 640, 464, 28; CX = (170, 470); PLATE_Y, PLATE_H, PLATE_W = 96, 206, 236; ICON_Y, ICON = 192, 112         # points; ICON_Y is the icon's centre, BAR the window's title bar
# nothing is signed: how to open it, the same in every image (Bernardo, 2026-12-27). macOS 15 took the Control-click way out.
OPEN = {False: "Not signed by Apple: Control-click it, then choose Open", True: "Not signed by Apple: the first time, Control-click the app, then choose Open"}
OPEN15 = "On macOS 15: double-click it, then Privacy & Security, Open Anyway"
RED, DARK = oaicon.rgb("primary_red"), oaicon.rgb("dark_surface")

def font(size, bold=False): return ImageFont.truetype("/System/Library/Fonts/HelveticaNeue.ttc", size, index=1 if bold else 0)
def spaced(d, xy, text, f, fill, gap, center=False):
    w = sum(d.textlength(c, font=f) + gap for c in text) - gap; x = xy[0] - (w / 2 if center else 0)
    for c in text: d.text((x, xy[1]), c, font=f, fill=fill); x += d.textlength(c, font=f) + gap

def background(c, version, app, s):
    top = tuple(min(255, v + 20) for v in DARK); im = Image.new("RGB", (1, H * s))
    for y in range(H * s): im.putpixel((0, y), tuple(round(a + (b - a) * y / (H * s)) for a, b in zip(top, DARK)))
    im = im.resize((W * s, H * s)); d = ImageDraw.Draw(im, "RGBA"); left = CX[0] - PLATE_W // 2; right = CX[1] + PLATE_W // 2
    def fits(x, text, f, limit): assert x + d.textlength(text, font=f) <= limit * s, "too long for the window: " + text
    d.rectangle((0, 0, W * s, 4 * s - 1), fill=RED)
    f = font(26 * s, True); d.text((left * s, 24 * s), c["name"], font=f, fill=(242, 244, 247)); x = left * s + d.textlength(c["name"] + " ", font=f)
    d.text((x, 24 * s), version, font=font(26 * s), fill=(140, 147, 157)); fits(x, version, font(26 * s), right)
    d.text((left * s, 59 * s), c["subtitle"], font=font(13 * s), fill=(168, 174, 183)); fits(left * s, c["subtitle"], font(13 * s), right)
    k = 4; plates = Image.new("L", (W * s * k // 2, H * s * k // 2), 0); q = ImageDraw.Draw(plates); m = s * k // 2     # smooth corners
    for cx in CX: q.rounded_rectangle([v * m for v in (cx - PLATE_W / 2, PLATE_Y, cx + PLATE_W / 2, PLATE_Y + PLATE_H)], 14 * m, fill=255)
    im.paste((232, 234, 237), (0, 0), plates.resize(im.size, Image.LANCZOS)); d = ImageDraw.Draw(im, "RGBA")
    for cx, text, col in zip(CX, ("DRAG", "INTO APPLICATIONS") if app else ("INSTALL", "UNINSTALL"), (RED, RED if app else (105, 112, 121))):
        spaced(d, (cx * s, (PLATE_Y + 14) * s), text, font(11 * s, True), col, 1.2 * s, True)
    if app:                                             # an arrow from one plate to the other
        y, a, b = (PLATE_Y + PLATE_H / 2) * s, (CX[0] + PLATE_W / 2 + 14) * s, (CX[1] - PLATE_W / 2 - 14) * s
        d.line((a, y, b, y), fill=RED, width=3 * s); d.line((b - 9 * s, y - 9 * s, b, y, b - 9 * s, y + 9 * s), fill=RED, width=3 * s, joint="curve")
    how = [(OPEN[app], True, 19), (OPEN15, False, 21)]; step = [(c["step"], True, 21)] if c.get("step") else []; y = 318; lines = []
    for text, bold, gap in step + how if app else how + step: lines.append((y, text, font((13 if bold else 12) * s, bold), (236, 238, 242) if bold else (168, 174, 183))); y += gap     # an application is dragged first
    for y, text, f, col in lines: d.text((W * s / 2, y * s), text, font=f, fill=col, anchor="mt"); assert d.textlength(text, font=f) <= (right - left) * s, "too long: " + text
    d.line((left * s, 386 * s, right * s, 386 * s), fill=(255, 255, 255, 34), width=s)
    req = c["requirements"]; assert 1 <= len(req) <= 4; f, v = font(10 * s, True), font(12 * s); gap = 24 * s
    widths = [max(d.textlength(b, font=v), 40 * s) for _, b in req]; free = (right - left) * s - sum(widths); assert free >= gap * (len(req) - 1), "requirements too long"
    x = left * s
    for (a, b), w in zip(req, widths): spaced(d, (x, 402 * s), a, f, RED, 0.6 * s); d.text((x, 418 * s), b, font=v, fill=(200, 205, 212)); x += w + free / max(1, len(req) - 1)
    return im

def main():
    p = argparse.ArgumentParser(); p.add_argument("config")
    for o in ("version", "icon"): p.add_argument("--" + o, required=True)
    for o in ("out", "pkg", "uninstaller", "app", "preview"): p.add_argument("--" + o)
    a = p.parse_args(); c = json.load(open(a.config)); app = bool(a.app); name = c["name"]
    if a.preview:
        im = background(c, a.version, app, 2).convert("RGBA"); src = Image.open(a.icon).convert("RGBA"); d = ImageDraw.Draw(im)
        for cx, i, t in zip(CX, (src, None) if app else (oaicon.badge(src, "install"), oaicon.badge(src, "uninstall")), (name, "Applications") if app else ("Install " + name, "Uninstall " + name)):
            if i: i = i.resize((ICON * 2,) * 2, Image.LANCZOS); im.alpha_composite(i, (cx * 2 - ICON, ICON_Y * 2 - ICON))
            d.text((cx * 2, (ICON_Y + ICON // 2 + 6) * 2), t, font=font(26), fill=(0, 0, 0), anchor="mt")
        im.convert("RGB").save(a.preview); return
    if not a.out or not (app or (a.pkg and a.uninstaller)): p.error("--out, and --app or both --pkg and --uninstaller")
    import dmgbuild, dmgbuild.core as core
    class Bookmark(core.Bookmark):                      # macOS 14 shows no background unless its bookmark has the whole path, /Volumes/<disk>/<file>; mac_alias writes only the end
        @classmethod
        def for_file(cls, path):
            b = super().for_file(path); toc = b.tocs[0][1]; root = os.path.dirname(path)
            toc[0x1004] = ["Volumes", f"{name} {a.version}", os.path.basename(path)]; toc[0x1005] = [os.stat(p).st_ino for p in ("/Volumes", root, path)]; toc[0xC001] = 1
            return b
    core.Bookmark = Bookmark
    with tempfile.TemporaryDirectory() as t:
        shots = []
        for s in (1, 2): f = f"{t}/bg{'@2x' if s == 2 else ''}.png"; background(c, a.version, app, s).save(f); shots.append(f); subprocess.check_call(["sips", "-s", "dpiWidth", str(72 * s), "-s", "dpiHeight", str(72 * s), f], stdout=subprocess.DEVNULL)
        subprocess.check_call(["tiffutil", "-cathidpicheck", *shots, "-out", f"{t}/background.tiff"], stderr=subprocess.DEVNULL)
        if "Resolution: 144" not in subprocess.check_output(["tiffutil", "-info", f"{t}/background.tiff"], text=True, stderr=subprocess.STDOUT): sys.exit("the Retina background has the wrong resolution")
        src = Image.open(a.icon).convert("RGBA"); oaicon.icns(src, f"{t}/Volume.icns"); links = {}
        if app: first = os.path.basename(a.app); files = [(os.path.abspath(a.app), first)]; second = "Applications"; links = {second: "/Applications"}; hide = [first]
        else:
            first, second = f"Install {name}.pkg", f"Uninstall {name}.app"; oaicon.icns(oaicon.badge(src, "install"), f"{t}/Install.icns")
            shutil.copyfile(a.pkg, f"{t}/{first}")      # a copy carries the Finder icon; the package in dist stays as it was built
            js = "ObjC.import('AppKit'); function run(a) { return $.NSWorkspace.sharedWorkspace.setIconForFileOptions($.NSImage.alloc.initWithContentsOfFile(a[0]), a[1], 0) }"
            if subprocess.check_output(["osascript", "-l", "JavaScript", "-e", js, f"{t}/Install.icns", f"{t}/{first}"], text=True).strip() != "true": sys.exit("the package's icon was not set")
            files = [(f"{t}/{first}", first), (os.path.abspath(a.uninstaller), second)]; hide = [first, second]
        if os.path.exists(a.out): os.remove(a.out)
        dmgbuild.build_dmg(a.out, f"{name} {a.version}", settings=dict(format="UDZO", filesystem="HFS+", icon=f"{t}/Volume.icns", background=f"{t}/background.tiff", files=files, symlinks=links,
            hide_extensions=hide, icon_locations={first: (CX[0], ICON_Y), second: (CX[1], ICON_Y)}, window_rect=((200, 140), (W, H + BAR)), default_view="icon-view", show_status_bar=False,
            show_tab_view=False, show_toolbar=False, show_pathbar=False, show_sidebar=False, arrange_by=None, label_pos="bottom", text_size=13, icon_size=ICON))
    print(a.out)
if __name__ == "__main__": main()
