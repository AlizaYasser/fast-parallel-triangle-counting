// counters.h - sequential and OpenMP triangle counters (paper's baseline). OWNER: Aliza.
#pragma once
#include <algorithm>
#include <cstdint>
#include <omp.h>
#include <string>
#include <vector>

#include "../common/graph.h"
#include "../common/intersect.h"

// Paper's NodeIteratorN: for each v, for each u in N^(v), add |N^(v) ∩ N^(u)|.
// Each triangle v<u<w is counted exactly once (at its lowest-rank node v).
inline uint64_t node_iterator_n(const Graph& g, int lo, int hi) {
    uint64_t t = 0;
    for (int v = lo; v < hi; ++v) {
        const int* nv = g.nbrs(v);
        size_t dv = g.hatDeg(v);
        for (size_t k = 0; k < dv; ++k) {
            int u = nv[k];
            t += intersect(nv, dv, g.nbrs(u), g.hatDeg(u));
        }
    }
    return t;
}
inline uint64_t node_iterator_n(const Graph& g) { return node_iterator_n(g, 0, g.n); }

// NodeIterator++ (for comparison): for each v, test every pair u<w in N^(v)
// for the edge (u,w) by binary search in N^(u).
inline uint64_t node_iterator_pp(const Graph& g) {
    uint64_t t = 0;
    for (int v = 0; v < g.n; ++v) {
        const int* nv = g.nbrs(v);
        size_t dv = g.hatDeg(v);
        for (size_t a = 0; a < dv; ++a) {
            const int* nu = g.nbrs(nv[a]);
            size_t du = g.hatDeg(nv[a]);
            for (size_t b = a + 1; b < dv; ++b)
                if (std::binary_search(nu, nu + du, nv[b])) ++t;
        }
    }
    return t;
}

// Brute force over all node triples on an adjacency matrix. Tiny graphs only.
inline uint64_t brute_force(const Graph& g) {
    int n = g.n;
    std::vector<char> A((size_t)n * n, 0);
    for (int v = 0; v < n; ++v)
        for (size_t k = g.offset[v]; k < g.offset[v + 1]; ++k)
            A[(size_t)v * n + g.adj[k]] = A[(size_t)g.adj[k] * n + v] = 1;
    uint64_t t = 0;
    for (int a = 0; a < n; ++a)
        for (int b = a + 1; b < n; ++b)
            if (A[(size_t)a * n + b])
                for (int c = b + 1; c < n; ++c)
                    if (A[(size_t)a * n + c] && A[(size_t)b * n + c]) ++t;
    return t;
}

// OpenMP NodeIteratorN over node range [lo,hi). sched: "static", "dynamic", "guided".
// chunk = 0 means the OpenMP default chunk (static) / 1 (dynamic, guided).
inline uint64_t node_iterator_n_omp(const Graph& g, int lo, int hi,
                                    const std::string& sched, int chunk = 0) {
    uint64_t t = 0;
    if (sched == "static") {
        #pragma omp parallel for schedule(static) reduction(+ : t)
        for (int v = lo; v < hi; ++v) {
            const int* nv = g.nbrs(v);
            size_t dv = g.hatDeg(v);
            for (size_t k = 0; k < dv; ++k)
                t += intersect(nv, dv, g.nbrs(nv[k]), g.hatDeg(nv[k]));
        }
    } else if (sched == "guided") {
        int c = chunk > 0 ? chunk : 1;
        #pragma omp parallel for schedule(guided, c) reduction(+ : t)
        for (int v = lo; v < hi; ++v) {
            const int* nv = g.nbrs(v);
            size_t dv = g.hatDeg(v);
            for (size_t k = 0; k < dv; ++k)
                t += intersect(nv, dv, g.nbrs(nv[k]), g.hatDeg(nv[k]));
        }
    } else {  // dynamic
        int c = chunk > 0 ? chunk : 64;
        #pragma omp parallel for schedule(dynamic, c) reduction(+ : t)
        for (int v = lo; v < hi; ++v) {
            const int* nv = g.nbrs(v);
            size_t dv = g.hatDeg(v);
            for (size_t k = 0; k < dv; ++k)
                t += intersect(nv, dv, g.nbrs(nv[k]), g.hatDeg(nv[k]));
        }
    }
    return t;
}
