# ANOP (non-overlapping partitioning) + AVX2 + OpenMP — Member 3 (Madiha)

## What is in this folder
| File | What |
|---|---|
| `anop.cpp` | MPI program: the paper's ANOP, **direct** and **surrogate** approach, with optional OpenMP threads and the AVX2 kernel |
| `intersect_avx2.h` | **Our contribution:** AVX2 intersection with the same signature as `intersect()` |
| `test_intersect_avx2.cpp` | Unit test of the AVX2 kernel against the scalar one, and a micro-benchmark (`--bench`) |

## Build and run
    make                 # builds bin/anop (needs mpicxx) and bin/test_avx2
    make test_avx2       # AVX2 kernel vs scalar on thousands of random list pairs
    make test_anop       # ANOP vs the known answers, p = 1,2,4,8, direct+surrogate, scalar+avx2, 1+2 threads
    bash scripts/test_anop.sh data/gen/big.txt   # also compare with ./bin/baseline on a bigger graph

    mpirun -np 4 ./bin/anop G.txt surrogate          # paper's surrogate approach
    mpirun -np 4 ./bin/anop G.txt direct             # paper's direct approach (comparison point)
    mpirun -np 4 ./bin/anop G.txt surrogate 1 avx2   # + AVX2 intersection
    mpirun -np 2 ./bin/anop G.txt surrogate 4 avx2   # + 4 OpenMP threads per rank
    ANOP_VERBOSE=1 mpirun -np 4 ./bin/anop G.txt surrogate   # prints messages, bytes, entries stored per rank (stderr)

Output is the team format: `triangles <n>` and `time_ms <t>` (slowest rank).

## Design (short)
* Each rank owns a range of consecutive nodes (equal node count) and keeps **only its own slice** of the CSR (every edge on one rank). All ranks first load the whole graph (not timed) and then drop everything outside their slice.
* **Direct** (paper): for every cut edge (v,u) ask the owner of u for N^(u), intersect locally. One request + one reply per cut edge.
* **Surrogate** (paper): send N^(v) once to each rank that owns a neighbour of v (**LastProc**: owners are non-decreasing along the sorted list, so one variable suffices); the owner intersects it for every u it owns.
* Messages: `MPI_Isend` straight out of the adjacency array, `MPI_Iprobe` + `MPI_Recv` while waiting (so two ranks never wait on each other). Completion: after its last data message a rank sends an **empty control message on the same tag**; MPI's non-overtaking rule keeps it behind the data; a rank stops after `P-1` control messages and all its own sends completed, then `MPI_Reduce`.
* Owner lookup: binary search on the `P+1` boundaries.

## What is the paper's and what is ours
* Paper: ANOP, direct and surrogate approaches, LastProc, completion messages (Section 6 of Arifuzzaman, Khan, Marathe 2019). We wrote the code ourselves from the description; no code or timings were copied.
* Ours: AVX2 intersection (`intersect_avx2.h`), OpenMP threads inside a rank (`MPI_THREAD_FUNNELED`: only the main thread calls MPI), the experiments E6/E7, the tests.
* SIMD set intersection itself is known work (Schlegel et al. 2011, Inoue et al. 2014, QFilter 2018, Green et al. 2018); what we add is using it inside ANOP's surrogate scheme and measuring it.

## Known limits (state them in the report)
* All ranks run on one machine, so messages go through shared memory; fewer messages may give a smaller time gain than on a cluster. Report messages and bytes next to times.
* Threads are used by the surrogate mode only (local edges and received lists). Direct mode ignores the thread count.
* Local counting runs after all sends are posted, but MPI only progresses inside MPI calls, so overlap of communication and computation is limited.
* Equal-node ranges can be imbalanced on skewed graphs; Member 2's partitioner is not plugged in.
* The AVX2 kernel falls back to scalar on a CPU without AVX2, and switches to a galloping search when one list is more than 32x longer (`ANOP_SKEW_RATIO`, tuned in E7).
