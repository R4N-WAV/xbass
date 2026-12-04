"""Compare an `xrender --golden` CSV with a stored baseline. Presets present in the baseline must match bit for bit
(hashes of riff, E1 and A2 renders); presets new since the baseline are listed. Exit 1 on any mismatch.
usage: python3 -I tools/golden_compare.py <baseline.csv> <candidate.csv>"""
import csv, sys
base = {r["preset"]: r for r in csv.DictReader(open(sys.argv[1]))}
cand = {r["preset"]: r for r in csv.DictReader(open(sys.argv[2]))}
keys = ("hash_riff", "hash_e1", "hash_a2")
missing = [k for k in base if k not in cand]
diff = [k for k in base if k in cand and any(base[k][h] != cand[k][h] for h in keys)]
new = [k for k in cand if k not in base]
print(f"baseline presets: {len(base)}, bit-identical: {len(base) - len(diff) - len(missing)}, different: {len(diff)}, missing: {len(missing)}, new: {len(new)}")
for k in diff: print("  DIFFERENT:", k)
for k in missing: print("  MISSING:", k)
sys.exit(1 if diff or missing else 0)
