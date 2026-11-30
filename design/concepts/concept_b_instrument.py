"""
Concept B - INSTRUMENT  (precision instrument / machined hardware)

A bead-blasted titanium chassis with two black-glass displays milled into it.
The hero is a *spectral terrain*: a ridgeline history of the output spectrum
(log frequency left->right, time back->front, level = height). The sub band is
lit signal-orange, harmonics warm white, so you can literally see the sub stay
put while BITE grows the harmonic ridges. Four knurled knobs with engraved
scales and per-knob readouts; detail sections are physical push buttons.

Run:  python concept_b_instrument.py [--preview]
"""
import os, sys, json, math
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "lib"))
import bpy
import xui
from xui import coll, mat, rbox, disc, ring, rr_loop, circle_loop, slab, tube, area_light, aim, P
import demo_content as dc

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "B_instrument")
PREVIEW = "--preview" in sys.argv
os.makedirs(OUT, exist_ok=True)

T = dict(ti="#7E848A", engrave="#1E2125", glass="#07080A", orange="#FF5A1F",
         warm="#EFE9DD", dim="#7C838C", dimglass="#3B4048", alu="#B9BEC4")

sc = xui.reset(samples=16 if PREVIEW else 128)
if PREVIEW:
    sc.render.resolution_percentage = 40

C_CH = coll("Chassis"); C_BR = coll("PresetBrowser"); C_HE = coll("Hero"); C_CT = coll("Controls")

M_ti = mat("Titanium_BeadBlast", T["ti"], rough=0.42, metal=1.0, aniso=0.35,
           bump=dict(kind="noise", scale=60, strength=0.06, stretch=(1, 40, 1), detail=4))
M_well = mat("Titanium_MilledWall", "#5E636A", rough=0.3, metal=1.0)
M_glass = mat("Display_BlackGlass", T["glass"], rough=0.22)
M_screw = mat("Screw_Steel", "#9FA4AA", rough=0.25, metal=1.0,
              bump=dict(kind="concentric", scale=4000, strength=0.05))
M_slot = mat("Screw_Slot", "#202326", rough=0.5, metal=1.0)
M_skirt = mat("Knob_Knurl", T["alu"], rough=0.28, metal=1.0,
              bump=dict(kind="radial", ridges=160, strength=0.35))
M_cap = mat("Knob_Cap_Black", "#101215", rough=0.32, metal=0.2,
            bump=dict(kind="concentric", scale=3000, strength=0.04))
M_pointer = mat("Knob_Pointer", "#3A1206", rough=0.3, emit=T["orange"], emit_strength=5)
M_tick = mat("Engraved_Tick", T["engrave"], rough=0.6, metal=0.6)
M_btn = mat("Button_Alu", "#A3A8AE", rough=0.33, metal=1.0,
            bump=dict(kind="noise", scale=80, strength=0.04, stretch=(40, 1, 1)))
M_btn_on = mat("Button_Alu_Pressed", "#8C9197", rough=0.36, metal=1.0)
M_ridge_sub = mat("Ridge_Sub", "#000000", emit=T["orange"], emit_strength=6)
M_ridge_hi = mat("Ridge_Harm", "#000000", emit=T["warm"], emit_strength=2.4)
M_ridge_old = mat("Ridge_Old", "#000000", emit="#9A9187", emit_strength=0.55)
M_occ = mat("Ridge_Occluder", "#050608", rough=0.9)
M_grid = mat("Terrain_Grid", "#000000", emit="#5A5550", emit_strength=0.25)
M_cover = mat("Display_CoverGlass", "#FFFFFF", rough=0.02, transmission=1.0, ior=1.5, alpha=1.0)

# ------------------------------------------------------------------ layout
BR = (24, 84, 320, 892)
WIN = (368, 84, 1208, 520)
KN_Y = 788
KN_X = [478, 702, 926, 1150]
KN_R = 70
BTN_X, BTN_W, BTN_H = 1262, 196, 50
BTN_Y = [632 + i * 64 for i in range(5)]
MET = (1488, 632, 88, 306)
STATUS = (1040, 18, 536, 46)

holes = [rr_loop(*BR, 12), rr_loop(*WIN, 12), rr_loop(*STATUS, 10), rr_loop(*MET, 10)]
holes += [circle_loop(x, KN_Y, KN_R + 14) for x in KN_X]
holes += [rr_loop(BTN_X - 8, 624, BTN_W + 16, 5 * 64 + 2, 12)]
holes += [rr_loop(x - 58, 880, 116, 34, 7) for x in KN_X]  # readout windows
slab("Chassis_Plate", rr_loop(0, 0, 1600, 1000, 0), 0.0, 0.40, M_ti, C_CH, holes=holes, bevel=0.025)
rbox("Chassis_Floor", -10, -10, 1620, 1020, 0, -0.1, 0.06, M_well, C_CH, bevel=0)
for name, r in (("Browser", BR), ("Window", WIN), ("Status", STATUS), ("Meter", MET)):
    rbox(f"Display_{name}_Glass", *r, 12, 0.06, 0.12, M_glass, C_BR if name == "Browser" else C_HE, bevel=0.004)
for x in KN_X:
    rbox(f"Readout_{x}_Glass", x - 58, 880, 116, 34, 7, 0.06, 0.14, M_glass, C_CT, bevel=0.003)
for i, (x, y) in enumerate(((14, 14), (1586, 14), (14, 986), (1586, 986), (346, 40), (12, 500))):
    if i >= 4:
        continue
    disc(f"Screw_{i}", x, y, 7, 0.36, 0.44, M_screw, C_CH, bevel=0.01)
    rbox(f"Screw_{i}_Slot", x - 5, y - 1, 10, 2, 1, 0.44, 0.45, M_slot, C_CH, bevel=0)

# --------------------------------------------------------- spectral terrain
wx0, wy0, ww, wh = WIN
FMIN, FMAX = 20.0, 6000.0
X0, X1 = wx0 + 40, wx0 + ww - 40
NROW, NPT = 30, 220
FRONT_Y, BACK_Y = wy0 + wh - 46, wy0 + 120


def fx(f):
    return X0 + (X1 - X0) * math.log(f / FMIN) / math.log(FMAX / FMIN)


def spectrum(f, age):
    """Level 0..1 for frequency f at 'age' rows back. Two notes: a fresh 808
    hit (front rows) and an older, decayed note further back."""
    def note(f0, amp, bright):
        v = 0
        for k in range(1, 48):
            fk = f0 * k
            a = amp * (1.0 if k == 1 else 0.72 * bright / k ** 1.15)
            v += a * math.exp(-(math.log(f / fk) / 0.05) ** 2)
        return v
    r = age  # row index: 0 = back/oldest, NROW-1 = front/newest
    if r < 12:  # an earlier D2 note, decaying
        return note(73.42, 0.55 * math.exp(-r / 4.5), 0.4)
    t = r - 12  # A1 808 struck at row 12: pitch drop + slow decay toward now
    drop = 1 + 0.5 * math.exp(-t / 1.8)
    env = math.exp(-t / 28)
    bright = 0.3 + 0.7 * math.exp(-t / 5)
    return note(55.0 * drop, env, bright)


rows = []
for r in range(NROW):  # r=0 back (oldest), r=NROW-1 front (newest)
    u = r / (NROW - 1)
    base_y = BACK_Y + (FRONT_Y - BACK_Y) * u
    age = NROW - 1 - r
    pts = []
    for i in range(NPT):
        f = FMIN * (FMAX / FMIN) ** (i / (NPT - 1))
        lvl = min(1.15, spectrum(f, r))
        pts.append((fx(f), base_y - lvl * 118, f, lvl))
    rows.append((base_y, pts))

M_sub_old = mat("Ridge_Sub_Old", "#000000", emit=T["orange"], emit_strength=1.6)
M_hi_old = mat("Ridge_Harm_Old", "#000000", emit="#CFC6B8", emit_strength=0.9)
for r, (base_y, pts) in enumerate(rows):
    z = 0.13 + r * 0.004
    occl = [(p[0], p[1]) for p in pts] + [(X1, base_y + 26), (X0, base_y + 26)]
    slab(f"Terrain_Occluder_{r:02d}", occl, z - 0.0015, z, M_occ, C_HE, bevel=0)
    fresh = r >= NROW - 5
    rad = 0.016 if r == NROW - 1 else 0.0085
    # split the ridge into runs: 'hot' where there is energy, 'cold' baseline
    def cls(p):
        if p[3] < 0.035:
            return "cold"
        return "sub" if p[2] <= 125 else "hi"
    runs, cur, kind = [], [], None
    for p in pts:
        k = cls(p)
        if k != kind and cur:
            runs.append((kind, cur + [p])); cur = [cur[-1]]
        cur.append(p); kind = k
    runs.append((kind, cur))
    for j, (k, run) in enumerate(runs):
        if len(run) < 2:
            continue
        m = {"cold": M_ridge_old,
             "sub": M_ridge_sub if fresh or r >= 14 else M_sub_old,
             "hi": M_ridge_hi if fresh else M_hi_old}[k]
        tube(f"Terrain_Ridge_{r:02d}_{j:02d}_{k}", [(p[0], p[1], 0) for p in run], z + 0.001,
             rad if k != "cold" else 0.007, m, C_HE, res=2)
# grid: faint engraved frequency lines on the glass floor
for f in (30, 60, 120, 250, 500, 1000, 2000, 4000):
    rbox(f"Terrain_Grid_{f}", fx(f) - 0.5, wy0 + 24, 1, wh - 56, 0, 0.12, 0.125, M_grid, C_HE, bevel=0)


# --------------------------------------------------------------- controls
def knob(name, cx, cy, r, value):
    disc(f"{name}_Knurl", cx, cy, r, 0.06, 0.62, M_skirt, C_CT, bevel=0.02)
    disc(f"{name}_Cap", cx, cy, r * 0.74, 0.62, 0.70, M_cap, C_CT, bevel=0.03)
    ang = math.radians(135 + 270 * value)
    # pointer line from 30% to 92% of cap radius
    pts = [(cx + math.cos(ang) * r * 0.74 * k, cy + math.sin(ang) * r * 0.74 * k, 0) for k in (0.34, 0.9)]
    tube(f"{name}_Pointer", pts, 0.71, 0.028, M_pointer, C_CT, res=3)
    for i in range(11):  # engraved scale on chassis
        a = math.radians(135 + 27 * i)
        r0, r1 = r + 20, r + (30 if i % 5 == 0 else 26)
        p0 = (cx + math.cos(a) * r0, cy + math.sin(a) * r0, 0)
        p1 = (cx + math.cos(a) * r1, cy + math.sin(a) * r1, 0)
        tube(f"{name}_Tick{i}", [p0, p1], 0.40, 0.011, M_tick, C_CH, res=1)


vals = [m[1] for m in dc.MACROS] + [dc.OUTPUT[0]]
for x, v, lab in zip(KN_X, vals, ["WEIGHT", "BITE", "MOTION", "OUTPUT"]):
    knob(f"Knob_{lab}", x, KN_Y, KN_R, v)
for i, (y, s_) in enumerate(zip(BTN_Y, dc.SECTIONS)):
    rbox(f"Section_Button_{s_}", BTN_X, y, BTN_W, BTN_H, 8, 0.06, 0.30 if i == 0 else 0.44,
         M_btn_on if i == 0 else M_btn, C_CT, bevel=0.02)

# ------------------------------------------------------------- lighting
L = {}
L["n_key"] = area_light("Neutral_Softbox", (500, -400), 18, 16, 7000, "#FFFFFF", size_y=10)
aim(L["n_key"], (800, 500))
L["n_fill"] = area_light("Neutral_Fill", (1400, 1300), 14, 10, 2500, "#F4F6FF")
aim(L["n_fill"], (800, 500))
L["d_key"] = area_light("Dramatic_Grazing", (-700, 200), 3.2, 3.0, 4200, "#FFE6CC", size_y=12)
aim(L["d_key"], (700, 520))
L["d_cool"] = area_light("Dramatic_Cool", (2300, 900), 4.0, 4, 1600, "#AFC4FF")
aim(L["d_cool"], (1100, 600))
L["d_top"] = area_light("Dramatic_Top", (800, 500), 20, 6, 500, "#FFFFFF")


def set_mode(mode):
    neutral = mode == "neutral"
    for k, ob in L.items():
        on = k.startswith("n_") if neutral else k.startswith("d_")
        ob.hide_render = not on
    xui.world_color(xui.hex2lin("#6E7378") if neutral else xui.hex2lin("#030406"),
                    0.3 if neutral else 0.12)
    f = 0.7 if neutral else 1.0
    for m, s_ in ((M_ridge_sub, 6), (M_ridge_hi, 2.4), (M_ridge_old, 0.35), (M_pointer, 5), (M_sub_old, 1.6), (M_hi_old, 0.9)):
        m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = s_ * f


# --------------------------------------------------------- native overlay
def layout():
    texts, regions, arcs, widgets = [], [], [], []

    def tx(t, x, y, size, font="inter-medium", color=T["warm"], anchor="la", track=0, alpha=1.0, **kw):
        d = dict(t=t, x=x, y=y, size=size, font=font, color=color, anchor=anchor, track=track, alpha=alpha)
        d.update(kw); texts.append(d)

    # engraved brand (dark on titanium)
    tx("X", 28, 20, 34, "inter-display-black", T["engrave"])
    tx("BASS INSTRUMENT", 66, 30, 11, "inter-bold", T["engrave"], track=2.6)
    tx("SERIES ONE", 66, 47, 9, "inter-semibold", "#3E434A", track=2.2)
    # status display
    sx, sy, sw, sh = STATUS
    tx("DROP POINT", sx + 18, sy + 23, 14, "inter-semibold", T["warm"], "lm", track=1.2)
    tx("808", sx + 140, sy + 23, 10, "inter-bold", T["orange"], "lm", track=1)
    tx("A1  55.0 Hz", sx + 262, sy + 23, 13, "mono-medium", T["orange"], "lm")
    tx("MONO", sx + 400, sy + 23, 10, "inter-bold", T["warm"], "lm", track=1.2)
    tx("2× HQ", sx + 460, sy + 23, 10, "inter-bold", T["dim"], "lm", track=1.2)
    regions.append(dict(r=[sx + 390, sy + 6, 136, 34], kind="interactive", label="Voice / quality"))
    regions.append(dict(r=[sx + 10, sy + 6, 230, 34], kind="interactive", label="Preset name (prev/next)"))
    # browser (inside glass display, all native)
    bx, by, bw, bh = BR
    widgets.append(dict(type="rect", r=[bx + 14, by + 14, bw - 28, 32], radius=4, outline=T["dimglass"], outline_width=1))
    widgets.append(dict(type="icon", kind="search", x=bx + 32, y=by + 31, size=11, color=T["dim"]))
    tx("Search", bx + 46, by + 22, 12.5, "inter", T["dim"])
    tx("⌘F", bx + bw - 26, by + 23, 10, "mono", T["dimglass"], "ra")
    regions.append(dict(r=[bx + 14, by + 14, bw - 28, 32], kind="interactive", label="Search"))
    cx = bx + 14; cy = by + 58
    for c in dc.CATEGORIES:
        w = 12 + 7.0 * len(c)
        if cx + w > bx + bw - 14:
            cx = bx + 14; cy += 26
        on = c == dc.ACTIVE_CATEGORY
        widgets.append(dict(type="rect", r=[cx, cy, w, 20], radius=3,
                            color=T["orange"] if on else None, outline=None if on else T["dimglass"]))
        tx(c, cx + w / 2, cy + 10, 9.5, "inter-bold", "#160903" if on else T["dim"], "mm", track=0.8)
        cx += w + 5
    regions.append(dict(r=[bx + 14, by + 58, bw - 28, 46], kind="interactive", label="Category filter"))
    widgets.append(dict(type="line", pts=[(bx + 14, by + 116), (bx + bw - 14, by + 116)], color=T["dimglass"]))
    ROW0, ROWH = by + 124, 33
    for i, (name, cat, desc, fav) in enumerate(dc.PRESETS[:21]):
        y = ROW0 + i * ROWH
        if y + ROWH > by + bh - 56:
            break
        sel = i == dc.SELECTED
        if sel:
            widgets.append(dict(type="rect", r=[bx + 8, y, bw - 16, ROWH - 2], radius=3, color="#24140C"))
            widgets.append(dict(type="rect", r=[bx + 8, y, 3, ROWH - 2], radius=1, color=T["orange"]))
        tx(f"{i + 1:02d}", bx + 20, y + 16, 9.5, "mono", T["orange"] if sel else T["dimglass"], "lm")
        tx(name, bx + 46, y + 16, 13, "inter-semibold" if sel else "inter-medium", T["warm"] if sel else "#C9C4BA", "lm")
        tx(cat, bx + bw - 40, y + 16, 9, "inter-bold", T["orange"] if sel else T["dimglass"], "rm", track=0.8)
        widgets.append(dict(type="icon", kind="star_full" if fav else "star", x=bx + bw - 24, y=y + 16, size=10,
                            color=T["orange"] if fav else T["dimglass"]))
        last = y + ROWH
    regions.append(dict(r=[bx + 8, ROW0, bw - 16, last - ROW0], kind="interactive", label="Preset list"))
    widgets.append(dict(type="line", pts=[(bx + 14, by + bh - 50), (bx + bw - 14, by + bh - 50)], color=T["dimglass"]))
    for k, (kind, x) in enumerate((("chev_l", bx + 30), ("chev_r", bx + 66))):
        widgets.append(dict(type="rect", r=[x - 14, by + bh - 40, 28, 28], radius=4, outline=T["dimglass"]))
        widgets.append(dict(type="icon", kind=kind, x=x, y=by + bh - 26, size=10, color=T["warm"]))
    tx("4 / 48", bx + 96, by + bh - 26, 11, "mono", T["dim"], "lm")
    widgets.append(dict(type="rect", r=[bx + bw - 86, by + bh - 40, 72, 28], radius=4, outline=T["dimglass"]))
    tx("SAVE", bx + bw - 50, by + bh - 26, 10, "inter-bold", T["warm"], "mm", track=1.2)
    regions.append(dict(r=[bx + 14, by + bh - 42, 74, 32], kind="interactive", label="Prev / next"))
    regions.append(dict(r=[bx + bw - 86, by + bh - 42, 72, 32], kind="interactive", label="Save"))
    # window labels
    tx("SPECTRAL TERRAIN", wx0 + 22, wy0 + 20, 10, "inter-bold", T["dim"], track=2.0)
    tx("time →  front", wx0 + ww - 22, wy0 + 20, 9.5, "inter-semibold", T["dimglass"], "ra", track=1.0)
    for f, lab in ((30, "30"), (60, "60"), (120, "120"), (250, "250"), (500, "500"), (1000, "1k"), (2000, "2k"), (4000, "4k")):
        tx(lab, fx(f), wy0 + wh - 16, 9.5, "mono", T["orange"] if f <= 120 else T["dim"], "mm")
    tx("SUB", fx(40), wy0 + 50, 10, "inter-bold", T["orange"], "mm", track=1.6)
    tx("HARMONICS", fx(700), wy0 + 50, 10, "inter-bold", T["dim"], "mm", track=1.6)
    widgets.append(dict(type="scope", r=[wx0 + ww - 260, wy0 + 40, 230, 54], color=T["warm"], width=1.3,
                        alpha=0.85, cycles=2.0, harm=[1, 0.4, 0.15, 0.06]))
    regions.append(dict(r=list(WIN), kind="live", label="Hero: spectral terrain (time × freq × level)"))
    # knobs
    labels = ["WEIGHT", "BITE", "MOTION", "OUTPUT"]
    readouts = [m[2] for m in dc.MACROS] + [dc.OUTPUT[1]]
    for x, lab, ro in zip(KN_X, labels, readouts):
        tx(lab, x, KN_Y - KN_R - 44, 12, "inter-bold", T["engrave"], "mm", track=2.6)
        tx(ro, x, 897, 13, "mono-medium", T["orange"], "mm")
        regions.append(dict(c=[x, KN_Y, KN_R + 6], kind="interactive", label=lab.title()))
    for i, (y, s_) in enumerate(zip(BTN_Y, dc.SECTIONS)):
        tx(s_, BTN_X + 40, y + BTN_H / 2, 11.5, "inter-bold", T["engrave"], "lm", track=2.0)
        widgets.append(dict(type="led", x=BTN_X + 20, y=y + BTN_H / 2, r=3.6,
                            color=T["orange"] if i == 0 else "#3A2A22", on=i == 0))
        tx("›", BTN_X + BTN_W - 18, y + BTN_H / 2 - 1, 16, "inter-semibold", "#4A4F56", "mm")
    regions.append(dict(r=[BTN_X, BTN_Y[0], BTN_W, 4 * 64 + BTN_H], kind="interactive", label="Detail sections"))
    mx, my, mw, mh = MET
    for ch, lv in enumerate((0.66, 0.61)):
        for seg in range(24):
            yy = my + mh - 22 - (seg + 1) * 11
            on = seg / 24 < lv
            col = T["orange"] if seg >= 19 else T["warm"]
            widgets.append(dict(type="rect", r=[mx + 22 + ch * 26, yy, 18, 7], radius=1,
                                color=col if on else "#1B1E22", alpha=1 if on else 1))
    tx("L   R", mx + mw / 2, my + mh - 12, 9, "inter-bold", T["dim"], "mm", track=1)
    tx("OUT", mx + mw / 2, my + 14, 9, "inter-bold", T["dim"], "mm", track=1.6)
    regions.append(dict(r=list(MET), kind="live", label="Meters"))
    return dict(concept="B", name="INSTRUMENT", texts=texts, regions=regions, arcs=arcs, widgets=widgets,
                tagline="precision instrument · machined titanium · spectral terrain")


lay = layout()
for t in lay["texts"]:
    if t["color"] == "#160903":
        pass
with open(os.path.join(OUT, "layout.json"), "w") as f:
    json.dump(lay, f, indent=1)

for mode in ("neutral", "dramatic"):
    set_mode(mode)
    xui.render(os.path.join(OUT, f"raw_{mode}{'_preview' if PREVIEW else ''}.png"))
set_mode("neutral")
if not PREVIEW:
    xui.save_blend(os.path.join(OUT, "B_instrument.blend"))
print("done B")
