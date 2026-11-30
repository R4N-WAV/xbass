"""
Concept A - MONOLITH  (sculpted mass / sonic object)

A single obsidian mass sits on a warm graphite slab. The mass *is* the sound:
its body swells with sub energy, its fine surface grain is upper-harmonic
detail, the amber halo under it is the fundamental, and the thin orbit rings
are harmonics 2-5. Controls are three large wells beneath it; everything else
is quiet.

Run:  python concept_a_monolith.py [--preview]
"""
import os, sys, json, math
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "lib"))
import bpy
import xui
from xui import coll, mat, rbox, disc, ring, rr_loop, circle_loop, slab, area_light, aim, P
import demo_content as dc

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "A_monolith")
PREVIEW = "--preview" in sys.argv
os.makedirs(OUT, exist_ok=True)

T = dict(  # design tokens
    slab="#17140F", floor="#0D0B09", knob="#1E1B17", amber="#FF9A3C",
    ember="#FF5200", bone="#ECE4D6", muted="#8C8478", faint="#4A443C",
    sel_plate="#3A2410",
)

sc = xui.reset(samples=16 if PREVIEW else 128)
if PREVIEW:
    sc.render.resolution_percentage = 40

C_CH = coll("Chassis"); C_BR = coll("PresetBrowser"); C_HE = coll("Hero")
C_CT = coll("Controls")

# ---------------------------------------------------------------- materials
M_slab = mat("Graphite_Cast", T["slab"], rough=0.62,
             bump=dict(kind="noise", scale=900, strength=0.08, detail=2))
M_floor = mat("Graphite_Floor", T["floor"], rough=0.8,
              bump=dict(kind="noise", scale=1200, strength=0.04, detail=1))
M_pill = mat("Smoked_Pill", "#1A1714", rough=0.55)
M_sel = mat("Amber_Selected", T["sel_plate"], rough=0.55,
            emit=T["amber"], emit_strength=0.35)
M_chip_on = mat("Amber_Chip", "#2E1D0D", rough=0.55, emit=T["amber"], emit_strength=0.25)
M_knob = mat("Knob_Anodised", T["knob"], rough=0.38, metal=0.6,
             bump=dict(kind="concentric", scale=900, strength=0.06))
M_knob_skirt = mat("Knob_Skirt", "#100E0C", rough=0.5, metal=0.4,
                   bump=dict(kind="radial", ridges=120, strength=0.25))
M_pointer = mat("Pointer_Amber", "#2A1A08", rough=0.3, emit=T["amber"], emit_strength=6)
M_halo = mat("Halo_Fundamental", "#000000", rough=0.5, emit=T["ember"], emit_strength=3)
M_orbit = [mat(f"Orbit_H{k}", "#000000", rough=0.5, emit=T["amber"], emit_strength=s)
           for k, s in ((2, 3.0), (3, 1.6), (4, 0.9), (5, 0.45))]


def obsidian():
    m = mat("Obsidian_Mass", "#0A0908", rough=0.2, coat=1.0, coat_rough=0.08,
            bump=dict(kind="noise", scale=26, strength=0.18, detail=8))
    nt = m.node_tree; n = nt.nodes
    bsdf = n["Principled BSDF"]
    lw = n.new("ShaderNodeLayerWeight"); lw.inputs["Blend"].default_value = 0.22
    pw = n.new("ShaderNodeMath"); pw.operation = "POWER"; pw.inputs[1].default_value = 4.0
    mul = n.new("ShaderNodeMath"); mul.operation = "MULTIPLY"; mul.inputs[1].default_value = 4.0
    mul.name = "RimStrength"
    nt.links.new(lw.outputs["Facing"], pw.inputs[0])
    nt.links.new(pw.outputs[0], mul.inputs[0])
    nt.links.new(mul.outputs[0], bsdf.inputs["Emission Strength"])
    bsdf.inputs["Emission Color"].default_value = (*xui.hex2lin(T["ember"]), 1)
    return m


M_obs = obsidian()

# ------------------------------------------------------------------- layout
BR = (24, 24, 300, 952)
HERO_C = (980, 360)
MAC_Y = 846
MAC_X = [720, 980, 1240]
MAC_R = 64
OUT_C = (1508, 864)

# --------------------------------------------------------------- chassis
holes = [rr_loop(*BR, 20)]
holes += [circle_loop(x, MAC_Y, MAC_R + 22) for x in MAC_X]
holes += [circle_loop(*OUT_C, 46)]
slab("Chassis_Slab", rr_loop(0, 0, 1600, 1000, 0), 0.0, 0.30, M_slab, C_CH,
     holes=holes, bevel=0.03)
rbox("Chassis_Floor", -10, -10, 1620, 1020, 0, -0.05, 0.10, M_floor, C_CH, bevel=0.0)

# ------------------------------------------------------- preset browser
bx, by, bw, bh = BR
rbox("Browser_Search", bx + 16, 92, bw - 32, 36, 18, 0.10, 0.15, M_pill, C_BR, bevel=0.01)
chips = []
cx = bx + 16; cy = 142
for c in dc.CATEGORIES:
    w = 14 + 7.4 * len(c)
    if cx + w > bx + bw - 16:
        cx = bx + 16; cy += 30
    chips.append((c, cx, cy, w))
    rbox(f"Browser_Chip_{c}", cx, cy, w, 24, 12, 0.10, 0.13,
         M_chip_on if c == dc.ACTIVE_CATEGORY else M_pill, C_BR, bevel=0.008)
    cx += w + 6
ROW0, ROWH = 222, 34
sel_y = ROW0 + dc.SELECTED * ROWH
rbox("Browser_SelectedRow", bx + 10, sel_y + 1, bw - 20, ROWH - 2, 9, 0.10, 0.14, M_sel, C_BR, bevel=0.01)
# footer: prev / next / save
for name, x in (("Prev", bx + 34), ("Next", bx + 76)):
    disc(f"Browser_{name}", x, 934, 16, 0.10, 0.16, M_pill, C_BR, bevel=0.012)
rbox("Browser_Save", bx + bw - 106, 918, 90, 32, 16, 0.10, 0.16, M_pill, C_BR, bevel=0.012)

# --------------------------------------------------------------- hero
hx, hy = HERO_C
bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=6, radius=1.62)
mass = bpy.context.object; mass.name = "Hero_Mass"
for c in mass.users_collection:
    c.objects.unlink(mass)
C_HE.objects.link(mass)
wx, wy = P(hx, hy)
mass.location = (wx, wy, 0.9)
mass.scale = (1.0, 0.96, 0.62)
mass.rotation_euler = (0.3, -0.2, 0.7)
t1 = bpy.data.textures.new("MassBody", "CLOUDS"); t1.noise_scale = 1.7; t1.noise_depth = 2
t2 = bpy.data.textures.new("MassGrain", "STUCCI"); t2.noise_scale = 0.12
d1 = mass.modifiers.new("BodySwell_SubEnergy", "DISPLACE"); d1.texture = t1; d1.strength = 0.28; d1.mid_level = 0.5
d2 = mass.modifiers.new("Grain_Harmonics", "DISPLACE"); d2.texture = t2; d2.strength = 0.012
bpy.ops.object.shade_smooth()
mass.data.materials.append(M_obs)

ring("Hero_Halo_Fundamental", hx, hy, 212, 205, 0.30, 0.34, M_halo, C_HE, bevel=0.004)
for k, (r, m) in enumerate(zip((236, 258, 276, 290), M_orbit)):
    ring(f"Hero_Orbit_H{k + 2}", hx, hy, r + 1.4, r - 1.4, 0.30, 0.32, m, C_HE, bevel=0.002)

# status pill + detail drawer tab (top right / right edge)
rbox("Global_StatusPill", 1338, 36, 238, 34, 17, 0.30, 0.36, M_pill, C_CT, bevel=0.012)
rbox("Detail_DrawerTab", 1556, 300, 30, 150, 15, 0.30, 0.36, M_pill, C_CT, bevel=0.012)
rbox("Sections_Strip", 588, 952, 784, 30, 15, 0.30, 0.34, M_pill, C_CT, bevel=0.01)

# --------------------------------------------------------------- controls
def knob(name, cx, cy, r, value, scale=1.0):
    disc(f"{name}_Skirt", cx, cy, r, 0.10, 0.52, M_knob_skirt, C_CT, bevel=0.03)
    disc(f"{name}_Cap", cx, cy, r * 0.86, 0.52, 0.60, M_knob, C_CT, bevel=0.025)
    ang = math.radians(135 + 270 * value)
    px, py = cx + math.cos(ang) * r * 0.64, cy + math.sin(ang) * r * 0.64
    disc(f"{name}_Pointer", px, py, 4.2 * scale, 0.60, 0.63, M_pointer, C_CT, bevel=0.004)


for (label, v, _), x in zip(dc.MACROS, MAC_X):
    knob(f"Macro_{label}", x, MAC_Y, MAC_R, v)
knob("Global_Output", *OUT_C, 30, dc.OUTPUT[0], 0.7)

# ------------------------------------------------------------- lighting
L = {}
L["n_key"] = area_light("Neutral_Softbox", (200, -600), 18, 14, 9000, "#FFF6EA", size_y=10)
aim(L["n_key"], (900, 500))
L["n_key"].data.energy = 7000
L["n_fill"] = area_light("Neutral_Fill", (1200, 1100), 14, 10, 1200, "#E8EEFF")
aim(L["n_fill"], (900, 500))
L["d_key"] = area_light("Dramatic_Key", (-500, -250), 6.0, 5, 5200, "#FFD9B0")
aim(L["d_key"], (980, 400))
L["d_rim"] = area_light("Dramatic_Rim", (2100, 300), 3.0, 3, 1400, "#9FB6FF")
aim(L["d_rim"], (980, 380))
L["d_top"] = area_light("Dramatic_Top", (980, 380), 16, 6, 600, "#FFFFFF")


def set_mode(mode):
    neutral = mode == "neutral"
    for k, ob in L.items():
        on = k.startswith("n_") if neutral else k.startswith("d_")
        ob.hide_render = not on
        ob.hide_viewport = not on
    xui.world_color(xui.hex2lin("#5A5650") if neutral else xui.hex2lin("#050403"),
                    0.18 if neutral else 0.15)
    f = 0.45 if neutral else 1.0
    M_halo.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 3 * f
    for m, s in zip(M_orbit, (3.0, 1.6, 0.9, 0.45)):
        m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = s * f
    M_obs.node_tree.nodes["RimStrength"].inputs[1].default_value = 4.0 * f
    M_pointer.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 6 * f
    M_sel.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 0.35 * f


# ------------------------------------------------- native overlay layout
def layout():
    texts, regions, arcs, widgets = [], [], [], []
    tx = lambda t, x, y, size, font="inter-medium", color=T["bone"], anchor="la", track=0, alpha=1.0: \
        texts.append(dict(t=t, x=x, y=y, size=size, font=font, color=color, anchor=anchor, track=track, alpha=alpha))
    # brand
    tx("X", bx + 18, 40, 34, "inter-display-black", T["bone"])
    tx("BASS INSTRUMENT", bx + 54, 49, 10, "inter-semibold", T["muted"], track=2.2)
    tx("v0.1", bx + bw - 18, 49, 10, "mono", T["faint"], "ra")
    # search
    widgets.append(dict(type="icon", kind="search", x=bx + 36, y=110, size=12, color=T["muted"]))
    tx("Search presets", bx + 52, 102, 12.5, "inter", T["muted"])
    regions.append(dict(r=[bx + 16, 92, bw - 32, 36], kind="interactive", label="Search"))
    for c, x, y, w in chips:
        on = c == dc.ACTIVE_CATEGORY
        tx(c, x + w / 2, y + 12, 10, "inter-semibold", T["amber"] if on else T["muted"], "mm", track=0.8)
    regions.append(dict(r=[bx + 16, 140, bw - 32, 58], kind="interactive", label="Category filter"))
    for i, (name, cat, desc, fav) in enumerate(dc.PRESETS[:19]):
        y = ROW0 + i * ROWH
        sel = i == dc.SELECTED
        tx(name, bx + 26, y + 9, 13.5, "inter-semibold" if sel else "inter-medium",
           "#FFF3E0" if sel else ("#D8D0C4" if i % 1 == 0 else T["bone"]))
        tx(cat, bx + bw - 46, y + 11, 9.5, "inter-semibold", T["amber"] if sel else T["faint"], "ra", track=0.8)
        widgets.append(dict(type="icon", kind="star_full" if fav else "star", x=bx + bw - 30, y=y + 17, size=10,
                            color=T["amber"] if fav else T["faint"]))
    regions.append(dict(r=[bx + 10, ROW0, bw - 20, ROWH * 19], kind="interactive", label="Preset list (scroll, click, fav)"))
    widgets.append(dict(type="scrollbar", x=bx + bw - 7, y=ROW0, h=ROWH * 19, frac=0.3, pos=0.0, color=T["faint"]))
    widgets.append(dict(type="icon", kind="chev_l", x=bx + 34, y=934, size=10, color=T["bone"]))
    widgets.append(dict(type="icon", kind="chev_r", x=bx + 76, y=934, size=10, color=T["bone"]))
    tx("48 presets", bx + 104, 927, 11, "inter", T["muted"])
    tx("SAVE", bx + bw - 61, 934, 10.5, "inter-semibold", T["bone"], "mm", track=1.2)
    regions.append(dict(r=[bx + 16, 916, 80, 36], kind="interactive", label="Prev / next"))
    regions.append(dict(r=[bx + bw - 106, 918, 90, 32], kind="interactive", label="Save user preset"))
    # hero readouts
    tx(dc.NOTE[0], 360, 36, 44, "inter-display-semibold", T["bone"])
    tx(dc.NOTE[1], 362, 92, 14, "mono", T["amber"])
    tx("DROP POINT  ·  808", 362, 116, 10.5, "inter-semibold", T["muted"], track=1.6)
    tx("MONO  ·  LEGATO  ·  2× HQ", 1457, 53, 10.5, "inter-semibold", T["bone"], "mm", track=1.2)
    regions.append(dict(r=[1338, 36, 238, 34], kind="interactive", label="Voice / quality"))
    regions.append(dict(c=[hx, hy, 296], kind="live", label="Hero: audio-reactive mass"))
    # supporting traces
    widgets.append(dict(type="scope", r=[362, 610, 290, 64], color=T["bone"], width=1.4, alpha=0.75, cycles=2.2,
                        harm=[1, 0.35, 0.12, 0.05]))
    tx("WAVE", 362, 588, 9.5, "inter-semibold", T["faint"], track=1.6)
    widgets.append(dict(type="spectrum", r=[1296, 610, 270, 64], color=T["bone"], sub_color=T["ember"], alpha=0.75))
    tx("SPECTRUM", 1296, 588, 9.5, "inter-semibold", T["faint"], track=1.6)
    tx("SUB", 1296, 680, 9, "mono", T["ember"])
    tx("1k", 1500, 680, 9, "mono", T["faint"])
    regions.append(dict(r=[362, 584, 290, 92], kind="live", label="Scope"))
    regions.append(dict(r=[1296, 584, 270, 108], kind="live", label="Spectrum"))
    # macros
    for (label, v, val), x in zip(dc.MACROS, MAC_X):
        arcs.append(dict(cx=x, cy=MAC_Y, r=MAC_R + 13, width=3.2, value=v, color=T["amber"], track=T["faint"], glow=True))
        tx(label, x, MAC_Y - MAC_R - 40, 12, "inter-semibold", T["bone"], "mm", track=2.4)
        tx(val, x, MAC_Y + MAC_R + 26, 11, "mono", T["muted"], "mm")
        regions.append(dict(c=[x, MAC_Y, MAC_R + 18], kind="interactive", label=f"Macro {label}"))
    arcs.append(dict(cx=OUT_C[0], cy=OUT_C[1], r=40, width=2.2, value=dc.OUTPUT[0], color=T["bone"], track=T["faint"]))
    tx("OUTPUT", OUT_C[0], OUT_C[1] - 62, 10, "inter-semibold", T["muted"], "mm", track=1.8)
    tx(dc.OUTPUT[1], OUT_C[0], OUT_C[1] + 58, 10.5, "mono", T["muted"], "mm")
    regions.append(dict(c=[*OUT_C, 44], kind="interactive", label="Output"))
    widgets.append(dict(type="meter_v", r=[1562, 820, 6, 92], level=0.62, color=T["amber"], track=T["faint"]))
    widgets.append(dict(type="meter_v", r=[1572, 820, 6, 92], level=0.58, color=T["amber"], track=T["faint"]))
    # sections + drawer
    xs = [588 + 784 * (i + 0.5) / 5 for i in range(5)]
    for s, x in zip(dc.SECTIONS, xs):
        tx(s, x, 967, 10, "inter-semibold", T["muted"], "mm", track=1.8)
    regions.append(dict(r=[588, 952, 784, 30], kind="interactive", label="Detail sections"))
    tx("DETAIL", 1571, 375, 9.5, "inter-semibold", T["muted"], "mm", track=1.6)
    texts[-1]["rotate"] = 90
    regions.append(dict(r=[1556, 300, 30, 150], kind="interactive", label="Detail drawer"))
    regions.append(dict(r=[0, 0, 1600, 1000], kind="decorative", label="Chassis (Blender bitmap)", skip_box=True))
    return dict(concept="A", name="MONOLITH", texts=texts, regions=regions, arcs=arcs, widgets=widgets)


with open(os.path.join(OUT, "layout.json"), "w") as f:
    json.dump(layout(), f, indent=1)

for mode in ("neutral", "dramatic"):
    set_mode(mode)
    xui.render(os.path.join(OUT, f"raw_{mode}{'_preview' if PREVIEW else ''}.png"))
set_mode("neutral")
if not PREVIEW:
    xui.save_blend(os.path.join(OUT, "A_monolith.blend"))
print("done A")
