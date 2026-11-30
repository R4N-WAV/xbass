"""
Concept C2 - FIELD / DARK  (approved direction, revision 2)

History
- rev1: user picked C, replaced the faders with A's knobs, and asked for a
  dark palette taken from the ink membrane.
- rev2 (user feedback on rev1): "approved, but way TOO 3D - feels like a
  studio scene. It's a plugin: valuable information must not sit in random
  places looking like the rest of the text. Presets: titles only. Title: just X."

rev2 rules
- Interface surfaces are nearly flat (thin cards, small bevels, short soft
  shadows, no glossy coat). One even "plugin" light; no raking key, no
  vignette, no warm/cool scene lighting.
- Depth is spent only where it means something: the knobs (things you grab)
  and the ink membrane (the sound).
- Information hierarchy: preset, note/Hz and voice/quality live in one
  readout strip; every value sits in a value box; scope, spectrum and the
  macro mapping each have a titled panel. No floating callouts.
- Preset rows show the name only (favourite star only where set). Brand is just "X".

Run:  python concept_c2_field_dark.py [--preview]
"""
import os, sys, json, math
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "lib"))
import bpy, bmesh
import xui
from xui import coll, mat, rbox, disc, ring, rr_loop, circle_loop, slab, area_light, aim, P, ch_loop, cbox
import demo_content as dc

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "C2_field_dark")
PREVIEW = "--preview" in sys.argv
os.makedirs(OUT, exist_ok=True)

T = dict(body="#0C0F1E", card="#121730", panel="#0E1226", well="#080A15", line="#232A4A",
         text="#E7E9F6", muted="#959BB8", faint="#6B7395", ultra="#3F51FF", peri="#A3AEFF",
         ultra_deep="#1D2690", ink="#070A1C")

sc = xui.reset(samples=16 if PREVIEW else 128)
if PREVIEW:
    sc.render.resolution_percentage = 40

C_CH = coll("Chassis"); C_BR = coll("PresetBrowser"); C_HE = coll("Hero"); C_CT = coll("Controls")

# matte surfaces, no clear-coat: reads as interface, not as a product shot
M_body = mat("Forged_Body", "#0A0C17", rough=0.62, metal=0.85, bump=dict(kind="noise", scale=420, strength=0.22, detail=6))
M_card = mat("Anodised_Plate", "#151A36", rough=0.4, metal=0.8, bump=dict(kind="noise", scale=90, strength=0.07, stretch=(1, 30, 1), detail=4))
M_panel = mat("Blasted_Panel", T["panel"], rough=0.7, metal=0.5, bump=dict(kind="noise", scale=800, strength=0.1, detail=2))
M_well = mat("InkMatte_Well", T["well"], rough=0.85)
M_chip = mat("Ultra_Chip", T["ultra"], rough=0.6, emit=T["ultra"], emit_strength=0.5)
M_sel = mat("Ultra_Selected", T["ultra_deep"], rough=0.6, emit=T["ultra"], emit_strength=0.8)
M_membrane = mat("Ink_Membrane", T["ink"], rough=0.06, coat=1.0, coat_rough=0.01, thin_film=380)
M_glow = mat("Rim_Glow", "#000000", emit="#4A56FF", emit_strength=5)
M_lip = mat("Machined_Lip", "#2A3158", rough=0.28, metal=1.0, bump=dict(kind="concentric", scale=2600, strength=0.12))
M_skirt = mat("Knob_Skirt", "#12152A", rough=0.38, metal=0.9, bump=dict(kind="radial", ridges=40, strength=0.9))
M_cap = mat("Knob_Cap", "#1E2440", rough=0.38, metal=0.6, bump=dict(kind="concentric", scale=900, strength=0.06))
M_pointer = mat("Knob_Pointer", "#101540", rough=0.3, emit=T["peri"], emit_strength=6)

# ------------------------------------------------------------------ layout
BR = (16, 16, 292, 968)
RC = (1212, 16, 372, 968)
CX0, CX1 = 324, 1196                     # centre column
HDR = (CX0, 16, CX1 - CX0, 64)           # readout strip
POOL_C, POOL_R = ((CX0 + CX1) // 2, 440), 300
WAVE = (CX0, 790, 428, 108)
SPEC = (CX0 + 444, 790, 428, 108)
SEC_Y = 914
KN_X, KN_Y, KN_R = 1294, [132, 300, 468], 52
OUT_C = (1272, 640)
MAP = (RC[0] + 16, 724, RC[2] - 32, 244)

Z0, ZC = 0.30, 0.56          # body top, raised card top (rev1 depth restored in rev3)

slab("Body", rr_loop(0, 0, 1600, 1000, 0), 0.0, Z0, M_body, C_CH,
     holes=[circle_loop(*POOL_C, POOL_R + 12, 160)], bevel=0.05)
rbox("Body_Underfloor", -10, -10, 1620, 1020, 0, -1.2, -1.0, M_well, C_CH, bevel=0)
ring("Pool_Lip", *POOL_C, POOL_R + 30, POOL_R + 4, Z0 - 0.02, Z0 + 0.16, M_lip, C_HE, bevel=0.012, seg=200)
ring("Pool_RimGlow", *POOL_C, POOL_R + 6, POOL_R + 1, 0.10, 0.16, M_glow, C_HE, bevel=0.005, seg=200)

# thin flat cards
wells = [circle_loop(KN_X, y, KN_R + 16) for y in KN_Y] + [circle_loop(*OUT_C, 32)]
slab("Card_Controls", ch_loop(*RC, 34), Z0, ZC, M_card, C_CT, holes=wells, bevel=0.014, bevel_res=2)
for k, y in enumerate(KN_Y):
    disc(f"KnobWell_{k}", KN_X, y, KN_R + 16, Z0 - 0.08, Z0 + 0.02, M_well, C_CT, bevel=0.005)
disc("KnobWell_Output", *OUT_C, 32, Z0 - 0.08, Z0 + 0.02, M_well, C_CT, bevel=0.005)
cbox("Panel_Mapping", *MAP, 10, ZC - 0.06, ZC + 0.005, M_panel, C_CT, bevel=0.006)

bx, by, bw, bh = BR
slab("Card_Browser", ch_loop(*BR, 34), Z0, ZC, M_card, C_BR, bevel=0.014, bevel_res=2)
cbox("Browser_Search", bx + 14, 120, bw - 28, 34, 8, ZC - 0.06, ZC + 0.005, M_well, C_BR, bevel=0.004)
chips = []
cx, cy = bx + 14, 166
for c in dc.CATEGORIES:
    w = 16 + 7.2 * len(c)
    if cx + w > bx + bw - 14:
        cx = bx + 14; cy += 30
    chips.append((c, cx, cy, w))
    if c == dc.ACTIVE_CATEGORY:
        cbox(f"Chip_{c}", cx, cy, w, 24, 6, ZC, ZC + 0.012, M_chip, C_BR, bevel=0.003)
    cx += w + 6
ROW0, ROWH = 236, 34
sel_y = ROW0 + dc.SELECTED * ROWH
cbox("Browser_Selected", bx + 8, sel_y + 1, bw - 16, ROWH - 2, 8, ZC, ZC + 0.012, M_sel, C_BR, bevel=0.003)

cbox("Readout_Strip", *HDR, 20, Z0, ZC, M_card, C_CT, bevel=0.014)
for r in (WAVE, SPEC):
    cbox(f"Panel_{r[0]}", *r, 22, Z0, ZC, M_card, C_HE, bevel=0.014)
sec_w = (CX1 - CX0 - 4 * 8) / 5
for i, s_ in enumerate(dc.SECTIONS):
    x = CX0 + i * (sec_w + 8)
    cbox(f"Section_{s_}", x, SEC_Y, sec_w, 44, 12, Z0, Z0 + 0.14, M_sel if i == 0 else M_card, C_CT, bevel=0.01)


# ------------------------------------------------------------ membrane
def bessel(n, x, steps=40):
    s_ = 0.0
    for k in range(steps):
        t = math.pi * (k + 0.5) / steps
        s_ += math.cos(n * t - x * math.sin(t))
    return s_ / steps


R = POOL_R + 6
N = 150 if PREVIEW else 240
bm = bmesh.new()
cxw, cyw = P(*POOL_C)
Rw = R * xui.S
vmap = {}
for i in range(N + 1):
    for j in range(N + 1):
        x = -Rw + 2 * Rw * i / N
        y = -Rw + 2 * Rw * j / N
        r = math.hypot(x, y)
        if r > Rw * 1.02:
            continue
        u = min(1.0, r / Rw)
        th = math.atan2(y, x)
        z = 0.62 * bessel(0, 2.405 * u)
        z += 0.20 * bessel(0, 5.520 * u)
        z += 0.13 * bessel(3, 9.761 * u) * math.cos(3 * th + 0.4)
        z += 0.08 * bessel(5, 12.0 * u) * math.cos(5 * th - 0.2)
        z += 0.05 * bessel(7, 15.0 * u) * math.cos(7 * th + 1.1)
        z += 0.006 * math.sin(48 * u) * math.exp(-2.5 * u)
        z *= (1 - u ** 8)
        vmap[(i, j)] = bm.verts.new((x, y, z))
for i in range(N):
    for j in range(N):
        q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
        if all(k in vmap for k in q):
            bm.faces.new([vmap[k] for k in q])
me = bpy.data.meshes.new("Hero_Membrane")
bm.to_mesh(me); bm.free()
for p in me.polygons:
    p.use_smooth = True
memb = bpy.data.objects.new("Hero_Membrane", me)
memb.location = (cxw, cyw, -0.30)
memb.data.materials.append(M_membrane)
C_HE.objects.link(memb)


# ------------------------------------------------------------ knobs (from A)
def knob(name, cx, cy, r, value):
    disc(f"{name}_Skirt", cx, cy, r, Z0, 0.95, M_skirt, C_CT, bevel=0.012)
    disc(f"{name}_Cap", cx, cy, r * 0.80, 0.95, 1.02, M_cap, C_CT, bevel=0.01)
    ang = math.radians(135 + 270 * value)
    px, py = cx + math.cos(ang) * r * 0.64, cy + math.sin(ang) * r * 0.64
    disc(f"{name}_Pointer", px, py, max(3.0, r * 0.065), 1.02, 1.05, M_pointer, C_CT, bevel=0.004)


for (lab, v, _), y in zip(dc.MACROS, KN_Y):
    knob(f"Macro_{lab}", KN_X, y, KN_R, v)
knob("Global_Output", *OUT_C, 24, dc.OUTPUT[0])


# ------------------------------------------------------- heavy hardware
M_bolt = mat("Bolt_Steel", "#3A4060", rough=0.3, metal=1.0, bump=dict(kind="concentric", scale=5000, strength=0.05))
M_groove = mat("X_Groove_Floor", "#04050B", rough=0.9)
M_groove_glow = mat("X_Groove_Glow", "#000000", emit="#3F51FF", emit_strength=4)


def bolt(name, cx, cy, r, z, c=C_CH):
    hexa = [(cx + r * math.cos(math.radians(30 + 60 * k)), cy + r * math.sin(math.radians(30 + 60 * k))) for k in range(6)]
    slab(name, hexa, z, z + 0.07, M_bolt, c, bevel=0.006, bevel_res=1)
    disc(name + "_Socket", cx, cy, r * 0.45, z + 0.07, z + 0.075, M_groove, c, bevel=0)


for name, (x, y, w, h) in (("Browser", BR), ("Controls", RC)):
    for k, (px, py) in enumerate(((x + 30, y + 30), (x + w - 30, y + 30), (x + 30, y + h - 30), (x + w - 30, y + h - 30))):
        bolt(f"Bolt_{name}_{k}", px, py, 6, ZC)
for k in range(4):  # cardinal bolts on the pool lip
    a = math.radians(90 * k)
    bolt(f"Bolt_Lip_{k}", POOL_C[0] + math.cos(a) * (POOL_R + 17), POOL_C[1] + math.sin(a) * (POOL_R + 17), 6, Z0 + 0.16)

# THE X carved through the chassis: four grooves on the diagonals, running
# from the corners of the centre bay into the pool lip
for k in range(4):
    a = math.radians(45 + 90 * k)
    dx, dy = math.cos(a), math.sin(a)
    r0 = POOL_R + 30
    r1 = min((POOL_C[1] - (HDR[1] + HDR[3] + 14)) / abs(dy), (WAVE[1] - 14 - POOL_C[1]) / abs(dy),
             (POOL_C[0] - CX0 - 10) / abs(dx))
    p0 = (POOL_C[0] + dx * r0, POOL_C[1] + dy * r0); p1 = (POOL_C[0] + dx * r1, POOL_C[1] + dy * r1)
    nx, ny = -dy * 5, dx * 5
    quad = [(p0[0] + nx, p0[1] + ny), (p1[0] + nx, p1[1] + ny), (p1[0] - nx, p1[1] - ny), (p0[0] - nx, p0[1] - ny)]
    slab(f"Brand_XGroove_{k}", quad, Z0 - 0.002, Z0 + 0.004, M_groove, coll("Brand"), bevel=0)
    xui.tube(f"Brand_XGroove_{k}_Glow", [(*p0, 0), (*p1, 0)], Z0 + 0.006, 0.016, M_groove_glow, coll("Brand"), res=2)

# ------------------------------------------------------------- lighting
# rev3: even, frontal-overhead light. No raking key, no falloff/vignette,
# no warm/cool scene split. A faint top strip only to catch bevel edges.
key = area_light("Plugin_Overhead", (800, 500), 16, 22, 2600, "#F2F4FF", size_y=16)
edge = area_light("Plugin_EdgeStrip", (800, -500), 7, 26, 900, "#DCE2FF", size_y=1.5)
aim(edge, (800, 400))
STRIPE, M_STRIPE = xui.stripe_light("Glossy_StripeDome", POOL_C, 9.0, 26, 2.5, 1.0, "#E4E8FF", sharp=9.0)
xui.world_color(xui.hex2lin("#1C2140"), 0.25)

# ------------------------------------------------------------- brand mark
# A real extruded X in the brand glaze: iridescent ink (same thin film as the
# membrane) with an ultramarine under-glow, so the logo and the sound share
# one material.
M_logo = mat("Brand_X_Iridescent", "#B4BEFF", rough=0.22, metal=1.0, thin_film=420,
             emit="#6F7DFF", emit_strength=0.35)
M_logo_glow = mat("Brand_X_Glow", "#000000", emit="#3F51FF", emit_strength=3)


def brand_x(name, cx, cy, cap_px, z, depth, glow=True):
    cu = bpy.data.curves.new(name, "FONT")
    cu.body = "X"
    cu.font = bpy.data.fonts.load("/usr/share/fonts/opentype/inter/InterDisplay-Black.otf", check_existing=True)
    cu.size = cap_px / 0.727 * xui.S        # Inter cap height = 0.727 em
    cu.align_x = "CENTER"; cu.align_y = "CENTER"
    cu.extrude = depth; cu.bevel_depth = depth * 0.35; cu.bevel_resolution = 0
    ob = bpy.data.objects.new(name, cu)
    wx, wy = P(cx, cy)
    ob.location = (wx, wy, z)
    ob.data.materials.append(M_logo)
    coll("Brand").objects.link(ob)
    if glow:  # emissive copy slightly larger and below: soft halo on the card
        cg = cu.copy(); cg.extrude = 0.004; cg.bevel_depth = 0.0; cg.offset = 0.0
        og = bpy.data.objects.new(name + "_Glow", cg)
        og.location = (wx, wy, z - depth - 0.03); og.scale = (1.22, 1.22, 1)
        cg.materials.clear(); cg.materials.append(M_logo_glow)
        coll("Brand").objects.link(og)
    return ob


brand_x("Brand_X", bx + 76, 62, 92, ZC + 0.16, 0.12)
# brand echo: the X axes cut into the pool lip as four lit diagonal notches
for k in range(4):
    a = math.radians(45 + 90 * k)
    r0, r1 = POOL_R + 6, POOL_R + 22
    pts = [(POOL_C[0] + math.cos(a) * rr, POOL_C[1] + math.sin(a) * rr, 0) for rr in (r0, r1)]
    xui.tube(f"Brand_LipNotch_{k}", pts, Z0 + 0.11, 0.022, M_logo_glow, coll("Brand"), res=3)

# --------------------------------------------------------- native overlay
def layout():
    texts, regions, arcs, widgets = [], [], [], []

    def tx(t, x, y, size, font="inter-medium", color=T["text"], anchor="la", track=0, alpha=1.0, **kw):
        d = dict(t=t, x=x, y=y, size=size, font=font, color=color, anchor=anchor, track=track, alpha=alpha)
        d.update(kw); texts.append(d)

    def label(t, x, y, anchor="la"):  # section label: one consistent style everywhere
        tx(t, x, y, 10, "inter-bold", T["faint"], anchor, track=2.2)

    def valuebox(x, y, w, h, text, size=13, color=T["peri"]):
        widgets.append(dict(type="rect", r=[x, y, w, h], radius=2, color=T["well"], outline=T["line"]))
        tx(text, x + w / 2, y + h / 2, size + 2, "mono-medium", color, "mm")

    # brand: the X is a rendered 3D mark (Blender), not overlay text
    regions.append(dict(r=[bx + 14, 14, 112, 96], kind="interactive", label="X mark (about / settings)"))
    # browser
    widgets.append(dict(type="icon", kind="search", x=bx + 34, y=137, size=12, color=T["muted"]))
    tx("Search", bx + 50, 137, 12.5, "inter", T["muted"], "lm")
    regions.append(dict(r=[bx + 14, 120, bw - 28, 34], kind="interactive", label="Search"))
    for c, x, y, w in chips:
        on = c == dc.ACTIVE_CATEGORY
        tx(c, x + w / 2, y + 12, 10, "inter-semibold", "#FFFFFF" if on else T["muted"], "mm", track=0.8)
    regions.append(dict(r=[bx + 14, 166, bw - 28, 54], kind="interactive", label="Category filter"))
    for i, (name, cat, desc, fav) in enumerate(dc.PRESETS[:22]):
        y = ROW0 + i * ROWH
        if y + ROWH > 918:
            break
        sel = i == dc.SELECTED
        if sel:
            widgets.append(dict(type="rect", r=[bx + 8, y + 1, 4, ROWH - 2], radius=0, color="#FFFFFF"))
        tx(name, bx + 24, y + 17, 13.5, "inter-semibold" if sel else "inter-medium",
           "#FFFFFF" if sel else T["text"], "lm")
        if fav:
            widgets.append(dict(type="icon", kind="star_full", x=bx + bw - 26, y=y + 17, size=9,
                                color="#FFFFFF" if sel else T["faint"]))
        last = y + ROWH
    regions.append(dict(r=[bx + 8, ROW0, bw - 16, last - ROW0], kind="interactive", label="Preset list"))
    widgets.append(dict(type="line", pts=[(bx + 14, 928), (bx + bw - 14, 928)], color=T["line"]))
    for kind, x in (("chev_l", bx + 32), ("chev_r", bx + 66)):
        widgets.append(dict(type="rect", r=[x - 14, 940, 28, 28], radius=2, outline=T["faint"]))
        widgets.append(dict(type="icon", kind=kind, x=x, y=954, size=9, color=T["text"]))
    tx("4 / 48", bx + 96, 954, 11, "mono", T["muted"], "lm")
    widgets.append(dict(type="rect", r=[bx + bw - 44, 940, 28, 28], radius=2, outline=T["faint"]))
    widgets.append(dict(type="icon", kind="plus", x=bx + bw - 30, y=954, size=10, color=T["text"]))
    regions.append(dict(r=[bx + 16, 938, 66, 32], kind="interactive", label="Prev / next"))
    regions.append(dict(r=[bx + bw - 46, 938, 32, 32], kind="interactive", label="Save"))

    # readout strip: the facts you glance at, in one place
    hx, hy, hw, hh = HDR
    mid = hy + hh / 2
    label("PRESET", hx + 18, hy + 14)
    tx("Drop Point", hx + 18, hy + 42, 18, "inter-semibold", T["text"], "lm")
    widgets.append(dict(type="rect", r=[hx + 134, hy + 32, 40, 20], radius=2, color=T["ultra_deep"]))
    tx("808", hx + 154, hy + 42, 10, "inter-bold", "#FFFFFF", "mm", track=0.8)
    widgets.append(dict(type="line", pts=[(hx + 330, hy + 14), (hx + 330, hy + hh - 14)], color=T["line"]))
    label("NOTE", hx + 350, hy + 14)
    tx(dc.NOTE[0], hx + 350, hy + 42, 18, "mono-medium", T["text"], "lm")
    tx(dc.NOTE[1], hx + 386, hy + 42, 18, "mono-medium", T["peri"], "lm")
    widgets.append(dict(type="line", pts=[(hx + 520, hy + 14), (hx + 520, hy + hh - 14)], color=T["line"]))
    label("VOICE", hx + 540, hy + 14)
    label("QUALITY", hx + 700, hy + 14)
    for x, opts, on in ((hx + 540, ("MONO", "POLY"), 0), (hx + 700, ("1×", "2×", "4×"), 1)):
        for k, o in enumerate(opts):
            w = 52 if len(opts) == 2 else 36
            ox = x + k * (w + 4)
            widgets.append(dict(type="rect", r=[ox, hy + 30, w, 22], radius=2,
                                color=T["ultra"] if k == on else None, outline=None if k == on else T["line"]))
            tx(o, ox + w / 2, hy + 41, 10, "inter-bold", "#FFFFFF" if k == on else T["muted"], "mm", track=0.6)
    regions.append(dict(r=[hx + 8, hy + 8, 312, hh - 16], kind="interactive", label="Preset (click to browse)"))
    regions.append(dict(r=[hx + 536, hy + 26, 300, 30], kind="interactive", label="Voice / quality"))
    regions.append(dict(r=[hx + 340, hy + 8, 170, hh - 16], kind="live", label="Note / Hz"))

    regions.append(dict(c=[*POOL_C, POOL_R + 18], kind="live", label="Hero: resonant membrane"))
    # scope + spectrum panels
    for (x, y, w, h), name in ((WAVE, "WAVE"), (SPEC, "SPECTRUM")):
        label(name, x + 16, y + 12)
        regions.append(dict(r=[x, y, w, h], kind="live", label=name.title()))
    widgets.append(dict(type="scope", r=[WAVE[0] + 16, WAVE[1] + 34, WAVE[2] - 32, 60], color=T["peri"], width=1.4,
                        alpha=0.95, cycles=2.0, harm=[1, 0.35, 0.12, 0.05], glow=True))
    widgets.append(dict(type="spectrum", r=[SPEC[0] + 16, SPEC[1] + 34, SPEC[2] - 32, 56], color=T["text"],
                        sub_color=T["ultra"], alpha=0.85))
    tx("SUB", SPEC[0] + SPEC[2] - 16, SPEC[1] + 12, 9.5, "inter-semibold", T["peri"], "ra", track=1.6)
    for i, s_ in enumerate(dc.SECTIONS):
        x = CX0 + i * (sec_w + 8)
        tx(s_.upper(), x + sec_w / 2, SEC_Y + 22, 10.5, "inter-bold", "#FFFFFF" if i == 0 else T["muted"], "mm", track=1.6)
    regions.append(dict(r=[CX0, SEC_Y, CX1 - CX0, 44], kind="interactive", label="Detail sections"))

    # controls card
    label("MACROS", RC[0] + 18, 34)
    for (lab, v, val), y in zip(dc.MACROS, KN_Y):
        arcs.append(dict(cx=KN_X, cy=y, r=KN_R + 11, width=3.0, value=v, color=T["ultra"], track=T["line"], glow=True))
        tx(lab, 1376, y - 14, 16, "inter-display-black", T["text"], track=1.6)
        valuebox(1376, y + 4, 86, 28, val, 14)
        regions.append(dict(c=[KN_X, y, KN_R + 14], kind="interactive", label=lab.title()))
    widgets.append(dict(type="line", pts=[(RC[0] + 16, 560), (RC[0] + RC[2] - 16, 560)], color=T["line"]))
    label("OUTPUT", RC[0] + 18, 578)
    arcs.append(dict(cx=OUT_C[0], cy=OUT_C[1], r=30, width=2.2, value=dc.OUTPUT[0], color=T["text"], track=T["line"]))
    valuebox(1316, 626, 86, 28, dc.OUTPUT[1], 13, T["text"])
    regions.append(dict(c=[*OUT_C, 34], kind="interactive", label="Output"))
    for k, lv in enumerate((0.64, 0.60)):
        widgets.append(dict(type="meter_h", r=[1420, 632 + k * 10, 140, 5], level=lv, color=T["ultra"], track=T["line"]))
    tx("L", 1414, 634, 8.5, "inter-bold", T["faint"], "rm"); tx("R", 1414, 644, 8.5, "inter-bold", T["faint"], "rm")
    regions.append(dict(r=[1404, 624, 160, 30], kind="live", label="Meters"))
    # macro mapping panel: titled, framed, values in a column
    mx, my, mw, mh = MAP
    label("WEIGHT  CONTROLS", mx + 16, my + 16)
    for k, (a, b) in enumerate((("Sub level", "−6 → +3 dB"), ("Body harmonics", "0 → 22 %"),
                                ("Amp decay", "0.8 → 1.6 s"))):
        yy = my + 52 + k * 40
        tx(a, mx + 16, yy, 12.5, "inter-medium", T["text"], "lm")
        tx(b, mx + mw - 16, yy, 12, "mono-medium", T["peri"], "rm")
        if k < 2:
            widgets.append(dict(type="line", pts=[(mx + 16, yy + 20), (mx + mw - 16, yy + 20)], color=T["line"]))
    widgets.append(dict(type="rect", r=[mx + 16, my + mh - 50, 116, 32], radius=2, outline=T["line"]))
    tx("RESET MACRO", mx + 74, my + mh - 34, 9.5, "inter-bold", T["peri"], "mm", track=1.2)
    regions.append(dict(r=list(MAP), kind="interactive", label="Macro mapping (visible, resettable)"))
    return dict(concept="C2", name="FIELD / DARK", texts=texts, regions=regions, arcs=arcs, widgets=widgets,
                modes=["final"], tagline="approved direction rev4: heavy / hard / forged; X carved through the chassis")


with open(os.path.join(OUT, "layout.json"), "w") as f:
    json.dump(layout(), f, indent=1)

xui.render(os.path.join(OUT, f"raw_final{'_preview' if PREVIEW else ''}.png"))
if not PREVIEW:
    xui.save_blend(os.path.join(OUT, "C2_field_dark.blend"))
print("done C2 rev4")
