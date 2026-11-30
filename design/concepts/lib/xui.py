"""
xui.py - shared Blender (bpy) helpers for the X concept-selection renders.

Design contract
---------------
* The camera is orthographic and looks straight down -Z at a 1600 x 1000 px
  "plugin window" that lives in the XY plane. 1 px == 0.01 Blender units, so a
  layout rectangle written in plugin pixels lands exactly on that pixel in the
  render. This keeps the renders 1:1 with the eventual JUCE editor at 100 %.
* Blender renders ONLY physical/static form: chassis, recesses, knob bodies,
  plates, the hero object and lighting. Text, value arcs, waveform and spectrum
  traces are drawn afterwards by compose.py (PIL), standing in for the native
  JUCE layer. That mirrors the intended implementation: Blender-rendered
  image layers underneath real, scalable native controls and text.
* Every object goes into a named collection so the .blend files stay readable.
"""
import bpy
import math

W, H = 1600, 1000
S = 0.01  # Blender units per plugin pixel


def P(x, y):
    """Plugin pixel (top-left origin, y down) -> world XY."""
    return (x * S, (H - y) * S)


# ----------------------------------------------------------------------------
# scene
# ----------------------------------------------------------------------------
def reset(samples=96):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.cycles.use_adaptive_sampling = True
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 8
    sc.cycles.transmission_bounces = 6
    sc.render.resolution_x = W
    sc.render.resolution_y = H
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGB"
    sc.render.image_settings.color_depth = "8"
    sc.view_settings.view_transform = "AgX"
    try:
        sc.view_settings.look = "AgX - Base Contrast"
    except TypeError:
        pass
    sc.render.threads_mode = "AUTO"

    cam_data = bpy.data.cameras.new("UI_OrthoCamera")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = W * S
    cam_data.clip_start = 0.1
    cam_data.clip_end = 100
    cam = bpy.data.objects.new("UI_OrthoCamera", cam_data)
    cam.location = (W * S / 2, H * S / 2, 40)
    coll("Camera").objects.link(cam)
    sc.camera = cam

    world = bpy.data.worlds.new("World")
    sc.world = world
    return sc


def coll(name):
    if name in bpy.data.collections:
        return bpy.data.collections[name]
    c = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(c)
    return c


def world_color(rgb, strength=1.0):
    w = bpy.context.scene.world
    w.use_nodes = True
    bg = w.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (*rgb, 1)
    bg.inputs["Strength"].default_value = strength


# ----------------------------------------------------------------------------
# colour helpers
# ----------------------------------------------------------------------------
def hex2lin(h):
    h = h.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in c)


# ----------------------------------------------------------------------------
# materials
# ----------------------------------------------------------------------------
def mat(name, base="#808080", rough=0.5, metal=0.0, emit=None, emit_strength=0.0,
        coat=0.0, coat_rough=0.05, sss=0.0, sss_radius=(0.2, 0.1, 0.05),
        transmission=0.0, ior=1.45, aniso=0.0, thin_film=0.0, alpha=1.0,
        bump=None):
    """Principled BSDF material. bump = dict(kind=..., scale=..., strength=...)."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    i = bsdf.inputs
    i["Base Color"].default_value = (*hex2lin(base), 1)
    i["Roughness"].default_value = rough
    i["Metallic"].default_value = metal
    i["Coat Weight"].default_value = coat
    i["Coat Roughness"].default_value = coat_rough
    i["Subsurface Weight"].default_value = sss
    i["Subsurface Radius"].default_value = sss_radius
    i["Transmission Weight"].default_value = transmission
    i["IOR"].default_value = ior
    i["Anisotropic"].default_value = aniso
    i["Alpha"].default_value = alpha
    if "Thin Film Thickness" in i and thin_film:
        i["Thin Film Thickness"].default_value = thin_film
    if emit:
        i["Emission Color"].default_value = (*hex2lin(emit), 1)
        i["Emission Strength"].default_value = emit_strength
    if bump:
        _add_bump(nt, bsdf, **bump)
    return m


def _add_bump(nt, bsdf, kind="noise", scale=40.0, strength=0.05, stretch=(1, 1, 1),
              ridges=96, detail=6.0):
    n = nt.nodes
    tc = n.new("ShaderNodeTexCoord")
    bump = n.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    if kind == "noise":
        mp = n.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = stretch
        nz = n.new("ShaderNodeTexNoise")
        nz.inputs["Scale"].default_value = scale
        nz.inputs["Detail"].default_value = detail
        nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], nz.inputs["Vector"])
        nt.links.new(nz.outputs["Fac"], bump.inputs["Height"])
    elif kind == "radial":
        # knurl / machined radial ridges: sin(atan2(y,x) * ridges)
        sep = n.new("ShaderNodeSeparateXYZ")
        at = n.new("ShaderNodeMath"); at.operation = "ARCTAN2"
        mul = n.new("ShaderNodeMath"); mul.operation = "MULTIPLY"
        mul.inputs[1].default_value = ridges
        sn = n.new("ShaderNodeMath"); sn.operation = "SINE"
        nt.links.new(tc.outputs["Object"], sep.inputs[0])
        nt.links.new(sep.outputs["Y"], at.inputs[0])
        nt.links.new(sep.outputs["X"], at.inputs[1])
        nt.links.new(at.outputs[0], mul.inputs[0])
        nt.links.new(mul.outputs[0], sn.inputs[0])
        nt.links.new(sn.outputs[0], bump.inputs["Height"])
    elif kind == "concentric":
        # lathe-turned concentric rings: sin(length(xy) * scale)
        sep = n.new("ShaderNodeSeparateXYZ")
        comb = n.new("ShaderNodeCombineXYZ")
        ln = n.new("ShaderNodeVectorMath"); ln.operation = "LENGTH"
        mul = n.new("ShaderNodeMath"); mul.operation = "MULTIPLY"
        mul.inputs[1].default_value = scale
        sn = n.new("ShaderNodeMath"); sn.operation = "SINE"
        nt.links.new(tc.outputs["Object"], sep.inputs[0])
        nt.links.new(sep.outputs["X"], comb.inputs["X"])
        nt.links.new(sep.outputs["Y"], comb.inputs["Y"])
        nt.links.new(comb.outputs[0], ln.inputs[0])
        nt.links.new(ln.outputs["Value"], mul.inputs[0])
        nt.links.new(mul.outputs[0], sn.inputs[0])
        nt.links.new(sn.outputs[0], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    if bsdf.inputs["Coat Weight"].default_value > 0:
        pass  # keep the coat perfectly smooth over textured base


# ----------------------------------------------------------------------------
# geometry
# ----------------------------------------------------------------------------
def rr_loop(x, y, w, h, r, seg=10):
    """Rounded-rect outline in plugin px (clockwise in screen space)."""
    r = max(0.0, min(r, w / 2, h / 2))
    pts = []
    if r == 0:
        return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    for cx, cy, a0 in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0),
                       (x + r, y + h - r, 90), (x + r, y + r, 180)):
        for k in range(seg + 1):
            a = math.radians(a0 + 90 * k / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def circle_loop(cx, cy, r, seg=96):
    return [(cx + r * math.cos(2 * math.pi * k / seg), cy + r * math.sin(2 * math.pi * k / seg))
            for k in range(seg)]


def slab(name, loop, z0, z1, material, collection, holes=(), bevel=0.02, bevel_res=4):
    """Extruded 2D shape (with optional holes) between z0 and z1 (world units)."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    for lp in (loop, *holes):
        sp = cu.splines.new("POLY")
        sp.points.add(len(lp) - 1)
        for k, (px, py) in enumerate(lp):
            wx, wy = P(px, py)
            sp.points[k].co = (wx, wy, 0, 1)
        sp.use_cyclic_u = True
    thick = max(0.0005, (z1 - z0) / 2 - bevel)
    cu.extrude = thick
    cu.bevel_depth = bevel
    cu.bevel_resolution = bevel_res
    ob = bpy.data.objects.new(name, cu)
    ob.location.z = (z0 + z1) / 2
    ob.data.materials.append(material)
    collection.objects.link(ob)
    return ob


def rbox(name, x, y, w, h, r, z0, z1, material, collection, bevel=0.02, holes=()):
    return slab(name, rr_loop(x, y, w, h, r), z0, z1, material, collection,
                holes=holes, bevel=bevel)


def disc(name, cx, cy, r, z0, z1, material, collection, bevel=0.02, seg=128):
    return slab(name, circle_loop(cx, cy, r, seg), z0, z1, material, collection, bevel=bevel)


def ring(name, cx, cy, r_out, r_in, z0, z1, material, collection, bevel=0.01, seg=128):
    return slab(name, circle_loop(cx, cy, r_out, seg), z0, z1, material, collection,
                holes=(circle_loop(cx, cy, r_in, seg),), bevel=bevel)


def tube(name, pts_px, z, radius, material, collection, res=6):
    """Polyline in px at height z, swept with a round profile."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts_px) - 1)
    for k, p in enumerate(pts_px):
        wx, wy = P(p[0], p[1])
        zz = z + (p[2] if len(p) > 2 else 0)
        sp.points[k].co = (wx, wy, zz, 1)
    cu.bevel_depth = radius
    cu.bevel_resolution = res
    ob = bpy.data.objects.new(name, cu)
    ob.data.materials.append(material)
    collection.objects.link(ob)
    return ob


def area_light(name, loc_px, z, size, energy, color="#FFFFFF", rot=(0, 0, 0),
               shape="RECTANGLE", size_y=None, spread=180):
    d = bpy.data.lights.new(name, "AREA")
    d.shape = shape
    d.size = size
    if size_y is not None:
        d.size_y = size_y
    d.energy = energy
    d.color = hex2lin(color)
    d.spread = math.radians(spread)
    ob = bpy.data.objects.new(name, d)
    wx, wy = P(*loc_px)
    ob.location = (wx, wy, z)
    ob.rotation_euler = rot
    coll("Lighting").objects.link(ob)
    return ob


def aim(ob, target_px, z=0.0):
    from mathutils import Vector
    tx, ty = P(*target_px)
    d = Vector((tx, ty, z)) - ob.location
    ob.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


def render(path):
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def save_blend(path):
    bpy.ops.wm.save_as_mainfile(filepath=path, compress=True)


def stripe_light(name, center_px, z, size, freq, strength, color="#FFFFFF", sharp=6.0, radial=True):
    """Emissive panel visible ONLY to glossy rays: its band pattern reflects in
    glossy surfaces and reveals their curvature (studio stripe lighting). It is
    invisible to the camera and casts no diffuse light or shadow."""
    import bpy
    bpy.ops.mesh.primitive_plane_add(size=size)
    ob = bpy.context.object
    ob.name = name
    for c in ob.users_collection:
        c.objects.unlink(ob)
    coll("Lighting").objects.link(ob)
    wx, wy = P(*center_px)
    ob.location = (wx, wy, z)
    ob.visible_camera = False
    ob.visible_diffuse = False
    ob.visible_shadow = False
    ob.visible_transmission = False
    ob.visible_volume_scatter = False
    ob.visible_glossy = True
    m = bpy.data.materials.new(name + "_Mat")
    m.use_nodes = True
    nt = m.node_tree; n = nt.nodes
    for nd in list(n):
        n.remove(nd)
    out = n.new("ShaderNodeOutputMaterial")
    em = n.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*hex2lin(color), 1)
    tc = n.new("ShaderNodeTexCoord")
    if radial:
        ln = n.new("ShaderNodeVectorMath"); ln.operation = "LENGTH"
        nt.links.new(tc.outputs["Object"], ln.inputs[0]); src = ln.outputs["Value"]
    else:
        sep = n.new("ShaderNodeSeparateXYZ")
        nt.links.new(tc.outputs["Object"], sep.inputs[0]); src = sep.outputs["X"]
    mul = n.new("ShaderNodeMath"); mul.operation = "MULTIPLY"; mul.inputs[1].default_value = freq
    sn = n.new("ShaderNodeMath"); sn.operation = "SINE"
    ad = n.new("ShaderNodeMath"); ad.operation = "MULTIPLY_ADD"
    ad.inputs[1].default_value = 0.5; ad.inputs[2].default_value = 0.5
    pw = n.new("ShaderNodeMath"); pw.operation = "POWER"; pw.inputs[1].default_value = sharp
    st = n.new("ShaderNodeMath"); st.operation = "MULTIPLY"; st.inputs[1].default_value = strength
    st.name = "StripeStrength"
    nt.links.new(src, mul.inputs[0]); nt.links.new(mul.outputs[0], sn.inputs[0])
    nt.links.new(sn.outputs[0], ad.inputs[0]); nt.links.new(ad.outputs[0], pw.inputs[0])
    nt.links.new(pw.outputs[0], st.inputs[0]); nt.links.new(st.outputs[0], em.inputs["Strength"])
    nt.links.new(em.outputs[0], out.inputs["Surface"])
    ob.data.materials.append(m)
    return ob, m


def ch_loop(x, y, w, h, c):
    """Chamfered rectangle: 45-degree cut corners (echoes the X diagonals)."""
    c = max(0.0, min(c, w / 2, h / 2))
    if c == 0:
        return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    return [(x + c, y), (x + w - c, y), (x + w, y + c), (x + w, y + h - c),
            (x + w - c, y + h), (x + c, y + h), (x, y + h - c), (x, y + c)]


def cbox(name, x, y, w, h, c, z0, z1, material, collection, bevel=0.012, holes=()):
    return slab(name, ch_loop(x, y, w, h, c), z0, z1, material, collection, holes=holes, bevel=bevel, bevel_res=2)
