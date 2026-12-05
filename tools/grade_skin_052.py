"""0.5.2 (U5): recolour the desk under the unit in the plugin skin from teal to a warm, low-contrast neutral that matches
the ivory unit. Runs on the build_skin.py outputs (Resources/UI/skin_*.jpg) in place; idempotent (only teal pixels change).

usage: python3 -I tools/grade_skin_052.py
"""
import os
from PIL import Image
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WARM = np.array([0.255, 0.215, 0.180])          # desk albedo direction (warm grey-brown), scaled by the original luminance
for k in ("on", "down", "off"):
    f = os.path.join(ROOT, "Resources", "UI", f"skin_{k}.jpg")
    im = np.asarray(Image.open(f).convert("RGB")).astype(np.float32) / 255.0
    r, g, b = im[..., 0], im[..., 1], im[..., 2]
    mx, mn = im.max(-1), im.min(-1)
    sat = np.where(mx > 1e-4, (mx - mn) / np.maximum(mx, 1e-4), 0)
    teal = (g > r * 1.25) & (g >= b * 0.95) & (sat > 0.25)                       # the desk: green-teal, saturated
    w = np.clip((sat - 0.25) / 0.15, 0, 1) * teal                                   # soft edge (no halo at the unit's shadow)
    lum = 0.2126 * r + 0.7152 * g + 0.0722 * b
    warm = lum[..., None] * (WARM / WARM.dot([0.2126, 0.7152, 0.0722]))
    out = im * (1 - w[..., None]) + np.clip(warm, 0, 1) * w[..., None]
    Image.fromarray((out * 255 + 0.5).astype(np.uint8)).save(f, quality=90, optimize=True)
    print(f, "recoloured", int(teal.sum()), "px")
