"""
Concept C - FIELD  (organic field / resonant matter)

Pale porcelain body, soft radii, and a pool of black ink set into it. The ink
surface is a resonating membrane: its broad central swell is the fundamental
(drum-head mode 0,1), the rings are the next radial modes, and the angular
lobes are upper harmonics. MOTION makes it breathe; it settles flat when the
note ends. Controls are three tall soft faders on their own card, with the
active macro's mapping written out underneath (no hidden macro behaviour).

Run:  python concept_c_field.py [--preview]
"""
import os, sys, json, math
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "lib"))
import bpy, bmesh
import xui
from xui import coll, mat, rbox, disc, ring, rr_loop, circle_loop, slab, tube, area_light, aim, P
import demo_content as dc

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "C_field")
PREVIEW = "--preview" in sys.argv
os.makedirs(OUT, exist_ok=True)

T = dict(porc="#E6E1D7", card="#F3F0EA", ink="#161822", mink="#646672", faint="#9B968D",
         ultra="#2E3BF0", ultra_soft="#C9CCF7", well="#D6D0C4")

sc = xui.reset(samples=16 if PREVIEW else 128)
if PREVIEW:
    sc.render.resolution_percentage = 40

C_CH = coll("Chassis"); C_BR = coll("PresetBrowser"); C_HE = coll("Hero"); C_CT = coll("Controls")

M_porc = mat("Porcelain_Body", T["porc"], rough=0.42, sss=0.15, sss_radius=(0.05, 0.04, 0.03), coat=0.3, coat_rough=0.25,
             bump=dict(kind="noise", scale=300, strength=0.015, detail=2))
M_card = mat("Porcelain_Card", T["card"], rough=0.38, sss=0.15, sss_radius=(0.05, 0.04, 0.03), coat=0.4, coat_rough=0.2)
M_well = mat("Porcelain_Well", T["well"], rough=0.6, sss=0.1)
M_ink = mat("Ink_Pill", T["ink"], rough=0.3, coat=0.8)
M_ultra = mat("Ultramarine_Pill", T["ultra"], rough=0.35, coat=0.6, emit=T["ultra"], emit_strength=0.25)
M_orb = mat("Porcelain_Orb", "#FAF8F4", rough=0.25, sss=0.2, coat=1.0, coat_rough=0.05)
M_membrane = mat("Ink_Membrane", "#070A1C", rough=0.06, coat=1.0, coat_rough=0.01, thin_film=380)
M_glow = mat("Rim_Glow", "#000000", emit="#4A56FF", emit_strength=4)
M_lip = mat("Porcelain_Lip", "#F6F3EE", rough=0.22, sss=0.2, coat=1.0, coat_rough=0.05)

# ------------------------------------------------------------------ layout
BR = (20, 20, 300, 960)
POOL_C, POOL_R = (790, 452), 318
RC = (1196, 20, 384, 960)  # right control card
FAD_X = [1278, 1388, 1498]
FAD_Y0, FAD_Y1 = 120, 548
SEC_Y = 918

# body with pool hole
slab("Body_Porcelain", rr_loop(0, 0, 1600, 1000, 0), 0.0, 0.30, M_porc, C_CH,
     holes=[circle_loop(*POOL_C, POOL_R + 14, 160)], bevel=0.05)
rbox("Body_Underfloor", -10, -10, 1620, 1020, 0, -0.6, -0.4, M_well, C_CH, bevel=0)
ring("Pool_Lip", *POOL_C, POOL_R + 24, POOL_R + 6, 0.28, 0.40, M_lip, C_HE, bevel=0.05, seg=200)
ring("Pool_RimGlow", *POOL_C, POOL_R + 8, POOL_R + 2, 0.10, 0.16, M_glow, C_HE, bevel=0.01, seg=200)

# cards
holes_r = [rr_loop(x - 13, FAD_Y0, 26, FAD_Y1 - FAD_Y0, 13) for x in FAD_X]
holes_r.append(rr_loop(1224, 690, 328, 18, 9))  # output slot
slab("Card_Controls", rr_loop(*RC, 30), 0.30, 0.56, M_card, C_CT, holes=holes_r, bevel=0.06)
for x in FAD_X:
    rbox(f"Fader_{x}_SlotFloor", x - 13, FAD_Y0, 26, FAD_Y1 - FAD_Y0, 13, 0.30, 0.40, M_well, C_CT, bevel=0.01)
rbox("Output_SlotFloor", 1224, 690, 328, 18, 9, 0.30, 0.40, M_well, C_CT, bevel=0.01)
bx, by, bw, bh = BR
slab("Card_Browser", rr_loop(*BR, 30), 0.30, 0.56, M_card, C_BR,
     holes=[rr_loop(bx + 16, 92, bw - 32, 38, 19)], bevel=0.06)
rbox("Browser_SearchWell", bx + 16, 92, bw - 32, 38, 19, 0.30, 0.46, M_well, C_BR, bevel=0.01)

chips = []
cx, cy = bx + 16, 146
for c in dc.CATEGORIES:
    w = 16 + 7.2 * len(c)
    if cx + w > bx + bw - 16:
        cx = bx + 16; cy += 32
    chips.append((c, cx, cy, w))
    if c == dc.ACTIVE_CATEGORY:
        rbox(f"Chip_{c}", cx, cy, w, 26, 13, 0.56, 0.60, M_ink, C_BR, bevel=0.012)
    cx += w + 6
ROW0, ROWH = 226, 34
sel_y = ROW0 + dc.SELECTED * ROWH
rbox("Browser_SelectedPill", bx + 10, sel_y + 1, bw - 20, ROWH - 2, 16, 0.56, 0.60, M_ultra, C_BR, bevel=0.012)

# ------------------------------------------------------------ membrane
def bessel(n, x, steps=40):
    s_ = 0.0
    for k in range(steps):
        t = math.pi * (k + 0.5) / steps
        s_ += math.cos(n * t - x * math.sin(t))
    return s_ / steps


R = POOL_R + 8
N = 150 if PREVIEW else 240
bm = bmesh.new()
cxw, cyw = P(*POOL_C)
Rw = R * xui.S
verts = {}
for i in range(N + 1):
    for j in range(N + 1):
        x = -Rw + 2 * Rw * i / N
        y = -Rw + 2 * Rw * j / N
        r = math.hypot(x, y)
        if r <= Rw * 1.02:
            verts[(i, j)] = (x, y, r)
J0_cache = {}
vmap = {}
for (i, j), (x, y, r) in verts.items():
    u = min(1.0, r / Rw)
    th = math.atan2(y, x)
    z = 0.55 * bessel(0, 2.405 * u)                       # (0,1) fundamental swell
    z += 0.12 * bessel(0, 5.520 * u)                      # (0,2) ring
    z += 0.07 * bessel(3, 9.761 * u) * math.cos(3 * th + 0.4)   # angular harmonic
    z += 0.04 * bessel(5, 12.0 * u) * math.cos(5 * th - 0.2)
    z += 0.006 * math.sin(46 * u) * math.exp(-3 * u)     # fine transient ripple
    z *= (1 - u ** 8)                                      # clamp at rim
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
memb.location = (cxw, cyw, -0.2)
memb.data.materials.append(M_membrane)
C_HE.objects.link(memb)

# ------------------------------------------------------------ controls
for (lab, v, _), x in zip(dc.MACROS, FAD_X):
    ty = FAD_Y1 - 24 - (FAD_Y1 - FAD_Y0 - 48) * v
    bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=0.27)
    o = bpy.context.object; o.name = f"Fader_{lab}_Orb"
    for c_ in o.users_collection:
        c_.objects.unlink(o)
    C_CT.objects.link(o)
    o.location = (*P(x, ty), 0.62); o.scale = (1, 1, 0.55)
    bpy.ops.object.shade_smooth()
    o.data.materials.append(M_orb)
ox = 1224 + 328 * dc.OUTPUT[0]
bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=0.19)
o = bpy.context.object; o.name = "Output_Orb"
for c_ in o.users_collection:
    c_.objects.unlink(o)
C_CT.objects.link(o)
o.location = (*P(ox, 699), 0.58); o.scale = (1, 1, 0.55)
bpy.ops.object.shade_smooth(); o.data.materials.append(M_orb)

sec_w = 150; sec_x0 = 344 + (1170 - 344 - 5 * sec_w - 4 * 10) / 2
for i, s_ in enumerate(dc.SECTIONS):
    x = sec_x0 + i * (sec_w + 10)
    rbox(f"Section_{s_}", x, SEC_Y, sec_w, 40, 20, 0.30, 0.40, M_ink if i == 0 else M_card, C_CT, bevel=0.02)
rbox("Status_Pill", 980, 34, 190, 36, 18, 0.30, 0.40, M_card, C_CT, bevel=0.02)

# ------------------------------------------------------------- lighting
L = {}
L["n_key"] = area_light("Neutral_Overcast", (300, -700), 16, 18, 9000, "#FFFFFF", size_y=8)
aim(L["n_key"], (800, 500))
L["n_fill"] = area_light("Neutral_Fill", (1500, 1500), 14, 12, 3000, "#FFF8F0")
aim(L["n_fill"], (800, 500))
L["n_pool"] = area_light("Neutral_PoolSheen", (790, 452), 14, 4, 400, "#FFFFFF")
L["d_sun"] = area_light("Dramatic_LowSun", (1900, -350), 4.0, 1.6, 3800, "#FFD2A0")
aim(L["d_sun"], (760, 520))
L["d_sky"] = area_light("Dramatic_Sky", (-300, 1300), 6.0, 10, 2600, "#9DB0FF")
aim(L["d_sky"], (800, 450))
L["d_pool"] = area_light("Dramatic_PoolSheen", (640, 300), 12, 2.2, 260, "#C8CEFF")
STRIPE, M_STRIPE = xui.stripe_light("Glossy_StripeDome", POOL_C, 9.0, 26, 2.2, 1.0, "#E9ECFF", sharp=5.0)


def set_mode(mode):
    neutral = mode == "neutral"
    for k, ob in L.items():
        on = k.startswith("n_") if neutral else k.startswith("d_")
        ob.hide_render = not on
    xui.world_color(xui.hex2lin("#D8D4CC") if neutral else xui.hex2lin("#1A1C26"),
                    0.55 if neutral else 0.18)
    M_glow.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 2.0 if neutral else 6.0
    M_STRIPE.node_tree.nodes["StripeStrength"].inputs[1].default_value = 0.9 if neutral else 0.55


# --------------------------------------------------------- native overlay
def layout():
    texts, regions, arcs, widgets = [], [], [], []

    def tx(t, x, y, size, font="inter-medium", color=T["ink"], anchor="la", track=0, alpha=1.0, **kw):
        d = dict(t=t, x=x, y=y, size=size, font=font, color=color, anchor=anchor, track=track, alpha=alpha)
        d.update(kw); texts.append(d)

    tx("X", bx + 20, 34, 34, "inter-display-black", T["ink"])
    tx("bass instrument", bx + 54, 44, 12, "inter-medium", T["mink"])
    widgets.append(dict(type="icon", kind="search", x=bx + 38, y=112, size=12, color=T["mink"]))
    tx("Search presets", bx + 54, 104, 12.5, "inter", T["mink"])
    regions.append(dict(r=[bx + 16, 92, bw - 32, 38], kind="interactive", label="Search"))
    for c, x, y, w in chips:
        on = c == dc.ACTIVE_CATEGORY
        tx(c, x + w / 2, y + 13, 10, "inter-semibold", T["card"] if on else T["mink"], "mm", track=0.8)
    regions.append(dict(r=[bx + 16, 146, bw - 32, 58], kind="interactive", label="Category filter"))
    for i, (name, cat, desc, fav) in enumerate(dc.PRESETS[:19]):
        y = ROW0 + i * ROWH
        sel = i == dc.SELECTED
        tx(name, bx + 28, y + 17, 13.5, "inter-semibold" if sel else "inter-medium",
           "#FFFFFF" if sel else T["ink"], "lm")
        tx(desc, bx + 28 + 7.6 * len(name) + 10, y + 17.5, 10.5, "inter", "#D6D9FF" if sel else T["faint"], "lm")
        widgets.append(dict(type="icon", kind="star_full" if fav else "star", x=bx + bw - 30, y=y + 17, size=10,
                            color=("#FFFFFF" if sel else T["ultra"]) if fav else T["faint"]))
    regions.append(dict(r=[bx + 10, ROW0, bw - 20, ROWH * 19], kind="interactive", label="Preset list"))
    for kind, x in (("chev_l", bx + 36), ("chev_r", bx + 70)):
        widgets.append(dict(type="rect", r=[x - 14, 924, 28, 28], radius=14, outline=T["faint"]))
        widgets.append(dict(type="icon", kind=kind, x=x, y=938, size=9, color=T["ink"]))
    tx("Drop Point · 4 of 48", bx + 96, 938, 11, "inter", T["mink"], "lm")
    widgets.append(dict(type="icon", kind="plus", x=bx + bw - 34, y=938, size=12, color=T["ink"]))
    regions.append(dict(r=[bx + 20, 922, 66, 32], kind="interactive", label="Prev / next"))
    regions.append(dict(r=[bx + bw - 52, 922, 36, 32], kind="interactive", label="Save"))
    # centre readouts
    tx(dc.NOTE[0], 352, 28, 46, "inter-display-light", T["ink"])
    tx(dc.NOTE[1], 356, 88, 14, "mono-medium", T["ultra"])
    tx("Drop Point — pronounced pitch drop", 356, 112, 11.5, "inter", T["mink"])
    tx("Mono · 2× HQ", 1075, 52, 11.5, "inter-semibold", T["ink"], "mm")
    regions.append(dict(r=[980, 34, 190, 36], kind="interactive", label="Voice / quality"))
    regions.append(dict(c=[*POOL_C, POOL_R + 24], kind="live", label="Hero: resonant membrane"))
    tx("fundamental", 372, 470, 10.5, "inter-medium", T["mink"])
    widgets.append(dict(type="line", pts=[(446, 476), (580, 476)], color=T["faint"]))
    tx("harmonics", 1140, 300, 10.5, "inter-medium", T["mink"], "ra")
    widgets.append(dict(type="line", pts=[(1085, 306), (1010, 330)], color=T["faint"]))
    widgets.append(dict(type="scope", r=[352, 820, 360, 60], color=T["ink"], width=1.3, alpha=0.8, cycles=2.0,
                        harm=[1, 0.35, 0.12, 0.05]))
    widgets.append(dict(type="spectrum", r=[790, 820, 380, 60], color=T["ink"], sub_color=T["ultra"], alpha=0.8))
    tx("wave", 352, 806, 10, "inter-medium", T["faint"])
    tx("spectrum", 790, 806, 10, "inter-medium", T["faint"])
    regions.append(dict(r=[352, 800, 360, 84], kind="live", label="Scope"))
    regions.append(dict(r=[790, 800, 380, 84], kind="live", label="Spectrum"))
    for i, s_ in enumerate(dc.SECTIONS):
        x = sec_x0 + i * (sec_w + 10)
        tx(s_.title(), x + sec_w / 2, SEC_Y + 20, 12, "inter-semibold", T["card"] if i == 0 else T["ink"], "mm")
    regions.append(dict(r=[sec_x0, SEC_Y, 5 * sec_w + 40, 40], kind="interactive", label="Detail sections"))
    # faders
    for (lab, v, val), x in zip(dc.MACROS, FAD_X):
        ty = FAD_Y1 - 24 - (FAD_Y1 - FAD_Y0 - 48) * v
        widgets.append(dict(type="rect", r=[x - 3, ty + 30, 6, FAD_Y1 - 42 - ty], radius=3, color=T["ultra"], under=True))
        tx(lab.title(), x, 80, 13, "inter-semibold", T["ink"], "mm")
        tx(val, x, 584, 12, "mono-medium", T["ultra"], "mm")
        regions.append(dict(r=[x - 36, FAD_Y0 - 8, 72, FAD_Y1 - FAD_Y0 + 16], kind="interactive", label=lab.title()))
    widgets.append(dict(type="rect", r=[1230, 696, 328 * dc.OUTPUT[0] - 32, 6], radius=3, color=T["ink"], under=True))
    tx("Output", 1224, 662, 12, "inter-semibold", T["ink"])
    tx(dc.OUTPUT[1], 1552, 662, 12, "mono-medium", T["mink"], "ra")
    regions.append(dict(r=[1214, 680, 348, 38], kind="interactive", label="Output"))
    widgets.append(dict(type="meter_h", r=[1224, 734, 328, 4], level=0.64, color=T["ultra"], track=T["faint"]))
    widgets.append(dict(type="meter_h", r=[1224, 742, 328, 4], level=0.6, color=T["ultra"], track=T["faint"]))
    # macro mapping disclosure
    widgets.append(dict(type="line", pts=[(1224, 782), (1552, 782)], color="#DDD8CF"))
    tx("WEIGHT  →  in this preset", 1224, 800, 10, "inter-semibold", T["mink"], track=1.0)
    for k, (a, b) in enumerate((("Sub level", "−6 → +3 dB"), ("Body harmonics", "0 → 22 %"),
                                ("Amp decay", "0.8 → 1.6 s"))):
        tx(a, 1224, 830 + k * 24, 12, "inter-medium", T["ink"])
        tx(b, 1552, 830 + k * 24, 11.5, "mono", T["mink"], "ra")
    tx("Reset macro", 1224, 916, 11.5, "inter-semibold", T["ultra"])
    regions.append(dict(r=[1214, 790, 348, 140], kind="interactive", label="Macro mapping (visible, resettable)"))
    return dict(concept="C", name="FIELD", texts=texts, regions=regions, arcs=arcs, widgets=widgets,
                tagline="organic field · porcelain & ink · resonant membrane")


with open(os.path.join(OUT, "layout.json"), "w") as f:
    json.dump(layout(), f, indent=1)

for mode in ("neutral", "dramatic"):
    set_mode(mode)
    xui.render(os.path.join(OUT, f"raw_{mode}{'_preview' if PREVIEW else ''}.png"))
set_mode("neutral")
if not PREVIEW:
    xui.save_blend(os.path.join(OUT, "C_field.blend"))
print("done C")
