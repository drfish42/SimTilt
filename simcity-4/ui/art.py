#!/usr/bin/env python3
"""Draw SimTilt's artwork. Needs Playwright with Chromium, Pillow and the Cabin font.

usage: art.py CABIN_FONT_FOLDER   (npm: @fontsource/cabin/files)

Writes src/art.rgba and src/art.h for the lens and ui/pictures/*.png for make_dat.py. The results are
committed, so a normal build needs none of this.
"""
import pathlib, sys
from PIL import Image, ImageFilter
from playwright.sync_api import sync_playwright
here = pathlib.Path(__file__).resolve().parent; font = pathlib.Path(sys.argv[1]).resolve()
WIDTHS = [120, 159, 112, 116, 42, 65, 114, 320]
page_file = here / "_art.html"
page_file.write_text((here / "art.html").read_text().replace("FONTDIR", font.as_uri()).replace("WIDTHS", str(WIDTHS)))
lens = ["front", "rear", "focus", "stop", "turn", "eye", "arc", "knob"]; game = ["body", "title", "flag_on", "flag_off"] + [f"b{w}" for w in WIDTHS]
pictures = here / "pictures"; pictures.mkdir(exist_ok=True); shots = {}
with sync_playwright() as p:
    b = p.chromium.launch(args=["--allow-file-access-from-files"], executable_path=sys.argv[2] if len(sys.argv) > 2 else None)
    g = b.new_page(viewport={"width": 2100, "height": 900}); g.goto(page_file.as_uri()); g.evaluate("document.fonts.ready"); g.wait_for_timeout(500)
    for n in lens + game:
        g.locator(f"[id='{n}']").screenshot(path=pictures / f"{n}.png", omit_background=True); shots[n] = Image.open(pictures / f"{n}.png").convert("RGBA").copy()
page_file.unlink()
for n in lens: (pictures / f"{n}.png").unlink()
W, H = 1024, 1152; atlas = Image.new("RGBA", (W, H)); x = y = row = 0; lines = []
for n in sorted(lens, key=lambda n: -shots[n].height):
    im = shots[n]; w, h = im.size
    if x + w + 2 > W: x, y, row = 0, y + row + 2, 0
    assert y + h <= H, "atlas is full"
    # Spread colour under transparent pixels so smooth sampling has no dark rim.
    a = im.getchannel("A"); flat = Image.new("RGBA", im.size); flat.paste(im, (0, 0), im)
    spread = im.copy()
    for r in (1, 2, 4):
        soft = im.filter(ImageFilter.GaussianBlur(r)); m = soft.getchannel("A")
        px, sp = spread.load(), soft.load()
        for yy in range(h):
            for xx in range(w):
                if px[xx, yy][3] == 0 and px[xx, yy][:3] == (0, 0, 0) and sp[xx, yy][3]: px[xx, yy] = sp[xx, yy][:3] + (0,)
    atlas.paste(spread, (x, y)); lines.append(f"constexpr Picture {n}{{{x}, {y}, {w}, {h}}};"); x += w + 2; row = max(row, h)
(here.parent / "src/art.rgba").write_bytes(atlas.tobytes())
(here.parent / "src/art.h").write_text("// Written by ui/art.py. Places in art.rgba, in pixels.\nstruct Picture { int x, y, w, h; };\nnamespace art {\nconstexpr int W = %d, H = %d;\n%s\n}\n" % (W, H, "\n".join(sorted(lines))))
atlas.save("/tmp/atlas.png")
