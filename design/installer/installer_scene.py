"""
X Setup (installer wizard) chassis - PROJECT X identity, same materials as the plugin.
Canvas 900 x 560 design px, rendered at 2x. Two states for the bottom keys (up / down) so the
running installer can show real pressed keys. Text, step list, options and progress are native.

Run:  python installer_scene.py --state=up|down [--preview]
"""
import os, sys, math
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "concepts", "lib"))
import bpy
import xui
xui.W, xui.H = 900, 560
from xui import coll, mat, rbox, disc, rr_loop, slab, area_light, aim, P

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "Resources", "Installer")
FONTS = os.path.join(HERE, "..", "fonts")
STATE = next((a.split("=", 1)[1] for a in sys.argv if a.startswith("--state=")), "up")
PREVIEW = "--preview" in sys.argv
os.makedirs(OUT, exist_ok=True)

sc = xui.reset(samples=16 if PREVIEW else 96)
sc.render.resolution_percentage = 50 if PREVIEW else 200

C = coll("Chassis"); K = coll("Keys"); B = coll("Brand")
M_putty = mat("Enamel_Putty", "#D5CEBD", rough=0.55, coat=0.15, coat_rough=0.4, bump=dict(kind="noise", scale=900, strength=0.03, detail=2))
M_putty_dk = mat("Enamel_Putty_Dark", "#C9C1AE", rough=0.6, bump=dict(kind="noise", scale=900, strength=0.02, detail=2))
M_steel = mat("Steel_Brushed", "#A9A59B", rough=0.32, metal=1.0, bump=dict(kind="noise", scale=60, strength=0.05, stretch=(1, 60, 1), detail=4))
M_paper = mat("Paper_Panel", "#E6E6E4", rough=0.8, bump=dict(kind="noise", scale=1500, strength=0.02, detail=2))
M_engrave = mat("Engraved_Line", "#2A2724", rough=0.8)
M_lamp = mat("Lamp_Amber", "#3A2408", rough=0.3, emit="#F0A43A", emit_strength=4)
BTN = {k: mat(f"Button_{k}", c, rough=0.35, coat=0.6, coat_rough=0.1)
       for k, c in (("cream", "#EDE6CF"), ("green", "#2D7853"), ("red", "#C2412F"))}

Z0, ZC = 0.30, 0.50
slab("Body", rr_loop(0, 0, 900, 560, 0), 0.0, Z0, M_putty, C, bevel=0.0)

# left: poster sheet in a steel frame
slab("Left_SteelFrame", rr_loop(12, 12, 288, 536, 6), Z0, ZC, M_steel, C, holes=[rr_loop(20, 20, 272, 520, 3)], bevel=0.012)
rbox("Left_Paper", 20, 20, 272, 520, 3, Z0, ZC - 0.04, M_paper, C, bevel=0.004)
# right: content panel, recessed putty in steel
slab("Right_SteelFrame", rr_loop(312, 12, 576, 464, 6), Z0, ZC, M_steel, C, holes=[rr_loop(320, 20, 560, 448, 3)], bevel=0.012)
rbox("Right_Panel", 320, 20, 560, 448, 3, Z0 - 0.06, ZC - 0.06, M_putty_dk, C, bevel=0.006)

# bottom keys: CANCEL (red) | BACK (cream) | NEXT (green)
pressed = STATE == "down"
for name, x, col_ in (("CANCEL", 312, "red"), ("BACK", 596, "cream"), ("NEXT", 748, "green")):
    rbox(f"Key_{name}", x, 488, 140, 52, 3, Z0, Z0 + (0.06 if pressed else 0.16), BTN[col_], K, bevel=0.012)
    disc(f"Key_{name}_Lamp", x + 16, 514, 4, Z0 + 0.06, Z0 + 0.08 if pressed else Z0 + 0.17, M_lamp if pressed else M_engrave, K, bevel=0.0)

# corner screws on the frames
def screw(name, cx, cy, z):
    disc(name, cx, cy, 4.5, z, z + 0.04, M_steel, C, bevel=0.01)
    rbox(name + "_Slot", cx - 3.5, cy - 0.7, 7, 1.4, 0, z + 0.04, z + 0.045, M_engrave, C, bevel=0)
for k, (x, y) in enumerate(((16, 16), (296, 16), (16, 544), (296, 544), (316, 16), (884, 16), (316, 472), (884, 472))):
    screw(f"Screw_{k}", x, y, ZC)

# brand X (heavy slab, ink-painted steel), same as the plugin
M_logo = mat("Brand_X_InkSteel", "#3C3C3C", rough=0.5, metal=0.2)
cu = bpy.data.curves.new("Brand_X", "FONT")
cu.body = "X"
cu.font = bpy.data.fonts.load(os.path.join(FONTS, "AlfaSlabOne-Regular.ttf"), check_existing=True)
cu.size = 92 / 0.70 * xui.S
cu.align_x = "CENTER"; cu.align_y = "CENTER"
cu.extrude = 0.05; cu.bevel_depth = 0.01; cu.bevel_resolution = 1
lx, ly = P(156, 92)
logo = bpy.data.objects.new("Brand_X", cu); logo.location = (lx, ly, ZC + 0.02)
logo.data.materials.append(M_logo); B.objects.link(logo)

key = area_light("Daylight_Window", (100, -500), 12, 16, 2400, "#FFF8EC", size_y=9)
aim(key, (450, 280))
fill = area_light("Daylight_Bounce", (850, 800), 8, 12, 700, "#F4F1EA")
aim(fill, (450, 280))
xui.world_color(xui.hex2lin("#EDEBE6"), 0.35)

xui.render(os.path.join(OUT, f"bg_{STATE}{'_preview' if PREVIEW else ''}.png"))
if not PREVIEW and STATE == "up":
    xui.save_blend(os.path.join(HERE, "installer_scene.blend"))
print("done installer", STATE)
