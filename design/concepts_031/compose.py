"""Overlay the native (live) layer on a raw concept render, exactly where the plugin draws it, with a fit/overlap QC.

usage: python3 -I compose.py <raw.png> <variant> <out.png>
"""
import math, sys, os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FB = os.path.join(HERE, "..", "fonts", "xpantograph", "XPantograph-Bold.ttf")
FR = os.path.join(HERE, "..", "fonts", "xpantograph", "XPantograph-Regular.ttf")
AMBER, AMBER_DIM, GREEN = (240, 164, 58), (120, 80, 30), (124, 242, 166)

# must match x_unit.py
L = dict(search=(56, 172, 240, 32), chips=(56, 218, 240, 74), list=(56, 306, 240, 548),
         header=(338, 64, 466, 62), note=(826, 64, 122, 62), tune=(970, 64, 140, 62),
         crt1=(470, 852, 92), crt2=(1056, 852, 92), macro=[(1302, 300), (1302, 470), (1302, 640)], map=(1226, 884, 318, 62))

problems = []

def font(path, px): return ImageFont.truetype(path, px)

def fit(d, text, f, box, what, pad=8):
    w = d.textlength(text, font=f)
    if w > box[2] - 2 * pad: problems.append(f"{what}: '{text}' {w:.0f}px > {box[2] - 2 * pad}px")
    return w

def glow_text(img, xy, text, f, colour, anchor="lm", radius=3):
    lay = Image.new("RGBA", img.size, (0, 0, 0, 0)); ld = ImageDraw.Draw(lay)
    ld.text(xy, text, font=f, fill=colour + (255,), anchor=anchor)
    blur = lay.filter(ImageFilter.GaussianBlur(radius))
    img.alpha_composite(blur); img.alpha_composite(blur); img.alpha_composite(lay)

def main(raw, var, out):
    img = Image.open(raw).convert("RGBA"); d = ImageDraw.Draw(img)
    # header readouts
    x, y, w, h = L["header"]; f = font(FB, 30); t = "FOUNDATION"
    fit(d, t, f, L["header"], "preset name"); glow_text(img, (x + 14, y + h / 2 + 2), t, f, AMBER)
    ft = font(FB, 13); tw = d.textlength("FINGER", font=ft)
    d.rounded_rectangle((x + w - tw - 34, y + 18, x + w - 12, y + h - 18), 3, outline=AMBER + (255,), width=2)
    d.text((x + w - 23 - tw / 2 + 0, y + h / 2 + 1), "FINGER", font=ft, fill=AMBER + (255,), anchor="mm")
    # readouts: main value left, unit right; boxes must stay inside the window and must not touch each other
    for key, main, unit in (("note", "A1", "55.0 HZ"), ("tune", "440.0", "HZ")):
        x, y, w, h = L[key]; f = font(FB, 28); fu = font(FR, 11)
        mb = d.textbbox((x + 14, y + h / 2 + 2), main, font=f, anchor="lm"); ub = d.textbbox((x + w - 12, y + h - 14), unit, font=fu, anchor="rs")
        if mb[2] + 6 > ub[0] or mb[0] < x + 6 or ub[2] > x + w - 6: problems.append(f"{key}: value and unit overlap or leave the window {mb} {ub}")
        glow_text(img, (x + 14, y + h / 2 + 2), main, f, AMBER, "lm")
        d.text((x + w - 12, y + h - 14), unit, font=fu, fill=AMBER_DIM + (255,), anchor="rs")
    # search + chips
    x, y, w, h = L["search"]; d.text((x + 12, y + h / 2 + 1), "SEARCH", font=font(FR, 13), fill=AMBER_DIM + (255,), anchor="lm")
    x, y, w, h = L["chips"]
    names = ["ALL", "FINGER", "PICK", "SLAP", "FRETLESS", "MUTED", "DRIVEN", "POLY", "USER"]
    fc = font(FB, 11)
    for i, n in enumerate(names):
        cx = x + (i % 3) * (w / 3) + 4; cy = y + (i // 3) * 26; cw = w / 3 - 8
        fit(d, n, fc, (cx, cy, cw, 20), "chip", pad=3)
        d.text((cx + cw / 2, cy + 11), n, font=fc, fill=(255, 255, 255, 255) if i == 0 else (52, 50, 47, 255), anchor="mm")
    # preset list on the smoked glass
    x, y, w, h = L["list"]; fl = font(FR, 17); row = 30
    presets = ["FOUNDATION", "BRIDGE PICK", "THUMB STRIKE", "LOW AUTHORITY", "FRETLESS GLIDE", "PALM MUTE", "GRIND", "SIX STRINGS",
               "ROUND WOUND", "FLAT WOUND", "JAZZ NECK", "MOTOWN THUMB", "DUB DEEP", "GLASS PLUCK", "STEEL KEY", "MUTED THUMB", "OCTAVE POP"]
    for i, n in enumerate(presets):
        ry = y + 12 + i * row
        if ry + row > y + h - 8: break
        fit(d, n, fl, (x, ry, w, row), "preset row", pad=14)
        if i == 0:
            d.rectangle((x + 6, ry, x + w - 6, ry + row - 4), fill=AMBER + (255,))
            d.text((x + 16, ry + row / 2 - 2), n, font=fl, fill=(22, 18, 12, 255), anchor="lm")
        else:
            glow_text(img, (x + 16, ry + row / 2 - 2), n, fl, AMBER if i < 8 else AMBER_DIM, radius=2)
    # macro values
    fv = font(FB, 22)
    for (mx, my), v in zip(L["macro"], ("50 %", "30 %", "0 %")):
        bx, by, bw, bh = mx + 96, my - 8, 120, 38
        fit(d, v, fv, (bx, by, bw, bh), "macro value"); glow_text(img, (bx + bw - 12, by + bh / 2 + 1), v, fv, AMBER, "rm")
    # macro card (printed card in the holder)
    x, y, w, h = L["map"]; fm = font(FR, 12)
    for i, (a, b) in enumerate((("DAMPING", "+20 %  >  -20 %"), ("PICKUP POS", "+3 %  >  -3 %"))):
        fit(d, a + "   " + b, fm, (x, y, w, h), "macro card", pad=14)
        d.text((x + 16, y + 20 + i * 20), a, font=fm, fill=(48, 46, 43, 255), anchor="lm")
        d.text((x + w - 16, y + 20 + i * 20), b, font=fm, fill=(48, 46, 43, 255), anchor="rm")
    # CRTs: waveform and spectrum in green phosphor (clipped to the round face)
    for key in ("crt1", "crt2"):
        cx, cy, r = L[key]
        lay = Image.new("RGBA", img.size, (0, 0, 0, 0)); ld = ImageDraw.Draw(lay)
        pts = []
        for i in range(181):
            u = i / 180; xx = cx - r * 0.86 + 2 * r * 0.86 * u
            if key == "crt1":
                yy = cy - r * 0.55 * (0.8 * math.sin(2 * math.pi * 2 * u) + 0.25 * math.sin(2 * math.pi * 4 * u + 0.6) + 0.1 * math.sin(2 * math.pi * 6 * u))
            else:
                k = 1 + u * 30; yy = cy + r * 0.6 - r * 1.15 * (0.9 * math.exp(-u * 3.2) * (0.6 + 0.4 * abs(math.cos(k * 1.7))))
            pts.append((xx, yy))
        ld.line(pts, fill=GREEN + (255,), width=3, joint="curve")
        mask = Image.new("L", img.size, 0); ImageDraw.Draw(mask).ellipse((cx - r + 4, cy - r + 4, cx + r - 4, cy + r - 4), fill=255)
        glow = lay.filter(ImageFilter.GaussianBlur(4))
        for layer in (glow, glow, lay):
            layer.putalpha(Image.composite(layer.getchannel("A"), Image.new("L", img.size, 0), mask))
            img.alpha_composite(layer)
    img.convert("RGB").save(out)
    if problems:
        print("QC FAIL:"); [print("  " + p) for p in problems]; sys.exit(1)
    print("QC ok:", out)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
