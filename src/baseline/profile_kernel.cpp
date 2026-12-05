// profile_kernel.cpp - profiling driver (not part of the timed experiments). OWNER: Aliza.
// Loads the graph once, then runs NodeIteratorN REPS times so that the counting kernel
// dominates a perf profile (a normal run spends about 94% of its time loading the graph).
// Build:  g++ -std=c++17 -O3 -g -fopenmp src/baseline/profile_kernel.cpp src/common/graph.cpp -o bin/profile_kernel
// Use:    perf stat -e cycles,instructions,cache-misses,cache-references,branch-misses ./bin/profile_kernel <graph> [reps]
//         perf record -o /tmp/k.data ./bin/profile_kernel <graph> [reps]; perf report -i /tmp/k.data --stdio --no-children
#include <cstdio>
#include <cstdlib>
#include "../common/graph.h"
#include "counters.h"

__attribute__((noinline)) static uint64_t kernel(const Graph& g) { return node_iterator_n(g); }

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: %s graph.txt [reps]\n", argv[0]); return 1; }
    int reps = argc > 2 ? std::atoi(argv[2]) : 40;
    Graph g;
    if (!load_graph(argv[1], g)) return 1;
    // The graph pointer is read through a volatile, and the loop has a memory barrier, so the
    // compiler cannot see that every call has the same input and cannot run the kernel only once.
    const Graph* volatile gp = &g;
    uint64_t sum = 0;
    double t0 = omp_get_wtime();
    for (int r = 0; r < reps; ++r) {
        sum += kernel(*gp);
        asm volatile("" ::: "memory");
    }
    double ms = (omp_get_wtime() - t0) * 1000.0 / reps;
    std::printf("triangles %llu\ntime_ms_per_run %.3f\n", (unsigned long long)(sum / reps), ms);
    return 0;
}
