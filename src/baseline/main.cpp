// baseline: sequential / OpenMP triangle counting. OWNER: Aliza.
// Usage: ./bin/baseline <graph.txt> [algo] [threads] [schedule] [chunk]
//   algo: nodeiter (default) | nodeiterpp | brute | omp
// Output (exactly two lines):  triangles <count>   time_ms <milliseconds>
// Only the counting kernel is timed (omp_get_wtime).
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../common/graph.h"
#include "counters.h"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s graph.txt [nodeiter|nodeiterpp|brute|omp] [threads] [static|dynamic|guided] [chunk]\n", argv[0]);
        return 1;
    }
    std::string algo = argc > 2 ? argv[2] : "nodeiter";
    int threads = argc > 3 ? std::atoi(argv[3]) : 1;
    std::string sched = argc > 4 ? argv[4] : "dynamic";
    int chunk = argc > 5 ? std::atoi(argv[5]) : 0;

    Graph g;
    if (!load_graph(argv[1], g)) return 1;
    omp_set_num_threads(threads);

    uint64_t tri = 0;
    double t0 = omp_get_wtime();
    if (algo == "nodeiter") tri = node_iterator_n(g);
    else if (algo == "nodeiterpp") tri = node_iterator_pp(g);
    else if (algo == "brute") tri = brute_force(g);
    else if (algo == "omp") tri = node_iterator_n_omp(g, 0, g.n, sched, chunk);
    else { std::fprintf(stderr, "unknown algo %s\n", algo.c_str()); return 1; }
    double ms = (omp_get_wtime() - t0) * 1000.0;

    std::printf("triangles %llu\n", (unsigned long long)tri);
    std::printf("time_ms %.3f\n", ms);
    return 0;
}
