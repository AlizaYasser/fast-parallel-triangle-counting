#!/usr/bin/env python3
"""Charts for the load-balancing results. OWNER: Navaira.

Usage (from the repo root): python3 scripts/make_plots.py [graph_for_rank_chart] [p]
Reads results/balance*.csv and writes into report/:
  fig_balance_speedup.png  speedup of MPI AOP vs p, one panel per graph, one line per scheme
  fig_balance_ranks.png    time of each rank for each scheme on one graph (default web-BerkStan, p = 4)
  fig_balance_work.png     work imbalance (max/mean) vs p for every scheme, from exact work counts
"""
import csv
import os
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

COLORS = {"N": "#4C72B0", "D": "#DD8452", "DH": "#8172B3", "DDH": "#937860",
          "DH2": "#DA8BC3", "DPD": "#55A868"}
os.makedirs("report", exist_ok=True)


def read(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def order(schemes):
    pref = ["N", "D", "DH", "DDH", "DH2", "DPD"]
    return sorted(schemes, key=lambda s: pref.index(s) if s in pref else 99)


def speedup_chart():
    rows = read("results/balance.csv")
    graphs = list(dict.fromkeys(r["graph"] for r in rows))
    fig, axes = plt.subplots(1, len(graphs), figsize=(3.2 * len(graphs), 3.0), squeeze=False)
    for ax, g in zip(axes[0], graphs):
        data = defaultdict(list)
        for r in rows:
            if r["graph"] == g:
                data[r["scheme"]].append((int(r["p"]), float(r["speedup"])))
        ps = sorted({p for v in data.values() for p, _ in v})
        ax.plot(ps, ps, ":", color="grey", lw=1, label="ideal")
        for s in order(data):
            pts = sorted(data[s])
            ax.plot([p for p, _ in pts], [y for _, y in pts], "o-", color=COLORS.get(s), label=s)
        ax.set_title(g, fontsize=10)
        ax.set_xlabel("MPI processes p")
        ax.set_xticks(ps)
        ax.grid(alpha=0.3)
    axes[0][0].set_ylabel("speedup vs sequential")
    axes[0][0].legend(fontsize=8)
    fig.tight_layout()
    fig.savefig("report/fig_balance_speedup.png", dpi=200)
    print("report/fig_balance_speedup.png")


def ranks_chart(graph, p):
    rows = [r for r in read("results/balance_ranks.csv") if r["graph"] == graph and r["p"] == str(p)]
    if not rows:
        print(f"no per-rank rows for {graph} p={p}")
        return
    schemes = order({r["scheme"] for r in rows})
    w = 0.8 / len(schemes)
    fig, ax = plt.subplots(figsize=(5.5, 3.0))
    for k, s in enumerate(schemes):
        rr = sorted((int(r["rank"]), float(r["time_ms"])) for r in rows if r["scheme"] == s)
        ax.bar([i + (k - (len(schemes) - 1) / 2) * w for i, _ in rr], [t for _, t in rr], w,
               color=COLORS.get(s), label=s)
    ax.set_xticks(range(p))
    ax.set_xticklabels([f"rank {i}" for i in range(p)])
    ax.set_ylabel("counting time (ms)")
    ax.set_title(f"Time per rank, {graph}, p = {p}", fontsize=10)
    ax.legend(fontsize=8)
    ax.grid(axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig("report/fig_balance_ranks.png", dpi=200)
    print("report/fig_balance_ranks.png")


def work_chart():
    rows = read("results/balance_work.csv")
    graphs = list(dict.fromkeys(r["graph"] for r in rows))
    fig, axes = plt.subplots(1, len(graphs), figsize=(3.2 * len(graphs), 3.0), squeeze=False)
    for ax, g in zip(axes[0], graphs):
        data = defaultdict(list)
        for r in rows:
            if r["graph"] == g:
                data[r["scheme"]].append((int(r["p"]), float(r["imbalance"])))
        for s in order(data):
            pts = sorted(data[s])
            ax.plot([p for p, _ in pts], [y for _, y in pts], "o-", color=COLORS.get(s), label=s)
        ax.axhline(1, color="grey", ls=":", lw=1)
        ax.set_title(g, fontsize=10)
        ax.set_xlabel("p")
        ax.set_xticks(sorted({p for v in data.values() for p, _ in v}))
        ax.grid(alpha=0.3)
    axes[0][0].set_ylabel("work imbalance (max / mean)")
    axes[0][0].legend(fontsize=8)
    fig.tight_layout()
    fig.savefig("report/fig_balance_work.png", dpi=200)
    print("report/fig_balance_work.png")


if __name__ == "__main__":
    graph = sys.argv[1] if len(sys.argv) > 1 else "web-BerkStan"
    p = int(sys.argv[2]) if len(sys.argv) > 2 else 4
    speedup_chart()
    ranks_chart(graph, p)
    work_chart()
