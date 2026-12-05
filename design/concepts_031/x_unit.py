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
FLUX = os.environ.get("XUNIT_FLUX", "bronze")
# Plugin skin passes (room view, straight-on camera): "on" (rest state, nothing live baked in), "down" (every key,
# chip and the MONO/POLY toggle pressed, for crops), "off" (power switch off, pilot dark), "glass" (V-FLUX blacked out:
# only what the dome glass reflects, for the native overlay). Empty = presentation render.
SKIN = os.environ.get("XUNIT_SKIN", "")    # V-FLUX material direction: obsidian | amber | bronze | brown
# Faceplate layout: "052" (X 0.5.2: warm ivory, raised centre plate with the horizontal V-FLUX tube, WIDTH / WIDTH CUTOFF,
# ADVANCED key, tactile knobs, restrained cables, warm desk running past the frame) or "031" (the 0.3.1 - 0.5.1 dome unit).
# The 0.5.2 glass passes are "glass" (tube core black) and "glassw" (tube core white): build_skin.py takes the alpha of
# everything in front of the liquid (glass reflections, clamps, fittings) from their difference.
NEW = os.environ.get("XUNIT_LAYOUT", "052") == "052"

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
              legend="#24221F", knob="#151312", knobcap="alu", pointer="#F1EDE0", trim="steel", form="console", sub=None,
              keys=dict(cream="#EAE2C8", teal="#3FA096", red="#C8413A", blue="#5C8DC8", green="#2E6D50", white="#EDEDEA")),
}[VAR]
if "keys" in FIN: PAL.update(FIN["keys"])
if NEW and VAR == "P":   # 0.5.2 (U1): warm ivory enamel, warm shadow band (albedo; the rendered tone is measured against Theme.h)
    FIN.update(panel=os.environ.get("XUNIT_PANEL", "#E4D8CC"), band=os.environ.get("XUNIT_BAND", "#DDCFC2"))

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
sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = W, H, int(os.environ.get("XUNIT_PCT", "100"))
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

WEAR_PNG = None   # set after the layout is known (handling-wear map in panel px)

def worn_paint(name, base, rough=0.42, hammer=False, wear=1.0, under="#8d8a84", use_map=False):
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
    final_col, metal_in = paint.outputs[2], thr.outputs[0]
    if use_map and WEAR_PNG:
        # handling wear from the map (object coords of panel-plane objects = world xy = panel px * S)
        mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1 / (W * S), 1 / (H * S), 1)
        l.new(tc.outputs["Object"], mp.inputs["Vector"])
        im = n.new("ShaderNodeTexImage"); im.image = bpy.data.images.load(WEAR_PNG, check_existing=True)
        im.image.colorspace_settings.name = "Non-Color"; im.extension = "CLIP"; l.new(mp.outputs[0], im.inputs["Vector"])
        sp = n.new("ShaderNodeSeparateColor"); l.new(im.outputs["Color"], sp.inputs[0])
        gm = n.new("ShaderNodeMix"); gm.data_type = "RGBA"; gm.blend_type = "MIX"      # grime: brown-grey finger oil and dust
        gk = n.new("ShaderNodeMath"); gk.operation = "MULTIPLY"; gk.inputs[1].default_value = 0.16 * wear
        l.new(sp.outputs[0], gk.inputs[0]); l.new(gk.outputs[0], gm.inputs["Factor"])
        l.new(final_col, gm.inputs[6]); gm.inputs[7].default_value = (*hex2lin("#5a5044"), 1)
        sk = n.new("ShaderNodeMix"); sk.data_type = "RGBA"; sk.blend_type = "MIX"      # scratches: pale primer showing
        skf = n.new("ShaderNodeMath"); skf.operation = "MULTIPLY"; skf.inputs[1].default_value = 0.22; l.new(sp.outputs[2], skf.inputs[0])
        l.new(skf.outputs[0], sk.inputs["Factor"]); l.new(gm.outputs[2], sk.inputs[6]); sk.inputs[7].default_value = (*hex2lin("#d9d4c9"), 1)
        # scratches are real grooves: they catch the light at the edges
        sbp = n.new("ShaderNodeBump"); sbp.invert = True; sbp.inputs["Strength"].default_value = 0.45; sbp.inputs["Distance"].default_value = 0.004
        l.new(sp.outputs[2], sbp.inputs["Height"]); l.new(sbp.outputs[0], b.inputs["Normal"])
        rt = n.new("ShaderNodeMix"); rt.data_type = "RGBA"; rt.blend_type = "MIX"      # rubbed through to steel
        rtf = n.new("ShaderNodeMath"); rtf.operation = "MULTIPLY"; rtf.inputs[1].default_value = 0.45; l.new(sp.outputs[1], rtf.inputs[0])
        l.new(rtf.outputs[0], rt.inputs["Factor"]); l.new(sk.outputs[2], rt.inputs[6]); rt.inputs[7].default_value = (*hex2lin(under), 1)
        final_col = rt.outputs[2]
        mx = n.new("ShaderNodeMath"); mx.operation = "MAXIMUM"; l.new(thr.outputs[0], mx.inputs[0]); l.new(rtf.outputs[0], mx.inputs[1])
        metal_in = mx.outputs[0]
        rg = n.new("ShaderNodeMath"); rg.operation = "MULTIPLY_ADD"; rg.inputs[1].default_value = 0.12   # grime is duller
        l.new(sp.outputs[0], rg.inputs[0])
        _rough_add = rg
    else:
        _rough_add = None
    l.new(final_col, b.inputs["Base Color"])
    met = n.new("ShaderNodeMath"); met.operation = "MULTIPLY"; met.inputs[1].default_value = 0.9
    l.new(metal_in, met.inputs[0]); l.new(met.outputs[0], b.inputs["Metallic"])
    # scratches: long stretched noise, thresholded -> roughness and slight brightening
    sm = n.new("ShaderNodeMapping"); sm.inputs["Scale"].default_value = (2.0, 60.0, 1.0); sm.inputs["Rotation"].default_value = (0, 0, 0.5)
    l.new(tc.outputs["Object"], sm.inputs["Vector"])
    sn = n.new("ShaderNodeTexNoise"); sn.inputs["Scale"].default_value = 6.0; sn.inputs["Detail"].default_value = 2.0
    l.new(sm.outputs[0], sn.inputs["Vector"])
    sr = n.new("ShaderNodeMapRange"); sr.inputs[1].default_value = 0.62; sr.inputs[2].default_value = 0.66
    sr.inputs[3].default_value = rough; sr.inputs[4].default_value = min(0.9, rough + 0.3 * wear)
    l.new(sn.outputs["Fac"], sr.inputs[0])
    if _rough_add is not None:
        l.new(sr.outputs[0], _rough_add.inputs[2]); l.new(_rough_add.outputs[0], b.inputs["Roughness"])
    else:
        l.new(sr.outputs[0], b.inputs["Roughness"])
    if hammer:   # hammertone: voronoi dimples in the normal
        v = n.new("ShaderNodeTexVoronoi"); v.inputs["Scale"].default_value = 55.0
        l.new(tc.outputs["Object"], v.inputs["Vector"])
        bp = n.new("ShaderNodeBump"); bp.inputs["Strength"].default_value = 0.18; bp.inputs["Distance"].default_value = 0.02
        l.new(v.outputs["Distance"], bp.inputs["Height"]); l.new(bp.outputs[0], b.inputs["Normal"])
    return m

def metal(name, base="#c9c9c6", rough=0.18, smudge=0.25, scratches=1.0):
    """Satin metal: very soft large-scale roughness drift (handling), plus sparse fine scratches cut into the surface."""
    m = principled(name, base, rough, metal=1.0)
    n, l = nodes(m); b = n["Principled BSDF"]
    tc = n.new("ShaderNodeTexCoord")
    nz = n.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 1.2; nz.inputs["Detail"].default_value = 1.0
    l.new(tc.outputs["Object"], nz.inputs["Vector"])
    mr = n.new("ShaderNodeMapRange"); mr.inputs[3].default_value = rough; mr.inputs[4].default_value = rough + min(smudge, 0.06)
    l.new(nz.outputs["Fac"], mr.inputs[0])
    if scratches > 0 and WEAR_PNG:
        mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1 / (W * S), 1 / (H * S), 1)
        l.new(tc.outputs["Object"], mp.inputs["Vector"])
        im = n.new("ShaderNodeTexImage"); im.image = bpy.data.images.load(WEAR_PNG, check_existing=True)
        im.image.colorspace_settings.name = "Non-Color"; im.extension = "CLIP"; l.new(mp.outputs[0], im.inputs["Vector"])
        sp = n.new("ShaderNodeSeparateColor"); l.new(im.outputs["Color"], sp.inputs[0])
        amt = n.new("ShaderNodeMath"); amt.operation = "MULTIPLY"; amt.inputs[1].default_value = scratches; l.new(sp.outputs[2], amt.inputs[0])
        ra = n.new("ShaderNodeMath"); ra.operation = "MULTIPLY_ADD"; ra.inputs[1].default_value = 0.3
        l.new(amt.outputs[0], ra.inputs[0]); l.new(mr.outputs[0], ra.inputs[2]); l.new(ra.outputs[0], b.inputs["Roughness"])
        bp = n.new("ShaderNodeBump"); bp.invert = True; bp.inputs["Strength"].default_value = 0.35; bp.inputs["Distance"].default_value = 0.003
        l.new(amt.outputs[0], bp.inputs["Height"]); l.new(bp.outputs[0], b.inputs["Normal"])
    else:
        l.new(mr.outputs[0], b.inputs["Roughness"])
    return m

def bakelite(name, base, rough=0.28):
    m = principled(name, base, rough, coat=0.6)
    n, l = nodes(m); b = n["Principled BSDF"]
    tc = n.new("ShaderNodeTexCoord"); nz = n.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 30.0
    l.new(tc.outputs["Object"], nz.inputs["Vector"])
    mr = n.new("ShaderNodeMapRange"); mr.inputs[3].default_value = rough; mr.inputs[4].default_value = rough + 0.25
    l.new(nz.outputs["Fac"], mr.inputs[0]); l.new(mr.outputs[0], b.inputs["Roughness"])
    return m

# Hardware grid: 48 px margins inside the panel; columns 48-320 | 352-1216 | 1248-1552 (gutters 32 with engraved
# double rules at 336 / 1232); every column starts at y 48 and ends at y 952.
L = dict(
    logo=(48, 48, 272, 88), search=(48, 172, 272, 32), chips=(48, 220, 272, 82), list=(48, 320, 272, 572), listnav=(48, 914, 272, 38),
    header=(352, 74, 496, 64), note=(872, 74, 120, 64), tune=(1016, 74, 120, 64), voice=(1180, 104),
    dome=(784, 452, 232), crt1=(484, 850, 70), crt2=(1084, 850, 70), keys=(620, 838, 328, 44),
    vu=(1248, 48, 304, 160), macro=[(1324, 312), (1324, 472), (1324, 632)], macroR=56, macroWin=(1420, 132, 38),
    rel=(1324, 760), out=(1476, 760), smallR=32, map=(1248, 872, 304, 80),
)
if NEW: L["keys"] = (700, 884, 168, 44)     # handling wear on the ADVANCED key (wear_map.py)
# 0.5.2 centre plate (panel px), the same rectangles as Face in Source/Plugin/PluginEditor.cpp
C52 = dict(plate=(346, 160, 876, 792), tube=(404, 226, 760, 196), endW=26, padY=14, widthC=(604, 588), widthR=54, cutC=(964, 588), cutR=44,
           adv=(700, 884, 168, 44))
GRID = dict(cols=((48, 320), (352, 1216), (1248, 1552)), top=48, bottom=952, rules=(336, 1232))

# handling wear: generated from the layout (wear_map.py), the same map the plugin skin uses
import importlib.util as _ilu
_ws = _ilu.spec_from_file_location("wear_map", os.path.join(HERE, "wear_map.py")); _wm = _ilu.module_from_spec(_ws); _ws.loader.exec_module(_wm)
WEAR_PNG = os.path.join(os.path.dirname(os.path.abspath(OUT)), "_wear_map.png")
_wm.build(L, WEAR_PNG)

M = dict(
    case=metal("case_steel", FIN["case"], 0.38, 0.12) if FIN.get("case_metal") else worn_paint("case", FIN["case"], hammer=FIN["case_hammer"], wear=1.8),
    band=worn_paint("band", FIN.get("band", "#000000"), rough=0.5, wear=1.0, use_map=True),
    panel=worn_paint("panel", FIN["panel"], rough=0.5, hammer=FIN["panel_hammer"], wear=1.0, use_map=True),
    legend=principled("legend", FIN["legend"], 0.55),
    legend_shadow=principled("legend_shadow", "#0d0c0b", 0.9),
    chrome=metal("chrome", "#d9d8d4", 0.22, 0.05) if FIN["trim"] == "chrome" else metal("steel", "#b3b1ac", 0.26, 0.05),   # satin nickel / steel
    alu=metal("alu", "#cfcdc8", 0.28, 0.06),
    screw=metal("screw", "#b8b6b0", 0.25, 0.3),
    knob=bakelite("knob", FIN["knob"], 0.36),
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

if NEW:
    M["plate"] = worn_paint("plate", os.environ.get("XUNIT_PLATE", "#EADFD3"), rough=0.46, wear=0.5, use_map=True)
    M["capmatte"] = principled("cap_matte", "#2a2622", 0.62, coat=0.05)        # U3: matte, slightly warm black cap
    M["knurl"] = bakelite("knurl_body", "#171412", 0.42)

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
if NEW: M["vflux"] = principled("vflux_bore", "#120C07", 0.5)      # 0.5.2: the tube's dark bore; the liquid itself is native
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

def knob(cx, cy, r, z, value=0.5, ticks=11, label=None, label_dy=None, scale=True, tick_z=None):
    """Bakelite skirted knob: engraved scale on the panel, fluted body, aluminium cap, white pointer line.
    0.5.2 (U3): the same heights (the native pointer stays on the cap_top plane), but a finely knurled grip and a matte cap."""
    if NEW: return tactile_knob(cx, cy, r, z, value, ticks, label, label_dy, scale, tick_z)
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
    if not SKIN:
        slab(f"ptr_{cx}_{cy}", [(qx + nx, qy + ny), (px + nx, py + ny), (px - nx, py - ny), (qx - nx, qy - ny)], z + 0.355, z + 0.37, M["pointer"], bevel=0.0, res=1)
    if label: text(label, cx, cy + (label_dy if label_dy is not None else r * 1.75), 15, M["legend"], z, FONT_B, track=0.25)

def ticks_scale(cx, cy, r, z, ticks):
    for k in range(ticks):
        a = math.radians(225 - 270 * k / (ticks - 1))
        major = k % 5 == 0
        r0, r1 = r * 1.18, r * (1.36 if major else 1.28)
        x0, y0 = cx + r0 * math.cos(a), cy - r0 * math.sin(a); x1, y1 = cx + r1 * math.cos(a), cy - r1 * math.sin(a)
        hw = 0.8 if major else 0.5
        nx, ny = -math.sin(a) * hw, -math.cos(a) * hw
        slab(f"tick_{cx}_{cy}_{k}", [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], z, z + 0.0012, M["legend"], bevel=0.0, res=1)

def tactile_knob(cx, cy, r, z, value, ticks, label, label_dy, scale, tick_z):
    """U3 tactile knob: skirt with a fine knurl, knurled grip (many narrow ridges), raised matte cap. The pointer is native."""
    if scale: ticks_scale(cx, cy, r, z if tick_z is None else tick_z, 21 if ticks == 11 else ticks)
    disc(f"skirt_{cx}_{cy}", cx, cy, r * 1.08, z, z + 0.09, M["knob"], bevel=0.03)
    nsk = max(40, int(r * 1.6))
    for k in range(nsk):            # skirt knurl: short radial ridges on the skirt's top edge
        a = 2 * math.pi * k / nsk; ca, sa = math.cos(a), math.sin(a); w_ = 0.9
        p0, p1 = (cx + r * 0.90 * ca, cy + r * 0.90 * sa), (cx + r * 1.06 * ca, cy + r * 1.06 * sa)
        slab(f"sknurl_{cx}_{cy}_{k}", [(p0[0] - sa * w_, p0[1] + ca * w_), (p1[0] - sa * w_, p1[1] + ca * w_), (p1[0] + sa * w_, p1[1] - ca * w_), (p0[0] + sa * w_, p0[1] - ca * w_)],
             z + 0.07, z + 0.105, M["knob"], bevel=0.004, res=1)
    disc(f"body_{cx}_{cy}", cx, cy, r * 0.84, z + 0.09, z + 0.32, M["knurl"], bevel=0.03, seg=96)
    ng = max(36, int(r * 1.2))
    for k in range(ng):             # grip knurl: narrow vertical ridges round the body
        a = 2 * math.pi * k / ng
        disc(f"flute_{cx}_{cy}_{k}", cx + r * 0.845 * math.cos(a), cy + r * 0.845 * math.sin(a), r * 0.028 + 0.6, z + 0.11, z + 0.30, M["knurl"], bevel=0.004, seg=10)
    disc(f"capring_{cx}_{cy}", cx, cy, r * 0.78, z + 0.31, z + 0.335, M["chrome"], bevel=0.008)
    disc(f"cap_{cx}_{cy}", cx, cy, r * 0.74, z + 0.32, z + 0.36, M["capmatte"], bevel=0.02)
    if not SKIN:
        a = math.radians(225 - 270 * value)
        px, py = cx + r * 0.70 * math.cos(a), cy - r * 0.70 * math.sin(a); qx, qy = cx + r * 0.14 * math.cos(a), cy - r * 0.14 * math.sin(a)
        nx, ny = -math.sin(a) * 1.6, -math.cos(a) * 1.6
        slab(f"ptr_{cx}_{cy}", [(qx + nx, qy + ny), (px + nx, py + ny), (px - nx, py - ny), (qx - nx, qy - ny)], z + 0.355, z + 0.37, M["pointer"], bevel=0.0, res=1)
    if label: text(label, cx, cy + (label_dy if label_dy is not None else r * 1.75), 15, M["legend"], z, FONT_B, track=0.25)

def pushkey(x, y, w, h, mat, z, label=None, lit=False):
    rbox(f"keywell_{x}", x - 4, y - 4, w + 8, h + 8, 5, z - 0.02, z + 0.01, M["rubber"], bevel=0.01)
    rbox(f"key_{x}", x, y, w, h, 3.5, z, z + (0.13 if not lit else 0.09), mat, bevel=0.03)
    if label: text(label, x + w / 2, y + h + 20, 12, M["legend"], z, FONT_B, track=0.3)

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

# ------------------------------------------------------------------------------------------------ case + panel
form = FIN["form"]
if form in ("rack", "console"):   # rack-style front / stainless console frame
    rbox("case", 2, 2, W - 4, H - 4, 14, 0, Z - 0.02, M["case"], bevel=0.06, holes=() if NEW else (circ_loop(*L["dome"][:2], L["dome"][2] - 6)[::-1],))
elif form == "cabinet":  # desktop cabinet, generous radius
    rbox("case", 2, 2, W - 4, H - 4, 34, 0, Z - 0.02, M["case"], bevel=0.12)
else:                    # field case with corner protectors
    rbox("case", 2, 2, W - 4, H - 4, 22, 0, Z - 0.02, M["case"], bevel=0.08)
_vcx, _vcy, _vr = L["dome"]
_hole = () if NEW else (circ_loop(_vcx, _vcy, _vr - 6)[::-1],)
rbox("panel", 26, 26, W - 52, H - 52, 10, Z - 0.1, Z, M["panel"], bevel=0.025, holes=_hole)
if FIN.get("band"):  # two-tone face: darker lower band, like the console in the reference
    slab("band", rr_loop(26, 742, W - 52, H - 26 - 742, 10), Z - 0.1, Z + 0.0003, M["band"], bevel=0.004)   # flush: legends sit on it
if not NEW: ring("vessel_well", _vcx, _vcy, _vr - 4, _vr - 9, Z - 0.66, Z, M["vwall"], bevel=0.005)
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
for x in GRID["rules"]:
    for dx in (-2, 2):
        slab(f"rule_{x}_{dx}", [(x + dx, GRID["top"]), (x + dx + 1.2, GRID["top"]), (x + dx + 1.2, GRID["bottom"]), (x + dx, GRID["bottom"])], Z, Z + 0.0012, M["legend"], bevel=0, res=1)

# ---- logo nameplate (logo itself is chosen separately; plate shows the engraved word mark)
lx, ly, lw, lh = L["logo"]
rbox("plate", lx, ly, lw, lh, 6, Z, Z + 0.05, M["chrome"], bevel=0.02)
rbox("plate_in", lx + 6, ly + 6, lw - 12, lh - 12, 4, Z + 0.03, Z + 0.06, M["sub"] if FIN["sub"] else M["panel"], bevel=0.01)
# the X badge (logo option 1): heavy X held in a ring, R4N cut into the bottom of the rim
bcx, bcy, bR, bw = lx + 54, ly + lh / 2, 36.0, 6.5
from shapely.geometry import Point as _Pt, LineString as _Ls, box as _box
from shapely.ops import unary_union as _union
_a = (bR - bw) / math.sqrt(2)
_badge = _union([_Pt(bcx, bcy).buffer(bR, 64).difference(_Pt(bcx, bcy).buffer(bR - bw, 64)),
                 _Ls([(bcx - _a, bcy - _a), (bcx + _a, bcy + _a)]).buffer(5.5, cap_style="flat"),
                 _Ls([(bcx - _a, bcy + _a), (bcx + _a, bcy - _a)]).buffer(5.5, cap_style="flat")])
_badge = _badge.difference(_box(bcx - 15, bcy + bR - 9, bcx + 15, bcy + bR + 7))   # gap in the rim for R4N
for _k, _pl in enumerate(getattr(_badge, "geoms", [_badge])):
    slab(f"badge_{_k}", list(_pl.exterior.coords)[:-1], Z + 0.06, Z + 0.075, M["legend"],
         holes=tuple(list(r.coords)[:-1] for r in _pl.interiors), bevel=0.0)   # one solid shape: no overlapping strokes
text("R4N", bcx, bcy + bR - 1, 9, M["legend"], Z + 0.06, FONT_B, track=0.3, shadow=False)
_tx = (lx + 98 + lx + lw - 12) / 2      # centred in the plate area right of the badge
text("VANTA", _tx, ly + 38, 19, M["legend"], Z + 0.06, FONT_B, track=0.6)
text("ENGINE", _tx, ly + 60, 11, M["legend"], Z + 0.06, FONT_R, track=0.8)
for (sx, sy) in ((lx + 10, ly + 10), (lx + lw - 10, ly + 10), (lx + 10, ly + lh - 10), (lx + lw - 10, ly + lh - 10)): screw(sx, sy, 3, Z + 0.05)

# ---- preset section
x, y, w, h = L["search"]; window("search", x, y, w, h, Z, 4)
text("PRESETS", x, y - 16, 12, M["legend"], Z, FONT_B, align="LEFT", track=0.4)
x, y, w, h = L["chips"]
cwid = (w - 16) / 3
for i in range(9):
    cx = x + (i % 3) * (cwid + 8); cy = y + (i // 3) * 30
    if SKIN: _cm, _cz = (M["red"], Z + 0.035) if SKIN == "down" else (M["creamkey"], Z + 0.05)
    else: _cm, _cz = (M["creamkey"] if i else M["red"]), Z + 0.05
    rbox(f"chip_{i}", cx, cy, cwid, 22, 3, Z, _cz, _cm, bevel=0.012)
x, y, w, h = L["list"]; window("list", x, y, w, h, Z, 6)
x, y, w, h = L["listnav"]
for i, lab in enumerate(("PREV", "NEXT", "SAVE")):   # legends printed on the key caps (like the reference console)
    kx = x + i * (cwid + 8)
    pushkey(kx, y, cwid, h, M["whitekey"], Z, None, lit=(SKIN == "down"))
    text(lab, kx + cwid / 2, y + h / 2, 11, M["legend"], Z + 0.13, FONT_B, track=0.35, shadow=False)

# ---- header readouts
for key, lab in (("header", "PRESET"), ("note", "NOTE"), ("tune", "A4 TUNE")):
    x, y, w, h = L[key]; window(key, x, y, w, h, Z, 5)
    text(lab, x - 4, y - 22, 11, M["legend"], Z, FONT_B, align="LEFT", track=0.4)

def xtube(name, x0, x1, py, zc, ro, ri, mat, seg=96):
    """Cylinder along x (panel px x0..x1, centre row py, axis height zc, radii in BU); ri = 0: solid, else a pipe."""
    bm = bmesh.new(); wy = (H - py) * S
    def ringv(x, r): return [bm.verts.new((x * S, wy + r * math.cos(2 * math.pi * j / seg), zc + r * math.sin(2 * math.pi * j / seg))) for j in range(seg)]
    o0, o1 = ringv(x0, ro), ringv(x1, ro)
    for j in range(seg): bm.faces.new((o0[j], o1[j], o1[(j + 1) % seg], o0[(j + 1) % seg]))
    if ri > 0:
        i0, i1 = ringv(x0, ri), ringv(x1, ri)
        for j in range(seg):
            bm.faces.new((i0[(j + 1) % seg], i1[(j + 1) % seg], i1[j], i0[j]))
            bm.faces.new((o0[(j + 1) % seg], i0[(j + 1) % seg], i0[j], o0[j])); bm.faces.new((o1[j], i1[j], i1[(j + 1) % seg], o1[(j + 1) % seg]))
    else:
        bm.faces.new(o0[::-1]); bm.faces.new(o1)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p_ in me.polygons: p_.use_smooth = True
    ob = link(bpy.data.objects.new(name, me)); ob.data.materials.append(mat)
    eb = ob.modifiers.new("edges", "BEVEL"); eb.width = 0.006; eb.segments = 2; eb.limit_method = "ANGLE"
    return ob

ZP = Z + 0.03          # 0.5.2 centre plate surface
def tube_axis():
    tx, ty, tw, th = C52["tube"]; R_ = (th - 2 * C52["padY"]) / 2 * S
    return tx, ty, tw, th, R_, ZP + R_ + 0.14       # the tube rests on two saddles 14 px above the plate

def build_centre_plate():
    """X 0.5.2 centre plate: raised warm ivory plate, horizontal V-FLUX glass tube on saddles with steel end fittings and two
    clamps, WIDTH / WIDTH CUTOFF tactile knobs with engraved scales and readout windows, the ADVANCED key and its lamp."""
    px_, py_, pw_, ph_ = C52["plate"]
    rbox("cplate", px_, py_, pw_, ph_, 8, Z - 0.03, ZP, M["plate"], bevel=0.012)
    for (sx, sy) in ((px_ + 14, py_ + 14), (px_ + pw_ - 14, py_ + 14), (px_ + 14, py_ + ph_ - 14), (px_ + pw_ - 14, py_ + ph_ - 14)): screw(sx, sy, 5.5, ZP)
    # ---- V-FLUX tube
    tx, ty, tw, th, R_, zc = tube_axis()
    cy_ = ty + th / 2; bx0, bx1 = tx + C52["endW"], tx + tw - C52["endW"]
    steel = M["chrome"]
    xtube("tube_glass", bx0 - 6, bx1 + 6, cy_, zc, R_, R_ - 0.035, M["glass"], seg=128)
    xtube("vflux_core", bx0 - 4, bx1 + 4, cy_, zc, R_ - 0.05, 0, M["vflux"], seg=96)       # the liquid's place (native)
    capw = C52["endW"] + R_ / S * 0.35
    for side in (0, 1):
        x0 = tx if side == 0 else tx + tw - capw; x1 = x0 + capw
        xtube(f"tube_end_{side}", x0, x1, cy_, zc, R_ + 0.08, 0, steel, seg=96)
        for k in (1, 2, 3):      # turned grooves
            gx = x0 + capw * 0.25 * k
            xtube(f"tube_groove_{side}_{k}", gx - 1.2, gx + 1.2, cy_, zc, R_ + 0.085, 0, M["legend_shadow"], seg=96)
        xtube(f"tube_collar_{side}", (x1 - 3) if side == 0 else x0, (x1) if side == 0 else (x0 + 3), cy_, zc, R_ + 0.11, 0, steel, seg=96)
        rbox(f"tube_foot_{side}", x0 + 2, cy_ - 56, capw - 4, 112, 6, ZP - 0.01, zc - 0.2, steel, bevel=0.02)     # pedestal
        for (fx, fy) in ((x0 + capw / 2, cy_ - 46), (x0 + capw / 2, cy_ + 46)): screw(fx, fy, 4.0, ZP)
    for f in (0.30, 0.70):       # clamps: a steel strap over the tube, screwed down through two tabs
        xc = bx0 + (bx1 - bx0) * f
        xtube(f"clamp_{f}", xc - 9, xc + 9, cy_, zc, R_ + 0.05, R_ + 0.002, M["knob"], seg=96)
        for sgn in (-1, 1):
            rbox(f"clamp_tab_{f}_{sgn}", xc - 12, cy_ + sgn * (R_ / S + 4) - 9, 24, 18, 3, ZP - 0.01, ZP + 0.04, M["knob"], bevel=0.01)
            screw(xc, cy_ + sgn * (R_ / S + 4), 4.0, ZP + 0.04)
        slab(f"clamp_post_{f}", rr_loop(xc - 8, cy_ - R_ / S - 6, 16, 2 * R_ / S + 12, 3), ZP - 0.01, zc - R_ * 0.55, M["knob"], bevel=0.01)   # saddle
    text("V-FLUX", 784, 454, 13, M["legend"], ZP, FONT_B, track=0.8)
    # ---- WIDTH / WIDTH CUTOFF
    for (kx, ky), r_, lab in ((C52["widthC"], C52["widthR"], "WIDTH"), (C52["cutC"], C52["cutR"], "WIDTH CUTOFF")):
        knob(kx, ky, r_, Z, 0.5, ticks=21, tick_z=ZP)
        text(lab, kx, ky - C52["widthR"] * 1.55, 13, M["legend"], ZP, FONT_B, track=0.3)
        window(f"win_{lab}", kx - 64, ky + 92 - 18, 128, 36, ZP, 4)
    wx_, cx_ = C52["widthC"][0] + C52["widthR"] * 1.55, C52["cutC"][0] - C52["cutR"] * 1.75; yb = C52["widthC"][1]
    slab("bracket", [(wx_, yb - 0.5), (cx_, yb - 0.5), (cx_, yb + 0.5), (wx_, yb + 0.5)], ZP, ZP + 0.0012, M["legend"], bevel=0, res=1)
    text("MONO BELOW", 784, yb - 12, 9.5, M["legend"], ZP, FONT_B, track=0.35)
    text("THE CUTOFF", 784, yb + 12, 9.5, M["legend"], ZP, FONT_B, track=0.35)
    # ---- ADVANCED key, legend printed on the cap, lamp above (lit natively when the drawer is open)
    ax, ay, aw, ah = C52["adv"]
    lit = SKIN == "down"
    pushkey(ax, ay, aw, ah, M["creamkey"], ZP, None, lit=lit)
    text("ADVANCED", ax + aw / 2, ay + ah / 2, 12, M["legend"], ZP + (0.09 if lit else 0.13), FONT_B, track=0.35, shadow=False)
    ring("advlamp_bezel", ax + aw / 2, ay - 12, 7.5, 4.5, ZP, ZP + 0.05, M["chrome"], bevel=0.012)
    disc("advlamp", ax + aw / 2, ay - 12, 4.6, ZP, ZP + 0.04, M["rubber"], bevel=0.01, seg=24)

def build_dome_unit():
    global cx, cy, rd, x, y, w, h
    # ---- V-FLUX vessel: bolted chrome rim, domed glass, the liquid
    cx, cy, rd = L["dome"]
    # the X behind the porthole (from the 2D panel): four engraved strokes on the diagonals, from under the flange outwards
    for sx in (-1, 1):
        for sy in (-1, 1):
            r0, r1 = (rd + 10) / math.sqrt(2), 262.0
            x0, y0, x1, y1 = cx + sx * r0, cy + sy * r0, cx + sx * r1, cy + sy * r1
            nx, ny = 2.2 * sy / math.sqrt(2), -2.2 * sx / math.sqrt(2)
            slab(f"xstroke_{sx}_{sy}", [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], Z, Z + 0.0012, M["legend"], bevel=0, res=1)
    ring("vessel_flange", cx, cy, rd + 26, rd - 6, Z, Z + 0.10, M["chrome"], bevel=0.04)
    ring("vessel_gasket", cx, cy, rd - 4, rd - 14, Z + 0.06, Z + 0.09, M["rubber"], bevel=0.01)
    for k in range(16):
        a = 2 * math.pi * (k + 0.5) / 16
        screw(cx + (rd + 13) * math.cos(a), cy + (rd + 13) * math.sin(a), 5.5, Z + 0.10, ang=random.uniform(0, 180))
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
            amp = 0.024 if VIEW == "ortho" else (0.02 if SKIN else 0.05)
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
    text("V-FLUX", cx, cy + rd + 46, 14, M["legend"], Z, FONT_B, track=0.8)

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
        pushkey(x + i * 68, y, 56, h, cols[i], Z, lab, lit=(SKIN == "down") if SKIN else (i == 0))
        disc(f"keylamp_{i}", x + i * 68 + 28, y - 14, 3.5, Z, Z + 0.06, M["lamp"] if (i == 0 and not SKIN) else M["rubber"], bevel=0.01, seg=24)

if NEW: build_centre_plate()
else: build_dome_unit()

# ---- right column: meter, macros, release/output, mapping card
x, y, w, h = L["vu"]
_vin = rr_loop(x + 12, y + 12, w - 24, h - 24, 5)
slab("vu_bezel", rr_loop(x, y, w, h, 9), Z, Z + 0.34, M["chrome"], holes=(_vin[::-1],), bevel=0.04)          # deep frame
slab("vu_well", rr_loop(x + 12, y + 12, w - 24, h - 24, 5), Z + 0.02, Z + 0.33, M["rubber"],
     holes=(rr_loop(x + 15, y + 15, w - 30, h - 30, 4)[::-1],), bevel=0.0)                                      # black inner walls
vudial = principled("vu_dial", "#efe5c6", 0.65, emit="#ffcf86", emit_strength=0.35)                              # warm backlit card
rbox("vu_dial", x + 15, y + 15, w - 30, h - 30, 4, Z + 0.02, Z + 0.04, vudial, bevel=0.002)
vcx, vcy = x + w / 2, y + h + 6          # pivot below the visible card, hidden by the movement cover
Rs = 104
def _arc(name, r0, r1, a0, a1, mat, z):
    pts = [(vcx + r1 * math.cos(math.radians(a)), vcy - r1 * math.sin(math.radians(a))) for a in [a0 + (a1 - a0) * k / 40 for k in range(41)]]
    pts += [(vcx + r0 * math.cos(math.radians(a)), vcy - r0 * math.sin(math.radians(a))) for a in [a1 + (a0 - a1) * k / 40 for k in range(41)]]
    slab(name, pts, z, z + 0.001, mat, bevel=0, res=1)
_arc("vu_scale", Rs - 0.8, Rs + 0.8, 142, 38, M["needle"], Z + 0.04)
_arc("vu_red", Rs, Rs + 7, 61, 38, M["red"], Z + 0.04)
for db_, lab in ((-20, "20"), (-10, "10"), (-7, "7"), (-5, "5"), (-3, "3"), (-2, ""), (-1, ""), (0, "0"), (1, ""), (2, ""), (3, "3")):
    vu_ = 10 ** (db_ / 20); a = 142 - (142 - 38) * (vu_ / 10 ** (3 / 20)) ** 0.75
    big = lab != ""
    r0, r1 = Rs, Rs + (11 if big else 7)
    ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a)); nx, ny = sa * 0.8, ca * 0.8
    slab(f"vu_t{db_}", [(vcx + r0 * ca + nx, vcy - r0 * sa + ny), (vcx + r1 * ca + nx, vcy - r1 * sa + ny), (vcx + r1 * ca - nx, vcy - r1 * sa - ny), (vcx + r0 * ca - nx, vcy - r0 * sa - ny)],
         Z + 0.04, Z + 0.041, M["red"] if db_ > 0 else M["needle"], bevel=0, res=1)
    if big: text(lab, vcx + (Rs + 19) * ca, vcy - (Rs + 19) * sa, 10, M["red"] if db_ > 0 else M["needle"], Z + 0.04, FONT_B, shadow=False)
text("VU", vcx, y + h - 74, 14, M["needle"], Z + 0.04, FONT_B, track=0.4, shadow=False)
a = math.radians(118)
_n0 = 30   # the needle begins under the movement cover (its pivot is hidden below the window)
if not SKIN: slab("vu_needle", [(vcx + _n0 * math.cos(a) - 1.1, vcy - _n0 * math.sin(a)), (vcx + _n0 * math.cos(a) + 1.1, vcy - _n0 * math.sin(a)),
                   (vcx + 114 * math.cos(a) + 0.5, vcy - 114 * math.sin(a)), (vcx + 114 * math.cos(a) - 0.5, vcy - 114 * math.sin(a))],
     Z + 0.12, Z + 0.125, M["needle"], bevel=0, res=1)                                                           # floats above the card
from shapely.geometry import Polygon as _Poly, box as _bx
_cov = [(vcx + 50 * math.cos(math.radians(t)), vcy - 50 * math.sin(math.radians(t))) for t in range(0, 181, 6)]
_cov = list(_Poly(_cov).intersection(_bx(x + 15, y, x + w - 15, y + h - 15)).exterior.coords)[:-1]   # stays inside the well
slab("vu_cover", _cov, Z + 0.04, Z + 0.16, M["knob"], bevel=0.02)                                                  # movement cover
# curved front glass (slight cylindrical bulge) so it catches the light like a real meter window
bm = bmesh.new(); gw, gh = (w - 24) * S, (h - 24) * S; gx0, gy0 = P(x + 12, y + h - 12)
nu, nv = 24, 12; vs = []
for j in range(nv + 1):
    row = []
    for i in range(nu + 1):
        u = i / nu; v = j / nv
        zz = Z + 0.29 + 0.06 * math.sin(math.pi * u)
        row.append(bm.verts.new((gx0 + u * gw, gy0 + v * gh, zz)))
    vs.append(row)
for j in range(nv):
    for i in range(nu): bm.faces.new((vs[j][i], vs[j][i + 1], vs[j + 1][i + 1], vs[j + 1][i]))
me = bpy.data.meshes.new("vu_glass"); bm.to_mesh(me); bm.free()
vuglass = principled("vu_glass", "#ffffff", 0.02, transmission=1.0, ior=1.5)
_gn, _gl = nodes(vuglass); _gb = _gn["Principled BSDF"]
_dust = _gn.new("ShaderNodeBsdfDiffuse"); _dust.inputs["Color"].default_value = (0.8, 0.78, 0.74, 1)
_gtc = _gn.new("ShaderNodeTexCoord"); _gnz = _gn.new("ShaderNodeTexNoise"); _gnz.inputs["Scale"].default_value = 30.0
_gl.new(_gtc.outputs["Object"], _gnz.inputs["Vector"])
_gmr = _gn.new("ShaderNodeMapRange"); _gmr.inputs[3].default_value = 0.02; _gmr.inputs[4].default_value = 0.09; _gl.new(_gnz.outputs["Fac"], _gmr.inputs[0])
_gmix = _gn.new("ShaderNodeMixShader"); _gl.new(_gmr.outputs[0], _gmix.inputs[0]); _gl.new(_gb.outputs[0], _gmix.inputs[1]); _gl.new(_dust.outputs[0], _gmix.inputs[2])
_gl.new(_gmix.outputs[0], _gn["Material Output"].inputs["Surface"])          # faint dust film: the glass reads as glass
og = link(bpy.data.objects.new("vu_glass", me)); og.data.materials.append(vuglass)
sol = og.modifiers.new("solid", "SOLIDIFY"); sol.thickness = 0.012
for pol in me.polygons: pol.use_smooth = True
wx_, ww_, wh_ = L["macroWin"]
for (mx, my), lab, val in zip(L["macro"], ("WEIGHT", "BITE", "MOTION"), (0.5, 0.3, 0.0)):
    knob(mx, my, L["macroR"], Z, val, label=None)
    text(lab, wx_, my - 30, 20, M["legend"], Z, FONT_B, align="LEFT", track=0.3)       # label and readout share the knob's rows
    window(f"val_{lab}", wx_, my - 8, ww_, wh_, Z, 4)
for (kx, ky), lab, val in ((L["rel"], "RELEASE", 0.35), (L["out"], "OUTPUT", 0.8)):
    knob(kx, ky, L["smallR"], Z, val, label=lab, label_dy=68)
x, y, w, h = L["map"]
rbox("card_holder", x, y, w, h, 4, Z, Z + 0.04, M["chrome"], bevel=0.015)
rbox("card", x + 6, y + 6, w - 12, h - 12, 2, Z + 0.02, Z + 0.045, M["dial"], bevel=0.002)
text("MACRO CONTROLS", x, y - 14, 11, M["legend"], Z, FONT_B, align="LEFT", track=0.4)
toggle(*L['voice'], Z, up=(SKIN != "down"))


# ------------------------------------------------------------------------------------------------ top cover hardware
def build_top(R, t, top_f, top_u, D):
    """Hardware on the top cover. Built with the faceplate helpers in 'top px' (x across 0..1600, y = 1000 at the front
    edge of the cover, smaller y towards the back: 1 px = 0.01), then mounted on the cover by one parent transform
    (axes X, -F, U: right-handed, so legends read correctly from the front)."""
    from mathutils import Matrix
    Uv, Fv = Vector((0, math.cos(t), math.sin(t))), Vector((0, -math.sin(t), math.cos(t)))
    origin = R(0, top_f, top_u)          # top px y = 1000 (world y offset 0) is the front edge of the cover
    mt = Matrix.Identity(4)
    for i, col in enumerate((Vector((1, 0, 0)), -Fv, Uv)):
        for j in range(3): mt[j][i] = col[j]
    for j in range(3): mt[j][3] = origin[j]
    before = set(bpy.data.objects)
    zt = 0.0
    yb = 1000 - (D + top_f) * 100 + 18       # back edge of the cover in top px (+ margin); the cover is D + top_f deep
    # vent grilles (stamped louvres) at the back left and back centre
    for gx in (330, 760):
        rbox(f"grille_{gx}", gx, yb + 20, 380, 150, 8, zt - 0.01, zt + 0.012, M["band"], bevel=0.006)
        for k in range(13):
            rbox(f"louvre_{gx}_{k}", gx + 18 + k * 27.5, yb + 34, 14, 122, 6, zt + 0.004, zt + 0.035, M["rubber"], bevel=0.006)
    # connector strip along the left edge of the cover: three locking chassis sockets, front to back
    rbox("conn_plate", 58, yb + 4, 184, 1000 - yb - 22, 8, zt, zt + 0.05, M["chrome"], bevel=0.02)
    sockets = []
    for k, (lab, r) in enumerate((("MAINS", 50), ("LINE OUT", 44), ("CONTROL", 44))):
        cx_, cy_ = 150, yb + 86 + k * 168
        rbox(f"sock_flange_{k}", cx_ - r - 16, cy_ - r - 16, 2 * r + 32, 2 * r + 32, 6, zt + 0.05, zt + 0.10, M["chrome"], bevel=0.015)
        for (dx, dy) in ((-1, -1), (1, -1), (-1, 1), (1, 1)): screw(cx_ + dx * (r + 7), cy_ + dy * (r + 7), 4, zt + 0.10)
        ring(f"sock_{k}", cx_, cy_, r + 4, r - 4, zt + 0.10, zt + 0.18, M["chrome"], bevel=0.02)
        disc(f"sock_in_{k}", cx_, cy_, r - 4, zt + 0.05, zt + 0.12, M["rubber"], bevel=0.005)
        text(lab, cx_, cy_ + r + 30, 11, M["legend"], zt + 0.05, FONT_B, track=0.3)
        sockets.append((cx_, cy_, r))
    # front strip: serial plate, voltage selector, fuse holder, power switch + pilot lamp
    rbox("serial", 340, 830, 380, 104, 4, zt, zt + 0.03, M["chrome"], bevel=0.008)
    rbox("serial_in", 348, 838, 364, 88, 3, zt + 0.015, zt + 0.032, M["knob"], bevel=0.003)      # black ID plate, light engraving
    for (sx, sy) in ((356, 846), (704, 846), (356, 918), (704, 918)): screw(sx, sy, 4, zt + 0.03)
    text("R4N  INSTRUMENTS", 530, 856, 13, M["legend_light"], zt + 0.032, FONT_B, track=0.5, shadow=False)
    text("MODEL X-1   VANTA ENGINE", 530, 880, 10, M["legend_light"], zt + 0.032, FONT_R, track=0.4, shadow=False)
    text("SER. NO. 0031     115 / 230 V  50-60 HZ", 530, 904, 9, M["legend_light"], zt + 0.032, FONT_R, track=0.3, shadow=False)
    # voltage selector: slotted chrome disc in a bezel
    ring("vsel_bezel", 1030, 880, 30, 22, zt, zt + 0.05, M["chrome"], bevel=0.015)
    disc("vsel", 1030, 880, 22, zt, zt + 0.04, M["screw"], bevel=0.01)
    slab("vsel_slot", [(1014, 878), (1046, 878), (1046, 882), (1014, 882)], zt + 0.035, zt + 0.045, M["legend_shadow"], bevel=0, res=1)
    text("115", 1000, 838, 10, M["legend"], zt, FONT_B, track=0.3); text("230", 1060, 838, 10, M["legend"], zt, FONT_B, track=0.3)
    text("VOLTS", 1030, 928, 10, M["legend"], zt, FONT_B, track=0.4)
    # fuse holder: knurled black bayonet cap
    ring("fuse_nut", 1160, 880, 24, 16, zt, zt + 0.05, M["chrome"], bevel=0.012)
    disc("fuse_cap", 1160, 880, 17, zt, zt + 0.22, M["knob"], bevel=0.03, seg=24)
    text("FUSE 1A", 1160, 928, 10, M["legend"], zt, FONT_B, track=0.4)
    # power: chrome bat toggle on a dress plate, red jewel pilot lamp
    rbox("pwr_plate", 1250, 828, 110, 112, 6, zt, zt + 0.03, M["chrome"], bevel=0.01)
    toggle(1305, 878, zt + 0.03, up=(SKIN != "off"), labels=("ON", "OFF"))
    ring("pilot_bezel", 1420, 878, 22, 13, zt, zt + 0.08, M["chrome"], bevel=0.02)
    jewel = principled("jewel", "#c8281e", 0.08, transmission=0.0, emit="#ff3a20", emit_strength=4.0)
    if SKIN == "off": jewel = principled("jewel_off", "#5a1410", 0.08)
    disc("pilot", 1420, 878, 14, zt, zt + 0.16, jewel, bevel=0.06, seg=48)
    text("POWER", 1340, 812, 12, M["legend"], zt, FONT_B, track=0.4)
    new = [o for o in bpy.data.objects if o not in before]
    for o in new:
        o.matrix_world = mt @ o.matrix_world
    # thick rubber cables: rise from the sockets, bend over the back edge and fall to the desk behind the unit
    cab = principled("cable", "#161514", 0.55, coat=0.1)
    _cn, _cl = nodes(cab); _ctc = _cn.new("ShaderNodeTexCoord"); _cw = _cn.new("ShaderNodeTexNoise"); _cw.inputs["Scale"].default_value = 3.0
    _cl.new(_ctc.outputs["Object"], _cw.inputs["Vector"])
    _cbp = _cn.new("ShaderNodeBump"); _cbp.inputs["Strength"].default_value = 0.15; _cl.new(_cw.outputs["Fac"], _cbp.inputs["Height"])
    _cl.new(_cbp.outputs[0], _cn["Principled BSDF"].inputs["Normal"])     # slightly lumpy, used rubber
    plug = metal("plug", "#9c9a95", 0.35, 0.25)
    knurl = metal("knurl", "#8c8a85", 0.45, 0.2)
    _kn, _kl = nodes(knurl); _ktc = _kn.new("ShaderNodeTexCoord"); _kw = _kn.new("ShaderNodeTexWave"); _kw.inputs["Scale"].default_value = 60.0
    _kw.wave_type = "RINGS"; _kl.new(_ktc.outputs["Object"], _kw.inputs["Vector"])
    _kbp = _kn.new("ShaderNodeBump"); _kbp.inputs["Strength"].default_value = 0.5; _kl.new(_kw.outputs["Fac"], _kbp.inputs["Height"])
    _kl.new(_kbp.outputs[0], _kn["Principled BSDF"].inputs["Normal"])
    def top_pt(px, py, h): return mt @ Vector((px * S, (H - py) * S, h))
    if NEW:   # U4: restrained. Two slim cables (mains, line out); the control socket carries a chained dust cap
        cx_, cy_, r = sockets[2]
        cap_ = principled("dustcap", "#1a1816", 0.5)
        o = bpy.data.objects.new("dustcap", None)
        for nm_, (h0, h1, rr_) in (("dustcap_body", (0.18, 0.30, r * S + 0.02)), ("dustcap_top", (0.30, 0.33, r * S - 0.03))):
            cu = bpy.data.curves.new(nm_, "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = rr_; cu.bevel_resolution = 8; cu.use_fill_caps = True
            sp = cu.splines.new("POLY"); sp.points.add(1)
            sp.points[0].co = (*top_pt(cx_, cy_, h0), 1); sp.points[1].co = (*top_pt(cx_, cy_, h1), 1)
            link(bpy.data.objects.new(nm_, cu)).data.materials.append(cap_)
        sockets = sockets[:2]
    for k, (cx_, cy_, r) in enumerate(sockets):
        rad = (0.42 if k == 0 else 0.34) if not NEW else (0.24 if k == 0 else 0.19)
        def tube(nm, h0, h1, rr, m):
            cu = bpy.data.curves.new(nm, "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = rr; cu.bevel_resolution = 8; cu.use_fill_caps = True
            sp = cu.splines.new("POLY"); sp.points.add(1)
            sp.points[0].co = (*top_pt(cx_, cy_, h0), 1); sp.points[1].co = (*top_pt(cx_, cy_, h1), 1)
            o = link(bpy.data.objects.new(nm, cu)); o.data.materials.append(m); return o
        tube(f"plug_ring_{k}", 0.16, 0.42, r * S + 0.06, knurl)            # knurled coupling ring
        tube(f"plug_body_{k}", 0.42, 0.82 + r * S, r * S - 0.02, plug)     # plug body (right-angle connector)
        exit_dir = Vector((-1, 0, 0))                                        # all three right-angle plugs face left
        def seg(nm, a_, b_, rr, m):
            cu = bpy.data.curves.new(nm, "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = rr; cu.bevel_resolution = 8; cu.use_fill_caps = True
            sp = cu.splines.new("POLY"); sp.points.add(1); sp.points[0].co = (*a_, 1); sp.points[1].co = (*b_, 1)
            o = link(bpy.data.objects.new(nm, cu)); o.data.materials.append(m); return o
        elbow0 = top_pt(cx_, cy_, 0.82)
        seg(f"plug_elbow_{k}", elbow0, elbow0 + exit_dir * (r * S + 0.35), r * S - 0.04, plug)
        b0 = elbow0 + exit_dir * (r * S + 0.35)
        seg(f"plug_boot_{k}", b0, b0 + exit_dir * 0.55, rad * 1.18, cab)                 # moulded strain-relief boot
        for j in range(4): seg(f"plug_rib_{k}_{j}", b0 + exit_dir * (0.05 + j * 0.12), b0 + exit_dir * (0.10 + j * 0.12), rad * 1.27, cab)
        cu = bpy.data.curves.new(f"cable_{k}", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = rad; cu.bevel_resolution = 8; cu.use_fill_caps = True
        sp = cu.splines.new("BEZIER")
        Bk = -Fv; Xr = Vector((1, 0, 0))
        u_desk = -0.16 + rad
        f_s = top_f - (1000 - cy_) * S                     # socket depth on the cover
        p0 = b0 + exit_dir * 0.55
        DB = -D - 3.0     # back edge of the desk
        Xl = Vector((-1, 0, 0))
        if NEW:   # run together over the left cheek, straight down its side and back along the desk, out of the way
            pts = [(p0, Xl * 0.5),
                   (R(-1.05, f_s - 0.1, top_u + 0.30), Xl * 0.35 - Uv * 0.35),
                   (R(-0.85 - 0.18 * k, f_s - 0.6 - 0.25 * k, top_u * 0.45), -Uv * 1.2 - Fv * 0.3),
                   (R(-0.95 - 0.30 * k, -D * 0.55, u_desk), -Fv * 1.2),
                   (R(-1.1 - 0.35 * k, -D - 2.6, u_desk), -Fv * 1.0)]
        else: pts = [(p0, Xl * 0.5),
               (R(-1.15, f_s, top_u + 0.5), Xl * 0.45 - Uv * 0.45),                         # over the left cheek
               (R(-1.35 - 0.1 * k, f_s + 0.25, top_u * 0.42), -Uv * 1.3),                    # down the side
               (R(-1.75 - 0.15 * k, f_s + 1.3, u_desk), Fv * 0.7 + Xl * 0.5),               # onto the table
               (R(-2.6 - rad - 0.06, f_s + 1.7 + 0.1 * k, u_desk - 0.45), -Uv * 0.6 + Xl * 0.15),   # over the table's edge
               (R(-2.6 - rad - 0.25, f_s + 1.8 + 0.15 * k, -4.5), -Uv * 1.5)]                    # hanging down to the floor
        sp.bezier_points.add(len(pts) - 1)
        for bp, (c, tdir) in zip(sp.bezier_points, pts):
            tl = tdir.normalized() * max(0.6, tdir.length)
            bp.co, bp.handle_left, bp.handle_right = c, c - tl, c + tl
        cu.resolution_u = 48
        o = link(bpy.data.objects.new(f"cable_{k}", cu)); o.data.materials.append(cab)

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
    build_top(R, t, top_f, top_u, D)
    # brushed stainless cheeks: protrude past the faceplate, so their front edges and inner faces are seen
    N = (math.cos(t), math.sin(t)); pr = 0.95
    cheek = [(pr * N[0], -0.16), (top_f + pr * N[0] + 0.02, top_u + 0.30), (-D, top_u + 0.30), (-D, -0.16)]
    prism("cheek_l", cheek, -0.55, 0.0, M["case"], bevel=0.05)
    prism("cheek_r", cheek, Wp, Wp + 0.55, M["case"], bevel=0.05)
    # desk: a 1960s steel work table in teal enamel, linoleum top with an aluminium edge band, tapered legs
    teal = worn_paint("desk_teal", "#3A6E69", rough=0.42, wear=0.6)
    lino = worn_paint("desk_top", "#44786F", rough=0.55, wear=0.4)
    alu_band = metal("desk_alu", "#c4c2bc", 0.3, 0.04, scratches=1.5)
    xl, xr, ff, fb, ut = -2.6, Wp + 2.6, 3.2, -D - 3.0, -0.16
    if NEW:   # U5: warm, low-contrast neutral work top that runs well past the frame on both sides (any window aspect)
        teal = worn_paint("desk_frame", "#5E554C", rough=0.45, wear=0.5)
        lino = worn_paint("desk_top", os.environ.get("XUNIT_DESK", "#7D7266"), rough=0.6, wear=0.35)
        xl, xr, ff, fb = -30.0, Wp + 30.0, 6.0, -D - 6.0
    prism("desk", [(ff, ut), (ff, ut - 0.42), (fb, ut - 0.42), (fb, ut)], xl, xr, lino, bevel=0.03)
    prism("desk_band", [(ff + 0.06, ut + 0.01), (ff + 0.06, ut - 0.44), (ff - 0.02, ut - 0.44), (ff - 0.02, ut + 0.01)], xl - 0.06, xr + 0.06, alu_band, bevel=0.015)
    prism("apron", [(ff - 0.4, ut - 0.42), (ff - 0.4, ut - 2.2), (fb + 0.4, ut - 2.2), (fb + 0.4, ut - 0.42)], xl + 0.4, xr - 0.4, teal, bevel=0.04)
    for lx_ in (xl + 0.4, xr - 1.0):
        for lf in (ff - 0.4, fb + 1.0):
            prism(f"leg_{lx_}_{lf}", [(lf, ut - 0.42), (lf - 0.08, -30.0), (lf - 0.52, -30.0), (lf - 0.6, ut - 0.42)], lx_, lx_ + 0.6, teal, bevel=0.04)
    floor = principled("floor", "#0a0a0a", 0.8)
    prism("floor", [(30.0, -30.0), (30.0, -30.5), (-60.0, -30.5), (-60.0, -30.0)], -60.0, Wp + 60.0, floor, bevel=0.0)
    wall = principled("wall", "#0b0b0b", 0.9)      # black room
    prism("wall", [(-D - 16.0, -30.0), (-D - 16.0, 40.0), (-D - 16.4, 40.0), (-D - 16.4, -30.0)], -60.0, Wp + 60.0, wall, bevel=0.0)
    return R, t

def live_content():
    """What the plugin draws live, placed on the panel in 3D (readouts, list, traces) for the room renders."""
    amber = principled("amber_txt", "#000000", 0.5, emit=PAL["lamp"], emit_strength=5.0)
    dim = principled("amber_dim", "#000000", 0.5, emit="#7a5022", emit_strength=3.0)
    green = principled("trace", "#000000", 0.5, emit="#7cf2a6", emit_strength=8.0)
    selm = principled("sel_row", "#000000", 0.5, emit=PAL["lamp"], emit_strength=1.6)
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
        cw = (w - 16) / 3; cx = x + (i % 3) * (cw + 8) + cw / 2; cy = y + (i // 3) * 30 + 11
        text(n, cx, cy, 11, M["legend_light"] if i == 0 else M["legend"], Z + 0.058, FONT_B, shadow=False)
    x, y, w, h = L["list"]
    rows = ["FOUNDATION", "BRIDGE PICK", "THUMB STRIKE", "LOW AUTHORITY", "FRETLESS GLIDE", "PALM MUTE", "GRIND", "SIX STRINGS",
            "ROUND WOUND", "FLAT WOUND", "JAZZ NECK", "JAZZ BRIDGE", "MOTOWN THUMB", "DEEP POCKET", "STUDIO UPRIGHT", "HARD FINGERS", "PUNK PICK"]
    for i, n in enumerate(rows):
        ry = y + 26 + i * 30
        if ry > y + h - 16: break
        if i == 0: rbox("sel_row", x + 6, ry - 13, w - 12, 26, 1, Z + 0.036, Z + 0.040, selm, bevel=0.0)
        text(n, x + 16, ry, 16, M["needle"] if i == 0 else (amber if i < 8 else dim), Z + 0.05, FONT_R, align="LEFT", shadow=False)
    for (mx, my), v in zip(L["macro"], ("50 %", "30 %", "0 %")):
        wx_, ww_, wh_ = L["macroWin"]; text(v, wx_ + ww_ - 12, my - 8 + wh_ / 2, 22, amber, zt, FONT_B, align="RIGHT", shadow=False)
    x, y, w, h = L["map"]
    for i, (a, b) in enumerate((("DAMPING", "+20 %  >  -20 %"), ("PICKUP POS", "+3 %  >  -3 %"))):
        text(a, x + 18, y + 28 + i * 24, 12, M["needle"], Z + 0.05, FONT_R, align="LEFT", shadow=False)
        text(b, x + w - 18, y + 28 + i * 24, 12, M["needle"], Z + 0.05, FONT_R, align="RIGHT", shadow=False)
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
    if not SKIN: live_content()
    target = Vector((W * S / 2, H * S / 2 + 0.35, Z))
    if VIEW == "room" and SKIN:   # plugin skin: camera axis exactly normal to the faceplate (shift lens), so the faceplate maps to
        # the image by a pure scale + offset and the native controls land exactly on the rendered ones
        e = math.radians(11.0); d = 37.0; lens = 64.0
        target = target + R(0, 0, 0.7)
        loc = target + Vector((0, math.sin(e), math.cos(e))) * d
    elif VIEW == "room":   # the plugin view: square to the faceplate, slightly above (top cover and cheeks visible)
        e = math.radians(11.0); d = 37.0; lens = 64.0
        target = target + R(0, 0, 0.7)
        loc = target + Vector((0, math.sin(e), math.cos(e))) * d
    else:                # hero: three-quarter product shot
        target = target + R(-0.5, -3.5, -1.6)   # aim at the middle of the whole unit, not just the faceplate
        target = target + R(0, 0, 0.9)
        loc = target + R(-15.0, 31.0, 12.5) * 0.97; lens = 50.0
    cam.data.type = "PERSP"; cam.data.lens = lens; cam.location = loc
    cam.rotation_euler = (target - loc).to_track_quat("-Z", "Y").to_euler()
    if VIEW == "room" and SKIN:
        from mathutils import Matrix
        frame_w = d * math.cos(e) * 36.0 / lens      # frame width at the target's depth (sensor 36 mm, fit = width)
        cam.matrix_world = Matrix.Identity(4); cam.location = Vector((target.x, loc.y, target.z + (loc - target).dot(Vector((0, 0, 1)))))
        cam.rotation_euler = (0.0, 0.0, 0.0)         # looking down -Z, up = +Y: the faceplate is parallel to the sensor
        cam.data.sensor_fit = "HORIZONTAL"
        cam.data.shift_y = -(cam.location.y - target.y) / frame_w
        cam.data.shift_x = 0.0
    elif True:           # keep the room's vertical as the image vertical (both views)
        up_world = Vector((0, math.cos(tilt), math.sin(tilt)))
        fwd = (target - loc).normalized(); right = fwd.cross(up_world).normalized(); upc = right.cross(fwd)
        from mathutils import Matrix
        cam.matrix_world = Matrix((right, upc, -fwd)).transposed().to_4x4() @ Matrix.Identity(4)
        cam.location = loc
    cam.data.dof.use_dof = not SKIN; cam.data.dof.focus_distance = (target - loc).length; cam.data.dof.aperture_fstop = 4.0 if VIEW == "room" else 2.8
    # black room: no environment light at all
    sc.world.node_tree.nodes["Background"].inputs[1].default_value = 0.0
    def light(name, pos, size, energy, color="#ffffff", shape="DISK"):
        dl = bpy.data.lights.new(name, "AREA"); dl.energy = energy; dl.size = size; dl.shape = shape; dl.color = hex2lin(color)
        o = link(bpy.data.objects.new(name, dl)); o.location = pos
        o.rotation_euler = (target - o.location).to_track_quat("-Z", "Y").to_euler(); return o
    # the only light in the room: one large warm softbox above and in front of the unit, with a narrow spread so it
    # falls off into darkness. Its face is also what the glass, chrome and the liquid reflect.
    sb = light("softbox", target + R(-2.0, 13.5, 16.5), 11.0, 2600, "#ffe9d2", shape="RECTANGLE")
    sb.data.size_y = 7.0; sb.data.spread = math.radians(62)

if SKIN:
    import json
    from bpy_extras.object_utils import world_to_camera_view
    bpy.context.view_layer.update()
    RW, RH = W, H                                  # report in plugin window units (1600 x 1000)
    def proj(v):
        c = world_to_camera_view(sc, cam, v); return (c.x * RW, (1 - c.y) * RH)
    geo = {"window": [RW, RH], "planes": {}}
    for name, zz in (("panel", Z), ("glass", Z + 0.035), ("liquid", Z + 0.02), ("crt", Z + 0.065), ("vu_needle", Z + 0.12),
                     ("key_top", Z + 0.13), ("cap_top", Z + 0.37), ("toggle_tip", Z + 0.34)) + ((("plate", ZP), ("tube", tube_axis()[5])) if NEW else ()):
        a0 = proj(Vector((0.0, H * S, zz))); a1 = proj(Vector((W * S, 0.0, zz)))       # panel px (0,0) and (W,H)
        sx, sy = (a1[0] - a0[0]) / W, (a1[1] - a0[1]) / H
        mid = proj(Vector((W * S * 0.37, H * S * 0.61, zz)))                          # check: affine is exact
        pred = (a0[0] + sx * W * 0.37, a0[1] + sy * H * 0.39)
        assert abs(mid[0] - pred[0]) < 0.05 and abs(mid[1] - pred[1]) < 0.05, (name, mid, pred)
        geo["planes"][name] = {"scale": sx, "ox": a0[0], "oy": a0[1], "scale_y": sy}
    def bbox(names):
        pts = []
        for o in bpy.data.objects:
            if any(o.name.startswith(n) for n in names):
                for c in o.bound_box: pts.append(proj(o.matrix_world @ Vector(c)))
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        return [min(xs), min(ys), max(xs) - min(xs), max(ys) - min(ys)] if pts else None
    geo["power_switch"] = bbox(["tog_nut_1305", "tog_base_1305", "tog_bat_1305", "tog_tip_1305", "pwr_plate"])
    geo["pilot"] = bbox(["pilot"])
    json.dump(geo, open(OUT.replace(".png", ".json"), "w"), indent=1)
    if NEW and SKIN in ("glass", "glassw"):
        # the tube core becomes a pure black / white background (emission only): build_skin.py solves for the alpha and
        # colour of everything in front of the liquid from the pair
        bgm = bpy.data.materials.new("core_bg"); bgm.use_nodes = True
        _n, _l = nodes(bgm); _n.remove(_n["Principled BSDF"]); em = _n.new("ShaderNodeEmission")
        em.inputs["Color"].default_value = (1, 1, 1, 1) if SKIN == "glassw" else (0, 0, 0, 1); em.inputs["Strength"].default_value = 1.0
        _l.new(em.outputs[0], _n["Material Output"].inputs["Surface"])
        core = bpy.data.objects["vflux_core"]; core.data.materials.clear(); core.data.materials.append(bgm)
        sc.cycles.samples = max(SAMPLES, 256); sc.cycles.use_denoising = False; sc.cycles.use_adaptive_sampling = False
        sc.cycles.seed = 7
        sc.view_settings.view_transform = "Standard"; sc.view_settings.look = "None"   # linear-to-display without a tone curve:
        # the white core then reads exactly 1.0, so (white - black) is the true transmission
        tx, ty, tw, th, R_, zc = tube_axis()
        x0_, y0_ = proj(Vector(((tx - 12) * S, (H - ty + 12) * S, zc))); x1_, y1_ = proj(Vector(((tx + tw + 12) * S, (H - ty - th - 12) * S, zc)))
        geo["tube_glass"] = [x0_, y0_, x1_ - x0_, y1_ - y0_]
        json.dump(geo, open(OUT.replace(".png", ".json"), "w"), indent=1)
        sc.render.use_border = True; sc.render.use_crop_to_border = False
        sc.render.border_min_x, sc.render.border_max_x = x0_ / RW, x1_ / RW
        sc.render.border_min_y, sc.render.border_max_y = 1 - y1_ / RH, 1 - y0_ / RH
    if SKIN == "glass" and not NEW:
        blk = principled("vflux_black", "#000000", 1.0)
        for o in bpy.data.objects:
            if o.name in ("vflux", "vessel_floor") or o.name.startswith("vflux"):
                o.data.materials.clear(); o.data.materials.append(blk)
        x0_, y0_ = proj(Vector(((L["dome"][0] - L["dome"][2] - 40) * S, (H - L["dome"][1] + L["dome"][2] + 40) * S, Z)))
        x1_, y1_ = proj(Vector(((L["dome"][0] + L["dome"][2] + 40) * S, (H - L["dome"][1] - L["dome"][2] - 40) * S, Z)))
        sc.render.use_border = True; sc.render.use_crop_to_border = False
        sc.render.border_min_x, sc.render.border_max_x = x0_ / RW, x1_ / RW
        sc.render.border_min_y, sc.render.border_max_y = 1 - y1_ / RH, 1 - y0_ / RH
sc.render.filepath = OUT
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT.replace(".png", ".blend"))
print("rendered", OUT)
