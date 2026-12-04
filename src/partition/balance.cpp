// balance: checks and measures the load-balancing schemes without MPI. OWNER: Navaira.
//
// Usage: ./bin/balance <graph.txt> [p ...]          (default p = 1 2 4 8)
// For every scheme and every p it cuts the graph with partition(), checks that the
// ranges are valid, and prints one CSV line:
//   scheme,p,part_ms,imbalance,max_share,work_rank0;work_rank1;...
// work = exact NodeIteratorN merge steps in a rank's range (no timing noise),
// imbalance = max work / mean work (1.0 is perfect), max_share = max work / total.
#include <omp.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../common/graph.h"
#include "partition.h"

static bool valid(const std::vector<int>& b, int n, int p) {
    if ((int)b.size() != p + 1 || b[0] != 0 || b[p] != n) return false;
    for (int i = 0; i < p; ++i)
        if (b[i] > b[i + 1]) return false;
    return true;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s graph.txt [p ...]\n", argv[0]);
        return 1;
    }
    std::vector<int> ps;
    for (int i = 2; i < argc; ++i) ps.push_back(std::atoi(argv[i]));
    if (ps.empty()) ps = {1, 2, 4, 8};

    Graph g;
    if (!load_graph(argv[1], g)) return 1;

    std::vector<uint64_t> work(g.n);
    for (int v = 0; v < g.n; ++v) work[v] = node_work(g, v);

    const Scheme all[] = {Scheme::N, Scheme::D, Scheme::DH, Scheme::DDH, Scheme::DH2, Scheme::DPD};
    std::printf("scheme,p,part_ms,imbalance,max_share,rank_work\n");
    int bad = 0;
    for (Scheme s : all) {
        for (int p : ps) {
            double t0 = omp_get_wtime();
            std::vector<int> b = partition(g, p, s);
            double ms = (omp_get_wtime() - t0) * 1000.0;
            if (!valid(b, g.n, p)) {
                std::fprintf(stderr, "INVALID partition: scheme %s p=%d\n", scheme_name(s), p);
                bad = 1;
                continue;
            }
            std::vector<uint64_t> w(p, 0);
            uint64_t total = 0, mx = 0;
            for (int i = 0; i < p; ++i) {
                for (int v = b[i]; v < b[i + 1]; ++v) w[i] += work[v];
                total += w[i];
                if (w[i] > mx) mx = w[i];
            }
            double mean = (double)total / p;
            std::printf("%s,%d,%.3f,%.3f,%.3f,", scheme_name(s), p, ms,
                        mean > 0 ? mx / mean : 1.0, total > 0 ? (double)mx / total : 0.0);
            for (int i = 0; i < p; ++i) std::printf("%s%llu", i ? ";" : "", (unsigned long long)w[i]);
            std::printf("\n");
        }
    }
    return bad;
}
