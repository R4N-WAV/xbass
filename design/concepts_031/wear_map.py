"""Handling-wear map for the faceplate, in panel px (1600 x 1000, y down), shared by the renders and the plugin skin.

R = grime (finger oil + dust, darkens), G = paint rubbed through to steel, B = scratches / fingernail swirls.
Wear follows use: around every knob (heavier on the lower right, where fingers land), on and around the keys and
buttons, a hand-rest smear along the bottom edge, and random scuffs. Deterministic (seeded).
"""
import math, random, sys
from PIL import Image, ImageDraw, ImageFilter, ImageChops

def build(L, out, W=1600, H=1000, seed=31):
    rnd = random.Random(seed)
    R = Image.new("L", (W, H), 0); G = Image.new("L", (W, H), 0); B = Image.new("L", (W, H), 0)
    dr, dg, db = ImageDraw.Draw(R), ImageDraw.Draw(G), ImageDraw.Draw(B)
    def grime_ring(cx, cy, r, amt):
        for k in range(140):   # finger contacts: denser towards the lower right of the knob
            a = rnd.gauss(math.radians(-35), 1.1); d = r * rnd.uniform(1.05, 1.9)
            x, y = cx + d * math.cos(a), cy - d * math.sin(a); s = rnd.uniform(4, 11)
            dr.ellipse((x - s, y - s, x + s, y + s), fill=int(amt * rnd.uniform(0.3, 1.0)))
        for k in range(9):     # fingernail arcs around the skirt
            rr = r * rnd.uniform(1.12, 1.5); a0 = rnd.uniform(0, 360); a1 = a0 + rnd.uniform(25, 80)
            db.arc((cx - rr, cy - rr, cx + rr, cy + rr), a0, a1, fill=rnd.randint(120, 220), width=1)
    knobs = [(x, y, L["macroR"]) for (x, y) in L["macro"]] + [(*L["rel"], L["smallR"]), (*L["out"], L["smallR"])]
    for (x, y, r) in knobs: grime_ring(x, y, r, 150 if r > 40 else 190)   # release/output: turned most
    def grime_box(x, y, w, h, amt, n=60, spread=8):
        for k in range(n):
            px, py = rnd.uniform(x - spread, x + w + spread), rnd.uniform(y - spread, y + h + spread); s = rnd.uniform(3, 9)
            dr.ellipse((px - s, py - s, px + s, py + s), fill=int(amt * rnd.uniform(0.3, 1.0)))
    x, y, w, h = L["keys"]; grime_box(x, y + h * 0.4, w, h * 0.8, 170, 160)
    x, y, w, h = L["listnav"]; grime_box(x, y + h * 0.3, w, h * 0.9, 170, 120)
    x, y, w, h = L["chips"]; grime_box(x, y, w, h, 110, 90, 4)
    x, y, w, h = L["map"]; grime_box(x, y + h, w, 30, 120, 60)
    # hand rest: the heel of the hand slides along the bottom edge -> smear, and paint rubbed thin to steel
    for k in range(500):
        px = rnd.gauss(800, 330); py = rnd.uniform(955, 990); s = rnd.uniform(6, 20)
        dr.ellipse((px - s, py - s * 0.5, px + s, py + s * 0.5), fill=rnd.randint(40, 120))
    for cx_ in (560, 1060, 1430):
        for k in range(45):
            px = rnd.gauss(cx_, 55); py = rnd.uniform(968, 984); s = rnd.uniform(3, 9)
            dg.ellipse((px - s * 1.8, py - s * 0.4, px + s * 1.8, py + s * 0.4), fill=rnd.randint(150, 255))
    # rubbed-through spots where the thumb rests beside the busiest controls
    for (x, y, r) in knobs[3:]:
        for k in range(14):
            px, py = x + r * 1.5 + rnd.gauss(0, 5), y + r * 0.9 + rnd.gauss(0, 5); s = rnd.uniform(2, 5)
            dg.ellipse((px - s, py - s, px + s, py + s), fill=rnd.randint(90, 200))
    # chips at panel corners and along the mounting holes
    for (sx, sy) in ((42, 42), (W - 42, 42), (42, H - 42), (W - 42, H - 42)):
        for k in range(10):
            a = rnd.uniform(0, 2 * math.pi); d = rnd.uniform(10, 20); s = rnd.uniform(1.5, 4)
            dg.ellipse((sx + d * math.cos(a) - s, sy + d * math.sin(a) - s, sx + d * math.cos(a) + s, sy + d * math.sin(a) + s), fill=255)
    # random scratches: a few long ones, many short ones
    for k in range(110):   # mostly short nicks, a handful of long tool/ring scratches, slightly curved
        x0, y0 = rnd.uniform(30, W - 30), rnd.uniform(30, H - 30); a = rnd.gauss(0.35, 0.7)
        ln = rnd.expovariate(1 / 22) if k > 6 else rnd.uniform(120, 300)
        bend = rnd.gauss(0, 0.002); pts = []
        for t in range(12):
            d = ln * t / 11; aa = a + bend * d; pts.append((x0 + d * math.cos(aa), y0 + d * math.sin(aa)))
        db.line(pts, fill=rnd.randint(90, 220), width=1)
    for k in range(18):    # dings: small dents where something knocked the panel
        x0, y0, s_ = rnd.uniform(40, W - 40), rnd.uniform(40, H - 40), rnd.uniform(1.5, 3.0)
        db.ellipse((x0 - s_, y0 - s_, x0 + s_, y0 + s_), fill=rnd.randint(120, 200))
    R = R.filter(ImageFilter.GaussianBlur(6)); G = G.filter(ImageFilter.GaussianBlur(1.6)); B = B.filter(ImageFilter.GaussianBlur(0.6))
    # dust settles along the top edges of things and in the corners: low-frequency mottling
    mott = Image.effect_noise((W // 16, H // 16), 40).resize((W, H), Image.BICUBIC).point(lambda v: max(0, v - 128))
    R = ImageChops.add(R, mott.point(lambda v: v // 7))
    Image.merge("RGB", (R, G, B)).save(out)

if __name__ == "__main__":
    import importlib
    sys.path.insert(0, "."); 
    from compose import L as _L
    build(_L, sys.argv[1] if len(sys.argv) > 1 else "wear.png")
