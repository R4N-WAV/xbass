"""X Pantograph - an original engraving typeface for X (R4N), built from cutter-path skeletons.

Idea: 1950s-70s equipment panels were lettered with pantograph engraving machines. A rotating cutter follows a
template path, so every stroke has the same width and round ends/joins. This font is designed the same way: each glyph is
a set of centre-line paths on one geometric system (cap height 700, one corner radius family, condensed widths), then
offset by the cutter radius. Two cutters give two weights: Regular (panel legends) and Bold (logo, headers).

usage: python3 build_font.py <outdir>      -> XPantograph-Regular.ttf, XPantograph-Bold.ttf, specimen.png
"""
import math, os, sys
from shapely.geometry import LineString, Point, MultiPolygon, Polygon
from shapely.ops import unary_union
from shapely.geometry.polygon import orient
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

CAP = 700          # cap height
R = 150            # corner radius of full-height rounds
R2 = 112           # corner radius of half-height bowls
MID = 352          # height of the middle bars / bowl joins

def arc(cx, cy, r, a0, a1, n=None):
    n = n or max(6, int(abs(a1 - a0) / 6))
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]

def chain(*parts):
    out = []
    for p in parts:
        for q in p:
            if not out or (abs(out[-1][0] - q[0]) > 1e-6 or abs(out[-1][1] - q[1]) > 1e-6): out.append(q)
    return out

def L(*pts): return [tuple(p) for p in pts]

# ---------------------------------------------------------------------------- glyph skeletons: (advance width, [paths])
def glyphs():
    g = {}
    w = 400; x1 = w
    # rounds
    O = chain(arc(x1 - R, CAP - R, R, 0, 90), arc(R, CAP - R, R, 90, 180), arc(R, R, R, 180, 270), arc(x1 - R, R, R, 270, 360), [(x1, CAP - R)])
    g['O'] = (w, [O])
    g['C'] = (w, [chain(arc(x1 - R, CAP - R, R, 28, 90), arc(R, CAP - R, R, 90, 180), arc(R, R, R, 180, 270), arc(x1 - R, R, R, 270, 332))])
    g['G'] = (w, [chain(arc(x1 - R, CAP - R, R, 28, 90), arc(R, CAP - R, R, 90, 180), arc(R, R, R, 180, 270), arc(x1 - R, R, R, 270, 360), L((x1, 320), (225, 320)))])
    g['D'] = (w, [chain(L((0, 0), (0, CAP)), arc(x1 - R, CAP - R, R, 90, 0), arc(x1 - R, R, R, 0, -90), L((0, 0)))])
    g['U'] = (w, [chain(L((0, CAP)), arc(R, R, R, 180, 270), arc(x1 - R, R, R, 270, 360), L((x1, CAP)))])
    g['J'] = (w - 20, [chain(L((x1 - 20, CAP)), arc(x1 - 20 - R, R, R, 0, -90), arc(R, R, R, -90, -180), L((0, 210)))])
    g['Q'] = (w, [O, L((235, 170), (x1 + 30, -60))])
    g['S'] = (w, [chain(arc(x1 - R2, CAP - R2, R2, 22, 90), arc(R2, CAP - R2, R2, 90, 180), arc(R2, MID + R2, R2, 180, 270), arc(x1 - R2, MID - R2, R2, 90, 0), arc(x1 - R2, R2, R2, 0, -90), arc(R2, R2, R2, -90, -158))])
    # straight
    g['A'] = (w + 20, [L((0, 0), (210, CAP), (w + 20, 0)), L((63, 210), (w + 20 - 63, 210))])
    g['B'] = (w, [chain(L((0, MID), (0, CAP)), arc(x1 - 40 - R2, CAP - R2, R2, 90, 0), arc(x1 - 40 - R2, MID + R2, R2, 0, -90), L((0, MID))),
                  chain(L((0, MID), (0, 0)), arc(x1 - R2, R2, R2, -90, 0), arc(x1 - R2, MID - R2 + 0.01, R2, 0, 90), L((0, MID)))])
    g['E'] = (w - 30, [L((x1 - 30, CAP), (0, CAP), (0, 0), (x1 - 30, 0)), L((0, MID), (x1 - 90, MID))])
    g['F'] = (w - 40, [L((x1 - 40, CAP), (0, CAP), (0, 0)), L((0, MID), (x1 - 100, MID))])
    g['H'] = (w, [L((0, 0), (0, CAP)), L((x1, 0), (x1, CAP)), L((0, MID), (x1, MID))])
    g['I'] = (0, [L((0, 0), (0, CAP))])
    g['K'] = (w, [L((0, 0), (0, CAP)), L((x1, CAP), (0, 250)), L((120, 385), (x1, 0))])
    g['L'] = (w - 50, [L((0, CAP), (0, 0), (x1 - 50, 0))])
    g['M'] = (w + 60, [L((0, 0), (0, CAP), ((w + 60) / 2, 220), (w + 60, CAP), (w + 60, 0))])
    g['N'] = (w, [L((0, 0), (0, CAP), (x1, 0), (x1, CAP))])
    g['P'] = (w, [chain(L((0, 0), (0, CAP)), arc(x1 - R2, CAP - R2, R2, 90, 0), arc(x1 - R2, 320 + R2, R2, 0, -90), L((0, 320)))])
    g['R'] = (w, [chain(L((0, 0), (0, CAP)), arc(x1 - R2, CAP - R2, R2, 90, 0), arc(x1 - R2, 330 + R2, R2, 0, -90), L((0, 330))), L((190, 330), (x1, 0))])
    g['T'] = (w, [L((0, CAP), (x1, CAP)), L((w / 2, CAP), (w / 2, 0))])
    g['V'] = (w + 20, [L((0, CAP), ((w + 20) / 2, 0), (w + 20, CAP))])
    g['W'] = (w + 120, [L((0, CAP), (125, 0), ((w + 120) / 2, 520), (w + 120 - 125, 0), (w + 120, CAP))])
    g['X'] = (w, [L((0, CAP), (x1, 0)), L((0, 0), (x1, CAP))])
    g['Y'] = (w, [L((0, CAP), (w / 2, MID), (x1, CAP)), L((w / 2, MID), (w / 2, 0))])
    g['Z'] = (w, [L((0, CAP), (x1, CAP), (0, 0), (x1, 0))])
    # figures (slightly narrower: tabular 360)
    f = 360; f1 = f
    g['0'] = (f, [chain(arc(f1 - R, CAP - R, R, 0, 90), arc(R, CAP - R, R, 90, 180), arc(R, R, R, 180, 270), arc(f1 - R, R, R, 270, 360), [(f1, CAP - R)]), L((f1 - 70, CAP - 160), (70, 160))])
    g['1'] = (f, [L((70, CAP - 130), (200, CAP), (200, 0)), L((70, 0), (f1 - 30, 0))])
    g['2'] = (f, [chain(arc(R2, CAP - R2, R2, 160, 90), arc(f1 - R2, CAP - R2, R2, 90, 0), L((f1, 470), (0, 0), (f1, 0)))])
    g['3'] = (f, [chain(L((0, CAP), (f1 - R2, CAP)), arc(f1 - R2, CAP - R2, R2, 90, 0), arc(f1 - R2, MID + R2, R2, 0, -90), L((110, MID))),
                  chain(L((f1 - R2, MID)), arc(f1 - R2, MID - R2, R2, 90, 0), arc(f1 - R2, R2, R2, 0, -90), L((R2, 0)), arc(R2, R2, R2, -90, -160))])
    g['4'] = (f, [L((270, 0), (270, CAP), (0, 220), (f1, 220))])
    g['5'] = (f, [chain(L((f1, CAP), (0, CAP), (0, 400), (f1 - R2, 400)), arc(f1 - R2, 400 - R2, R2, 90, 0), arc(f1 - R2, R2, R2, 0, -90), L((R2, 0)), arc(R2, R2, R2, -90, -160))])
    g['6'] = (f, [chain(arc(f1 - R2, CAP - R2, R2, 22, 90), arc(R, CAP - R, R, 90, 180), arc(R2, R2, R2, 180, 270), arc(f1 - R2, R2, R2, 270, 360), arc(f1 - R2, 420 - R2, R2, 0, 90), L((R2, 420)), arc(R2, 420 - R2, R2, 90, 180))])
    g['7'] = (f, [L((0, CAP), (f1, CAP), (110, 0))])
    g['8'] = (f, [chain(arc(f1 - 20 - R2, CAP - R2, R2, 0, 90), arc(20 + R2, CAP - R2, R2, 90, 180), arc(20 + R2, MID + 20 + R2, R2, 180, 270), arc(f1 - 20 - R2, MID + 20 + R2, R2, 270, 360), [(f1 - 20, CAP - R2)]),
                  chain(arc(f1 - R2, MID + 20 - R2, R2, 0, 90), arc(R2, MID + 20 - R2, R2, 90, 180), arc(R2, R2, R2, 180, 270), arc(f1 - R2, R2, R2, 270, 360), [(f1, MID + 20 - R2)])])
    g['9'] = (f, [[(f1 - x, CAP - y) for (x, y) in p] for p in g['6'][1]])
    # punctuation and symbols
    g['.'] = (0, [[(0, 0), (0.1, 0)]])
    g[','] = (0, [L((20, 20), (-30, -110))])
    g[':'] = (0, [[(0, 0), (0.1, 0)], [(0, 430), (0.1, 430)]])
    g['-'] = (220, [L((0, MID), (220, MID))])
    g['_'] = (400, [L((0, -90), (400, -90))])
    g['/'] = (300, [L((0, -40), (300, CAP + 40))])
    g['|'] = (0, [L((0, -80), (0, CAP + 80))])
    g['+'] = (360, [L((0, MID), (360, MID)), L((180, MID - 180), (180, MID + 180))])
    g['='] = (360, [L((0, MID - 95), (360, MID - 95)), L((0, MID + 95), (360, MID + 95))])
    g['<'] = (320, [L((320, MID + 230), (0, MID), (320, MID - 230))])
    g['>'] = (320, [L((0, MID + 230), (320, MID), (0, MID - 230))])
    g['%'] = (520, [L((0, 0), (520, CAP)), chain(arc(100, CAP - 110, 100, 0, 360, 48)), chain(arc(420, 110, 100, 0, 360, 48))])
    g['('] = (172, [chain(arc(520, MID, 520, 132, 228))])     # spans -50 .. 750 like the brackets
    g[')'] = (172, [chain(arc(-348, MID, 520, -48, 48))])
    g['['] = (160, [L((160, CAP + 60), (0, CAP + 60), (0, -60), (160, -60))])
    g[']'] = (160, [L((0, CAP + 60), (160, CAP + 60), (160, -60), (0, -60))])
    g["'"] = (0, [L((0, CAP), (0, CAP - 200))])
    g['"'] = (140, [L((0, CAP), (0, CAP - 200)), L((140, CAP), (140, CAP - 200))])
    g['!'] = (0, [L((0, CAP), (0, 210)), [(0, 0), (0.1, 0)]])
    g['?'] = (340, [chain(arc(R2, CAP - R2, R2, 160, 90), arc(340 - R2, CAP - R2, R2, 90, 0), arc(340 - R2, 470 - R2 + R2, R2, 0, -90), L((170, 360), (170, 210))), [(170, 0), (170.1, 0)]])
    g['*'] = (300, [L((150, CAP), (150, CAP - 300)), L((20, CAP - 75), (280, CAP - 225)), L((20, CAP - 225), (280, CAP - 75))])
    g['#'] = (440, [L((120, -20), (180, CAP + 20)), L((260, -20), (320, CAP + 20)), L((40, 470), (430, 470)), L((10, 230), (400, 230))])
    g['&'] = (430, [chain(L((430, 0), (90, 470))) + chain(arc(200, CAP - 110, 110, 220, -40)) , L((300, 560 - 200), (0, 120)) ])
    g['°'] = (220, [chain(arc(110, CAP - 110, 110, 0, 360, 48))])
    g['@'] = (560, [chain(arc(280, MID, 280, 0, 340, 72)), chain(arc(280, MID, 120, 0, 360, 48)), L((400, MID - 120), (400, MID + 120))])
    return g

def outline(paths, sw):
    shapes = []
    for p in paths:
        if len(p) == 1 or (len(p) == 2 and abs(p[0][0] - p[1][0]) < 1 and abs(p[0][1] - p[1][1]) < 1):
            shapes.append(Point(p[0]).buffer(sw / 2 * 1.25, resolution=12))   # dots are slightly larger: the cutter dwells
        else:
            shapes.append(LineString(p).buffer(sw / 2, cap_style='round', join_style='round', resolution=12))
    u = unary_union(shapes).simplify(0.6)
    polys = list(u.geoms) if isinstance(u, MultiPolygon) else [u]
    return [orient(pl, sign=-1.0) for pl in polys]   # TrueType: outer contours clockwise

def draw(pen, polys, dx):
    for pl in polys:
        for ring in [pl.exterior] + list(pl.interiors):
            pts = list(ring.coords)[:-1]
            pen.moveTo((round(pts[0][0] + dx), round(pts[0][1])))
            for q in pts[1:]: pen.lineTo((round(q[0] + dx), round(q[1])))
            pen.closePath()

def build(outdir, style, sw, tracking):
    gl = glyphs()
    names = {c: ('space' if c == ' ' else 'uni%04X' % ord(c)) for c in gl}
    order = ['.notdef', 'space'] + [names[c] for c in gl]
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order)
    cmap = {32: 'space'}
    for c in gl:
        cmap[ord(c)] = names[c]
        if c.isalpha(): cmap[ord(c.lower())] = names[c]     # lower case maps to the capitals (panel lettering is all caps)
    fb.setupCharacterMap(cmap)
    glyf, metrics = {}, {}
    side = sw / 2 + tracking
    pen = TTGlyphPen(None); pen.moveTo((60, 0)); pen.lineTo((60, CAP)); pen.lineTo((340, CAP)); pen.lineTo((340, 0)); pen.closePath()
    glyf['.notdef'] = pen.glyph(); metrics['.notdef'] = (400, 60)
    pen = TTGlyphPen(None); glyf['space'] = pen.glyph(); metrics['space'] = (int(250 + tracking), 0)
    for c, (adv, paths) in gl.items():
        polys = outline(paths, sw)
        pen = TTGlyphPen(None); draw(pen, polys, side)
        glyf[names[c]] = pen.glyph()
        minx = min(pl.bounds[0] for pl in polys) + side
        metrics[names[c]] = (int(round(adv + 2 * side)), int(round(minx)))
    fb.setupGlyf(glyf)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=900, descent=-220)
    fam = 'X Pantograph'
    fb.setupNameTable({'familyName': fam, 'styleName': style, 'uniqueFontIdentifier': f'R4N:{fam}-{style}:0.3.1',
                       'fullName': f'{fam} {style}', 'psName': f'XPantograph-{style}', 'version': 'Version 0.301',
                       'manufacturer': 'R4N', 'copyright': 'Copyright (c) R4N. Original design for X.'})
    fb.setupOS2(sTypoAscender=900, sTypoDescender=-220, usWinAscent=1000, usWinDescent=240, usWeightClass=700 if style == 'Bold' else 400,
                sCapHeight=CAP, sxHeight=CAP, fsSelection=0x20 if style == 'Bold' else 0x40)
    fb.setupPost()
    if style == 'Bold': fb.updateHead(macStyle=1)
    path = os.path.join(outdir, f'XPantograph-{style}.ttf')
    fb.save(path)
    return path

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    reg = build(out, 'Regular', 62, 34)
    bold = build(out, 'Bold', 112, 40)
    from PIL import Image, ImageDraw, ImageFont
    img = Image.new('RGB', (1600, 900), (230, 230, 228)); d = ImageDraw.Draw(img)
    y = 30
    for path, size, txt in [(bold, 120, 'X  V-FLUX  VANTA'), (bold, 64, 'ABCDEFGHIJKLM'), (bold, 64, 'NOPQRSTUVWXYZ'), (reg, 64, 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'),
                            (reg, 64, '0123456789 -+=/%°()[]#*!?:.,'), (reg, 34, 'SUSTAIN  DAMPING  PLUCK POS  PICKUP  DRIVE  RELEASE  A4 440.0 HZ  R4N')]:
        f = ImageFont.truetype(path, size); d.text((40, y), txt, font=f, fill=(58, 58, 58)); y += int(size * 1.35)
    img.save(os.path.join(out, 'specimen.png'))
    print('wrote', reg, bold)
