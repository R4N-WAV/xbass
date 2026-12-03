"""Measure every factory preset with `xrender --level` and write the output trims into FactoryPresets.h.
usage: python3 -I tools/apply_levels.py <path to xrender> <path to FactoryPresets.h>"""
import re, subprocess, sys
xr, header = sys.argv[1], sys.argv[2]
out = subprocess.run([xr, "--level"], capture_output=True, text=True, check=True).stdout
trims = {m.group(1).strip(): float(m.group(3)) for m in re.finditer(r"^\s+(.+?)\s+(-?[\d.]+) dBFS -> ([+-][\d.]+) dB", out, re.M)}
src = open(header).read().split("\n"); n = 0
for i, line in enumerate(src):
    m = re.match(r'\s*\{ "([^"]+)",', line)
    if m and m.group(1) in trims:
        src[i] = re.sub(r",\s*-?[\d.]+f?\s*\},\s*$", f", {trims[m.group(1)]:.2f}f }},", line); n += 1
open(header, "w").write("\n".join(src))
print(f"applied {n} trims; range {min(trims.values()):+.2f} .. {max(trims.values()):+.2f} dB")
missing = [k for k in trims if not any(f'"{k}"' in l for l in src)]
if missing: print("not found:", missing); sys.exit(1)
