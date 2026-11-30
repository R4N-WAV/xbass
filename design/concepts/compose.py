"""
compose.py - draws the *native* UI layer (text, value arcs, traces, icons) over
the Blender renders, then builds annotated views and the contact sheet.

The overlay stands in for what JUCE will draw at runtime. Nothing here is
baked into Blender geometry, so it can scale, localise and update live.

Usage:  python3 compose.py            (all concepts that have raw renders)
        python3 compose.py --preview  (uses *_preview.png raws)
"""
import json, math, os, sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
PREVIEW = "--preview" in sys.argv
SS = 2  # supersampling factor for the overlay
W, H = 1600, 1000
CONCEPTS = [("A", "A_monolith"), ("B", "B_instrument"), ("C", "C_field"), ("C2", "C2_field_dark"), ("D", "D_project_x")]

FONTS = {
    "inter": "/usr/share/fonts/opentype/inter/Inter-Regular.otf",
    "inter-medium": "/usr/share/fonts/opentype/inter/Inter-Medium.otf",
    "inter-semibold": "/usr/share/fonts/opentype/inter/Inter-SemiBold.otf",
    "inter-bold": "/usr/share/fonts/opentype/inter/Inter-Bold.otf",
    "inter-display-black": "/usr/share/fonts/opentype/inter/InterDisplay-Black.otf",
    "inter-display-semibold": "/usr/share/fonts/opentype/inter/InterDisplay-SemiBold.otf",
    "inter-display-light": "/usr/share/fonts/opentype/inter/InterDisplay-Light.otf",
    "mono": "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf",
    "mono-medium": "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Medium.ttf",
    "slab": os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "AlfaSlabOne-Regular.ttf"),
    "plex-med": os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "IBMPlexMono-Medium.ttf"),
    "plex-semi": os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "IBMPlexMono-SemiBold.ttf"),
    "plex-bold": os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "IBMPlexMono-Bold.ttf"),
}
_fc = {}


def font(key, size):
    k = (key, size)
    if k not in _fc:
        _fc[k] = ImageFont.truetype(FONTS[key], int(round(size * SS)))
    return _fc[k]


def rgba(hexs, a=1.0):
    h = hexs.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), int(255 * a))


def s(v):
    return v * SS


# ---------------------------------------------------------------- primitives
def draw_text(layer, t):
    d = ImageDraw.Draw(layer)
    f = font(t["font"], t["size"])
    col = rgba(t["color"], t.get("alpha", 1.0))
    track = t.get("track", 0) * SS
    anchor = t.get("anchor", "la")
    text = t["t"]
    if t.get("rotate"):
        tmp = Image.new("RGBA", (int(s(400)), int(s(60))), (0, 0, 0, 0))
        dt = dict(t); dt.pop("rotate"); dt["x"], dt["y"], dt["anchor"] = 200, 30, "mm"
        draw_text(tmp, dt)
        tmp = tmp.rotate(t["rotate"], expand=True, resample=Image.BICUBIC)
        layer.alpha_composite(tmp, (int(s(t["x"]) - tmp.width / 2), int(s(t["y"]) - tmp.height / 2)))
        return
    if track == 0:
        d.text((s(t["x"]), s(t["y"])), text, font=f, fill=col, anchor=anchor)
        return
    widths = [d.textlength(ch, font=f) for ch in text]
    total = sum(widths) + track * (len(text) - 1)
    x = s(t["x"])
    if anchor[0] == "m":
        x -= total / 2
    elif anchor[0] == "r":
        x -= total
    va = "l" + anchor[1]
    for ch, w in zip(text, widths):
        d.text((x, s(t["y"])), ch, font=f, fill=col, anchor=va)
        x += w + track


def draw_arc(layer, glow, a):
    d = ImageDraw.Draw(layer)
    cx, cy, r, wdt = s(a["cx"]), s(a["cy"]), s(a["r"]), s(a["width"])
    start, sweep = a.get("start", 135), a.get("sweep", 270)
    box = [cx - r, cy - r, cx + r, cy + r]
    if a.get("track"):
        d.arc(box, start, start + sweep, fill=rgba(a["track"], 0.55), width=int(max(1, wdt * 0.5)))
    end = start + sweep * a["value"]
    d.arc(box, start, end, fill=rgba(a["color"]), width=int(wdt))
    for ang in (start, end):  # round caps
        x = cx + (r - wdt / 2) * math.cos(math.radians(ang))
        y = cy + (r - wdt / 2) * math.sin(math.radians(ang))
        if ang == start and a["value"] == 0:
            continue
        d.ellipse([x - wdt / 2, y - wdt / 2, x + wdt / 2, y + wdt / 2], fill=rgba(a["color"]))
    if a.get("glow"):
        ImageDraw.Draw(glow).arc(box, start, end, fill=rgba(a["color"], 0.9), width=int(wdt * 3))


def scope_points(r, cycles=2.0, harm=(1, 0.3, 0.1), phase=0.0, n=400):
    x, y, w, h = r
    pts = []
    norm = sum(abs(a) for a in harm)
    for i in range(n):
        u = i / (n - 1)
        th = 2 * math.pi * cycles * u + phase
        v = sum(a * math.sin((k + 1) * th) for k, a in enumerate(harm)) / norm
        pts.append((s(x + u * w), s(y + h / 2 - v * h * 0.44)))
    return pts


def spectrum_values(n=120, f0=55.0, fmin=20, fmax=4000):
    """Plausible 808 spectrum: strong fundamental, decaying harmonics, smoothed."""
    vals = []
    for i in range(n):
        f = fmin * (fmax / fmin) ** (i / (n - 1))
        v = 0.0
        for k in range(1, 40):
            fk = f0 * k
            amp = (1.0 / k ** 1.25) * (1.0 if k == 1 else 0.7)
            bw = 0.06
            v += amp * math.exp(-((math.log(f / fk)) / bw) ** 2)
        vals.append((f, min(1.0, v * 1.05)))
    return vals


def draw_widget(layer, glow, wd):
    d = ImageDraw.Draw(layer)
    g = ImageDraw.Draw(glow)
    t = wd["type"]
    if t == "scope":
        pts = scope_points(wd["r"], wd.get("cycles", 2), wd.get("harm", (1, 0.3, 0.1)))
        col = rgba(wd["color"], wd.get("alpha", 1.0))
        d.line(pts, fill=col, width=int(s(wd.get("width", 1.5))), joint="curve")
        if wd.get("glow"):
            g.line(pts, fill=rgba(wd.get("glow_color", wd["color"]), 0.9), width=int(s(wd.get("width", 1.5) * 4)))
        if wd.get("axis"):
            x, y, w, h = wd["r"]
            d.line([(s(x), s(y + h / 2)), (s(x + w), s(y + h / 2))], fill=rgba(wd["axis"], 0.5), width=1)
    elif t == "spectrum":
        x, y, w, h = wd["r"]
        vals = spectrum_values()
        pts = []
        sub_pts = []
        for i, (f, v) in enumerate(vals):
            px = s(x + w * i / (len(vals) - 1))
            py = s(y + h - v * h * 0.92)
            pts.append((px, py))
            if f <= 120:
                sub_pts.append((px, py))
        base = s(y + h)
        if sub_pts:
            poly = sub_pts + [(sub_pts[-1][0], base), (sub_pts[0][0], base)]
            d.polygon(poly, fill=rgba(wd["sub_color"], 0.55))
            g.polygon(poly, fill=rgba(wd["sub_color"], 0.5))
        fill_poly = pts + [(pts[-1][0], base), (pts[0][0], base)]
        if wd.get("fill"):
            d.polygon(fill_poly, fill=rgba(wd["fill"], wd.get("fill_alpha", 0.15)))
        d.line(pts, fill=rgba(wd["color"], wd.get("alpha", 1.0)), width=int(s(1.2)), joint="curve")
    elif t == "meter_v":
        x, y, w, h = wd["r"]
        d.rounded_rectangle([s(x), s(y), s(x + w), s(y + h)], radius=s(w / 2), fill=rgba(wd["track"], 0.6))
        top = y + h * (1 - wd["level"])
        d.rounded_rectangle([s(x), s(top), s(x + w), s(y + h)], radius=s(w / 2), fill=rgba(wd["color"]))
    elif t == "meter_h":
        x, y, w, h = wd["r"]
        d.rounded_rectangle([s(x), s(y), s(x + w), s(y + h)], radius=s(h / 2), fill=rgba(wd["track"], 0.6))
        d.rounded_rectangle([s(x), s(y), s(x + w * wd["level"]), s(y + h)], radius=s(h / 2), fill=rgba(wd["color"]))
    elif t == "scrollbar":
        x, y, h = wd["x"], wd["y"], wd["h"]
        d.rounded_rectangle([s(x - 1.5), s(y + h * wd["pos"]), s(x + 1.5), s(y + h * (wd["pos"] + wd["frac"]))],
                            radius=s(1.5), fill=rgba(wd["color"], 0.9))
    elif t == "led":
        x, y, r = wd["x"], wd["y"], wd["r"]
        d.ellipse([s(x - r), s(y - r), s(x + r), s(y + r)], fill=rgba(wd["color"], wd.get("alpha", 1)))
        if wd.get("on", True):
            g.ellipse([s(x - r * 2.5), s(y - r * 2.5), s(x + r * 2.5), s(y + r * 2.5)], fill=rgba(wd["color"], 0.8))
    elif t == "rect":
        x, y, w, h = wd["r"]
        d.rounded_rectangle([s(x), s(y), s(x + w), s(y + h)], radius=s(wd.get("radius", 0)),
                            fill=rgba(wd["color"], wd.get("alpha", 1)) if wd.get("color") else None,
                            outline=rgba(wd["outline"], wd.get("outline_alpha", 1)) if wd.get("outline") else None,
                            width=int(s(wd.get("outline_width", 1))))
    elif t == "line":
        d.line([(s(px), s(py)) for px, py in wd["pts"]], fill=rgba(wd["color"], wd.get("alpha", 1)),
               width=int(s(wd.get("width", 1))))
    elif t == "icon":
        draw_icon(d, wd)


def draw_icon(d, wd):
    x, y, sz = s(wd["x"]), s(wd["y"]), s(wd["size"])
    col = rgba(wd["color"], wd.get("alpha", 1))
    k = wd["kind"]
    lw = int(max(2, sz * 0.14))
    if k == "search":
        r = sz * 0.38
        d.ellipse([x - r, y - r - sz * 0.08, x + r, y + r - sz * 0.08], outline=col, width=lw)
        d.line([(x + r * 0.7, y + r * 0.62), (x + sz * 0.55, y + sz * 0.5)], fill=col, width=lw)
    elif k in ("star", "star_full"):
        pts = []
        for i in range(10):
            a = -math.pi / 2 + i * math.pi / 5
            rr = sz * 0.55 if i % 2 == 0 else sz * 0.23
            pts.append((x + rr * math.cos(a), y + rr * math.sin(a)))
        if k == "star_full":
            d.polygon(pts, fill=col)
        else:
            d.polygon(pts, outline=col, width=max(1, lw // 2))
    elif k == "chev_l":
        d.line([(x + sz * 0.2, y - sz * 0.4), (x - sz * 0.2, y), (x + sz * 0.2, y + sz * 0.4)], fill=col, width=lw, joint="curve")
    elif k == "chev_r":
        d.line([(x - sz * 0.2, y - sz * 0.4), (x + sz * 0.2, y), (x - sz * 0.2, y + sz * 0.4)], fill=col, width=lw, joint="curve")
    elif k == "chev_d":
        d.line([(x - sz * 0.4, y - sz * 0.2), (x, y + sz * 0.2), (x + sz * 0.4, y - sz * 0.2)], fill=col, width=lw, joint="curve")
    elif k == "trefoil":  # three 60-degree blades + hub (poster motif)
        r = sz * 0.5
        d.ellipse([x - r, y - r, x + r, y + r], outline=col, width=max(1, lw // 2))
        for i in range(3):
            st = -90 + i * 120 - 30
            d.pieslice([x - r * 0.82, y - r * 0.82, x + r * 0.82, y + r * 0.82], st, st + 60, fill=col)
        d.ellipse([x - r * 0.2, y - r * 0.2, x + r * 0.2, y + r * 0.2], fill=col)
    elif k == "plus":
        d.line([(x - sz * 0.4, y), (x + sz * 0.4, y)], fill=col, width=lw)
        d.line([(x, y - sz * 0.4), (x, y + sz * 0.4)], fill=col, width=lw)


# ------------------------------------------------------------------ compose
def overlay(lay):
    layer = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
    glow = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
    for wd in lay.get("widgets", []):
        if wd.get("under", False):
            draw_widget(layer, glow, wd)
    for a in lay.get("arcs", []):
        draw_arc(layer, glow, a)
    for wd in lay.get("widgets", []):
        if not wd.get("under", False):
            draw_widget(layer, glow, wd)
    for t in lay.get("texts", []):
        draw_text(layer, t)
    layer = layer.resize((W, H), Image.LANCZOS)
    glow = glow.resize((W, H), Image.LANCZOS).filter(ImageFilter.GaussianBlur(6))
    return layer, glow


def compose(base_png, lay, glow_amount):
    base = Image.open(base_png).convert("RGBA").resize((W, H), Image.LANCZOS)
    layer, glow = overlay(lay)
    if glow_amount > 0:
        g = glow.copy()
        a = g.getchannel("A").point(lambda v: int(v * glow_amount))
        g.putalpha(a)
        rgb = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        rgb.alpha_composite(g)
        base = Image.alpha_composite(base, rgb)
    return Image.alpha_composite(base, layer).convert("RGB")


def annotate(img, lay):
    im = img.convert("RGBA")
    dim = Image.new("RGBA", im.size, (0, 0, 0, 110))
    im = Image.alpha_composite(im, dim)
    over = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(over)
    cols = {"interactive": "#35E0FF", "live": "#C6FF3D"}
    lf = font("inter-semibold", 10)
    for rg in lay["regions"]:
        if rg.get("skip_box"):
            continue
        col = rgba(cols[rg["kind"]])
        if "r" in rg:
            x, y, w, h = rg["r"]
            box = [s(x), s(y), s(x + w), s(y + h)]
            if rg["kind"] == "live":
                _dashed_rect(d, box, col)
            else:
                d.rounded_rectangle(box, radius=s(4), outline=col, width=int(s(1.5)))
            lx, ly = s(x), s(y) - s(14)
        else:
            cx, cy, r = rg["c"]
            box = [s(cx - r), s(cy - r), s(cx + r), s(cy + r)]
            if rg["kind"] == "live":
                for k in range(0, 360, 8):
                    d.arc(box, k, k + 4, fill=col, width=int(s(1.5)))
            else:
                d.ellipse(box, outline=col, width=int(s(1.5)))
            lx, ly = s(cx - r), s(cy - r) - s(14)
        ly = max(ly, s(2))
        tw = d.textlength(rg["label"], font=lf)
        d.rectangle([lx, ly, lx + tw + s(8), ly + s(14)], fill=(0, 0, 0, 200))
        d.text((lx + s(4), ly + s(7)), rg["label"], font=lf, fill=col, anchor="lm")
    # legend
    lx, ly = s(W - 330), s(H - 92)
    d.rounded_rectangle([lx, ly, lx + s(318), ly + s(80)], radius=s(8), fill=(0, 0, 0, 215))
    lg = font("inter-semibold", 11)
    d.rectangle([lx + s(12), ly + s(12), lx + s(26), ly + s(24)], outline=rgba(cols["interactive"]), width=int(s(2)))
    d.text((lx + s(34), ly + s(18)), "Interactive (native JUCE control)", font=lg, fill=(240, 240, 240, 255), anchor="lm")
    _dashed_rect(d, [lx + s(12), ly + s(34), lx + s(26), ly + s(46)], rgba(cols["live"]))
    d.text((lx + s(34), ly + s(40)), "Live audio-driven display", font=lg, fill=(240, 240, 240, 255), anchor="lm")
    d.text((lx + s(12), ly + s(62)), "Unmarked = decorative Blender bitmap layer", font=lg, fill=(170, 170, 170, 255), anchor="lm")
    over = over.resize((W, H), Image.LANCZOS)
    return Image.alpha_composite(im, over).convert("RGB")


def _dashed_rect(d, box, col, dash=10):
    x0, y0, x1, y1 = box
    w = int(s(1.5))
    for (ax, ay, bx, by) in ((x0, y0, x1, y0), (x1, y0, x1, y1), (x1, y1, x0, y1), (x0, y1, x0, y0)):
        L = math.hypot(bx - ax, by - ay)
        n = max(1, int(L / s(dash)))
        for i in range(0, n, 2):
            t0, t1 = i / n, min(1, (i + 1) / n)
            d.line([(ax + (bx - ax) * t0, ay + (by - ay) * t0), (ax + (bx - ax) * t1, ay + (by - ay) * t1)], fill=col, width=w)


def contact_sheet(items, path):
    tw, th = 760, 475
    pad, head = 28, 64
    sheet = Image.new("RGB", (pad * 3 + tw * 2, head + (th + 58) * len(items) + pad), (18, 18, 20))
    d = ImageDraw.Draw(sheet)
    ft = ImageFont.truetype(FONTS["inter-semibold"], 22)
    fs = ImageFont.truetype(FONTS["inter"], 14)
    d.text((pad, 22), "X — concept selection  ·  neutral lighting (left)  /  dramatic lighting (right)", font=ft, fill=(236, 232, 224))
    y = head
    for code, title, sub, neu, dra in items:
        d.text((pad, y + 8), f"{code}  {title}", font=ft, fill=(236, 232, 224))
        d.text((pad + 260, y + 14), sub, font=fs, fill=(150, 146, 140))
        y += 44
        for k, im in enumerate((neu, dra)):
            sheet.paste(im.resize((tw, th), Image.LANCZOS), (pad + k * (tw + pad), y))
        y += th + 14
    sheet.save(path, optimize=True)


def main():
    suffix = "_preview" if PREVIEW else ""
    items = []
    for code, folder in CONCEPTS:
        d = os.path.join(HERE, folder)
        lp = os.path.join(d, "layout.json")
        if not os.path.exists(lp):
            continue
        lay = json.load(open(lp))
        outs = {}
        glow = {"neutral": 0.45, "dramatic": 1.0, "final": 0.6}
        modes = lay.get("modes", ["neutral", "dramatic"])
        for mode in modes:
            g = glow[mode]
            raw = os.path.join(d, f"raw_{mode}{suffix}.png")
            if not os.path.exists(raw):
                break
            im = compose(raw, lay, g * lay.get("glow_scale", 1.0))
            im.save(os.path.join(d, f"X_{folder}_{mode}{suffix}.png"), optimize=True)
            outs[mode] = im
        if len(outs) == len(modes):
            annotate(outs[modes[0]], lay).save(os.path.join(d, f"X_{folder}_annotated{suffix}.png"), optimize=True)
            print("composed", folder)
        if len(outs) == 2 and "dramatic" in outs:
            annotate(outs["neutral"], lay).save(os.path.join(d, f"X_{folder}_annotated{suffix}.png"), optimize=True)
            items.append((code, lay["name"], lay.get("tagline", ""), outs["neutral"], outs["dramatic"]))
    if items:
        contact_sheet(items, os.path.join(HERE, f"X_concepts_contact_sheet{suffix}.png"))


if __name__ == "__main__":
    main()
