"""Measure every factory preset with `xrender --level` and write the kTrims051 output-trim table.
usage: python3 -I tools/apply_levels.py <path to xrender> <path to FactoryPresets.h> [--v051]
(--v051 is accepted for older command lines; the table is the only trim source.)"""
import re, subprocess, sys
xr, header = sys.argv[1], sys.argv[2]
out = subprocess.run([xr, "--level"], capture_output=True, text=True, check=True).stdout
trims = {m.group(1).strip(): float(m.group(3)) for m in re.finditer(r"^\s+(.+?)\s+(-?[\d.]+) dBFS -> ([+-][\d.]+) dB", out, re.M)}
text = open(header).read()
rows = ",\n".join(f'    {{ "{k}", {v:.2f}f }}' for k, v in trims.items())
new = "// BEGIN kTrims051\ninline const Trim051 kTrims051[] = {\n" + rows + "\n};\n// END kTrims051"
text, n = re.subn(r"// BEGIN kTrims051.*?// END kTrims051", new, text, flags=re.S)
if n != 1: print("kTrims051 markers not found"); sys.exit(1)
open(header, "w").write(text)
print(f"applied {len(trims)} trims; range {min(trims.values()):+.2f} .. {max(trims.values()):+.2f} dB")
