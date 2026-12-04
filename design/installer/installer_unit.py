"""X Setup chassis, built as the same physical unit as the X plugin (design/concepts_031/x_unit.py):
same worn two-tone enamel, satin steel bezels, smoked-glass readout window, engraved X Pantograph legends,
the X badge and real bakelite push keys. Orthographic front view, 900 x 560 design px rendered at 2x.

Run:  python3 installer_unit.py up|down [samples]
Writes Resources/Installer/bg_up.jpg or bg_down.jpg (keys pressed). Everything that changes (steps, page text,
options, progress, key captions) is drawn natively by Source/Installer/SetupApp.cpp at the coordinates in L below.
"""
import os, sys, math
HERE = os.path.dirname(os.path.abspath(__file__))
UNIT = os.path.join(HERE, "..", "concepts_031", "x_unit.py")
STATE = sys.argv[1] if len(sys.argv) > 1 else "up"
SAMPLES = sys.argv[2] if len(sys.argv) > 2 else "128"
OUTDIR = os.path.join(HERE, "..", "..", "Resources", "Installer")
TMP = os.path.join(HERE, "_render"); os.makedirs(TMP, exist_ok=True)
PNG = os.path.join(TMP, f"bg_{STATE}.png")

# --- the shared unit library: everything in x_unit.py before the plugin faceplate is built (scene, materials, helpers)
src = open(UNIT).read()
head = src[: src.index("# ------------------------------------------------------------------------------------------------ case + panel")]
assert head.count("W, H, S = 1600, 1000, 0.01") == 1
head = head.replace("W, H, S = 1600, 1000, 0.01", "W, H, S = 900, 560, 0.01")
sys.argv = ["x_unit", "P", PNG, SAMPLES]
os.environ["XUNIT_VIEW"] = "ortho"; os.environ["XUNIT_PCT"] = "200"
g = {"__file__": UNIT, "__name__": "x_unit_lib"}
exec(compile(head, UNIT, "exec"), g)
for k in ("bpy", "bmesh", "Vector", "M", "P", "S", "W", "H", "Z", "rbox", "slab", "disc", "ring", "rr_loop", "circ_loop", "text", "screw",
          "pushkey", "window", "principled", "hex2lin", "link", "FONT_B", "FONT_R", "WEAR_PNG", "sc", "random"):
    globals()[k] = g[k]

# --- layout (installer px); SetupApp.cpp draws its native layer at exactly these rectangles
L = dict(
    plate=(44, 40, 228, 84),               # badge + word mark
    steps=(44, 156, 228, 270),             # smoked glass: setup sequence (native amber text)
    lamp=(58, 500),                        # READY pilot lamp
    card=(300, 40, 556, 416),              # steel holder with the printed card (native page text)
    keys=[(300, 488, 136, 46), (560, 488, 136, 46), (716, 488, 136, 46)],   # CANCEL, BACK, NEXT
)
KEY_MATS = ("red", "creamkey", "green")

# --- handling wear for this face: grime where the keys are pressed, a few scratches and nicks
from PIL import Image, ImageDraw, ImageFilter
rnd = random.Random(7)
R_ = Image.new("L", (W, H), 0); G_ = Image.new("L", (W, H), 0); B_ = Image.new("L", (W, H), 0)
dr, dg, db = ImageDraw.Draw(R_), ImageDraw.Draw(G_), ImageDraw.Draw(B_)
for (x, y, w, h) in L["keys"]:
    for k in range(90):
        px, py = rnd.uniform(x - 6, x + w + 6), rnd.uniform(y + h * 0.4, y + h + 10); s = rnd.uniform(3, 8)
        dr.ellipse((px - s, py - s, px + s, py + s), fill=int(150 * rnd.uniform(0.3, 1.0)))
for k in range(300):
    px = rnd.gauss(560, 200); py = rnd.uniform(538, 552); s = rnd.uniform(5, 14)
    dr.ellipse((px - s, py - s * 0.5, px + s, py + s * 0.5), fill=rnd.randint(30, 90))
for k in range(60):
    x0, y0 = rnd.uniform(20, W - 20), rnd.uniform(20, H - 20); a = rnd.gauss(0.35, 0.7)
    ln = rnd.expovariate(1 / 18) if k > 4 else rnd.uniform(90, 200)
    db.line((x0, y0, x0 + ln * math.cos(a), y0 + ln * math.sin(a)), fill=rnd.randint(90, 210), width=1)
for k in range(10):
    x0, y0, s = rnd.uniform(30, W - 30), rnd.uniform(30, H - 30), rnd.uniform(1.5, 2.8)
    db.ellipse((x0 - s, y0 - s, x0 + s, y0 + s), fill=rnd.randint(120, 200))
for (sx, sy) in ((40, 40), (W - 40, 40), (40, H - 40), (W - 40, H - 40)):
    for k in range(8):
        a = rnd.uniform(0, 2 * math.pi); d = rnd.uniform(9, 16); s = rnd.uniform(1.2, 3)
        dg.ellipse((sx + d * math.cos(a) - s, sy + d * math.sin(a) - s, sx + d * math.cos(a) + s, sy + d * math.sin(a) + s), fill=255)
Image.merge("RGB", (R_.filter(ImageFilter.GaussianBlur(6)), G_.filter(ImageFilter.GaussianBlur(1.4)), B_.filter(ImageFilter.GaussianBlur(0.6)))).save(WEAR_PNG)
for im in bpy.data.images: im.reload()

# --- case and two-tone faceplate
rbox("case", 2, 2, W - 4, H - 4, 12, 0, Z - 0.02, M["case"], bevel=0.05)
rbox("panel", 18, 18, W - 36, H - 36, 8, Z - 0.1, Z, M["panel"], bevel=0.02)
slab("band", rr_loop(18, 462, W - 36, H - 18 - 462, 8), Z - 0.1, Z + 0.0003, M["band"], bevel=0.004)
for (sx, sy) in ((30, 30), (W - 30, 30), (30, H - 30), (W - 30, H - 30)): screw(sx, sy, 6.0, Z)
for dx in (-2, 2):   # engraved double rule between the columns
    slab(f"rule_{dx}", [(286 + dx, 40), (287.2 + dx, 40), (287.2 + dx, 456), (286 + dx, 456)], Z, Z + 0.0012, M["legend"], bevel=0, res=1)

# --- badge plate (same badge as the plugin: one solid shape, R4N in the rim)
lx, ly, lw, lh = L["plate"]
rbox("plate", lx, ly, lw, lh, 6, Z, Z + 0.05, M["chrome"], bevel=0.02)
rbox("plate_in", lx + 6, ly + 6, lw - 12, lh - 12, 4, Z + 0.03, Z + 0.06, M["panel"], bevel=0.01)
bcx, bcy, bR, bw = lx + 46, ly + lh / 2, 30.0, 5.5
from shapely.geometry import Point as _Pt, LineString as _Ls, box as _box
from shapely.ops import unary_union as _union
_a = (bR - bw) / math.sqrt(2)
_badge = _union([_Pt(bcx, bcy).buffer(bR, 64).difference(_Pt(bcx, bcy).buffer(bR - bw, 64)),
                 _Ls([(bcx - _a, bcy - _a), (bcx + _a, bcy + _a)]).buffer(4.6, cap_style="flat"),
                 _Ls([(bcx - _a, bcy + _a), (bcx + _a, bcy - _a)]).buffer(4.6, cap_style="flat")])
_badge = _badge.difference(_box(bcx - 13, bcy + bR - 8, bcx + 13, bcy + bR + 6))
for _k, _pl in enumerate(getattr(_badge, "geoms", [_badge])):
    slab(f"badge_{_k}", list(_pl.exterior.coords)[:-1], Z + 0.06, Z + 0.075, M["legend"],
         holes=tuple(list(r.coords)[:-1] for r in _pl.interiors), bevel=0.0)
text("R4N", bcx, bcy + bR - 1, 8, M["legend"], Z + 0.06, FONT_B, track=0.3, shadow=False)
_tx = (lx + 84 + lx + lw - 10) / 2
text("X SETUP", _tx, ly + 36, 19, M["legend"], Z + 0.06, FONT_B, track=0.5)
text("INSTALLER", _tx, ly + 58, 10, M["legend"], Z + 0.06, FONT_R, track=0.8)
for (sx, sy) in ((lx + 10, ly + 10), (lx + lw - 10, ly + 10), (lx + 10, ly + lh - 10), (lx + lw - 10, ly + lh - 10)): screw(sx, sy, 3, Z + 0.05)

# --- setup sequence window
x, y, w, h = L["steps"]
text("SETUP SEQUENCE", x - 2, y - 18, 11, M["legend"], Z, FONT_B, align="LEFT", track=0.4)
window("steps", x, y, w, h, Z, 6)

# --- pilot lamp + model legend (bottom left, on the band)
lcx, lcy = L["lamp"]
jewel = principled("ready_jewel", "#7a4a12", 0.1, emit="#f0a43a", emit_strength=1.2)
ring("lamp_bezel", lcx, lcy, 11, 6, Z, Z + 0.08, M["chrome"], bevel=0.02)
disc("lamp", lcx, lcy, 6.5, Z, Z + 0.12, jewel, bevel=0.04, seg=48)
text("READY", lcx + 22, lcy, 11, M["legend"], Z, FONT_B, align="LEFT", track=0.4)
text("MODEL X-1  /  R4N INSTRUMENTS", 48, lcy + 28, 9, M["legend"], Z, FONT_R, align="LEFT", track=0.3)

# --- printed card in a steel holder (page content is printed on it natively)
x, y, w, h = L["card"]
slab("card_holder", rr_loop(x, y, w, h, 7), Z, Z + 0.07, M["chrome"], holes=(rr_loop(x + 8, y + 8, w - 16, h - 16, 3)[::-1],), bevel=0.025)
card = principled("card_paper", "#ECE6D3", 0.75)
_n, _l = g["nodes"](card); _tc = _n.new("ShaderNodeTexCoord"); _nz = _n.new("ShaderNodeTexNoise"); _nz.inputs["Scale"].default_value = 260.0
_l.new(_tc.outputs["Object"], _nz.inputs["Vector"])
_bp = _n.new("ShaderNodeBump"); _bp.inputs["Strength"].default_value = 0.04; _l.new(_nz.outputs["Fac"], _bp.inputs["Height"])
_l.new(_bp.outputs[0], _n["Principled BSDF"].inputs["Normal"])      # paper tooth
rbox("card", x + 8, y + 8, w - 16, h - 16, 3, Z + 0.01, Z + 0.03, card, bevel=0.002)
for (sx, sy) in ((x + 14, y + 14), (x + w - 14, y + 14), (x + 14, y + h - 14), (x + w - 14, y + h - 14)): screw(sx, sy, 3.5, Z + 0.07)

# --- keys (pressed in the 'down' state); captions are printed natively on the caps
for (kx, ky, kw, kh), mk in zip(L["keys"], KEY_MATS):
    pushkey(kx, ky, kw, kh, M[mk], Z, None, lit=(STATE == "down"))

# --- lights (the plugin's orthographic studio set)
def area(name, loc_px, z, size, energy, color="#ffffff", target=None, shape="RECTANGLE", sy=None):
    d = bpy.data.lights.new(name, "AREA"); d.energy = energy; d.color = hex2lin(color); d.shape = shape
    d.size = size; d.size_y = sy if sy else size
    ob = bpy.data.objects.new(name, d); wx, wy = P(*loc_px); ob.location = (wx, wy, z); link(ob)
    tx, ty = P(*(target or (W / 2, H / 2)))
    ob.rotation_euler = (Vector((tx, ty, 0)) - ob.location).to_track_quat("-Z", "Y").to_euler()
    return ob
# one warm softbox high and to the left (as in the plugin's dark room), a faint cool fill so shadows keep detail
k = area("key", (-260, -420), 7.0, 5.0, 2600, "#ffeedd", sy=3.0)
area("fill", (1300, 400), 8, 6, 160, "#dfe8ff")
sc.world.node_tree.nodes["Background"].inputs[1].default_value = 0.25

sc.render.filepath = PNG
bpy.ops.render.render(write_still=True)
Image.open(PNG).convert("RGB").save(os.path.join(OUTDIR, f"bg_{STATE}.jpg"), quality=92)
print("wrote", os.path.join(OUTDIR, f"bg_{STATE}.jpg"))
