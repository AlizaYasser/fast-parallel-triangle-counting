#!/usr/bin/env python3
"""Seeded random graph generators for the experiments. OWNER: Navaira.

Usage:
    python3 data/gen/gen_graph.py gnp <n> <avg_degree> <seed> <out.txt>
    python3 data/gen/gen_graph.py pa  <n> <avg_degree> <seed> <out.txt>

gnp : Erdos-Renyi random graph with about n*d/2 edges chosen uniformly at random.
      Degrees are nearly equal (uniform work per node).
pa  : Preferential attachment (Barabasi-Albert). Each new node links to d/2
      existing nodes chosen with probability proportional to their degree.
      A few nodes get very high degrees (skewed, like real social graphs).
Output is a SNAP-style edge list ("u v" per line). Duplicate edges that may
appear are removed by the loader, exactly as for SNAP files.
"""
import random
import sys


def gnp(n, d, rng):
    m = n * d // 2
    for _ in range(m):
        u = rng.randrange(n)
        v = rng.randrange(n)
        while v == u:
            v = rng.randrange(n)
        yield u, v


def pa(n, d, rng):
    k = max(1, d // 2)            # edges added per new node
    targets = []                  # every node appears once per unit of degree
    for u in range(k + 1):        # start from a small clique of k+1 nodes
        for v in range(u + 1, k + 1):
            yield u, v
            targets += (u, v)
    for u in range(k + 1, n):
        chosen = set()
        while len(chosen) < k:
            chosen.add(targets[rng.randrange(len(targets))])
        for v in chosen:
            yield u, v
            targets += (u, v)


def main():
    if len(sys.argv) != 6 or sys.argv[1] not in ("gnp", "pa"):
        sys.exit(__doc__)
    kind, n, d, seed, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
    rng = random.Random(seed)
    gen = gnp if kind == "gnp" else pa
    with open(out, "w") as f:
        f.write(f"# {kind} n={n} d={d} seed={seed}\n")
        for u, v in gen(n, d, rng):
            f.write(f"{u} {v}\n")


if __name__ == "__main__":
    main()
