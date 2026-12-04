"""Measure every factory preset with `xrender --level` and write the output trims.
usage: python3 -I tools/apply_levels.py <path to xrender> <path to FactoryPresets.h> [--v051]
--v051 (0.5.1 and later): writes the kTrims051 table (the per-row `out` column keeps the 0.4.0 trims, which the legacy
library and old projects use)."""
import re, subprocess, sys
xr, header = sys.argv[1], sys.argv[2]
v051 = "--v051" in sys.argv[3:]
out = subprocess.run([xr, "--level"], capture_output=True, text=True, check=True).stdout
trims = {m.group(1).strip(): float(m.group(3)) for m in re.finditer(r"^\s+(.+?)\s+(-?[\d.]+) dBFS -> ([+-][\d.]+) dB", out, re.M)}
text = open(header).read()
if v051:
    rows = ",\n".join(f'    {{ "{k}", {v:.2f}f }}' for k, v in trims.items())
    new = "// BEGIN kTrims051\ninline const Trim051 kTrims051[] = {\n" + rows + "\n};\n// END kTrims051"
    text, n = re.subn(r"// BEGIN kTrims051.*?// END kTrims051", new, text, flags=re.S)
    if n != 1: print("kTrims051 markers not found"); sys.exit(1)
    open(header, "w").write(text)
    print(f"applied {len(trims)} 0.5.1 trims; range {min(trims.values()):+.2f} .. {max(trims.values()):+.2f} dB")
    sys.exit(0)
src = text.split("\n"); n = 0
for i, line in enumerate(src):
    m = re.match(r'\s*\{ "([^"]+)",', line)
    if m and m.group(1) in trims:
        src[i] = re.sub(r",\s*-?[\d.]+f?\s*\},\s*$", f", {trims[m.group(1)]:.2f}f }},", line); n += 1
open(header, "w").write("\n".join(src))
print(f"applied {n} trims; range {min(trims.values()):+.2f} .. {max(trims.values()):+.2f} dB")
missing = [k for k in trims if not any(f'"{k}"' in l for l in src)]
if missing: print("not found:", missing); sys.exit(1)
