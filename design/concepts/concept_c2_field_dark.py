"""
Concept C2 - FIELD / DARK  (user-directed combination, 2026-11-30)

User direction: "C is best, but not the faders. Use the knobs from A inside C.
Dark mode. Keep the colour of the centre organic field / resonant matter."

So: C's layout, soft forms and resonant-membrane hero; A's machined knob
(ridged skirt, lathe-turned cap, lit pointer) replacing the faders; the whole
palette re-derived from the ink membrane - deep ink-navy glaze, ultramarine
and periwinkle light, iridescent thin-film accents.

Run:  python concept_c2_field_dark.py [--preview]
"""
import os, sys, json, math
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "lib"))
import bpy, bmesh
import xui
from xui import coll, mat, rbox, disc, ring, rr_loop, circle_loop, slab, area_light, aim, P
import demo_content as dc

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "C2_field_dark")
PREVIEW = "--preview" in sys.argv
os.makedirs(OUT, exist_ok=True)

T = dict(body="#0C0F1E", card="#141932", well="#080A15", text="#E7E9F6", muted="#8F95B2",
         faint="#6B7395", ultra="#3F51FF", peri="#9AA6FF", ultra_deep="#1A2280", ink="#070A1C")

sc = xui.reset(samples=16 if PREVIEW else 128)
if PREVIEW:
    sc.render.resolution_percentage = 40

C_CH = coll("Chassis"); C_BR = coll("PresetBrowser"); C_HE = coll("Hero"); C_CT = coll("Controls")

# dark glazed ceramic: same soft language as C, re-glazed in ink
M_body = mat("InkGlaze_Body", T["body"], rough=0.5, coat=0.35, coat_rough=0.3,
             bump=dict(kind="noise", scale=300, strength=0.02, detail=2))
M_card = mat("InkGlaze_Card", T["card"], rough=0.42, coat=0.5, coat_rough=0.22)
M_well = mat("InkGlaze_Well", T["well"], rough=0.7)
M_chip = mat("Ultra_Chip", T["ultra"], rough=0.35, coat=0.6, emit=T["ultra"], emit_strength=0.6)
M_sel = mat("Ultra_SelectedPill", T["ultra_deep"], rough=0.35, coat=0.6, emit=T["ultra"], emit_strength=0.9)
M_membrane = mat("Ink_Membrane", T["ink"], rough=0.06, coat=1.0, coat_rough=0.01, thin_film=380)
M_glow = mat("Rim_Glow", "#000000", emit="#4A56FF", emit_strength=6)
M_lip = mat("InkGlaze_Lip", "#1B2140", rough=0.25, coat=1.0, coat_rough=0.05)
# Concept A knob, re-finished for the dark palette
M_skirt = mat("Knob_Skirt", "#0E1020", rough=0.5, metal=0.4, bump=dict(kind="radial", ridges=120, strength=0.25))
M_cap = mat("Knob_Cap", "#1C2138", rough=0.36, metal=0.6, bump=dict(kind="concentric", scale=900, strength=0.06))
M_pointer = mat("Knob_Pointer", "#101540", rough=0.3, emit=T["peri"], emit_strength=7)

# ------------------------------------------------------------------ layout
BR = (20, 20, 300, 960)
POOL_C, POOL_R = (790, 452), 318
RC = (1196, 20, 384, 960)
KN_X, KN_Y, KN_R = 1282, [150, 322, 494], 54
OUT_C = (1258, 672)
SEC_Y = 918

slab("Body_InkGlaze", rr_loop(0, 0, 1600, 1000, 0), 0.0, 0.30, M_body, C_CH,
     holes=[circle_loop(*POOL_C, POOL_R + 14, 160)], bevel=0.05)
rbox("Body_Underfloor", -10, -10, 1620, 1020, 0, -0.6, -0.4, M_well, C_CH, bevel=0)
ring("Pool_Lip", *POOL_C, POOL_R + 24, POOL_R + 6, 0.28, 0.40, M_lip, C_HE, bevel=0.05, seg=200)
ring("Pool_RimGlow", *POOL_C, POOL_R + 8, POOL_R + 2, 0.10, 0.16, M_glow, C_HE, bevel=0.01, seg=200)

# control card with knob wells (A-style) instead of fader slots
wells = [circle_loop(KN_X, y, KN_R + 18) for y in KN_Y] + [circle_loop(*OUT_C, 36)]
slab("Card_Controls", rr_loop(*RC, 30), 0.30, 0.56, M_card, C_CT, holes=wells, bevel=0.06)
for k, y in enumerate(KN_Y):
    disc(f"KnobWell_{k}", KN_X, y, KN_R + 18, 0.30, 0.38, M_well, C_CT, bevel=0.01)
disc("KnobWell_Output", *OUT_C, 36, 0.30, 0.38, M_well, C_CT, bevel=0.01)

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
        rbox(f"Chip_{c}", cx, cy, w, 26, 13, 0.56, 0.60, M_chip, C_BR, bevel=0.012)
    cx += w + 6
ROW0, ROWH = 226, 34
sel_y = ROW0 + dc.SELECTED * ROWH
rbox("Browser_SelectedPill", bx + 10, sel_y + 1, bw - 20, ROWH - 2, 16, 0.56, 0.60, M_sel, C_BR, bevel=0.012)


# ------------------------------------------------------------ membrane (as C)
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
        z = 0.55 * bessel(0, 2.405 * u)
        z += 0.12 * bessel(0, 5.520 * u)
        z += 0.07 * bessel(3, 9.761 * u) * math.cos(3 * th + 0.4)
        z += 0.04 * bessel(5, 12.0 * u) * math.cos(5 * th - 0.2)
        z += 0.006 * math.sin(46 * u) * math.exp(-3 * u)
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
memb.location = (cxw, cyw, -0.2)
memb.data.materials.append(M_membrane)
C_HE.objects.link(memb)


# ------------------------------------------------------------ knobs (from A)
def knob(name, cx, cy, r, value):
    disc(f"{name}_Skirt", cx, cy, r, 0.38, 0.80, M_skirt, C_CT, bevel=0.03)
    disc(f"{name}_Cap", cx, cy, r * 0.86, 0.80, 0.88, M_cap, C_CT, bevel=0.025)
    ang = math.radians(135 + 270 * value)
    px, py = cx + math.cos(ang) * r * 0.64, cy + math.sin(ang) * r * 0.64
    disc(f"{name}_Pointer", px, py, max(3.0, r * 0.065), 0.88, 0.91, M_pointer, C_CT, bevel=0.004)


for (lab, v, _), y in zip(dc.MACROS, KN_Y):
    knob(f"Macro_{lab}", KN_X, y, KN_R, v)
knob("Global_Output", *OUT_C, 26, dc.OUTPUT[0])

sec_w = 150; sec_x0 = 344 + (1170 - 344 - 5 * sec_w - 4 * 10) / 2
for i, s_ in enumerate(dc.SECTIONS):
    x = sec_x0 + i * (sec_w + 10)
    rbox(f"Section_{s_}", x, SEC_Y, sec_w, 40, 20, 0.30, 0.40, M_sel if i == 0 else M_card, C_CT, bevel=0.02)
rbox("Status_Pill", 980, 34, 190, 36, 18, 0.30, 0.40, M_card, C_CT, bevel=0.02)

# ------------------------------------------------------------- lighting
L = {}
L["n_key"] = area_light("Neutral_Soft", (300, -700), 16, 18, 6000, "#F2F4FF", size_y=8)
aim(L["n_key"], (800, 500))
L["n_fill"] = area_light("Neutral_Fill", (1500, 1500), 14, 12, 2000, "#E8ECFF")
aim(L["n_fill"], (800, 500))
L["d_key"] = area_light("Dramatic_LowKey", (1900, -350), 4.0, 1.8, 3200, "#C9D2FF")
aim(L["d_key"], (760, 520))
L["d_warm"] = area_light("Dramatic_WarmKick", (-300, 1300), 5.0, 6, 900, "#FFC9A0")
aim(L["d_warm"], (800, 450))
STRIPE, M_STRIPE = xui.stripe_light("Glossy_StripeDome", POOL_C, 9.0, 26, 2.2, 1.0, "#DDE2FF", sharp=5.0)


def set_mode(mode):
    neutral = mode == "neutral"
    for k, ob in L.items():
        on = k.startswith("n_") if neutral else k.startswith("d_")
        ob.hide_render = not on
    xui.world_color(xui.hex2lin("#2A3050") if neutral else xui.hex2lin("#05060E"),
                    0.35 if neutral else 0.12)
    M_glow.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 4.0 if neutral else 8.0
    M_STRIPE.node_tree.nodes["StripeStrength"].inputs[1].default_value = 0.8 if neutral else 0.6


# --------------------------------------------------------- native overlay
def layout():
    texts, regions, arcs, widgets = [], [], [], []

    def tx(t, x, y, size, font="inter-medium", color=T["text"], anchor="la", track=0, alpha=1.0, **kw):
        d = dict(t=t, x=x, y=y, size=size, font=font, color=color, anchor=anchor, track=track, alpha=alpha)
        d.update(kw); texts.append(d)

    tx("X", bx + 20, 34, 34, "inter-display-black", T["text"])
    tx("bass instrument", bx + 54, 44, 12, "inter-medium", T["muted"])
    widgets.append(dict(type="icon", kind="search", x=bx + 38, y=112, size=12, color=T["muted"]))
    tx("Search presets", bx + 54, 104, 12.5, "inter", T["muted"])
    regions.append(dict(r=[bx + 16, 92, bw - 32, 38], kind="interactive", label="Search"))
    for c, x, y, w in chips:
        on = c == dc.ACTIVE_CATEGORY
        tx(c, x + w / 2, y + 13, 10, "inter-semibold", "#FFFFFF" if on else T["muted"], "mm", track=0.8)
    regions.append(dict(r=[bx + 16, 146, bw - 32, 58], kind="interactive", label="Category filter"))
    for i, (name, cat, desc, fav) in enumerate(dc.PRESETS[:19]):
        y = ROW0 + i * ROWH
        sel = i == dc.SELECTED
        tx(name, bx + 28, y + 17, 13.5, "inter-semibold" if sel else "inter-medium",
           "#FFFFFF" if sel else T["text"], "lm")
        tx(desc, bx + 28 + 7.6 * len(name) + 10, y + 17.5, 10.5, "inter", T["peri"] if sel else T["faint"], "lm")
        widgets.append(dict(type="icon", kind="star_full" if fav else "star", x=bx + bw - 30, y=y + 17, size=10,
                            color=("#FFFFFF" if sel else T["peri"]) if fav else T["faint"]))
    regions.append(dict(r=[bx + 10, ROW0, bw - 20, ROWH * 19], kind="interactive", label="Preset list"))
    for kind, x in (("chev_l", bx + 36), ("chev_r", bx + 70)):
        widgets.append(dict(type="rect", r=[x - 14, 924, 28, 28], radius=14, outline=T["faint"]))
        widgets.append(dict(type="icon", kind=kind, x=x, y=938, size=9, color=T["text"]))
    tx("Drop Point · 4 of 48", bx + 96, 938, 11, "inter", T["muted"], "lm")
    widgets.append(dict(type="icon", kind="plus", x=bx + bw - 34, y=938, size=12, color=T["text"]))
    regions.append(dict(r=[bx + 20, 922, 66, 32], kind="interactive", label="Prev / next"))
    regions.append(dict(r=[bx + bw - 52, 922, 36, 32], kind="interactive", label="Save"))
    # centre
    tx(dc.NOTE[0], 352, 28, 46, "inter-display-light", T["text"])
    tx(dc.NOTE[1], 356, 88, 14, "mono-medium", T["peri"])
    tx("Drop Point — pronounced pitch drop", 356, 112, 11.5, "inter", T["muted"])
    tx("Mono · 2× HQ", 1075, 52, 11.5, "inter-semibold", T["text"], "mm")
    regions.append(dict(r=[980, 34, 190, 36], kind="interactive", label="Voice / quality"))
    regions.append(dict(c=[*POOL_C, POOL_R + 24], kind="live", label="Hero: resonant membrane"))
    tx("fundamental", 372, 470, 10.5, "inter-medium", T["muted"])
    widgets.append(dict(type="line", pts=[(446, 476), (580, 476)], color=T["faint"]))
    tx("harmonics", 1140, 300, 10.5, "inter-medium", T["muted"], "ra")
    widgets.append(dict(type="line", pts=[(1085, 306), (1010, 330)], color=T["faint"]))
    widgets.append(dict(type="scope", r=[352, 820, 360, 60], color=T["peri"], width=1.3, alpha=0.9, cycles=2.0,
                        harm=[1, 0.35, 0.12, 0.05], glow=True))
    widgets.append(dict(type="spectrum", r=[790, 820, 380, 60], color=T["text"], sub_color=T["ultra"], alpha=0.8))
    tx("wave", 352, 806, 10, "inter-medium", T["faint"])
    tx("spectrum", 790, 806, 10, "inter-medium", T["faint"])
    regions.append(dict(r=[352, 800, 360, 84], kind="live", label="Scope"))
    regions.append(dict(r=[790, 800, 380, 84], kind="live", label="Spectrum"))
    for i, s_ in enumerate(dc.SECTIONS):
        x = sec_x0 + i * (sec_w + 10)
        tx(s_.title(), x + sec_w / 2, SEC_Y + 20, 12, "inter-semibold", "#FFFFFF" if i == 0 else T["text"], "mm")
    regions.append(dict(r=[sec_x0, SEC_Y, 5 * sec_w + 40, 40], kind="interactive", label="Detail sections"))
    # knobs: label, value and one-line mapping summary beside each
    hints = ["sub level · body · decay", "harmonics · drive · edge", "pitch · shape · filter motion"]
    for (lab, v, val), y, h in zip(dc.MACROS, KN_Y, hints):
        arcs.append(dict(cx=KN_X, cy=y, r=KN_R + 12, width=3.2, value=v, color=T["ultra"], track=T["faint"], glow=True))
        tx(lab, 1366, y - 22, 13, "inter-semibold", T["text"], track=2.2)
        tx(val, 1366, y + 2, 18, "mono-medium", T["peri"])
        tx(h, 1366, y + 30, 10.5, "inter", T["muted"])
        regions.append(dict(c=[KN_X, y, KN_R + 16], kind="interactive", label=lab.title()))
    arcs.append(dict(cx=OUT_C[0], cy=OUT_C[1], r=34, width=2.2, value=dc.OUTPUT[0], color=T["text"], track=T["faint"]))
    tx("OUTPUT", 1310, 652, 11, "inter-semibold", T["text"], track=1.8)
    tx(dc.OUTPUT[1], 1310, 672, 12, "mono-medium", T["muted"])
    regions.append(dict(c=[*OUT_C, 38], kind="interactive", label="Output"))
    widgets.append(dict(type="meter_h", r=[1404, 662, 152, 4], level=0.64, color=T["ultra"], track=T["faint"]))
    widgets.append(dict(type="meter_h", r=[1404, 672, 152, 4], level=0.6, color=T["ultra"], track=T["faint"]))
    # macro mapping disclosure (kept from C)
    widgets.append(dict(type="line", pts=[(1224, 742), (1552, 742)], color="#262C4A"))
    tx("WEIGHT  →  in this preset", 1224, 762, 10, "inter-semibold", T["muted"], track=1.0)
    for k, (a, b) in enumerate((("Sub level", "−6 → +3 dB"), ("Body harmonics", "0 → 22 %"),
                                ("Amp decay", "0.8 → 1.6 s"))):
        tx(a, 1224, 794 + k * 26, 12, "inter-medium", T["text"])
        tx(b, 1552, 794 + k * 26, 11.5, "mono", T["muted"], "ra")
    tx("Reset macro", 1224, 890, 11.5, "inter-semibold", T["peri"])
    regions.append(dict(r=[1214, 752, 348, 160], kind="interactive", label="Macro mapping (visible, resettable)"))
    return dict(concept="C2", name="FIELD / DARK", texts=texts, regions=regions, arcs=arcs, widgets=widgets,
                tagline="C layout + A knobs · ink-glaze dark mode · resonant membrane")


with open(os.path.join(OUT, "layout.json"), "w") as f:
    json.dump(layout(), f, indent=1)

for mode in ("neutral", "dramatic"):
    set_mode(mode)
    xui.render(os.path.join(OUT, f"raw_{mode}{'_preview' if PREVIEW else ''}.png"))
set_mode("neutral")
if not PREVIEW:
    xui.save_blend(os.path.join(OUT, "C2_field_dark.blend"))
print("done C2")
