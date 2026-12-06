#!/usr/bin/env python3
"""Reads results/anop_runs.csv (made by run_anop_experiments.sh) and prints/saves the median table.
speedup = median(baseline sequential) / median(this setting); efficiency = speedup / (ranks*threads).
Writes results/anop_summary.csv. OWNER: Madiha."""
import csv, statistics, collections, os, sys

src = "results/anop_runs.csv"
if not os.path.exists(src):
    sys.exit("run scripts/run_anop_experiments.sh first")
runs = collections.defaultdict(list)   # (graph, program, variant, ranks, threads) -> [ms]
extra = {}                              # same key -> (triangles, messages, bytes)
for row in csv.DictReader(open(src)):
    if not row["kernel_ms"]:
        continue
    k = (row["graph"], row["program"], row["variant"], int(row["ranks"]), int(row["threads"]))
    runs[k].append(float(row["kernel_ms"]))
    extra[k] = (row["triangles"], row["messages"], row["bytes"])

base = {k[0]: statistics.median(v) for k, v in runs.items() if k[1] == "baseline"}
rows = []
for k in sorted(runs):
    g, prog, var, p, t = k
    med = statistics.median(runs[k])
    sp = base[g] / med if g in base and med > 0 else float("nan")
    eff = sp / (p * t)
    tri, msgs, byts = extra[k]
    rows.append([g, prog, var, p, t, len(runs[k]), tri, f"{med:.3f}", f"{sp:.3f}", f"{eff:.3f}", msgs, byts])
hdr = ["graph", "program", "variant", "ranks", "threads", "runs", "triangles", "median_ms", "speedup", "efficiency", "messages", "bytes"]
with open("results/anop_summary.csv", "w", newline="") as f:
    w = csv.writer(f); w.writerow(hdr); w.writerows(rows)
print("| " + " | ".join(hdr) + " |"); print("|" + "---|" * len(hdr))
for r in rows: print("| " + " | ".join(str(x) for x in r) + " |")
print("\nsaved results/anop_summary.csv")
