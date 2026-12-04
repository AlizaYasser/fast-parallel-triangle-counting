// partition.cpp - load-balancing schemes for MPI AOP. OWNER: Navaira.
#include "partition.h"

#include <vector>

bool parse_scheme(const std::string& name, Scheme& s) {
    if (name == "N") s = Scheme::N;
    else if (name == "D") s = Scheme::D;
    else if (name == "DH") s = Scheme::DH;
    else if (name == "DDH") s = Scheme::DDH;
    else if (name == "DH2") s = Scheme::DH2;
    else if (name == "DPD") s = Scheme::DPD;
    else return false;
    return true;
}

const char* scheme_name(Scheme s) {
    switch (s) {
        case Scheme::N: return "N";
        case Scheme::D: return "D";
        case Scheme::DH: return "DH";
        case Scheme::DDH: return "DDH";
        case Scheme::DH2: return "DH2";
        case Scheme::DPD: return "DPD";
    }
    return "?";
}

uint64_t node_work(const Graph& g, int v) {
    const uint64_t dv = g.hatDeg(v);
    const int* nv = g.nbrs(v);
    uint64_t w = 0;
    for (uint64_t k = 0; k < dv; ++k) w += dv + g.hatDeg(nv[k]);
    return w;
}

uint64_t node_cost(const Graph& g, int v, Scheme s) {
    const uint64_t d = (uint64_t)g.fullDegree[v];
    const uint64_t dh = g.hatDeg(v);
    switch (s) {
        case Scheme::N: return 1;
        case Scheme::D: return d;
        case Scheme::DH: return dh;
        case Scheme::DDH: return d * dh;
        case Scheme::DH2: return dh * dh;
        case Scheme::DPD: return node_work(g, v);
    }
    return 1;
}

// Paper's cut (Equation 4): with F(t) = f(0) + ... + f(t), boundary j is the first
// node x with F(x) >= j*F/p. Here b[j] = first t whose prefix sum over [0, t)
// reaches j*F/p, compared exactly in 128-bit integers.
std::vector<int> partition(const Graph& g, int p, Scheme s) {
    const int n = g.n;
    std::vector<int> b(p + 1, n);
    b[0] = 0;

    std::vector<uint64_t> prefix(n + 1, 0);  // prefix[t] = cost of nodes [0, t)
    for (int v = 0; v < n; ++v) prefix[v + 1] = prefix[v] + node_cost(g, v, s);
    const unsigned __int128 total = prefix[n];

    if (total == 0) {  // no work at all: fall back to equal numbers of nodes
        for (int i = 0; i <= p; ++i) b[i] = (int)((long long)n * i / p);
        return b;
    }

    int t = 0;
    for (int j = 1; j < p; ++j) {
        const unsigned __int128 target = total * (unsigned)j;  // compare prefix*p >= total*j
        while (t < n && (unsigned __int128)prefix[t] * (unsigned)p < target) ++t;
        b[j] = t;
    }
    b[p] = n;
    return b;
}
