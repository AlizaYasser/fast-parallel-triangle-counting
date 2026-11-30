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

## Expected output (exactly two lines)
    triangles 4
    time_ms 0.001
Only the counting kernel is timed. For MPI the slowest rank is reported.
