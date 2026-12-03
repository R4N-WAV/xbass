"""Interpenetration check for the room scene: cables, plugs and the table against the unit and against each other.

usage: python3 clip_check.py <scene.blend>
Objects that are meant to touch (a plug seated in its socket, the unit standing on the table) are listed in ALLOWED.
"""
import bpy, sys, fnmatch
from mathutils.bvhtree import BVHTree

bpy.ops.wm.open_mainfile(filepath=sys.argv[-1])
dg = bpy.context.evaluated_depsgraph_get()
def tree(o):
    e = o.evaluated_get(dg); me = e.to_mesh()
    if me is None or not len(me.polygons): return None
    vs = [o.matrix_world @ v.co for v in me.vertices]; ps = [tuple(p.vertices) for p in me.polygons]
    e.to_mesh_clear(); return BVHTree.FromPolygons(vs, ps)
FREE = ["cable_*", "plug_*"]
SOLID = ["body", "cheek_*", "desk", "desk_band", "apron", "leg_*", "case", "panel", "grille_*", "serial*", "pwr_plate", "fuse_*", "vsel*", "pilot*",
         "vu_*", "vessel_*", "conn_plate", "sock_*"]
ALLOWED = [("plug_ring_*", "sock_*"), ("plug_ring_*", "conn_plate"), ("plug_*", "plug_*"), ("cable_*", "plug_boot_*"), ("cable_*", "plug_rib_*"),
           ("cable_*", "desk"), ("cable_*", "desk_band"), ("body", "*"), ("cheek_*", "body"), ("desk", "cheek_*"), ("desk", "body"), ("desk", "case"),
           ("desk", "leg_*"), ("desk", "apron"), ("apron", "leg_*"), ("desk_band", "desk"), ("desk_band", "*"), ("leg_*", "*"), ("vu_*", "vu_*"),
           ("vessel_*", "vessel_*"), ("sock_*", "sock_*"), ("sock_*", "conn_plate"), ("conn_plate", "body")]
def match(n, pats): return any(fnmatch.fnmatch(n, p) for p in pats)
def allowed(a, b): return any((fnmatch.fnmatch(a, p) and fnmatch.fnmatch(b, q)) or (fnmatch.fnmatch(b, p) and fnmatch.fnmatch(a, q)) for p, q in ALLOWED)
obs = [o for o in bpy.data.objects if o.type in ("MESH", "CURVE") and (match(o.name, FREE) or match(o.name, SOLID))]
trees = {o.name: tree(o) for o in obs}
bad = []
names = [n for n, t in trees.items() if t]
for i, a in enumerate(names):
    for b in names[i + 1:]:
        if not (match(a, FREE) or match(b, FREE) or a.startswith("desk") or b.startswith("desk")): continue
        if allowed(a, b): continue
        if trees[a].overlap(trees[b]): bad.append((a, b))
print("CLIP CHECK:", "ok" if not bad else f"{len(bad)} intersections")
for a, b in bad: print("  ", a, "x", b)
