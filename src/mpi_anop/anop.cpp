// anop: the paper's non-overlapping algorithm ANOP (space-efficient) + our AVX2 and OpenMP additions.
// OWNER: Madiha (Member 3).
//
// Usage: mpirun -np P ./bin/anop <graph.txt> [direct|surrogate] [threads] [scalar|avx2]
//   direct    : paper's direct approach. For every cut edge (v,u) the rank of v asks the rank
//               of u for N^(u) and intersects it itself. One request + one reply per cut edge.
//   surrogate : paper's surrogate approach (default). The rank of v sends N^(v) to the owner of
//               u, which intersects it for every u it owns. LastProc: one message per
//               (v, owner rank). Completion is signalled by an empty control message.
//   threads   : OpenMP threads inside each rank (default 1). Used by the surrogate mode only
//               (local edges and received lists); direct mode ignores it.
//   scalar|avx2 : intersection kernel (default scalar). avx2 = intersect_avx2.h.
// Output (rank 0 only, exactly two lines):  triangles <count>   time_ms <milliseconds>
// Set ANOP_VERBOSE=1 to also print each rank's numbers and the totals
// (messages, bytes, list entries stored per rank) to stderr. These are the E6 numbers.
//
// ANOP idea: each edge is stored on exactly ONE rank (its own range [lo,hi) of consecutive
// node ids, equal number of nodes per rank). A rank therefore keeps only the N^(v) of its own
// nodes. For v in my range and u in N^(v): if u is mine the test is local, otherwise N^(v)
// and N^(u) are on different ranks and one list must travel. Every triangle v<u<w is found
// once, by the rank that owns u (surrogate) or by the rank that owns v (direct).
//
// Simplification (same as aop.cpp): every rank loads the whole CSR graph first (loading is
// not timed) and then KEEPS ONLY its own slice, freeing the rest. So the counting loop only
// ever uses the memory of its own partition, which is what ANOP is about.
#include <mpi.h>
#include <omp.h>
#include <sched.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../common/graph.h"
#include "../common/intersect.h"
#include "intersect_avx2.h"

namespace {

const int TAG_DATA = 11;  // surrogate: neighbour lists, and the empty control message
const int TAG_REQ = 21;   // direct: requests (one int = u), and the empty control message
const int TAG_REP = 22;   // direct: replies (one neighbour list, may be empty)

typedef size_t (*IsectFn)(const int*, size_t, const int*, size_t);
size_t isect_scalar(const int* a, size_t na, const int* b, size_t nb) { return intersect(a, na, b, nb); }

struct Ctx {
    int me = 0, P = 1, n = 0, lo = 0, hi = 0, threads = 1;
    std::vector<int> bound;            // P+1 boundaries; rank r owns nodes [bound[r], bound[r+1])
    std::vector<size_t> off;           // my slice of the CSR: N^(v) = adj[off[v-lo] .. off[v-lo+1])
    std::vector<int> adj;
    IsectFn isect = isect_scalar;
    std::vector<MPI_Request> reqs;     // outstanding sends
    size_t reapAt = 1024;
    uint64_t msgs = 0, bytes = 0;      // messages and bytes this rank sent
    int ctrl = 0;                      // empty control messages received

    const int* nbrs(int v) const { return adj.data() + off[v - lo]; }
    size_t deg(int v) const { return off[v - lo + 1] - off[v - lo]; }
    // Rank that owns node u: binary search in the boundaries.
    int owner(int u) const { return (int)(std::upper_bound(bound.begin(), bound.end(), u) - bound.begin()) - 1; }
};

int g_dummy = 0;  // buffer for empty messages

// Free completed sends so the list of requests stays short.
void reap(Ctx& c) {
    if (!c.reqs.empty()) {
        std::vector<int> idx(c.reqs.size());
        int out = 0;
        MPI_Testsome((int)c.reqs.size(), c.reqs.data(), &out, idx.data(), MPI_STATUSES_IGNORE);
        c.reqs.erase(std::remove(c.reqs.begin(), c.reqs.end(), (MPI_Request)MPI_REQUEST_NULL), c.reqs.end());
    }
    c.reapAt = std::max<size_t>(1024, 2 * c.reqs.size());
}

// Non-blocking send of buf[0..cnt) ints. buf must stay valid until the send completes
// (we only ever send straight out of c.adj, which lives for the whole run).
void post(Ctx& c, const int* buf, int cnt, int dst, int tag) {
    MPI_Request r;
    MPI_Isend(buf, cnt, MPI_INT, dst, tag, MPI_COMM_WORLD, &r);
    c.reqs.push_back(r);
    ++c.msgs;
    c.bytes += 4ull * (uint64_t)cnt;
    if (c.reqs.size() >= c.reapAt) reap(c);
}

// ---------------------------------------------------------------- surrogate approach
// A received list X = N^(v) of some remote v. For every u in X that I own, count |X ∩ N^(u)|.
uint64_t handle_list(const Ctx& c, const int* X, int cnt) {
    const int* first = std::lower_bound(X, X + cnt, c.lo);
    const int* last = std::lower_bound(first, X + cnt, c.hi);
    long long m = (long long)(last - first);
    uint64_t s = 0;
#pragma omp parallel for schedule(dynamic, 16) reduction(+ : s) num_threads(c.threads) if (c.threads > 1 && m >= 64)
    for (long long q = 0; q < m; ++q) {
        int u = first[q];
        s += c.isect(X, (size_t)cnt, c.nbrs(u), c.deg(u));
    }
    return s;
}

uint64_t run_surrogate(Ctx& c) {
    uint64_t total = 0;
    std::vector<int> rbuf;

    // Receive everything that has arrived (data lists and control messages).
    auto poll = [&]() -> bool {
        bool any = false;
        while (true) {
            int flag = 0;
            MPI_Status st;
            MPI_Iprobe(MPI_ANY_SOURCE, TAG_DATA, MPI_COMM_WORLD, &flag, &st);
            if (!flag) break;
            int cnt = 0;
            MPI_Get_count(&st, MPI_INT, &cnt);
            if (cnt == 0) {  // control: that rank has finished sending
                MPI_Recv(&g_dummy, 0, MPI_INT, st.MPI_SOURCE, TAG_DATA, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                ++c.ctrl;
            } else {
                rbuf.resize((size_t)cnt);
                MPI_Recv(rbuf.data(), cnt, MPI_INT, st.MPI_SOURCE, TAG_DATA, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                total += handle_list(c, rbuf.data(), cnt);
            }
            any = true;
        }
        return any;
    };

    // Phase 1: send. For each of my nodes v, send N^(v) once to every other rank that owns
    // a neighbour of v. Neighbours are sorted and ranges are consecutive, so the owners
    // are non-decreasing along N^(v): one variable (LastProc) is enough, and after
    // sending to rank j we jump to the end of j's range.
    for (int v = c.lo; v < c.hi; ++v) {
        const int* nv = c.nbrs(v);
        size_t dv = c.deg(v);
        size_t k = (size_t)(std::lower_bound(nv, nv + dv, c.hi) - nv);  // skip my own neighbours
        int lastProc = -1;
        while (k < dv) {
            int j = c.owner(nv[k]);
            if (j != lastProc) {
                post(c, nv, (int)dv, j, TAG_DATA);
                lastProc = j;
            }
            k = (size_t)(std::lower_bound(nv + k, nv + dv, c.bound[j + 1]) - nv);
        }
        if (((v - c.lo) & 15) == 0) poll();  // keep receiving so nobody blocks on us
    }
    // Control message after the last data message (same tag, so MPI keeps it behind the data).
    for (int r = 0; r < c.P; ++r)
        if (r != c.me) post(c, &g_dummy, 0, r, TAG_DATA);

    // Phase 2: count the edges whose both ends are mine (no messages needed).
    uint64_t loc = 0;
#pragma omp parallel for schedule(dynamic, 64) reduction(+ : loc) num_threads(c.threads)
    for (int v = c.lo; v < c.hi; ++v) {
        const int* nv = c.nbrs(v);
        size_t dv = c.deg(v);
        for (size_t k = 0; k < dv && nv[k] < c.hi; ++k) {
            int u = nv[k];
            loc += c.isect(nv, dv, c.nbrs(u), c.deg(u));
        }
    }
    total += loc;

    // Phase 3: keep serving until all my sends are done and all P-1 control messages are in.
    while (true) {
        bool got = poll();
        reap(c);
        if (c.reqs.empty() && c.ctrl == c.P - 1) break;
        if (!got) sched_yield();
    }
    return total;
}

// ---------------------------------------------------------------- direct approach
uint64_t run_direct(Ctx& c) {
    uint64_t total = 0;
    std::vector<int> rbuf;

    // Answer requests for my lists; count control messages (a rank that finished asking).
    auto serve = [&]() -> bool {
        bool any = false;
        while (true) {
            int flag = 0;
            MPI_Status st;
            MPI_Iprobe(MPI_ANY_SOURCE, TAG_REQ, MPI_COMM_WORLD, &flag, &st);
            if (!flag) break;
            int cnt = 0;
            MPI_Get_count(&st, MPI_INT, &cnt);
            if (cnt == 0) {
                MPI_Recv(&g_dummy, 0, MPI_INT, st.MPI_SOURCE, TAG_REQ, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                ++c.ctrl;
            } else {
                int u = -1;
                MPI_Recv(&u, 1, MPI_INT, st.MPI_SOURCE, TAG_REQ, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                if (u >= c.lo && u < c.hi) post(c, c.nbrs(u), (int)c.deg(u), st.MPI_SOURCE, TAG_REP);
            }
            any = true;
        }
        return any;
    };

    for (int v = c.lo; v < c.hi; ++v) {
        const int* nv = c.nbrs(v);
        size_t dv = c.deg(v);
        size_t kr = (size_t)(std::lower_bound(nv, nv + dv, c.hi) - nv);
        for (size_t k = 0; k < kr; ++k)  // my own neighbours: local
            total += c.isect(nv, dv, c.nbrs(nv[k]), c.deg(nv[k]));
        // One request per cut edge (v,u): "send me N^(u)". The request is the int nv[k] itself.
        int expected = (int)(dv - kr), got = 0;
        for (size_t k = kr; k < dv; ++k) post(c, nv + k, 1, c.owner(nv[k]), TAG_REQ);
        while (got < expected) {
            bool any = serve();  // we must answer others while we wait, or two ranks wait on each other
            while (true) {
                int flag = 0;
                MPI_Status st;
                MPI_Iprobe(MPI_ANY_SOURCE, TAG_REP, MPI_COMM_WORLD, &flag, &st);
                if (!flag) break;
                int cnt = 0;
                MPI_Get_count(&st, MPI_INT, &cnt);
                rbuf.resize((size_t)cnt);
                MPI_Recv(rbuf.data(), cnt, MPI_INT, st.MPI_SOURCE, TAG_REP, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                total += c.isect(nv, dv, rbuf.data(), (size_t)cnt);
                ++got;
                any = true;
            }
            if (!any) sched_yield();
        }
    }
    // I will ask for nothing more. Tell everyone, then keep answering until everyone is done.
    for (int r = 0; r < c.P; ++r)
        if (r != c.me) post(c, &g_dummy, 0, r, TAG_REQ);
    while (true) {
        bool got = serve();
        reap(c);
        if (c.reqs.empty() && c.ctrl == c.P - 1) break;
        if (!got) sched_yield();
    }
    return total;
}

}  // namespace

int main(int argc, char** argv) {
    int provided = 0;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);  // only the main thread calls MPI
    Ctx c;
    MPI_Comm_rank(MPI_COMM_WORLD, &c.me);
    MPI_Comm_size(MPI_COMM_WORLD, &c.P);

    if (argc < 2) {
        if (c.me == 0) std::fprintf(stderr, "usage: mpirun -np P %s graph.txt [direct|surrogate] [threads] [scalar|avx2]\n", argv[0]);
        MPI_Finalize();
        return 1;
    }
    std::string mode = argc > 2 ? argv[2] : "surrogate";
    c.threads = argc > 3 ? std::atoi(argv[3]) : 1;
    std::string kernel = argc > 4 ? argv[4] : "scalar";
    if ((mode != "direct" && mode != "surrogate") || c.threads < 1 || (kernel != "scalar" && kernel != "avx2")) {
        if (c.me == 0) std::fprintf(stderr, "bad arguments: mode=%s threads=%d kernel=%s\n", mode.c_str(), c.threads, kernel.c_str());
        MPI_Finalize();
        return 1;
    }
    if (kernel == "avx2") {
        c.isect = intersect_avx2;  // falls back to scalar by itself on a CPU without AVX2
        if (c.me == 0 && !cpu_has_avx2()) std::fprintf(stderr, "note: this CPU has no AVX2, using the scalar kernel\n");
    }

    // ---- load (not timed), keep only my slice ----
    Graph g;
    int ok = load_graph(argv[1], g) ? 1 : 0;
    int allok = 0;
    MPI_Allreduce(&ok, &allok, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
    if (!allok) { MPI_Finalize(); return 1; }

    c.n = g.n;
    c.bound.resize((size_t)c.P + 1);
    for (int i = 0; i <= c.P; ++i) c.bound[(size_t)i] = (int)((long long)g.n * i / c.P);  // equal nodes per rank
    c.lo = c.bound[(size_t)c.me];
    c.hi = c.bound[(size_t)c.me + 1];
    c.off.assign((size_t)(c.hi - c.lo) + 1, 0);
    for (int v = c.lo; v < c.hi; ++v) c.off[(size_t)(v - c.lo) + 1] = c.off[(size_t)(v - c.lo)] + g.hatDeg(v);
    c.adj.assign(g.adj.begin() + (long)g.offset[(size_t)c.lo], g.adj.begin() + (long)g.offset[(size_t)c.hi]);
    std::vector<size_t>().swap(g.offset);  // everything outside my slice is dropped
    std::vector<int>().swap(g.adj);
    std::vector<int>().swap(g.fullDegree);

    // ---- timed kernel: messaging + counting, up to the point where every rank is done ----
    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();
    uint64_t local = (mode == "direct") ? run_direct(c) : run_surrogate(c);
    double mine = MPI_Wtime() - t0;

    uint64_t total = 0;
    MPI_Reduce(&local, &total, 1, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
    double slowest = 0;
    MPI_Reduce(&mine, &slowest, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    if (std::getenv("ANOP_VERBOSE")) {
        uint64_t msgs = 0, bytes = 0, entries = c.adj.size(), maxEntries = 0;
        MPI_Reduce(&c.msgs, &msgs, 1, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
        MPI_Reduce(&c.bytes, &bytes, 1, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
        MPI_Reduce(&entries, &maxEntries, 1, MPI_UINT64_T, MPI_MAX, 0, MPI_COMM_WORLD);
        std::fprintf(stderr, "rank %d nodes [%d,%d) entries=%zu local=%llu sent_msgs=%llu time_ms=%.3f\n", c.me, c.lo, c.hi,
                     c.adj.size(), (unsigned long long)local, (unsigned long long)c.msgs, mine * 1000.0);
        if (c.me == 0)
            std::fprintf(stderr, "ANOP mode=%s kernel=%s P=%d threads=%d messages=%llu bytes=%llu max_entries_per_rank=%llu\n",
                         mode.c_str(), kernel.c_str(), c.P, c.threads, (unsigned long long)msgs, (unsigned long long)bytes,
                         (unsigned long long)maxEntries);
    }
    if (c.me == 0) {
        std::printf("triangles %llu\n", (unsigned long long)total);
        std::printf("time_ms %.3f\n", slowest * 1000.0);
    }
    MPI_Finalize();
    return 0;
}
