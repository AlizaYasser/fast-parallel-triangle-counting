# Parallel Triangle Counting in Big Graphs (Paper 43)

CS-3006 Parallel and Distributed Computing, Fall 2026. Group: Parallel Minds (Section B).
Members: Aliza Yasser (23i-0501), Navaira Azmat (22i-1039), Madiha Shahzad (23i-0784)

Base paper: S. Arifuzzaman, M. Khan, M. Marathe, *Fast Parallel Algorithms for Counting and Listing Triangles in Big Graphs*, ACM TKDD 14(1), Article 5, 2019.

We reproduce the paper's algorithms as our baseline (sequential NodeIteratorN and NodeIterator++, MPI AOP) and add our own improvements: OpenMP threads (alone and inside each MPI process), the paper's load-balancing schemes (N, D, DPD) inside AOP, MPI ANOP with direct and surrogate communication, and an AVX2 set-intersection kernel.

All code in this repository was written by the group. No code from the paper's authors or any repository was copied. AI assistance is disclosed in the report.

## Dependencies

- Ubuntu (tested on 24.04), `g++` with C++17 and OpenMP (tested with g++ 13.3), `make`
- OpenMPI: `sudo apt install openmpi-bin libopenmpi-dev`
- CPU with AVX2 for the SIMD kernel (Intel Core i7-13620H used)
- `python3` with `pandas` and `matplotlib` only for the plotting script (optional)

## Folder layout

```
src/common/      graph loader, CSR graph, scalar intersect         (Aliza)
src/baseline/    NodeIteratorN, NodeIterator++, brute force,
                 OpenMP version, run_baseline.sh                   (Aliza)
src/mpi_aop/     MPI AOP and AOP + OpenMP hybrid                   (Aliza)
src/partition/   load-balancing schemes N, D, DPD                  (Navaira)
src/mpi_anop/    MPI ANOP direct + surrogate, AVX2 intersect       (Madiha)
data/tiny/       hand-checked test graphs
data/gen/        graph generators and download script              (Navaira)
scripts/         experiment and plot scripts, tiny-graph test
results/         CSV timings (our own runs only)
report/          figures made by scripts/make_plots.py (the report itself is report.pdf)
```

## Input format

A SNAP edge list: a text file with one edge `u v` per line; lines starting with `#` are comments. The loader treats the graph as undirected, removes self-loops and duplicate edges, ranks the nodes by degree (lowest first, ties by id), renames them 0..n-1 in that order, and stores for each node only its higher-ranked neighbours in CSR arrays.

## Build

```bash
make            # builds bin/baseline, bin/balance, and bin/aop if mpicxx is installed
make test       # checks the tiny graphs against their known answers
make clean
```

Everything is compiled with `-std=c++17 -O3 -fopenmp`.

## Download the datasets

The SNAP graphs are not stored in the repository (they are git-ignored). Download them into `data/snap/`:

```bash
mkdir -p data/snap && cd data/snap
wget -c https://snap.stanford.edu/data/email-Enron.txt.gz
wget -c https://snap.stanford.edu/data/web-Google.txt.gz
wget -c https://snap.stanford.edu/data/web-BerkStan.txt.gz
gunzip *.gz
cd ../..
```

## Run

Every program prints exactly two lines: `triangles <count>` and `time_ms <milliseconds>`. Only the counting kernel is timed (not loading, graph building, memory allocation or printing). For MPI, the slowest rank is reported.

```bash
# sequential and OpenMP: ./bin/baseline <graph> [algo] [threads] [schedule]
./bin/baseline data/tiny/k4.txt                         # NodeIteratorN (default)
./bin/baseline data/snap/email-Enron.txt nodeiter       # sequential NodeIteratorN
./bin/baseline data/snap/email-Enron.txt nodeiterpp     # sequential NodeIterator++
./bin/baseline data/tiny/bowtie.txt brute               # brute force (tiny graphs only)
./bin/baseline data/snap/web-Google.txt omp 8 dynamic   # OpenMP, 8 threads (static|dynamic|guided)

# MPI AOP: mpirun -np P ./bin/aop <graph> [scheme] [threads] [schedule]
mpirun --oversubscribe -np 4 ./bin/aop data/snap/web-Google.txt N          # 4 processes, equal-node split
mpirun --oversubscribe -np 4 ./bin/aop data/snap/web-Google.txt N 2 dynamic  # 4 processes x 2 OpenMP threads
mpirun --oversubscribe -np 4 ./bin/aop data/snap/web-Google.txt DPD        # load-balanced split: N | D | DH | DDH | DH2 | DPD
mpirun --oversubscribe --bind-to none -np 2 ./bin/aop data/snap/web-Google.txt DPD 4 dynamic  # 2 processes x 4 threads
./bin/balance data/snap/web-Google.txt 2 4 8   # check the ranges and the exact work per rank for every scheme

# per-rank times (to stderr), to see load imbalance
AOP_VERBOSE=1 mpirun --oversubscribe -np 4 ./bin/aop data/snap/web-BerkStan.txt N
```

For runs that mix MPI processes and OpenMP threads, add `--bind-to none` to `mpirun`. OpenMPI otherwise pins each process to a single core when two or fewer processes are started, which traps all of its threads on that one core and makes the run look much slower than it is.

ANOP and the AVX2 kernel are described in the section for Madiha below.

### Expected output

```
$ ./bin/baseline data/snap/email-Enron.txt
triangles 727044
time_ms 13.336
```

The `time_ms` value depends on the machine. The triangle counts must be:

| Graph | Nodes | Triangles |
|---|---|---|
| email-Enron | 36,692 | 727,044 |
| web-Google | 875,713 | 13,391,903 |
| web-BerkStan | 685,230 | 64,690,980 |

These match the paper's Table 12. Tiny graphs: triangle = 1, K4 = 4, star = 0, bowtie = 2, `dirty.txt` (duplicates and a self-loop) = 1.

## Reproduce our results

```bash
make
make test                                  # all counters on all tiny graphs (and AOP for p = 1, 2, 4, 8)
bash src/baseline/run_baseline.sh data/snap/email-Enron.txt data/snap/web-Google.txt data/snap/web-BerkStan.txt
```

`run_baseline.sh` does one warm-up run and takes the median of 5 runs for NodeIterator++, NodeIteratorN, OpenMP (1, 2, 4, 8 threads with static, dynamic and guided scheduling), MPI AOP with the schemes N, D and DPD (p = 1, 2, 4, 8) and the hybrid (2x2, 2x4, 4x2 ranks x threads). It runs MPI with `--bind-to none`. It writes `results/baseline.csv` and stops with an error if any version gives a different triangle count from NodeIteratorN. Do not run other heavy programs while it runs, and keep the laptop plugged in. The run takes several minutes.

## Notes and limitations

- All MPI processes run on one machine and share memory. The paper used a 64-node, 1,024-core cluster. Absolute speedups are therefore not comparable with the paper, and all timings in our report are from our own runs.
- In our AOP each rank loads the whole CSR graph (loading is not timed) but counts only the triangles whose lowest node is in its own range. The work, and therefore the speedup behaviour, is the same as in the paper's AOP, but we do not measure its memory saving.
- The laptop has 10 physical cores (6 performance + 4 efficiency), so we use at most 8 processes x threads for speedup results.
- Medians are reported because timings on a laptop vary from run to run.

## Load balancing and partitioner (Navaira)

`src/partition/partition.h` gives `partition(g, p, scheme)`, which cuts the degree-ordered nodes into p contiguous ranges of about equal total cost, for the schemes N, D, DH, DDH, DH2 and DPD (Table 3 of the paper). AOP calls it; the Makefile builds it in.

```bash
bash data/gen/download_snap.sh                         # SNAP graphs into data/snap/ (not committed)
python3 data/gen/gen_graph.py pa 200000 20 1 out.txt   # seeded skewed graph (or "gnp" for a uniform one)
bash scripts/test_partition.sh                         # every scheme, p = 1, 2, 4, 8, must match the baseline count
bash scripts/run_experiments.sh                        # writes results/balance*.csv (1 warm-up + median of 5)
python3 scripts/make_plots.py web-BerkStan 4           # charts into report/
```

`./bin/balance <graph> 2 4 8` prints, for each scheme and p, the partition time, the imbalance (max work / mean work, 1.0 is perfect) and the exact NodeIteratorN work of every rank, without timing noise.

## ANOP and AVX2 (Madiha)

ANOP (non-overlapping partitions, direct and surrogate approach) with an optional AVX2 intersection kernel and OpenMP threads inside each process. Source: `src/mpi_anop/` (see also `src/mpi_anop/README.md`). Built by `make` (needs `mpicxx`).

```bash
# mpirun --oversubscribe --bind-to none -np P ./bin/anop <graph> <direct|surrogate> [threads] [scalar|avx2]
mpirun --oversubscribe --bind-to none -np 4 ./bin/anop data/snap/web-Google.txt surrogate          # paper's surrogate approach
mpirun --oversubscribe --bind-to none -np 4 ./bin/anop data/snap/web-Google.txt direct             # paper's direct approach
mpirun --oversubscribe --bind-to none -np 4 ./bin/anop data/snap/web-Google.txt surrogate 1 avx2   # with the AVX2 kernel
mpirun --oversubscribe --bind-to none -np 2 ./bin/anop data/snap/web-Google.txt surrogate 4 avx2   # 2 processes x 4 threads
ANOP_VERBOSE=1 mpirun --oversubscribe --bind-to none -np 4 ./bin/anop data/snap/web-Google.txt surrogate   # messages, bytes per rank (stderr)
```

Expected output: the same two lines as the other programs, `triangles 13391903` for web-Google (the count must be identical for direct and surrogate, scalar and AVX2, and every p and thread count), and `time_ms <t>` for the slowest rank.

Tests:

```bash
make test_avx2    # AVX2 kernel against the scalar merge on random sorted lists; prints "AVX2 TEST PASSED"
make test_anop    # ANOP against the known answers: p = 1, 2, 4, 8, direct and surrogate, scalar and AVX2, 1 and 2 threads
```

Experiments (write `results/anop_runs.csv`, `results/anop_summary.csv` and `results/anop_kernel_bench.csv`; the scripts use `--bind-to none` by default, set `MPIRUN` to change it):

```bash
REPS=5 bash scripts/run_anop_experiments.sh data/snap/email-Enron.txt data/snap/web-Google.txt data/snap/web-BerkStan.txt
```

Without a graph argument the script uses two small generated graphs (`pa_50k`, `gnp_4k`). Our reported ANOP results come from the command above.

## Reproducing the load-balancing and ANOP experiments

The experiment scripts run MPI with `--bind-to none` by default (see the note in the Run section). The SNAP graphs must be in `data/snap/` first (see "Download the datasets"). Do not run two experiment scripts at the same time, and keep the laptop idle while they run.
