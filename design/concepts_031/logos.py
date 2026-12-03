"""Three logo options for X (R4N), drawn with the X Pantograph cutter geometry. Output: one sheet, each option on the
light and the dark panel finish, plus engraved 1:1 size checks.

usage: python3 -I logos.py <out.png>
"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FB = os.path.join(HERE, "..", "fonts", "xpantograph", "XPantograph-Bold.ttf")
FR = os.path.join(HERE, "..", "fonts", "xpantograph", "XPantograph-Regular.ttf")
SS = 4  # supersampling

def stroke(d, pts, w, col):
    """Cutter path: the round tool is stamped densely along the path (smooth joins at any width, round ends)."""
    r = w / 2
    for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]):
        n = max(1, int(math.hypot(x1 - x0, y1 - y0) / 1.5))
        for k in range(n + 1):
            x, y = x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n
            d.ellipse((x - r, y - r, x + r, y + r), fill=col)

def option_badge(d, cx, cy, s, ink, ground):
    """1: manufacturer's badge - a heavy X struck through a ring, R4N engraved along the bottom of the ring."""
    R, w = 150 * s, 22 * s
    d.ellipse((cx - R, cy - R, cx + R, cy + R), outline=ink, width=int(w))
    a = (R - w) / math.sqrt(2)   # the X ends exactly at the ring's inner edge
    stroke(d, [(cx - a, cy - a), (cx + a, cy + a)], w * 1.6, ink); stroke(d, [(cx - a, cy + a), (cx + a, cy - a)], w * 1.6, ink)
    f = ImageFont.truetype(FB, int(30 * s))
    txt = "R4N"; tw = d.textlength(txt, font=f) + 18 * s
    d.rectangle((cx - tw / 2, cy + R - w * 1.4, cx + tw / 2, cy + R + w * 1.4), fill=ground)
    d.text((cx, cy + R + 2 * s), txt, font=f, fill=ink, anchor="mm")

def option_string(d, cx, cy, s, ink, ground):
    """2: the vibrating string - one diagonal of the X is a decaying wave (the VANTA string), the other a clean cut."""
    a, w = 120 * s, 26 * s
    stroke(d, [(cx - a, cy + a), (cx + a, cy - a)], w, ink)
    pts = []
    for i in range(121):
        u = i / 120; t = -1 + 2 * u
        off = 21 * s * math.sin(math.pi * u) * math.sin(4 * math.pi * u)   # fixed at both ends, node at the crossing
        x, y = cx + t * a, cy + t * a
        pts.append((x + off * 0.7071, y - off * 0.7071))
    stroke(d, pts, w, ink)
    fs = ImageFont.truetype(FR, int(20 * s))
    d.text((cx, cy + a + 54 * s), "R4N  /  VANTA", font=fs, fill=ink, anchor="mm")

def option_plate(d, cx, cy, s, ink, ground):
    """3: engraved type plate - X set in the Bold cut inside a chamfered frame, with the maker line under a double rule."""
    W, Hh, c, w = 300 * s, 230 * s, 26 * s, 9 * s
    pts = [(cx - W / 2 + c, cy - Hh / 2), (cx + W / 2 - c, cy - Hh / 2), (cx + W / 2, cy - Hh / 2 + c), (cx + W / 2, cy + Hh / 2 - c),
           (cx + W / 2 - c, cy + Hh / 2), (cx - W / 2 + c, cy + Hh / 2), (cx - W / 2, cy + Hh / 2 - c), (cx - W / 2, cy - Hh / 2 + c), (cx - W / 2 + c, cy - Hh / 2)]
    stroke(d, pts, w, ink)
    d.text((cx, cy - 22 * s), "X", font=ImageFont.truetype(FB, int(150 * s)), fill=ink, anchor="mm")
    for k in (0, 1): d.line((cx - W / 2 + 34 * s, cy + 62 * s + k * 9 * s, cx + W / 2 - 34 * s, cy + 62 * s + k * 9 * s), fill=ink, width=int(3 * s))
    d.text((cx, cy + 92 * s), "R4N   VANTA", font=ImageFont.truetype(FB, int(19 * s)), fill=ink, anchor="mm")

def main(out):
    Wd, Hd = 1800, 1000
    img = Image.new("RGB", (Wd * SS, Hd * SS), (231, 229, 224)); d = ImageDraw.Draw(img)
    dark, light = (52, 50, 47), (222, 218, 203)
    title = ImageFont.truetype(FB, 26 * SS); cap = ImageFont.truetype(FR, 17 * SS)
    opts = [(option_badge, "1  BADGE", "MAKER'S BADGE: HEAVY X THROUGH A RING, R4N ON THE RIM"),
            (option_string, "2  STRING", "ONE STROKE IS THE VIBRATING STRING (VANTA)"),
            (option_plate, "3  TYPE PLATE", "X IN THE BOLD CUT, ENGRAVED FRAME AND MAKER LINE")]
    for i, (fn, name, desc) in enumerate(opts):
        x0 = (60 + i * 580) * SS
        d.text((x0, 50 * SS), name, font=title, fill=dark)
        d.text((x0, 88 * SS), desc, font=cap, fill=(90, 88, 84))
        for k, (ground, ink) in enumerate(((light, dark), (dark, light))):
            bx, by = x0, (130 + k * 420) * SS
            d.rounded_rectangle((bx, by, bx + 540 * SS, by + 390 * SS), 14 * SS, fill=ground)
            fn(d, bx + 270 * SS, by + 190 * SS, SS * 0.95, ink, ground)
    img.resize((Wd, Hd), Image.LANCZOS).save(out)
    print("wrote", out)

if __name__ == "__main__":
    main(sys.argv[1])
