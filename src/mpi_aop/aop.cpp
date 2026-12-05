// aop: the paper's basic MPI algorithm AOP (overlapping partitions) + our OpenMP hybrid.
// OWNER: Aliza.
//
// Usage: mpirun -np P ./bin/aop <graph.txt> [scheme] [threads] [schedule]
//   scheme   : N (default, equal nodes) | D | DH | DDH | DH2 | DPD   (all but N use Navaira's partition())
//   threads  : OpenMP threads inside each rank (default 1 = pure MPI AOP)
//   schedule : static | dynamic | guided (default dynamic; only used when threads > 1)
// Output (rank 0 only, exactly two lines):  triangles <count>   time_ms <milliseconds>
// Set AOP_VERBOSE=1 to also print each rank's time to stderr.
//
// AOP idea: each rank owns a contiguous node range [lo,hi) and needs N^(v) for v in
// its range plus N^(u) for their neighbours u. It counts with NO messages and the
// partial counts are added with one MPI_Reduce. Here all ranks run on one machine
// and each loads the CSR graph (loading is not timed), so the "overlapping copy" is
// the whole CSR; the rank still only COUNTS inside its own range, which is what
// determines the work and the speedup.
#include <mpi.h>
#include <omp.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../baseline/counters.h"
#include "../common/graph.h"

#ifdef HAVE_PARTITION
#include "../partition/partition.h"
#endif

// Equal number of nodes per rank (scheme N). Returns p+1 boundaries.
static std::vector<int> partition_equal_nodes(int n, int p) {
    std::vector<int> b(p + 1);
    for (int i = 0; i <= p; ++i) b[i] = (int)((long long)n * i / p);
    return b;
}

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int rank = 0, p = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &p);

    if (argc < 2) {
        if (rank == 0) std::fprintf(stderr, "usage: mpirun -np P %s graph.txt [N|D|DPD] [threads] [schedule]\n", argv[0]);
        MPI_Finalize();
        return 1;
    }
    std::string scheme = argc > 2 ? argv[2] : "N";
    int threads = argc > 3 ? std::atoi(argv[3]) : 1;
    std::string sched = argc > 4 ? argv[4] : "dynamic";

    Graph g;
    int ok = load_graph(argv[1], g) ? 1 : 0;
    int allok = 0;
    MPI_Allreduce(&ok, &allok, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
    if (!allok) { MPI_Finalize(); return 1; }

    std::vector<int> bound;
    if (scheme == "N") {
        bound = partition_equal_nodes(g.n, p);
    } else {
#ifdef HAVE_PARTITION
        Scheme s;
        if (!parse_scheme(scheme, s)) {
            if (rank == 0) std::fprintf(stderr, "unknown scheme %s (use N, D, DH, DDH, DH2 or DPD)\n", scheme.c_str());
            MPI_Finalize();
            return 1;
        }
        bound = partition(g, p, s);
#else
        if (rank == 0) std::fprintf(stderr, "scheme %s needs Navaira's partition(); build with -DHAVE_PARTITION\n", scheme.c_str());
        MPI_Finalize();
        return 1;
#endif
    }
    int lo = bound[rank], hi = bound[rank + 1];
    omp_set_num_threads(threads);

    // ---- timed kernel: only the counting + its reduce ----
    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();
    uint64_t local = (threads > 1) ? node_iterator_n_omp(g, lo, hi, sched)
                                   : node_iterator_n(g, lo, hi);
    double mine = MPI_Wtime() - t0;
    uint64_t total = 0;
    MPI_Reduce(&local, &total, 1, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
    double slowest = 0;
    MPI_Reduce(&mine, &slowest, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    if (std::getenv("AOP_VERBOSE"))
        std::fprintf(stderr, "rank %d nodes [%d,%d) local=%llu time_ms=%.3f\n", rank, lo, hi,
                     (unsigned long long)local, mine * 1000.0);
    if (rank == 0) {
        std::printf("triangles %llu\n", (unsigned long long)total);
        std::printf("time_ms %.3f\n", slowest * 1000.0);
    }
    MPI_Finalize();
    return 0;
}
