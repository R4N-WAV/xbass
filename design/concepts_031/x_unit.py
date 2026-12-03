"""X 0.3.1 - photoreal 1960s instrument concepts (Blender/Cycles), three finishes of one layout.

Run:  python3 x_unit.py <variant A|B|C> <out.png> [samples]

Camera: orthographic, straight on, 1600 x 1000 px = the plugin window, 1 px = 0.01 Blender units (same contract as
design/concepts/lib/xui.py), so every rendered control sits exactly where the native control will be.
Blender renders the physical unit only (case, panel, engraved legends, knobs, glass, V-FLUX liquid, CRT tubes, wear).
Changing content (preset names, readouts, traces) is drawn natively on top (compose.py), as in the plugin.
"""
import bpy, bmesh, math, os, sys, random
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_B = os.path.join(HERE, "..", "fonts", "xpantograph", "XPantograph-Bold.ttf")
FONT_R = os.path.join(HERE, "..", "fonts", "xpantograph", "XPantograph-Regular.ttf")
W, H, S = 1600, 1000, 0.01
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
VAR = args[0] if args else "A"
OUT = args[1] if len(args) > 1 else os.path.join(HERE, f"concept_{VAR}.png")
SAMPLES = int(args[2]) if len(args) > 2 else 96
random.seed(31)
VIEW = os.environ.get("XUNIT_VIEW", "ortho")    # ortho (UI layout) | room (unit placed in a room) | hero (3/4 product shot)
FLUX = os.environ.get("XUNIT_FLUX", "brown")    # V-FLUX material direction: obsidian | amber | bronze | brown

# ------------------------------------------------------------------------------------------------ palette (current X)
PAL = dict(paper="#E6E6E4", cream="#EDE6CF", ink="#565656", inkDark="#3A3A3A", teal="#3F9C91", red="#C2412F",
           blue="#6E9ACB", green="#2D7853", lamp="#F0A43A", smoke="#2A2118", white="#F1F0EC")

# per-variant finish: the same palette, aged into real hardware colours
FIN = {   # A laboratory / B broadcast / C field
    "A": dict(case="#D8D3C4", case_hammer=False, panel="#34322F", panel_hammer=True, legend="#ECE7D6", knob="#161412",
              knobcap="alu", pointer="#F1EDE0", trim="chrome", form="rack", sub=None),
    "B": dict(case="#2E2C29", case_hammer=True, panel="#DEDACB", panel_hammer=False, legend="#2F2D2A", knob="#E6DFC9",
              knobcap="ivory", pointer="#C2412F", trim="chrome", form="cabinet", sub="#2A2118"),
    "C": dict(case="#D8D3C4", case_hammer=False, panel="#4A7873", panel_hammer=True, legend="#EDE6CF", knob="#171513",
              knobcap="black", pointer="#EDE6CF", trim="steel", form="field", sub=None),
    # P: the X palette as real 1960s console hardware (reference: the user's IBM tape-console photo): warm light-grey
    # enamel in two tones, brushed stainless frame and cheeks, black details, keys in cream/teal/red/blue/green/white
    "P": dict(case="#A9A59D", case_hammer=False, case_metal=True, panel="#D3CEC2", band="#C2BCAF", panel_hammer=False,
              legend="#3B3835", knob="#151312", knobcap="alu", pointer="#F1EDE0", trim="steel", form="console", sub=None,
              keys=dict(cream="#EAE2C8", teal="#3FA096", red="#C8413A", blue="#5C8DC8", green="#2E6D50", white="#EDEDEA")),
}[VAR]
if "keys" in FIN: PAL.update(FIN["keys"])

def P(x, y): return (x * S, (H - y) * S)

def hex2lin(h):
    h = h.lstrip("#"); c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in c)

# ------------------------------------------------------------------------------------------------ scene
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = SAMPLES
sc.cycles.use_adaptive_sampling = True; sc.cycles.use_denoising = True
sc.cycles.max_bounces = 10; sc.cycles.transmission_bounces = 10; sc.cycles.glossy_bounces = 6
sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = W, H, 100
sc.render.image_settings.file_format = "PNG"
sc.view_settings.view_transform = "AgX"
try: sc.view_settings.look = "AgX - Medium High Contrast"
except TypeError: pass
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
cam.data.type = "ORTHO"; cam.data.ortho_scale = W * S; cam.location = (W * S / 2, H * S / 2, 40)
sc.collection.objects.link(cam); sc.camera = cam
sc.world = bpy.data.worlds.new("W"); sc.world.use_nodes = True
sc.world.node_tree.nodes["Background"].inputs[0].default_value = (*hex2lin("#8a8680"), 1)
sc.world.node_tree.nodes["Background"].inputs[1].default_value = 1.0
# studio environment: dark overhead (flat glossy faces stay dark and readable), bright soft horizon (bevels, chrome,
# glass and the liquid's waves pick up real reflections)
_wn, _wl = sc.world.node_tree.nodes, sc.world.node_tree.links
_tc = _wn.new("ShaderNodeTexCoord"); _sep = _wn.new("ShaderNodeSeparateXYZ"); _ramp = _wn.new("ShaderNodeValToRGB")
_wl.new(_tc.outputs["Generated"], _sep.inputs[0]); _wl.new(_sep.outputs["Z"], _ramp.inputs[0])
_ramp.color_ramp.elements[0].position = 0.0; _ramp.color_ramp.elements[0].color = (0.55, 0.53, 0.50, 1)
_ramp.color_ramp.elements[1].position = 0.55; _ramp.color_ramp.elements[1].color = (0.075, 0.074, 0.072, 1)
_e = _ramp.color_ramp.elements.new(0.18); _e.color = (0.30, 0.29, 0.28, 1)
_wl.new(_ramp.outputs["Color"], _wn["Background"].inputs[0])

def link(ob): sc.collection.objects.link(ob); return ob

# ------------------------------------------------------------------------------------------------ materials
def nodes(m): return m.node_tree.nodes, m.node_tree.links

def principled(name, base, rough=0.5, metal=0.0, coat=0.0, transmission=0.0, ior=1.45, emit=None, emit_strength=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True
    n, l = nodes(m); b = n["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*hex2lin(base), 1)
    b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metal
    b.inputs["Coat Weight"].default_value = coat; b.inputs["Transmission Weight"].default_value = transmission
    b.inputs["IOR"].default_value = ior
    if emit: b.inputs["Emission Color"].default_value = (*hex2lin(emit), 1); b.inputs["Emission Strength"].default_value = emit_strength
    return m

def worn_paint(name, base, rough=0.42, hammer=False, wear=1.0, under="#8d8a84"):
    """Enamel over steel: edges chipped to metal (bevel-normal edge mask x noise), scratches, grime, hammertone."""
    m = principled(name, base, rough, coat=0.25)
    n, l = nodes(m); b = n["Principled BSDF"]
    tc = n.new("ShaderNodeTexCoord")
    # edge mask: difference between rounded (bevel) normal and true normal
    bev = n.new("ShaderNodeBevel"); bev.inputs["Radius"].default_value = 0.035
    geo = n.new("ShaderNodeNewGeometry")
    dot = n.new("ShaderNodeVectorMath"); dot.operation = "DOT_PRODUCT"
    l.new(bev.outputs[0], dot.inputs[0]); l.new(geo.outputs["Normal"], dot.inputs[1])
    edge = n.new("ShaderNodeMapRange"); edge.inputs[1].default_value = 0.999; edge.inputs[2].default_value = 0.93
    l.new(dot.outputs["Value"], edge.inputs[0])
    nz = n.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 9.0; nz.inputs["Detail"].default_value = 8.0
    l.new(tc.outputs["Object"], nz.inputs["Vector"])
    chip = n.new("ShaderNodeMath"); chip.operation = "MULTIPLY"
    l.new(edge.outputs[0], chip.inputs[0]); l.new(nz.outputs["Fac"], chip.inputs[1])
    thr = n.new("ShaderNodeMapRange"); thr.inputs[1].default_value = 0.30 / max(wear, 0.1); thr.inputs[2].default_value = 0.42 / max(wear, 0.1)
    l.new(chip.outputs[0], thr.inputs[0])
    # grime / handling: large soft noise darkens and roughens
    g = n.new("ShaderNodeTexNoise"); g.inputs["Scale"].default_value = 1.6; g.inputs["Detail"].default_value = 3.0
    l.new(tc.outputs["Object"], g.inputs["Vector"])
    grime = n.new("ShaderNodeMix"); grime.data_type = "RGBA"; grime.blend_type = "MULTIPLY"
    grime.inputs["Factor"].default_value = 0.22 * wear
    grime.inputs[6].default_value = (*hex2lin(base), 1); l.new(g.outputs["Color"], grime.inputs[7])
    paint = n.new("ShaderNodeMix"); paint.data_type = "RGBA"
    l.new(thr.outputs[0], paint.inputs["Factor"]); l.new(grime.outputs[2], paint.inputs[6]); paint.inputs[7].default_value = (*hex2lin(under), 1)
    l.new(paint.outputs[2], b.inputs["Base Color"])
    met = n.new("ShaderNodeMath"); met.operation = "MULTIPLY"; met.inputs[1].default_value = 0.9
    l.new(thr.outputs[0], met.inputs[0]); l.new(met.outputs[0], b.inputs["Metallic"])
    # scratches: long stretched noise, thresholded -> roughness and slight brightening
    sm = n.new("ShaderNodeMapping"); sm.inputs["Scale"].default_value = (2.0, 60.0, 1.0); sm.inputs["Rotation"].default_value = (0, 0, 0.5)
    l.new(tc.outputs["Object"], sm.inputs["Vector"])
    sn = n.new("ShaderNodeTexNoise"); sn.inputs["Scale"].default_value = 6.0; sn.inputs["Detail"].default_value = 2.0
    l.new(sm.outputs[0], sn.inputs["Vector"])
    sr = n.new("ShaderNodeMapRange"); sr.inputs[1].default_value = 0.62; sr.inputs[2].default_value = 0.66
    sr.inputs[3].default_value = rough; sr.inputs[4].default_value = min(0.9, rough + 0.3 * wear)
    l.new(sn.outputs["Fac"], sr.inputs[0]); l.new(sr.outputs[0], b.inputs["Roughness"])
    if hammer:   # hammertone: voronoi dimples in the normal
        v = n.new("ShaderNodeTexVoronoi"); v.inputs["Scale"].default_value = 55.0
        l.new(tc.outputs["Object"], v.inputs["Vector"])
        bp = n.new("ShaderNodeBump"); bp.inputs["Strength"].default_value = 0.18; bp.inputs["Distance"].default_value = 0.02
        l.new(v.outputs["Distance"], bp.inputs["Height"]); l.new(bp.outputs[0], b.inputs["Normal"])
    return m

def metal(name, base="#c9c9c6", rough=0.18, smudge=0.25):
    m = principled(name, base, rough, metal=1.0)
    n, l = nodes(m); b = n["Principled BSDF"]
    tc = n.new("ShaderNodeTexCoord")
    nz = n.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 14.0; nz.inputs["Detail"].default_value = 6.0
    l.new(tc.outputs["Object"], nz.inputs["Vector"])
    mr = n.new("ShaderNodeMapRange"); mr.inputs[3].default_value = rough; mr.inputs[4].default_value = rough + smudge
    l.new(nz.outputs["Fac"], mr.inputs[0]); l.new(mr.outputs[0], b.inputs["Roughness"])
    return m

def bakelite(name, base, rough=0.28):
    m = principled(name, base, rough, coat=0.6)
    n, l = nodes(m); b = n["Principled BSDF"]
    tc = n.new("ShaderNodeTexCoord"); nz = n.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 30.0
    l.new(tc.outputs["Object"], nz.inputs["Vector"])
    mr = n.new("ShaderNodeMapRange"); mr.inputs[3].default_value = rough; mr.inputs[4].default_value = rough + 0.25
    l.new(nz.outputs["Fac"], mr.inputs[0]); l.new(mr.outputs[0], b.inputs["Roughness"])
    return m

M = dict(
    case=metal("case_steel", FIN["case"], 0.38, 0.12) if FIN.get("case_metal") else worn_paint("case", FIN["case"], hammer=FIN["case_hammer"], wear=1.8),
    band=worn_paint("band", FIN.get("band", "#000000"), rough=0.5, wear=1.1),
    panel=worn_paint("panel", FIN["panel"], rough=0.5, hammer=FIN["panel_hammer"], wear=1.3),
    legend=principled("legend", FIN["legend"], 0.55),
    legend_shadow=principled("legend_shadow", "#0d0c0b", 0.9),
    chrome=metal("chrome", "#d9d8d4", 0.24, 0.10) if FIN["trim"] == "chrome" else metal("steel", "#aeaca7", 0.34, 0.10),   # satin nickel / steel
    alu=metal("alu", "#cfcdc8", 0.28, 0.06),
    screw=metal("screw", "#b8b6b0", 0.25, 0.3),
    knob=bakelite("knob", FIN["knob"]),
    cap=metal("cap", "#cbc9c3", 0.24, 0.05) if FIN["knobcap"] == "alu" else bakelite("cap", "#efe9d6" if FIN["knobcap"] == "ivory" else "#232120", 0.35),
    sub=worn_paint("subpanel", FIN["sub"] or "#000000", rough=0.45, wear=1.0),
    legend_light=principled("legend_light", "#ECE7D6", 0.55),
    glass=principled("glass", "#ffffff", 0.03, transmission=1.0, ior=1.47),
    vflux=None,
    crt=principled("crt", "#0c1a12", 0.06, coat=1.0, emit="#3fd07e", emit_strength=0.02),
    crt_face=principled("crt_face", "#09140e", 0.35, emit="#1c5a36", emit_strength=0.08),
    window=principled("window", "#0e0d0b", 0.08, coat=1.0),
    rubber=principled("rubber", "#121110", 0.8),
    red=principled("key_red", PAL["red"], 0.3, coat=0.5), teal=principled("key_teal", PAL["teal"], 0.3, coat=0.5),
    blue=principled("key_blue", PAL["blue"], 0.3, coat=0.5), green=principled("key_green", PAL["green"], 0.3, coat=0.5),
    creamkey=principled("key_cream", PAL["cream"], 0.3, coat=0.5),
    whitekey=principled("key_white", PAL["white"], 0.3, coat=0.5),
    lamp=principled("lamp", PAL["lamp"], 0.2, emit=PAL["lamp"], emit_strength=6.0),
    dial=principled("dial", "#e9e1c8", 0.6),
    needle=principled("needle", "#1b1a18", 0.4),
    pointer=principled("pointer", FIN["pointer"], 0.4),
)

def flux_material(kind):
    """V-FLUX directions. obsidian: black liquid with an oil-film iridescence where it moves. amber: deep translucent
    liquid glowing from below. bronze: liquid metal. brown: the first concept (rejected)."""
    if kind == "obsidian":
        m = principled("vflux", "#060509", 0.035, coat=0.0)
        b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Thin Film Thickness"].default_value = 520.0; b.inputs["Thin Film IOR"].default_value = 1.38
        b.inputs["Specular IOR Level"].default_value = 0.9
        return m
    if kind == "amber":
        m = principled("vflux", "#d0863a", 0.02, transmission=1.0, ior=1.36)
        return m
    if kind == "bronze":
        return principled("vflux", "#9b6b47", 0.09, metal=1.0)
    if kind == "pearl":   # rheoscopic: suspended mica in a dark liquid makes every current visible as a silky shimmer
        m = principled("vflux", "#161311", 0.06, coat=1.0)
        n, l = nodes(m); b = n["Principled BSDF"]
        tc = n.new("ShaderNodeTexCoord")
        mp = n.new("ShaderNodeMapping"); vx, vy = P(762, 440); mp.inputs["Location"].default_value = (-vx, -vy, 0.0)   # centred on the vessel
        l.new(tc.outputs["Object"], mp.inputs["Vector"])
        wv = n.new("ShaderNodeTexNoise"); wv.inputs["Scale"].default_value = 0.55
        wv.inputs["Distortion"].default_value = 7.5; wv.inputs["Detail"].default_value = 8.0; wv.inputs["Roughness"].default_value = 0.55
        l.new(mp.outputs[0], wv.inputs["Vector"])   # strongly distorted noise = marbled streaks, like mica tracing currents
        ramp = n.new("ShaderNodeValToRGB"); ramp.color_ramp.elements[0].position = 0.42; ramp.color_ramp.elements[1].position = 0.72
        l.new(wv.outputs["Fac"], ramp.inputs[0])
        mix = n.new("ShaderNodeMix"); mix.data_type = "RGBA"
        mix.inputs[6].default_value = (*hex2lin("#141110"), 1); mix.inputs[7].default_value = (*hex2lin("#cfc6b6"), 1)
        l.new(ramp.outputs["Color"], mix.inputs["Factor"]); l.new(mix.outputs[2], b.inputs["Base Color"])
        met = n.new("ShaderNodeMath"); met.operation = "MULTIPLY"; met.inputs[1].default_value = 0.85
        l.new(ramp.outputs["Color"], met.inputs[0]); l.new(met.outputs[0], b.inputs["Metallic"])
        b.inputs["Roughness"].default_value = 0.22
        b.inputs["Thin Film Thickness"].default_value = 300.0; b.inputs["Thin Film IOR"].default_value = 1.45
        return m
    return principled("vflux", "#5a3519", 0.10, coat=1.0)
M["vflux"] = flux_material(FLUX)
def flux_floor():
    """The vessel floor: for a translucent V-FLUX it glows from below in slow, uneven veins (the 'source')."""
    m = principled("vfloor", "#0b0806", 0.6)
    if FLUX != "amber": return m
    n, l = nodes(m); b = n["Principled BSDF"]
    tc = n.new("ShaderNodeTexCoord"); nz = n.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 1.1
    nz.inputs["Detail"].default_value = 3.0; nz.inputs["Distortion"].default_value = 0.8
    l.new(tc.outputs["Object"], nz.inputs["Vector"])
    ramp = n.new("ShaderNodeValToRGB"); ramp.color_ramp.elements[0].position = 0.40; ramp.color_ramp.elements[1].position = 0.85
    l.new(nz.outputs["Fac"], ramp.inputs[0])
    b.inputs["Emission Color"].default_value = (*hex2lin("#ff7a1c"), 1)
    st = n.new("ShaderNodeMath"); st.operation = "MULTIPLY"; st.inputs[1].default_value = 1.4
    l.new(ramp.outputs["Color"], st.inputs[0]); l.new(st.outputs[0], b.inputs["Emission Strength"])
    return m
M["vfloor"] = flux_floor()
M["vwall"] = principled("vwall", "#0a0908", 0.35, metal=0.6)

# ------------------------------------------------------------------------------------------------ geometry helpers
def rr_loop(x, y, w, h, r, seg=10):
    pts = []
    for cx, cy, a0 in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90), (x + r, y + r, 180)):
        for k in range(seg + 1):
            a = math.radians(a0 + 90 * k / seg); pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts

def circ_loop(cx, cy, r, seg=128): return [(cx + r * math.cos(2 * math.pi * k / seg), cy + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]

def slab(name, loop, z0, z1, mat, holes=(), bevel=0.02, res=4):
    cu = bpy.data.curves.new(name, "CURVE"); cu.dimensions = "2D"; cu.fill_mode = "BOTH"
    for lp in (loop, *holes):
        sp = cu.splines.new("POLY"); sp.points.add(len(lp) - 1)
        for k, (px, py) in enumerate(lp): wx, wy = P(px, py); sp.points[k].co = (wx, wy, 0, 1)
        sp.use_cyclic_u = True
    cu.extrude = max(0.0005, (z1 - z0) / 2 - bevel); cu.bevel_depth = bevel; cu.bevel_resolution = res
    ob = bpy.data.objects.new(name, cu); ob.location.z = (z0 + z1) / 2; ob.data.materials.append(mat)
    return link(ob)

def rbox(name, x, y, w, h, r, z0, z1, mat, bevel=0.02, holes=()): return slab(name, rr_loop(x, y, w, h, r), z0, z1, mat, holes, bevel)
def disc(name, cx, cy, r, z0, z1, mat, bevel=0.02, seg=128): return slab(name, circ_loop(cx, cy, r, seg), z0, z1, mat, (), bevel)
def ring(name, cx, cy, ro, ri, z0, z1, mat, bevel=0.01): return slab(name, circ_loop(cx, cy, ro), z0, z1, mat, (circ_loop(cx, cy, ri)[::-1],), bevel)

def text(body, x, y, size, mat, z, font=FONT_R, align="CENTER", track=0.0, shadow=True):
    """Engraved, paint-filled legend: fill flush with the surface + a 1 px recess shadow (lower right)."""
    obs = []
    if FIN["sub"] and mat is M["legend"] and (x < 306 or x > 1216): mat, z = M["legend_light"], z + 0.03
    for k, (m, dx, dy) in enumerate(((M["legend_shadow"], 0.9, 0.9), (mat, 0, 0)) if shadow else ((mat, 0, 0),)):
        cu = bpy.data.curves.new(f"t_{body}_{k}", "FONT"); cu.body = body; cu.font = bpy.data.fonts.load(font, check_existing=True)
        cu.size = size * S; cu.align_x = align; cu.align_y = "CENTER"; cu.space_character = 1.0 + track
        cu.extrude = 0.0004
        ob = bpy.data.objects.new(cu.name, cu); wx, wy = P(x + dx, y + dy); ob.location = (wx, wy, z + 0.0006 + 0.0003 * k)
        ob.data.materials.append(m); obs.append(link(ob))
    return obs

def screw(cx, cy, r, z, ang=None):
    disc(f"screw_{cx}_{cy}", cx, cy, r, z, z + 0.05, M["screw"], bevel=0.03, seg=48)
    a = math.radians(ang if ang is not None else random.uniform(0, 180))
    for t in (0, 90):
        b = a + math.radians(t)
        hx, hy = math.cos(b) * r * 0.7, math.sin(b) * r * 0.7
        slab(f"slot_{cx}_{cy}_{t}", [(cx - hx - 0.9 * math.sin(b), cy - hy + 0.9 * math.cos(b)), (cx + hx - 0.9 * math.sin(b), cy + hy + 0.9 * math.cos(b)),
                                      (cx + hx + 0.9 * math.sin(b), cy + hy - 0.9 * math.cos(b)), (cx - hx + 0.9 * math.sin(b), cy - hy - 0.9 * math.cos(b))],
             z + 0.035, z + 0.06, M["legend_shadow"], bevel=0.002, res=1)

def knob(cx, cy, r, z, value=0.5, ticks=11, label=None, label_dy=None, scale=True):
    """Bakelite skirted knob: engraved scale on the panel, fluted body, aluminium cap, white pointer line."""
    if scale:
        for k in range(ticks):
            a = math.radians(225 - 270 * k / (ticks - 1))
            r0, r1 = r * 1.18, r * (1.36 if k % 5 == 0 else 1.28)
            x0, y0 = cx + r0 * math.cos(a), cy - r0 * math.sin(a); x1, y1 = cx + r1 * math.cos(a), cy - r1 * math.sin(a)
            nx, ny = -math.sin(a) * 1.1, -math.cos(a) * 1.1
            tm, tz = (M["legend_light"], z + 0.03) if FIN["sub"] and (cx < 306 or cx > 1216) else (M["legend"], z)
            slab(f"tick_{cx}_{cy}_{k}", [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], tz, tz + 0.0012, tm, bevel=0.0, res=1)
    disc(f"skirt_{cx}_{cy}", cx, cy, r * 1.08, z, z + 0.10, M["knob"], bevel=0.035)
    # fluted body: 24 flutes
    body = disc(f"body_{cx}_{cy}", cx, cy, r * 0.86, z + 0.10, z + 0.32, M["knob"], bevel=0.05, seg=96)
    for k in range(24):
        a = 2 * math.pi * k / 24
        disc(f"flute_{cx}_{cy}_{k}", cx + r * 0.86 * math.cos(a), cy + r * 0.86 * math.sin(a), r * 0.055, z + 0.12, z + 0.30, M["knob"], bevel=0.01, seg=16)
    disc(f"cap_{cx}_{cy}", cx, cy, r * 0.62, z + 0.32, z + 0.36, M["cap"], bevel=0.015)
    a = math.radians(225 - 270 * value)
    px, py = cx + r * 0.95 * math.cos(a), cy - r * 0.95 * math.sin(a); qx, qy = cx + r * 0.20 * math.cos(a), cy - r * 0.20 * math.sin(a)
    nx, ny = -math.sin(a) * 1.6, -math.cos(a) * 1.6
    slab(f"ptr_{cx}_{cy}", [(qx + nx, qy + ny), (px + nx, py + ny), (px - nx, py - ny), (qx - nx, qy - ny)], z + 0.355, z + 0.37, M["pointer"], bevel=0.0, res=1)
    if label: text(label, cx, cy + (label_dy if label_dy is not None else r * 1.75), 15, M["legend"], z, FONT_B, track=0.25)

def pushkey(x, y, w, h, mat, z, label=None, lit=False):
    rbox(f"keywell_{x}", x - 4, y - 4, w + 8, h + 8, 5, z - 0.02, z + 0.01, M["rubber"], bevel=0.01)
    rbox(f"key_{x}", x, y, w, h, 3.5, z, z + (0.13 if not lit else 0.09), mat, bevel=0.03)
    if label: text(label, x + w / 2, y + h + 18, 12, M["legend"], z, FONT_B, track=0.3)

def toggle(cx, cy, z, up=True, labels=("MONO", "POLY")):
    ring(f"tog_nut_{cx}", cx, cy, 13, 6, z, z + 0.07, M["chrome"], bevel=0.02)
    disc(f"tog_base_{cx}", cx, cy, 7, z + 0.05, z + 0.12, M["chrome"])
    dy = -16 if up else 16
    slab(f"tog_bat_{cx}", [(cx - 4, cy), (cx + 4, cy), (cx + 3, cy + dy), (cx - 3, cy + dy)], z + 0.12, z + 0.3, M["chrome"], bevel=0.015)
    disc(f"tog_tip_{cx}", cx, cy + dy, 4.6, z + 0.2, z + 0.34, M["chrome"], bevel=0.02, seg=32)
    text(labels[0], cx, cy - 30, 11, M["legend"], z, FONT_B, track=0.3); text(labels[1], cx, cy + 30, 11, M["legend"], z, FONT_B, track=0.3)

def window(name, x, y, w, h, z, r=6):
    """Recessed readout window: chrome bezel, dark smoked glass (native text is drawn on top)."""
    slab(f"{name}_bezel", rr_loop(x - 7, y - 7, w + 14, h + 14, r + 5), z - 0.02, z + 0.06, M["chrome"],
         holes=(rr_loop(x + 1, y + 1, w - 2, h - 2, max(1, r - 1))[::-1],), bevel=0.025)   # a frame, open over the glass
    rbox(f"{name}_glass", x, y, w, h, r, z - 0.05, z + 0.035, M["window"], bevel=0.01)

# ------------------------------------------------------------------------------------------------ layout (px)
Z = 0.60  # panel surface
L = dict(
    logo=(56, 48, 240, 96), search=(56, 172, 240, 32), chips=(56, 218, 240, 74), list=(56, 306, 240, 548), listnav=(56, 878, 240, 52),
    header=(338, 64, 466, 62), note=(826, 64, 122, 62), tune=(970, 64, 140, 62), voice=(1162, 95),
    dome=(762, 440, 268), crt1=(470, 852, 92), crt2=(1056, 852, 92), keys=(596, 816, 316, 56),
    vu=(1226, 52, 318, 164), macro=[(1302, 300), (1302, 470), (1302, 640)], macroR=58,
    rel=(1286, 778), out=(1462, 778), smallR=34, map=(1226, 884, 318, 62),
)

# ------------------------------------------------------------------------------------------------ case + panel
form = FIN["form"]
if form in ("rack", "console"):   # rack-style front / stainless console frame
    rbox("case", 2, 2, W - 4, H - 4, 14, 0, Z - 0.02, M["case"], bevel=0.06, holes=(circ_loop(*L["dome"][:2], L["dome"][2] - 6)[::-1],))
elif form == "cabinet":  # desktop cabinet, generous radius
    rbox("case", 2, 2, W - 4, H - 4, 34, 0, Z - 0.02, M["case"], bevel=0.12)
else:                    # field case with corner protectors
    rbox("case", 2, 2, W - 4, H - 4, 22, 0, Z - 0.02, M["case"], bevel=0.08)
_vcx, _vcy, _vr = L["dome"]
_hole = (circ_loop(_vcx, _vcy, _vr - 6)[::-1],)
rbox("panel", 26, 26, W - 52, H - 52, 10, Z - 0.1, Z, M["panel"], bevel=0.025, holes=_hole)
if FIN.get("band"):  # two-tone face: darker lower band, like the console in the reference
    slab("band", rr_loop(26, 742, W - 52, H - 26 - 742, 10), Z - 0.1, Z + 0.0003, M["band"], bevel=0.004)   # flush: legends sit on it
ring("vessel_well", _vcx, _vcy, _vr - 4, _vr - 9, Z - 0.66, Z, M["vwall"], bevel=0.005)
for (sx, sy) in ((42, 42), (W - 42, 42), (42, H - 42), (W - 42, H - 42)): screw(sx, sy, 7.5, Z)
if form == "field":   # inset L-shaped corner brackets, fully inside the frame
    for (sx, sy) in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        ox, oy = (8 if sx > 0 else W - 8), (8 if sy > 0 else H - 8)
        pts = [(ox, oy), (ox + sx * 64, oy), (ox + sx * 64, oy + sy * 16), (ox + sx * 16, oy + sy * 16), (ox + sx * 16, oy + sy * 64), (ox, oy + sy * 64)]
        slab(f"bracket_{sx}_{sy}", pts, Z - 0.04, Z + 0.07, M["chrome"], bevel=0.02)
        screw(ox + sx * 36, oy + sy * 8, 4, Z + 0.07); screw(ox + sx * 8, oy + sy * 36, 4, Z + 0.07)
if FIN["sub"]:       # broadcast finish: painted sub-panels behind the side columns
    for (x0, x1) in ((40, 306), (1216, 1560)):
        rbox(f"sub_{x0}", x0, 40, x1 - x0, H - 80, 8, Z, Z + 0.03, M["sub"], bevel=0.012)

# column separators (engraved double rules)
for x in (318, 1206):
    for dx in (0, 4):
        slab(f"rule_{x}_{dx}", [(x + dx, 46), (x + dx + 1.2, 46), (x + dx + 1.2, H - 46), (x + dx, H - 46)], Z, Z + 0.0012, M["legend"], bevel=0, res=1)

# ---- logo nameplate (logo itself is chosen separately; plate shows the engraved word mark)
lx, ly, lw, lh = L["logo"]
rbox("plate", lx, ly, lw, lh, 6, Z, Z + 0.05, M["chrome"], bevel=0.02)
rbox("plate_in", lx + 6, ly + 6, lw - 12, lh - 12, 4, Z + 0.03, Z + 0.06, M["sub"] if FIN["sub"] else M["panel"], bevel=0.01)
# the X badge (logo option 1): heavy X held in a ring, R4N cut into the bottom of the rim
bcx, bcy, bR, bw = lx + 54, ly + lh / 2, 36.0, 6.5
ring("badge_ring", bcx, bcy, bR, bR - bw, Z + 0.06, Z + 0.075, M["legend"], bevel=0.0)
_a = (bR - bw) / math.sqrt(2)
for sgn in (1, -1):
    x0, y0, x1, y1 = bcx - _a, bcy - sgn * _a, bcx + _a, bcy + sgn * _a
    nx, ny = (y1 - y0), -(x1 - x0); ln = math.hypot(nx, ny); nx, ny = nx / ln * 5.5, ny / ln * 5.5
    slab(f"badge_x{sgn}", [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], Z + 0.06, Z + 0.075, M["legend"], bevel=0.0)
rbox("badge_gap", bcx - 15, bcy + bR - 9, 30, 16, 2, Z + 0.06, Z + 0.078, M["sub"] if FIN["sub"] else M["panel"], bevel=0.0)
text("R4N", bcx, bcy + bR - 1, 9, M["legend"], Z + 0.078, FONT_B, track=0.3, shadow=False)
text("VANTA", lx + 160, ly + 38, 16, M["legend"], Z + 0.06, FONT_B, track=0.6)
text("ENGINE", lx + 160, ly + 58, 10, M["legend"], Z + 0.06, FONT_R, track=0.8)
text("R4N", lx + 160, ly + 76, 10, M["legend"], Z + 0.06, FONT_B, track=0.8)
for (sx, sy) in ((lx + 10, ly + 10), (lx + lw - 10, ly + 10), (lx + 10, ly + lh - 10), (lx + lw - 10, ly + lh - 10)): screw(sx, sy, 3, Z + 0.05)

# ---- preset section
x, y, w, h = L["search"]; window("search", x, y, w, h, Z, 4)
text("PRESETS", x, y - 16, 12, M["legend"], Z, FONT_B, align="LEFT", track=0.4)
x, y, w, h = L["chips"]
for i in range(9):
    cx = x + (i % 3) * (w / 3) + 4; cy = y + (i // 3) * 26
    rbox(f"chip_{i}", cx, cy, w / 3 - 8, 20, 3, Z, Z + 0.05, M["creamkey"] if i else M["red"], bevel=0.012)
x, y, w, h = L["list"]; window("list", x, y, w, h, Z, 6)
x, y, w, h = L["listnav"]
for i, lab in enumerate(("PREV", "NEXT", "SAVE")):
    pushkey(x + 8 + i * 80, y + 2, 64, 26, M["creamkey"], Z, None)
    text(lab, x + 40 + i * 80, y + 44, 10, M["legend"], Z, FONT_B, track=0.35)

# ---- header readouts
for key, lab in (("header", "PRESET"), ("note", "NOTE"), ("tune", "A4 TUNE")):
    x, y, w, h = L[key]; window(key, x, y, w, h, Z, 5)
    text(lab, x - 4, y - 22, 11, M["legend"], Z, FONT_B, align="LEFT", track=0.4)

# ---- V-FLUX vessel: bolted chrome rim, domed glass, the liquid
cx, cy, rd = L["dome"]
ring("vessel_flange", cx, cy, rd + 30, rd - 6, Z, Z + 0.10, M["chrome"], bevel=0.04)
ring("vessel_gasket", cx, cy, rd - 4, rd - 14, Z + 0.06, Z + 0.09, M["rubber"], bevel=0.01)
for k in range(16):
    a = 2 * math.pi * (k + 0.5) / 16
    screw(cx + (rd + 15) * math.cos(a), cy + (rd + 15) * math.sin(a), 6.0, Z + 0.10, ang=random.uniform(0, 180))
disc("vessel_floor", cx, cy, rd - 8, Z - 0.66, Z - 0.6, M["vfloor"], bevel=0.01)
# liquid surface: standing waves of the struck note (circular-membrane-like modes), fills the vessel
bm = bmesh.new(); rings, segs = 90, 220; R0 = (rd - 10) * S
wx0, wy0 = P(cx, cy); zl = Z + 0.02
centre = bm.verts.new((wx0, wy0, zl + 0.012))
prev = None; vs_all = []
for i in range(1, rings + 1):
    rr = R0 * i / rings
    row = []
    for j in range(segs):
        a = 2 * math.pi * j / segs
        u = rr / R0
        amp = 0.024 if VIEW == "ortho" else 0.05
        h = amp * math.cos(13.0 * math.pi * u) * (1 - u ** 3) * (0.5 + 0.5 * math.cos(math.pi * u)) + 0.3 * amp * math.cos(3 * a) * math.sin(6 * math.pi * u) * u
        h += 0.10 * max(0.0, (u - 0.93) / 0.07) ** 2   # meniscus: the liquid climbs the vessel wall
        row.append(bm.verts.new((wx0 + rr * math.cos(a), wy0 + rr * math.sin(a), zl + h)))
    vs_all.append(row)
for j in range(segs): bm.faces.new((centre, vs_all[0][j], vs_all[0][(j + 1) % segs]))
for i in range(rings - 1):
    for j in range(segs):
        bm.faces.new((vs_all[i][j], vs_all[i + 1][j], vs_all[i + 1][(j + 1) % segs], vs_all[i][(j + 1) % segs]))
me = bpy.data.meshes.new("vflux"); bm.to_mesh(me); bm.free()
for p in me.polygons: p.use_smooth = True
liq = link(bpy.data.objects.new("vflux", me)); liq.data.materials.append(M["vflux"])
# domed glass: shallow spherical cap, solidified
bm = bmesh.new(); Rg = (rd - 4) * S; sag = 0.42; Rs = (Rg * Rg + sag * sag) / (2 * sag)
top = bm.verts.new((wx0, wy0, Z + 0.08 + sag)); grid = []
for i in range(1, 60):
    rr = Rg * i / 59; zc = Z + 0.08 + sag - (Rs - math.sqrt(Rs * Rs - rr * rr))
    grid.append([bm.verts.new((wx0 + rr * math.cos(2 * math.pi * j / 160), wy0 + rr * math.sin(2 * math.pi * j / 160), zc)) for j in range(160)])
for j in range(160): bm.faces.new((top, grid[0][j], grid[0][(j + 1) % 160]))
for i in range(len(grid) - 1):
    for j in range(160): bm.faces.new((grid[i][j], grid[i + 1][j], grid[i + 1][(j + 1) % 160], grid[i][(j + 1) % 160]))
me = bpy.data.meshes.new("dome"); bm.to_mesh(me); bm.free()
for p in me.polygons: p.use_smooth = True
dome = link(bpy.data.objects.new("dome", me)); dome.data.materials.append(M["glass"])
sol = dome.modifiers.new("solid", "SOLIDIFY"); sol.thickness = 0.03
text("V-FLUX", cx, cy + rd + 52, 16, M["legend"], Z, FONT_B, track=0.8)

# ---- CRT displays (wave, spectrum)
for key, lab in (("crt1", "WAVE"), ("crt2", "SPECTRUM")):
    x, y, r = L[key]
    ring(f"{key}_bezel", x, y, r + 14, r - 2, Z, Z + 0.16, M["chrome"], bevel=0.05)
    disc(f"{key}_face", x, y, r, Z - 0.05, Z + 0.06, M["crt_face"], bevel=0.02)
    # graticule (engraved on the face glass)
    for k in (-2, -1, 0, 1, 2):
        g = k * r * 0.33
        hw = math.sqrt(max(0, (r * 0.92) ** 2 - g * g))
        slab(f"{key}_gx{k}", [(x - hw, y + g - 0.5), (x + hw, y + g - 0.5), (x + hw, y + g + 0.5), (x - hw, y + g + 0.5)], Z + 0.06, Z + 0.061, M["crt"], bevel=0, res=1)
        slab(f"{key}_gy{k}", [(x + g - 0.5, y - hw), (x + g + 0.5, y - hw), (x + g + 0.5, y + hw), (x + g - 0.5, y + hw)], Z + 0.06, Z + 0.061, M["crt"], bevel=0, res=1)
    disc(f"{key}_glass", x, y, r - 1, Z + 0.07, Z + 0.09, M["glass"], bevel=0.01)
    text(lab, x, y - r - 26, 12, M["legend"], Z, FONT_B, track=0.4)

# ---- section keys (current palette colours)
x, y, w, h = L["keys"]
cols = [M["creamkey"], M["teal"], M["blue"], M["green"], M["red"]]
for i, lab in enumerate(("STRING", "EXCITE", "PICKUP", "VOICE", "DRIVE")):
    pushkey(x + i * 64, y, 52, 40, cols[i], Z, lab, lit=(i == 0))
    disc(f"keylamp_{i}", x + i * 64 + 26, y - 14, 3.5, Z, Z + 0.06, M["lamp"] if i == 0 else M["rubber"], bevel=0.01, seg=24)

# ---- right column: meter, macros, release/output, mapping card
x, y, w, h = L["vu"]
rbox("vu_bezel", x, y, w, h, 8, Z, Z + 0.08, M["chrome"], bevel=0.03)
rbox("vu_dial", x + 10, y + 10, w - 20, h - 20, 4, Z + 0.02, Z + 0.09, M["dial"], bevel=0.005)
vcx, vcy = x + w / 2, y + h - 22
for k in range(13):
    a = math.radians(140 - 100 * k / 12); r0, r1 = 92, 100 if k % 3 else 108
    x0, y0, x1, y1 = vcx + r0 * math.cos(a), vcy - r0 * math.sin(a), vcx + r1 * math.cos(a), vcy - r1 * math.sin(a)
    nx, ny = -math.sin(a) * 0.9, -math.cos(a) * 0.9
    slab(f"vu_t{k}", [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], Z + 0.09, Z + 0.092, M["needle"] if k < 10 else M["red"], bevel=0, res=1)
a = math.radians(118)
slab("vu_needle", [(vcx - 1, vcy), (vcx + 1, vcy), (vcx + 112 * math.cos(a) + 0.6, vcy - 112 * math.sin(a)), (vcx + 112 * math.cos(a) - 0.6, vcy - 112 * math.sin(a))],
     Z + 0.095, Z + 0.1, M["needle"], bevel=0, res=1)
disc("vu_pivot", vcx, vcy, 6, Z + 0.09, Z + 0.105, M["needle"], bevel=0.003, seg=32)
rbox("vu_glass", x + 10, y + 10, w - 20, h - 20, 4, Z + 0.11, Z + 0.12, M["glass"], bevel=0.003)
text("VU", x + 34, y + 30, 13, M["needle"], Z + 0.092, FONT_B, track=0.4, shadow=False)
for (mx, my), lab, val in zip(L["macro"], ("WEIGHT", "BITE", "MOTION"), (0.5, 0.3, 0.0)):
    knob(mx, my, L["macroR"], Z, val, label=None)
    text(lab, mx + 96, my - 30, 20, M["legend"], Z, FONT_B, align="LEFT", track=0.3)
    window(f"val_{lab}", mx + 96, my - 8, 120, 38, Z, 4)
for (kx, ky), lab, val in ((L["rel"], "RELEASE", 0.35), (L["out"], "OUTPUT", 0.8)):
    knob(kx, ky, L["smallR"], Z, val, label=lab, label_dy=56)
x, y, w, h = L["map"]
rbox("card_holder", x, y, w, h, 4, Z, Z + 0.04, M["chrome"], bevel=0.015)
rbox("card", x + 6, y + 6, w - 12, h - 12, 2, Z + 0.02, Z + 0.045, M["dial"], bevel=0.002)
text("MACRO CONTROLS", x, y - 16, 11, M["legend"], Z, FONT_B, align="LEFT", track=0.4)
toggle(*L['voice'], Z, up=True)


# ------------------------------------------------------------------------------------------------ room: the unit placed somewhere
def build_room():
    """The faceplate is built in the XY plane (panel coordinates). The console leans back by TILT, so the room's 'up'
    in panel coordinates is U = (0, cos t, sin t) and its 'towards the viewer' is F = (0, -sin t, cos t)."""
    t = math.radians(12.0)
    Uv, Fv, Xv = Vector((0, math.cos(t), math.sin(t))), Vector((0, -math.sin(t), math.cos(t))), Vector((1, 0, 0))
    def R(x, f, u): return x * Xv + f * Fv + u * Uv
    Hp, Wp, D = H * S, W * S, 8.0
    def prism(name, prof, x0, x1, mat, bevel=0.03):
        bm = bmesh.new()
        a = [bm.verts.new(R(x0, f, u)) for (f, u) in prof]; b = [bm.verts.new(R(x1, f, u)) for (f, u) in prof]
        n = len(prof)
        bm.faces.new(a[::-1]); bm.faces.new(b)
        for k in range(n): bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
        ob = link(bpy.data.objects.new(name, me)); ob.data.materials.append(mat)
        if bevel: mb = ob.modifiers.new("bevel", "BEVEL"); mb.width = bevel; mb.segments = 3; mb.limit_method = "ANGLE"
        return ob
    top_f, top_u = -Hp * math.sin(t), Hp * math.cos(t)
    # console body behind the faceplate (enamel), top cover with vent slots near the back
    prism("body", [(0.0, 0.0), (top_f, top_u), (-D, top_u), (-D, 0.0)], 0.02, Wp - 0.02, M["panel"], bevel=0.0)
    for k in range(26):
        x0 = 1.6 + k * 0.5
        bm = bmesh.new()
        q = [R(x0, -D + 1.0, top_u + 0.003), R(x0 + 0.22, -D + 1.0, top_u + 0.003), R(x0 + 0.22, -D + 3.2, top_u + 0.003), R(x0, -D + 3.2, top_u + 0.003)]
        bm.faces.new([bm.verts.new(v) for v in q]); me = bpy.data.meshes.new(f"vent{k}"); bm.to_mesh(me); bm.free()
        o = link(bpy.data.objects.new(f"vent{k}", me)); o.data.materials.append(M["rubber"])
    # brushed stainless cheeks: protrude past the faceplate, so their front edges and inner faces are seen
    N = (math.cos(t), math.sin(t)); pr = 0.95
    cheek = [(pr * N[0], -0.16), (top_f + pr * N[0] + 0.02, top_u + 0.30), (-D, top_u + 0.30), (-D, -0.16)]
    prism("cheek_l", cheek, -0.55, 0.0, M["case"], bevel=0.05)
    prism("cheek_r", cheek, Wp, Wp + 0.55, M["case"], bevel=0.05)
    # desk and wall
    desk = principled("desk", "#3a2a1f", 0.55, coat=0.08)
    dn, dl = nodes(desk); db = dn["Principled BSDF"]
    tc = dn.new("ShaderNodeTexCoord"); wv = dn.new("ShaderNodeTexWave"); wv.inputs["Scale"].default_value = 2.2
    wv.inputs["Distortion"].default_value = 2.5; wv.inputs["Detail"].default_value = 6.0; wv.inputs["Detail Scale"].default_value = 2.0
    dl.new(tc.outputs["Object"], wv.inputs["Vector"])
    mix = dn.new("ShaderNodeMix"); mix.data_type = "RGBA"; mix.inputs[6].default_value = (*hex2lin("#33241a"), 1); mix.inputs[7].default_value = (*hex2lin("#3f2d20"), 1)
    dl.new(wv.outputs["Fac"], mix.inputs["Factor"]); dl.new(mix.outputs[2], db.inputs["Base Color"])
    prism("desk", [(14.0, -0.16), (14.0, -0.9), (-D - 6.0, -0.9), (-D - 6.0, -0.16)], -30.0, Wp + 30.0, desk, bevel=0.02)
    wall = principled("wall", "#e4e0d8", 0.85)
    prism("wall", [(-D - 6.0, -0.9), (-D - 6.0, 40.0), (-D - 6.4, 40.0), (-D - 6.4, -0.9)], -40.0, Wp + 40.0, wall, bevel=0.0)
    return R, t

def live_content():
    """What the plugin draws live, placed on the panel in 3D (readouts, list, traces) for the room renders."""
    amber = principled("amber_txt", "#000000", 0.5, emit=PAL["lamp"], emit_strength=5.0)
    dim = principled("amber_dim", "#000000", 0.5, emit="#7a5022", emit_strength=3.0)
    green = principled("trace", "#000000", 0.5, emit="#7cf2a6", emit_strength=8.0)
    zt = Z + 0.05
    x, y, w, h = L["header"]; text("FOUNDATION", x + 14, y + h / 2, 30, amber, zt, FONT_B, align="LEFT", shadow=False)
    text("FINGER", x + w - 50, y + h / 2, 12, amber, zt, FONT_B, shadow=False)
    x, y, w, h = L["note"]; text("A1", x + 14, y + h / 2, 28, amber, zt, FONT_B, align="LEFT", shadow=False)
    text("55.0 HZ", x + w - 36, y + h - 14, 10, dim, zt, FONT_R, shadow=False)
    x, y, w, h = L["tune"]; text("440.0", x + 14, y + h / 2, 28, amber, zt, FONT_B, align="LEFT", shadow=False)
    text("HZ", x + w - 20, y + h - 14, 10, dim, zt, FONT_R, shadow=False)
    x, y, w, h = L["search"]; text("SEARCH", x + 12, y + h / 2, 12, dim, zt, FONT_R, align="LEFT", shadow=False)
    names = ["ALL", "FINGER", "PICK", "SLAP", "FRETLESS", "MUTED", "DRIVEN", "POLY", "SYNTH"]
    x, y, w, h = L["chips"]
    for i, n in enumerate(names):
        cx = x + (i % 3) * (w / 3) + 4 + (w / 3 - 8) / 2; cy = y + (i // 3) * 26 + 10
        text(n, cx, cy, 10, M["legend_light"] if i == 0 else M["legend"], Z + 0.058, FONT_B, shadow=False)
    x, y, w, h = L["list"]
    rows = ["FOUNDATION", "BRIDGE PICK", "THUMB STRIKE", "LOW AUTHORITY", "FRETLESS GLIDE", "PALM MUTE", "GRIND", "SIX STRINGS",
            "ROUND WOUND", "FLAT WOUND", "JAZZ NECK", "JAZZ BRIDGE", "MOTOWN THUMB", "DEEP POCKET", "STUDIO UPRIGHT", "HARD FINGERS", "PUNK PICK"]
    for i, n in enumerate(rows):
        ry = y + 26 + i * 30
        if ry > y + h - 16: break
        if i == 0: rbox("sel_row", x + 6, ry - 13, w - 12, 26, 1, Z + 0.036, Z + 0.042, amber, bevel=0.0)
        text(n, x + 16, ry, 16, M["window"] if i == 0 else (amber if i < 8 else dim), Z + 0.05, FONT_R, align="LEFT", shadow=False)
    for (mx, my), v in zip(L["macro"], ("50 %", "30 %", "0 %")):
        text(v, mx + 96 + 108, my - 8 + 19, 22, amber, zt, FONT_B, align="RIGHT", shadow=False)
    x, y, w, h = L["map"]
    for i, (a, b) in enumerate((("DAMPING", "+20 %  >  -20 %"), ("PICKUP POS", "+3 %  >  -3 %"))):
        text(a, x + 16, y + 20 + i * 20, 11, M["needle"], Z + 0.05, FONT_R, align="LEFT", shadow=False)
        text(b, x + w - 16, y + 20 + i * 20, 11, M["needle"], Z + 0.05, FONT_R, align="RIGHT", shadow=False)
    for key in ("crt1", "crt2"):
        cx, cy, r = L[key]; pts = []
        for i in range(161):
            u = i / 160; xx = cx - r * 0.84 + 2 * r * 0.84 * u
            if key == "crt1": yy = cy - r * 0.5 * (0.8 * math.sin(4 * math.pi * u) + 0.25 * math.sin(8 * math.pi * u + 0.6))
            else: yy = cy + r * 0.55 - r * 1.05 * (0.9 * math.exp(-u * 3.2) * (0.6 + 0.4 * abs(math.cos((1 + u * 30) * 1.7))))
            if (xx - cx) ** 2 + (yy - cy) ** 2 < (r * 0.92) ** 2: pts.append((xx, yy))
        cu = bpy.data.curves.new(f"trace_{key}", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = 0.012
        sp = cu.splines.new("POLY"); sp.points.add(len(pts) - 1)
        for k, (px, py) in enumerate(pts): wx, wy = P(px, py); sp.points[k].co = (wx, wy, Z + 0.065, 1)
        o = link(bpy.data.objects.new(f"trace_{key}", cu)); o.data.materials.append(green)

if VIEW == "ortho":
    # ------------------------------------------------------------------------------------------------ lights
    def area(name, loc_px, z, size, energy, color="#ffffff", target=None, shape="RECTANGLE", sy=None):
        d = bpy.data.lights.new(name, "AREA"); d.energy = energy; d.color = hex2lin(color); d.shape = shape
        d.size = size; d.size_y = sy if sy else size
        ob = bpy.data.objects.new(name, d); wx, wy = P(*loc_px); ob.location = (wx, wy, z); link(ob)
        tx, ty = P(*(target or (W / 2, H / 2)))
        ob.rotation_euler = (Vector((tx, ty, 0)) - ob.location).to_track_quat("-Z", "Y").to_euler()
        return ob
    key = area("key", (-300, -500), 14, 6.0, 9000, "#fff3e2", shape="DISK")   # warm round softbox, upper left (small: its mirror image in the liquid stays a highlight)
    key.visible_glossy = False                                                # lights the unit, but is not mirrored as a blob
    refl = bpy.data.objects.new("reflector", bpy.data.meshes.new("reflector")); link(refl)
    _bm = bmesh.new(); bmesh.ops.create_circle(_bm, cap_ends=True, radius=0.45, segments=48); _bm.to_mesh(refl.data); _bm.free()
    refl.location = (*P(-200, -400), 14); refl.rotation_euler = (Vector((*P(W / 2, H / 2), 0)) - refl.location).to_track_quat("-Z", "Y").to_euler()
    _rm = principled("reflector", "#000000", 1.0, emit="#fff6e8", emit_strength=6.0); refl.data.materials.append(_rm)
    refl.visible_camera = False; refl.visible_diffuse = False; refl.visible_shadow = False   # seen only in reflections: a small soft highlight
    area("fill", (2100, 500), 9, 8, 1600, "#dfe8ff")                  # cool fill, right
    top = area("top", (800, 500), 18, 14, 900, "#ffffff", sy=8)      # soft top, keeps the panel readable
    top.visible_glossy = False; top.visible_transmission = False         # ...but never seen as a mirror image in glass/chrome
    strip = area("strip", (800, -700), 6, 14, 700, "#ffffff", sy=4.0)   # soft side light for relief
    strip.visible_glossy = False


else:
    R, tilt = build_room()
    live_content()
    target = Vector((W * S / 2, H * S / 2 + 0.35, Z))
    if VIEW == "room":   # the plugin view: square to the faceplate, slightly above (top cover and cheeks visible)
        e = math.radians(7.0); d = 37.0; lens = 64.0
        loc = target + Vector((0, math.sin(e), math.cos(e))) * d
    else:                # hero: three-quarter product shot
        target = target + R(-0.5, -3.5, -1.6)   # aim at the middle of the whole unit, not just the faceplate
        loc = target + R(-15.0, 31.0, 12.5); lens = 50.0
    cam.data.type = "PERSP"; cam.data.lens = lens; cam.location = loc
    cam.rotation_euler = (target - loc).to_track_quat("-Z", "Y").to_euler()
    if True:             # keep the room's vertical as the image vertical (both views)
        up_world = Vector((0, math.cos(tilt), math.sin(tilt)))
        fwd = (target - loc).normalized(); right = fwd.cross(up_world).normalized(); upc = right.cross(fwd)
        from mathutils import Matrix
        cam.matrix_world = Matrix((right, upc, -fwd)).transposed().to_4x4() @ Matrix.Identity(4)
        cam.location = loc
    cam.data.dof.use_dof = True; cam.data.dof.focus_distance = (target - loc).length; cam.data.dof.aperture_fstop = 4.0 if VIEW == "room" else 2.8
    sc.world.node_tree.nodes["Background"].inputs[1].default_value = 0.22
    def light(name, pos, size, energy, color="#ffffff", shape="DISK"):
        dl = bpy.data.lights.new(name, "AREA"); dl.energy = energy; dl.size = size; dl.shape = shape; dl.color = hex2lin(color)
        o = link(bpy.data.objects.new(name, dl)); o.location = pos
        o.rotation_euler = (target - o.location).to_track_quat("-Z", "Y").to_euler(); return o
    light("key", R(-9.0, 14.0, 16.0), 6.0, 11000, "#fff1df")
    light("fill", R(28.0, 10.0, 8.0), 9.0, 3000, "#e6eeff")
    light("top", R(8.0, 2.0, 24.0), 12.0, 3500, "#ffffff").visible_glossy = False
    light("rim", R(8.0, -14.0, 14.0), 8.0, 6000, "#fff4e6")
    light("wallwash", R(-6.0, 2.0, 12.0), 6.0, 2500, "#ffe9d0")
    # reflection card above the camera: seen only in reflections (liquid, glass, glossy keys), like a photographer's card
    card = bpy.data.objects.new("card", bpy.data.meshes.new("card")); link(card)
    _bm = bmesh.new(); bmesh.ops.create_grid(_bm, x_segments=1, y_segments=1, size=1.0); _bm.to_mesh(card.data); _bm.free()
    card.scale = (11.0, 1.6, 1.0)
    card.location = loc + (cam.matrix_world.to_3x3() @ Vector((0, 1, 0))) * 7.0
    card.rotation_euler = (target - card.location).to_track_quat("-Z", "Y").to_euler()
    _cm = principled("card", "#000000", 1.0, emit="#fff6ea", emit_strength=2.6)
    _n, _l = nodes(_cm); _tc = _n.new("ShaderNodeTexCoord"); _gr = _n.new("ShaderNodeTexGradient"); _gr.gradient_type = "SPHERICAL"
    _l.new(_tc.outputs["Object"], _gr.inputs["Vector"])
    _mul = _n.new("ShaderNodeMath"); _mul.operation = "MULTIPLY"; _mul.inputs[1].default_value = 2.6
    _l.new(_gr.outputs["Fac"], _mul.inputs[0]); _l.new(_mul.outputs[0], _n["Principled BSDF"].inputs["Emission Strength"])   # soft oval, no hard edges
    card.data.materials.append(_cm)
    card.visible_camera = False; card.visible_diffuse = False; card.visible_shadow = False; card.visible_transmission = False

sc.render.filepath = OUT
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT.replace(".png", ".blend"))
print("rendered", OUT)
