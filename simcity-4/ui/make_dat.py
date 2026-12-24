#!/usr/bin/env python3
"""Build package/SimTilt.dat, SimTilt's native SimCity 4 window. Needs Pillow.

usage: make_dat.py OUTPUT.dat

The window scripts use the game's own frame, sliders, plain buttons and fonts by reference. The other
pictures come from art.py. Element ids must match src/native.h.
"""
import pathlib, struct, sys
from PIL import Image, ImageEnhance, ImageOps

GROUP, SLIDERS, LENS, CORNER = 0x51711750, 0x51711700, 0x51711A00, 0x517117F0
ART = 0x51711800  # pictures count up from here
VIEWS = ["Off", "Depth", "Focus Map", "Lens"]
INK, NAVY = (32, 40, 80), (63, 73, 103)
yes = lambda v: "yes" if v else "no"
tup = lambda v: "(" + ",".join(map(str, v)) + ")"


def flags(pbuff=False, trans=True, alpha=True, focus=False, mouse=True, move=True):
    on = dict(visible=True, enabled=True, moveable=move, sizeable=False, sortable=False, pbuff=pbuff, pbufftrans=trans,
              pbufferase=True, pbuffvid=False, alphablend=alpha, acceptfocus=focus, mousetrans=not mouse, ignoremouse=not mouse)
    return " ".join(f"winflag_{k}={yes(v)}" for k, v in on.items())


def element(kind, id, area, caption, rest):
    text = "" if caption is None else f' caption="{caption}"'
    return f"<LEGACY clsid=GZWin{kind} iid=IGZWin{kind} id=0x{id:08X} area={tup(area)}{text} {rest} >"


def label(id, area, text, font="GenBodyMedium", align="leftcenter"):
    return element("Text", id, area, text, f"fillcolor=(0,0,0) {flags(alpha=False, mouse=False)} font={font} align={align} "
                   f"notify=no wrapped=no opaque=no forecolor={tup(INK)} bkgcolor=(0,0,0) gutters=(2,2)")


def button(id, area, text, image, toggle=False, bare=False, tip=""):
    return element("Btn", id, area, text, f"fillcolor=(204,204,204) {flags(pbuff=True, trans=bare, focus=True, move=not bare)} image={{{image}}} "
                   f"font=GenButton colorfontnormal={tup(NAVY)} colorfontdisabled=(102,102,102) colorfonthilited={tup(NAVY)} "
                   f"toggle={'on' if toggle else 'off'} triggerondown=off showcaption={yes(text)} fill=yes autosize=no wrapcaption=no shiftcaption={yes(text)} "
                   f'tips={yes(tip)} tipsdelay=no tipstimeout=no style={"toggle" if toggle else "standard"} gutters=(0,0,0,0) tiptext="{tip}" '
                   "tipoffsets=(0,0) tipflag=0x01000000 align=center btnclicksnd={ca47efd9,4a5c31d7}")


def slider(id, area):
    return element("Slider", id, area, None, f"fillcolor=(0,0,0) {flags(focus=True)} minmaxvalue=(0,1000) direction=horizontal image={{46a006b0,46a006a7}} initvalue=500")


def picture(id, x, y, name):
    w, h = pictures[name][1].size
    return element("BMP", id, (x, y, x + w, y + h), None, f"fillcolor=(0,0,0) {flags(pbuff=True, mouse=False, move=False)} image={{{art(name)}}} "
                   f"imagerect=(0,0,{w},{h}) notify=no transparentbkg=yes edgeimage=no")


def window(id, area, title, children, frame):
    look = "image={46a006b0,6bb93cb5} blttype=edge " if frame else ""
    head = element("Gen", id, area, title, f"fillcolor=(228,231,238) {flags(focus=frame, move=frame)} {look}userdata=0 moveable={yes(frame)} sizeable=no "
                   "defaultkeys=no closevisible=no gobackvisible=no minmaxvisible=no closedisabled=no gobackdisabled=no minmaxdisabled=no titlebar=no "
                   f"fill={yes(frame)} outline=no paint={yes(frame)} sidebar=no gutters={'(4,34)' if frame else '(0,0)'}")
    return "\n".join([f"# SimTilt: {title}", head, "<CHILDREN>", *("   " + c for c in children), "</CHILDREN>", "</LEGACY>", ""]).encode("ascii")


# --- art drawn by art.py ---------------------------------------------------------------------
folder = pathlib.Path(__file__).resolve().parent / "pictures"
pictures = {p.stem: (ART + i, Image.open(p).convert("RGBA")) for i, p in enumerate(sorted(folder.glob("*.png")))}
clear = Image.new("RGBA", (80, 28)); pictures["clear"] = (ART + 0x7F, clear)  # the unseen button over the flag's light
art = lambda name: f"{GROUP:08x},{pictures[name][0]:08x}"


def fsh(image, name):
    """An uncompressed-package FSH with one DXT3 picture, the format the game's UI art uses."""
    w, h = image.size; assert w % 4 == h % 4 == 0 and len(name) == 8
    pixel, blocks = image.load(), bytearray()
    pack = lambda c: (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3
    def unpack(v):
        r, g, b = v >> 11, v >> 5 & 63, v & 31
        return r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2
    for y in range(0, h, 4):
        for x in range(0, w, 4):
            p = [pixel[x + i % 4, y + i // 4] for i in range(16)]
            blocks += sum(round(c[3] / 17) << 4 * i for i, c in enumerate(p)).to_bytes(8, "little")
            ends = sorted({pack(c) for c in p if c[3] > 8} or {0}, reverse=True); best = None
            for i, a in enumerate(ends):
                for b in ends[i:]:
                    u, v = unpack(a), unpack(b); table = [u, v, [(2 * m + n) // 3 for m, n in zip(u, v)], [(m + 2 * n) // 3 for m, n in zip(u, v)]]
                    error, bits = 0, 0
                    for j, c in enumerate(p):
                        e, k = min((sum((m - n) ** 2 for m, n in zip(t, c)), k) for k, t in enumerate(table)); bits |= k << 2 * j; error += e * c[3]
                    if best is None or error < best[0]: best = error, a, b, bits
            blocks += struct.pack("<HHI", *best[1:])
    body = struct.pack("<IHHHHI", 0x61, w, h, 0, 0, 0) + blocks
    return b"SHPI" + struct.pack("<II", 32 + len(body), 1) + b"G264" + b"NONE" + struct.pack("<I", 32) + name + body


def package(resources):
    data, index = bytearray(), bytearray()
    for type, instance, blob in resources:
        index += struct.pack("<5I", type, GROUP, instance, 96 + len(data), len(blob)); data += blob
    head = bytearray(96); head[:4] = b"DBPF"; struct.pack_into("<I", head, 4, 1)
    struct.pack_into("<4I", head, 0x20, 7, len(resources), 96 + len(data), len(index))
    return bytes(head + data + index)


# --- layout. The last byte of each id means the same in both windows and in src/native.h ------
STOCK, CLOSE = "46a006b0,144161eb", "46a006b0,144161f9"


def choices(base, part, y, items):
    """Buttons that stay green while chosen: (x, width, caption)."""
    return [button(base + part + i, (x, y, x + w, y + 28), text, art(f"b{w}"), True) for i, (x, w, text) in enumerate(items)]


def frame(base, w, h, view_width, other, children):
    gap = (w - 40 - 4 * view_width) // 3
    return window(base, (0, 0, w, h), "SimTilt", [picture(base + 0x70, 10, 3, "title"), label(base + 1, (40, 4, w - 60, 30), "SimTilt", "GenHeader"), *children,
        *choices(base, 0x10, 46, [(20 + i * (view_width + gap), view_width, v) for i, v in enumerate(VIEWS)]),
        button(base + 2, (w - 30, 10, w - 8, 30), "", CLOSE, tip="Close"), button(base + 4, (20, h - 44, 132, h - 16), "Reset Lens", STOCK),
        button(base + 6, (w // 2 - 78, h - 44, w // 2 + 78, h - 16), other, STOCK), button(base + 5, (w - 112, h - 44, w - 20, h - 16), "Close", STOCK)], True)


b, rows = SLIDERS, []
for i, name in enumerate(["Focus", "Aperture", "Tilt", "Rotation", "Focal length", "Camera to model", "Rays per pixel"]):
    y = 88 + 31 * i
    rows += [label(b + 0x30 + i, (30, y, 168, y + 22), name), slider(b + 0x20 + i, (172, y, 408, y + 22)), label(b + 0x40 + i, (424, y, 516, y + 22), "-")]
rows += [label(b + 0x37, (30, 307, 168, 329), "Model scale"), *choices(b, 0x60, 304, [(172, 114, "Follow Zoom"), (292, 116, "Locked")]), label(b + 0x47, (424, 307, 516, 329), "-"),
         label(b + 3, (30, 346, 516, 368), "Speed", "GenBodyLight")]
sliders = frame(b, 536, 446, 120, "Use Lens Rings", rows)

b = LENS  # the barrel, tilt scale and eye are drawn by src/lens_view.h
parts = [picture(b + 0x71, 86, 379, "body")]
for i, (name, x, y) in enumerate([("Focus", 22, 150), ("Aperture", 22, 208), ("Tilt", 580, 211), ("Rotation", 22, 306)]):
    parts += [label(b + 0x30 + i, (x, y, x + 88, y + 20), name), label(b + 0x40 + i, (x, y + 18, x + 88, y + 38), "-")]
parts += [label(b + 0x34, (520, 304, 676, 326), "Through the lens"), label(b + 0x36, (104, 392, 222, 414), "Rays per pixel"), label(b + 0x37, (104, 438, 222, 460), "Model scale"),
          *choices(b, 0x58, 390, [(222 + 48 * i, 42, n) for i, n in enumerate(["8", "16", "24", "32", "64"])]), *choices(b, 0x60, 435, [(222, 112, "Follow Zoom"), (342, 114, "Lock Scale")]),
          label(b + 0x38, (26, 515, 70, 537), "Lens"), *choices(b, 0x50, 512, [(70 + 70 * i, 65, f"{n} mm") for i, n in enumerate([24, 50, 90, 135])] + [(350, 320, "Yours")]),
          label(b + 0x35, (26, 554, 150, 576), "Camera to model"), slider(b + 0x25, (156, 554, 500, 576)), label(b + 0x45, (512, 554, 576, 576), "-"), label(b + 0x39, (576, 554, 620, 576), "Scale"), label(b + 0x47, (620, 554, 682, 576), "-"),
          label(b + 3, (26, 592, 664, 614), "Speed", "GenBodyLight")]
lens = frame(b, 690, 680, 159, "Use Sliders", parts)

flag = window(CORNER, (0, 0, 60, 72), "SimTilt button", [button(CORNER + 1, (0, 0, 60, 72), "", art("flag_on"), bare=True, tip="SimTilt"),
    button(CORNER + 2, (0, 0, 60, 72), "", art("flag_off"), bare=True, tip="SimTilt"), button(CORNER + 3, (40, 46, 60, 72), "", art("clear"), bare=True, tip="Lens on or off")], False)


def four(image):
    """Disabled, normal, pressed and hovered versions of one picture."""
    w, h = image.size; out = Image.new("RGBA", (w * 4, h)); a = image.getchannel("A"); rgb = image.convert("RGB")
    looks = [ImageOps.grayscale(rgb).convert("RGB"), rgb, ImageEnhance.Brightness(rgb).enhance(0.78), ImageEnhance.Brightness(rgb).enhance(1.15)]
    for i, look in enumerate(looks): look.putalpha(a); out.paste(look, (w * i, 0))
    return out


blobs = []
for name, (id, image) in pictures.items():
    image = four(image) if name.startswith("flag") else image
    full = Image.new("RGBA", (-(-image.width // 4) * 4, -(-image.height // 4) * 4)); full.paste(image, (0, 0))
    blobs.append((0x856DDBAC, id, fsh(full, b"SIMTILT" + bytes([48 + len(blobs)]))))
open(sys.argv[1], "wb").write(package([(0, SLIDERS, sliders), (0, LENS, lens), (0, CORNER, flag), *blobs]))
