# PDC Final Project - Parallel Minds (Paper 43: Fast Parallel Algorithms for Counting and Listing Triangles in Big Graphs)

## Dependencies
Ubuntu, g++ (C++17, tested with 13.3), OpenMPI (`sudo apt install openmpi-bin libopenmpi-dev`), make.

## Build
    make            # builds bin/baseline and, if mpicxx exists, bin/aop
    make test       # checks the tiny graphs against known answers

## Input
SNAP edge list: text file, one edge `u v` per line, lines starting with `#` are comments.
The graph is treated as undirected; self-loops and duplicate edges are removed;
nodes are ranked by degree (lowest first, ties by id).

## Run
    ./bin/baseline data/tiny/k4.txt                    # sequential NodeIteratorN
    ./bin/baseline G.txt nodeiterpp                    # NodeIterator++
    ./bin/baseline G.txt brute                         # brute force (tiny graphs only)
    ./bin/baseline G.txt omp 4 dynamic                 # OpenMP: threads, schedule (static|dynamic|guided)
    mpirun -np 4 ./bin/aop G.txt N                     # MPI AOP, scheme N
    mpirun -np 4 ./bin/aop G.txt N 2 dynamic           # AOP + 2 OpenMP threads per rank
    mpirun -np 4 ./bin/aop G.txt DPD                   # AOP with load balancing: N | D | DH | DDH | DH2 | DPD
    ./bin/balance G.txt 2 4 8                          # check ranges + exact work per rank for every scheme

## Load-balancing experiments
    bash data/gen/download_snap.sh                     # SNAP graphs into data/snap/ (not committed)
    python3 data/gen/gen_graph.py pa 200000 20 1 out.txt   # or gnp: seeded random / skewed graphs
    bash scripts/test_partition.sh                     # every scheme, p = 1,2,4,8, must match the baseline
    bash scripts/run_experiments.sh                    # results/balance*.csv (1 warm-up + median of 5)
    python3 scripts/make_plots.py web-BerkStan 4       # charts into report/

## Expected output (exactly two lines)
    triangles 4
    time_ms 0.001
Only the counting kernel is timed. For MPI the slowest rank is reported.
