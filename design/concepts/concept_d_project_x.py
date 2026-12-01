"""
Concept D - PROJECT X  (approved layout, new identity; user direction 2026-11-30)

User: "The layout and everything of the UI is fine. The design looks horrible.
I liked the earlier white version better. Use the whites of picture 1 (tour
poster: paper grey + ink grey, heavy slab type, trefoil marks). Use the feel,
beige and palette of picture 2 (1960s IBM tape drive: putty enamel, brushed
steel frame, smoked brown glass, colour-coded square push-buttons, mechanical
counter). It should feel like a secret government project from the 60s."

Mapping
- Paper-grey (#E6E6E4) browser card with ink-grey (#565656) heavy type = poster.
- Putty enamel body, brushed-steel frames = tape-drive cabinet.
- The sound lives behind a smoked-glass porthole (the reel window), with an
  engraved X reticle on the glass: the brand mark IS the instrument's sight.
- Square IBM push-buttons, colour-coded per section; one lit = selected.
- Values in black mechanical-counter windows. Bakelite knobs, printed scales.
- No glow, no neon. Light = soft daylight, like the reference photo.

Run:  python concept_d_project_x.py [--preview]
"""
import os, sys, json, math
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "lib"))
import bpy, bmesh
import xui
from xui import coll, mat, rbox, disc, ring, rr_loop, circle_loop, slab, area_light, aim, P, ch_loop, cbox
import demo_content as dc

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "D_project_x")
FONTS = os.path.join(HERE, "..", "fonts")
PREVIEW = "--preview" in sys.argv
# --ui=up|down : runtime asset mode (Phase 6). Renders the static chassis at 2x with every key/chip in one
# state and WITHOUT live elements (membrane, reticle, knob pointers, selected row): those are drawn natively.
UI = next((a.split("=", 1)[1] for a in sys.argv if a.startswith("--ui=")), None)
UI_OUT = os.path.join(HERE, "..", "..", "Resources", "UI")
os.makedirs(OUT, exist_ok=True)

T = dict(paper="#E6E6E4", rule="#C4C4C0", ink="#565656", ink_dark="#3A3A3A", ink_soft="#8A8A86",
         putty="#D5CEBD", putty_dk="#B9B19E", steel="#A9A59B", glass="#2F2B27",
         counter="#171513", counter_txt="#F2EFE6",
         cream="#EDE6CF", teal="#3F9C91", red="#C2412F", blue="#6E9ACB", green="#2D7853", white="#F1F0EC",
         lamp="#F0A43A")

sc = xui.reset(samples=16 if PREVIEW else (96 if UI else 128))
if PREVIEW:
    sc.render.resolution_percentage = 40
if UI:
    sc.render.resolution_percentage = 200

C_CH = coll("Chassis"); C_BR = coll("PresetBrowser"); C_HE = coll("Hero"); C_CT = coll("Controls")

M_putty = mat("Enamel_Putty", T["putty"], rough=0.55, coat=0.15, coat_rough=0.4,
              bump=dict(kind="noise", scale=900, strength=0.03, detail=2))        # orange-peel enamel
M_putty_dk = mat("Enamel_Putty_Dark", T["putty_dk"], rough=0.6)
M_steel = mat("Steel_Brushed", T["steel"], rough=0.32, metal=1.0,
              bump=dict(kind="noise", scale=60, strength=0.05, stretch=(1, 60, 1), detail=4))
M_paper = mat("Paper_Panel", T["paper"], rough=0.8, bump=dict(kind="noise", scale=1500, strength=0.02, detail=2))
M_ink = mat("Ink_Plate", T["ink"], rough=0.7)
M_glass_floor = mat("Smoked_Interior", "#14110F", rough=0.9)
M_counter = mat("Counter_Black", T["counter"], rough=0.5)
M_membrane = mat("Oil_Membrane_Smoked", "#2A2118", rough=0.06, coat=1.0, coat_rough=0.01)
M_smoke = mat("Smoked_Glass", "#D8C6AE", rough=0.03, transmission=1.0, ior=1.5)
M_bakelite = mat("Bakelite_Black", "#141210", rough=0.28, coat=0.8, coat_rough=0.1,
                 bump=dict(kind="radial", ridges=28, strength=0.8))
M_knobcap = mat("Knob_Alu_Cap", "#C9C6BE", rough=0.3, metal=1.0, bump=dict(kind="concentric", scale=2400, strength=0.06))
M_pointer = mat("Knob_Pointer_Ink", "#1A1816", rough=0.5)
M_engrave = mat("Engraved_Line", "#2A2724", rough=0.8)
BTN = {k: mat(f"Button_{k}", T[k], rough=0.35, coat=0.6, coat_rough=0.1)
       for k in ("cream", "teal", "red", "blue", "green", "white")}
M_lamp = mat("Lamp_Amber", "#3A2408", rough=0.3, emit=T["lamp"], emit_strength=4)

# ------------------------------------------------------------------ layout (unchanged)
BR = (16, 16, 292, 968)
RC = (1212, 16, 372, 968)
CX0, CX1 = 324, 1196
HDR = (CX0, 16, CX1 - CX0, 64)
POOL_C, POOL_R = ((CX0 + CX1) // 2, 440), 300
WAVE = (CX0, 790, 428, 108)
SPEC = (CX0 + 444, 790, 428, 108)
SEC_Y = 914
KN_X, KN_Y, KN_R = 1294, [132, 300, 468], 52
OUT_C = (1272, 640)
MAP = (RC[0] + 16, 724, RC[2] - 32, 244)
Z0, ZC = 0.30, 0.50

# cabinet: putty enamel body, steel frames around every bay
slab("Cabinet_Putty", rr_loop(0, 0, 1600, 1000, 0), 0.0, Z0, M_putty, C_CH,
     holes=[circle_loop(*POOL_C, POOL_R + 12, 160)], bevel=0.02)
rbox("Cabinet_Underfloor", -10, -10, 1620, 1020, 0, -1.2, -1.0, M_glass_floor, C_CH, bevel=0)
# porthole: thick brushed-steel bezel + smoked glass over the membrane
ring("Porthole_Bezel", *POOL_C, POOL_R + 34, POOL_R + 2, Z0 - 0.02, Z0 + 0.20, M_steel, C_HE, bevel=0.03, seg=200)
# (smoke tint lives in the membrane material; a glass slab blocked the reflections that make it readable)

# browser = a sheet of poster paper in a steel frame
bx, by, bw, bh = BR
slab("Browser_SteelFrame", rr_loop(*BR, 6), Z0, ZC, M_steel, C_BR, holes=[rr_loop(bx + 8, by + 8, bw - 16, bh - 16, 3)], bevel=0.012)
rbox("Browser_Paper", bx + 8, by + 8, bw - 16, bh - 16, 3, Z0, ZC - 0.04, M_paper, C_BR, bevel=0.004)
rbox("Browser_SearchSlot", bx + 18, 120, bw - 36, 32, 2, ZC - 0.05, ZC - 0.035, M_counter, C_BR, bevel=0.002)
chips = []
cx, cy = bx + 18, 166
for c in dc.CATEGORIES:
    w = 16 + 7.4 * len(c)
    if cx + w > bx + bw - 18:
        cx = bx + 18; cy += 30
    chips.append((c, cx, cy, w))
    chip_on = (UI == "down") if UI else c == dc.ACTIVE_CATEGORY
    rbox(f"Chip_{c}", cx, cy, w, 24, 2, ZC - 0.04, ZC + (0.0 if chip_on else 0.03),
         BTN["red"] if chip_on else BTN["cream"], C_BR, bevel=0.006)
    cx += w + 6
ROW0, ROWH = 236, 34
sel_y = ROW0 + dc.SELECTED * ROWH
if not UI:
    rbox("Browser_SelectedBar", bx + 12, sel_y + 2, bw - 24, ROWH - 4, 1, ZC - 0.04, ZC - 0.035, M_ink, C_BR, bevel=0)

# control cabinet (right): putty panel in steel frame
slab("Controls_SteelFrame", rr_loop(*RC, 6), Z0, ZC, M_steel, C_CT, holes=[rr_loop(RC[0] + 8, RC[1] + 8, RC[2] - 16, RC[3] - 16, 3)], bevel=0.012)
wells = [circle_loop(KN_X, y, KN_R + 14) for y in KN_Y] + [circle_loop(*OUT_C, 30)]
slab("Controls_Panel", rr_loop(RC[0] + 8, RC[1] + 8, RC[2] - 16, RC[3] - 16, 3), Z0, ZC - 0.04, M_putty, C_CT, holes=wells, bevel=0.006)
for k, y in enumerate(KN_Y):
    disc(f"KnobWell_{k}", KN_X, y, KN_R + 14, Z0 - 0.04, Z0 + 0.02, M_putty_dk, C_CT, bevel=0.004)
disc("KnobWell_Output", *OUT_C, 30, Z0 - 0.04, Z0 + 0.02, M_putty_dk, C_CT, bevel=0.004)
rbox("Mapping_Paper", *MAP, 2, ZC - 0.04, ZC - 0.02, M_paper, C_CT, bevel=0.003)

# readout strip: steel console header (like the drive's control box)
rbox("Readout_Steel", *HDR, 4, Z0, ZC + 0.04, M_steel, C_CT, bevel=0.01)
# wave / spectrum: small smoked-glass CRT windows in steel
for r in (WAVE, SPEC):
    x, y, w, h = r
    slab(f"Scope_Frame_{x}", rr_loop(*r, 4), Z0, ZC, M_steel, C_HE, holes=[rr_loop(x + 10, y + 26, w - 20, h - 36, 3)], bevel=0.01)
    rbox(f"Scope_Glass_{x}", x + 10, y + 26, w - 20, h - 36, 3, Z0 - 0.04, Z0 + 0.02, M_counter, C_HE, bevel=0.002)
# section buttons: colour-coded square IBM keys
sec_w = (CX1 - CX0 - 4 * 8) / 5
SEC_COL = ["cream", "teal", "blue", "green", "red"]
for i, s_ in enumerate(dc.SECTIONS):
    x = CX0 + i * (sec_w + 8)
    pressed = (UI == "down") if UI else i == 0
    rbox(f"Section_{s_}", x, SEC_Y, sec_w, 44, 3, Z0, Z0 + (0.06 if pressed else 0.16), BTN[SEC_COL[i]], C_CT, bevel=0.012)
    disc(f"Section_{s_}_Lamp", x + 14, SEC_Y + 22, 4, Z0 + 0.06, Z0 + 0.08 if pressed else Z0 + 0.17,
         M_lamp if pressed else M_engrave, C_CT, bevel=0.0)


# ------------------------------------------------------------ membrane (behind the glass)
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
if not UI:
    C_HE.objects.link(memb)

if not UI:
    M_reticle = mat("Reticle_Etch", "#D9CDB4", rough=0.6, emit="#D9CDB4", emit_strength=0.15)
    # engraved X reticle on the glass + range rings (the brand as the instrument's sight)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        pts = [(POOL_C[0] + math.cos(a) * rr, POOL_C[1] + math.sin(a) * rr, 0) for rr in (26, POOL_R - 6)]
        xui.tube(f"Reticle_X_{k}", pts, Z0 + 0.065, 0.006, M_reticle, coll("Brand"), res=2)
    for rr in (POOL_R * 0.33, POOL_R * 0.66):
        ring(f"Reticle_Ring_{int(rr)}", *POOL_C, rr + 0.5, rr - 0.5, Z0 + 0.06, Z0 + 0.065, M_reticle, coll("Brand"), bevel=0, seg=200)

# the X also continues out through the cabinet as engraved lines
for k in range(4):
    a = math.radians(45 + 90 * k)
    dx, dy = math.cos(a), math.sin(a)
    r0 = POOL_R + 36
    r1 = min((POOL_C[1] - (HDR[1] + HDR[3] + 14)) / abs(dy), (WAVE[1] - 14 - POOL_C[1]) / abs(dy),
             (POOL_C[0] - CX0 - 10) / abs(dx))
    pts = [(POOL_C[0] + dx * r0, POOL_C[1] + dy * r0, 0), (POOL_C[0] + dx * r1, POOL_C[1] + dy * r1, 0)]
    xui.tube(f"Cabinet_XEngrave_{k}", pts, Z0 + 0.002, 0.03, M_engrave, coll("Brand"), res=2)


# ------------------------------------------------------------ knobs: bakelite + aluminium cap
def knob(name, cx, cy, r, value):
    disc(f"{name}_Bakelite", cx, cy, r, Z0, 0.92, M_bakelite, C_CT, bevel=0.03)
    disc(f"{name}_AluCap", cx, cy, r * 0.62, 0.92, 0.96, M_knobcap, C_CT, bevel=0.008)
    ang = math.radians(135 + 270 * value)
    pts = [(cx + math.cos(ang) * r * 0.62 * k, cy + math.sin(ang) * r * 0.62 * k, 0) for k in (0.15, 0.95)]
    if not UI:
        xui.tube(f"{name}_Pointer", pts, 0.965, 0.022, M_pointer, C_CT, res=2)


for (lab, v, _), y in zip(dc.MACROS, KN_Y):
    knob(f"Macro_{lab}", KN_X, y, KN_R, v)
knob("Global_Output", *OUT_C, 22, dc.OUTPUT[0])


def screw(name, cx, cy, z):
    disc(name, cx, cy, 5, z, z + 0.04, M_steel, C_CH, bevel=0.01)
    rbox(name + "_Slot", cx - 4, cy - 0.8, 8, 1.6, 0, z + 0.04, z + 0.045, M_engrave, C_CH, bevel=0)


for name, (x, y, w, h) in (("Browser", BR), ("Controls", RC)):
    for k, (px, py) in enumerate(((x + 4, y + 4), (x + w - 4, y + 4), (x + 4, y + h - 4), (x + w - 4, y + h - 4))):
        pass
for k in range(8):  # bezel screws
    a = math.radians(22.5 + 45 * k)
    screw(f"Bezel_Screw_{k}", POOL_C[0] + math.cos(a) * (POOL_R + 18), POOL_C[1] + math.sin(a) * (POOL_R + 18), Z0 + 0.20)

# ------------------------------------------------------------- brand X (heavy slab, ink-painted steel)
M_logo = mat("Brand_X_InkSteel", "#3C3C3C", rough=0.5, metal=0.2)
cu = bpy.data.curves.new("Brand_X", "FONT")
cu.body = "X"
cu.font = bpy.data.fonts.load(os.path.join(FONTS, "AlfaSlabOne-Regular.ttf"), check_existing=True)
cu.size = 104 / 0.70 * xui.S
cu.align_x = "CENTER"; cu.align_y = "CENTER"
cu.extrude = 0.05; cu.bevel_depth = 0.01; cu.bevel_resolution = 1
lx, ly = P(bx + 82, 70)
logo = bpy.data.objects.new("Brand_X", cu); logo.location = (lx, ly, ZC - 0.04 + 0.06)
logo.data.materials.append(M_logo); coll("Brand").objects.link(logo)

# ------------------------------------------------------------- light: soft daylight, like the reference photo
key = area_light("Daylight_Window", (200, -900), 16, 26, 5600, "#FFF8EC", size_y=14)
aim(key, (800, 500))
fill = area_light("Daylight_Bounce", (1500, 1400), 10, 20, 1800, "#F4F1EA")
aim(fill, (800, 500))
STRIPE, M_STRIPE = xui.stripe_light("Glossy_StripeDome", POOL_C, 9.0, 26, 2.5, 0.9, "#FFF4E2", sharp=8.0)
xui.world_color(xui.hex2lin("#EDEBE6"), 0.35)


# --------------------------------------------------------- native overlay
def layout():
    texts, regions, arcs, widgets = [], [], [], []

    def tx(t, x, y, size, font="plex-med", color=T["ink"], anchor="la", track=0, alpha=1.0, **kw):
        d = dict(t=t, x=x, y=y, size=size, font=font, color=color, anchor=anchor, track=track, alpha=alpha)
        d.update(kw); texts.append(d)

    def label(t, x, y, anchor="la", color=T["ink"]):   # stencil-ish section label, one style everywhere
        tx(t, x, y, 10, "plex-bold", color, anchor, track=2.0)

    def counter(x, y, w, h, text, size=15):            # mechanical counter window
        widgets.append(dict(type="rect", r=[x, y, w, h], radius=1, color=T["counter"], outline="#000000"))
        n = len(text); cw = (w - 8) / n
        for k, ch in enumerate(text):
            if k:
                widgets.append(dict(type="line", pts=[(x + 4 + k * cw, y + 3), (x + 4 + k * cw, y + h - 3)], color="#2E2B27"))
            tx(ch, x + 4 + (k + 0.5) * cw, y + h / 2, size, "plex-semi", T["counter_txt"], "mm")

    # browser (poster sheet)
    regions.append(dict(r=[bx + 20, 20, 120, 90], kind="interactive", label="X mark (about)"))
    tx("SEARCH", bx + 30, 136, 11, "plex-semi", "#9D978C", "lm", track=1.5)
    regions.append(dict(r=[bx + 18, 120, bw - 36, 32], kind="interactive", label="Search"))
    for c, x, y, w in chips:
        on = c == dc.ACTIVE_CATEGORY
        tx(c, x + w / 2, y + (13 if on else 11), 9.5, "plex-bold", T["white"] if on else T["ink_dark"], "mm", track=0.6)
    regions.append(dict(r=[bx + 18, 166, bw - 36, 54], kind="interactive", label="Category filter"))
    for i, (name, cat, desc, fav) in enumerate(dc.PRESETS[:22]):
        y = ROW0 + i * ROWH
        if y + ROWH > 918:
            break
        sel = i == dc.SELECTED
        tx(name.upper(), bx + 24, y + 17, 13, "plex-bold", T["paper"] if sel else T["ink"], "lm", track=0.4)
        if fav:
            widgets.append(dict(type="icon", kind="trefoil", x=bx + bw - 30, y=y + 17, size=12,
                                color=T["paper"] if sel else T["ink"]))
        if not sel and i < 21:
            widgets.append(dict(type="line", pts=[(bx + 18, y + ROWH), (bx + bw - 18, y + ROWH)], color=T["rule"]))
        last = y + ROWH
    regions.append(dict(r=[bx + 12, ROW0, bw - 24, last - ROW0], kind="interactive", label="Preset list"))
    for kind, x in (("chev_l", bx + 34), ("chev_r", bx + 68)):
        widgets.append(dict(type="rect", r=[x - 14, 936, 28, 28], radius=1, color=T["ink"]))
        widgets.append(dict(type="icon", kind=kind, x=x, y=950, size=9, color=T["paper"]))
    for k in range(5):
        widgets.append(dict(type="icon", kind="trefoil", x=bx + 116 + k * 22, y=950, size=12, color=T["ink"]))
    widgets.append(dict(type="rect", r=[bx + bw - 48, 936, 28, 28], radius=1, color=T["ink"]))
    widgets.append(dict(type="icon", kind="plus", x=bx + bw - 34, y=950, size=10, color=T["paper"]))
    regions.append(dict(r=[bx + 18, 934, 66, 32], kind="interactive", label="Prev / next"))
    regions.append(dict(r=[bx + bw - 50, 934, 32, 32], kind="interactive", label="Save"))

    # readout strip
    hx, hy, hw, hh = HDR
    label("PRESET", hx + 18, hy + 12, color=T["ink_dark"])
    tx("DROP POINT", hx + 18, hy + 42, 19, "slab", T["ink_dark"], "lm", track=0.5)
    widgets.append(dict(type="rect", r=[hx + 178, hy + 32, 40, 20], radius=1, color=T["red"]))
    tx("808", hx + 198, hy + 42, 10, "plex-bold", T["white"], "mm", track=0.8)
    label("NOTE", hx + 300, hy + 12, color=T["ink_dark"])
    counter(hx + 300, hy + 28, 150, 28, "A1 55.0Hz", 14)
    label("VOICE", hx + 520, hy + 12, color=T["ink_dark"])
    label("QUALITY", hx + 682, hy + 12, color=T["ink_dark"])
    for x, opts, on, col in ((hx + 520, ("MONO", "POLY"), 0, T["blue"]), (hx + 682, ("1×", "2×", "4×"), 1, T["teal"])):
        for k, o in enumerate(opts):
            w = 64 if len(opts) == 2 else 44
            ox = x + k * (w + 4)
            widgets.append(dict(type="rect", r=[ox, hy + 28, w, 28], radius=2,
                                color=col if k == on else T["white"], outline="#8E897E"))
            tx(o, ox + w / 2, hy + 42, 10.5, "plex-bold", T["white"] if k == on else T["ink_dark"], "mm", track=0.6)
    regions.append(dict(r=[hx + 8, hy + 8, 280, hh - 16], kind="interactive", label="Preset (click to browse)"))
    regions.append(dict(r=[hx + 516, hy + 24, 320, 36], kind="interactive", label="Voice / quality"))
    regions.append(dict(r=[hx + 296, hy + 24, 160, 36], kind="live", label="Note / Hz"))

    regions.append(dict(c=[*POOL_C, POOL_R + 30], kind="live", label="Hero: membrane behind smoked glass"))
    for (x, y, w, h), name in ((WAVE, "WAVE"), (SPEC, "SPECTRUM")):
        label(name, x + 12, y + 8, color=T["ink_dark"])
        regions.append(dict(r=[x, y, w, h], kind="live", label=name.title()))
    widgets.append(dict(type="scope", r=[WAVE[0] + 18, WAVE[1] + 32, WAVE[2] - 36, 56], color="#E9E2CF", width=1.4,
                        alpha=0.95, cycles=2.0, harm=[1, 0.35, 0.12, 0.05]))
    widgets.append(dict(type="spectrum", r=[SPEC[0] + 18, SPEC[1] + 34, SPEC[2] - 36, 52], color="#E9E2CF",
                        sub_color=T["lamp"], alpha=0.9))
    tx("SUB", SPEC[0] + SPEC[2] - 12, SPEC[1] + 8, 10, "plex-bold", T["red"], "ra", track=2.0)
    for i, s_ in enumerate(dc.SECTIONS):
        x = CX0 + i * (sec_w + 8)
        dark_txt = SEC_COL[i] in ("cream", "white")
        tx(s_, x + sec_w / 2 + 8, SEC_Y + 22 + (0 if i else 1), 11, "plex-bold",
           T["ink_dark"] if dark_txt else T["white"], "mm", track=1.6)
    regions.append(dict(r=[CX0, SEC_Y, CX1 - CX0, 44], kind="interactive", label="Detail sections"))

    # controls
    label("MACROS", RC[0] + 22, 30, color=T["ink_dark"])
    for (lab, v, val), y in zip(dc.MACROS, KN_Y):
        for k in range(11):  # printed scale ticks
            a = math.radians(135 + 27 * k)
            r0, r1 = KN_R + 16, KN_R + (26 if k % 5 == 0 else 21)
            widgets.append(dict(type="line", pts=[(KN_X + math.cos(a) * r0, y + math.sin(a) * r0),
                                                  (KN_X + math.cos(a) * r1, y + math.sin(a) * r1)],
                                color=T["ink_dark"], width=1.6))
        arcs.append(dict(cx=KN_X, cy=y, r=KN_R + 19, width=2.6, value=v, color=T["red"], track=None))
        tx(lab, 1380, y - 16, 18, "slab", T["ink_dark"], track=1.0)
        counter(1380, y + 6, 96, 30, val.rjust(4), 16)
        regions.append(dict(c=[KN_X, y, KN_R + 26], kind="interactive", label=lab.title()))
    label("OUTPUT", RC[0] + 22, 578, color=T["ink_dark"])
    arcs.append(dict(cx=OUT_C[0], cy=OUT_C[1], r=36, width=2.2, value=dc.OUTPUT[0], color=T["red"], track=None))
    counter(1320, 626, 104, 28, dc.OUTPUT[1].replace(" ", ""), 14)
    regions.append(dict(c=[*OUT_C, 38], kind="interactive", label="Output"))
    for k, lv in enumerate((0.64, 0.60)):
        widgets.append(dict(type="meter_h", r=[1440, 630 + k * 12, 124, 6], level=lv, color=T["ink_dark"], track="#B8B09D"))
    regions.append(dict(r=[1434, 624, 136, 30], kind="live", label="Meters"))
    mx, my, mw, mh = MAP
    label("WEIGHT  CONTROLS", mx + 14, my + 12, color=T["ink_dark"])
    widgets.append(dict(type="line", pts=[(mx + 14, my + 34), (mx + mw - 14, my + 34)], color=T["ink"], width=1.5))
    for k, (a, b) in enumerate((("SUB LEVEL", "-6 → +3 dB"), ("BODY HARMONICS", "0 → 22 %"),
                                ("AMP DECAY", "0.8 → 1.6 s"))):
        yy = my + 60 + k * 38
        tx(a, mx + 14, yy, 11.5, "plex-semi", T["ink"], "lm", track=0.6)
        tx(b, mx + mw - 14, yy, 12, "plex-bold", T["ink_dark"], "rm")
        widgets.append(dict(type="line", pts=[(mx + 14, yy + 19), (mx + mw - 14, yy + 19)], color=T["rule"]))
    widgets.append(dict(type="rect", r=[mx + 14, my + mh - 48, 130, 32], radius=2, color=T["red"]))
    tx("RESET MACRO", mx + 79, my + mh - 32, 10, "plex-bold", T["white"], "mm", track=1.2)
    regions.append(dict(r=list(MAP), kind="interactive", label="Macro mapping (visible, resettable)"))
    return dict(concept="D", name="PROJECT X", texts=texts, regions=regions, arcs=arcs, widgets=widgets,
                modes=["final"], tagline="1960s classified instrument: poster paper, putty enamel, steel, smoked glass")


with open(os.path.join(OUT, "layout.json" if not UI else "layout_ui_unused.json"), "w") as f:
    json.dump(layout(), f, indent=1)

if UI:
    os.makedirs(UI_OUT, exist_ok=True)
    xui.render(os.path.join(UI_OUT, f"bg_{UI}.png"))
    print("done UI", UI)
    sys.exit(0)
xui.render(os.path.join(OUT, f"raw_final{'_preview' if PREVIEW else ''}.png"))
if not PREVIEW:
    xui.save_blend(os.path.join(OUT, "D_project_x.blend"))
print("done D")
