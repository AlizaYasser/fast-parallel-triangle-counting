#include "graph.h"

#include <algorithm>
#include <cstdio>
#include <numeric>
#include <unordered_map>

typedef std::vector<std::pair<long long, long long>> EdgeList;

void build_graph(const EdgeList& raw, Graph& g) {
    // 1. normalise: drop self-loops, store each edge as (min,max), dedupe.
    EdgeList e;
    e.reserve(raw.size());
    for (const auto& p : raw) {
        if (p.first == p.second) continue;
        e.emplace_back(std::min(p.first, p.second), std::max(p.first, p.second));
    }
    std::sort(e.begin(), e.end());
    e.erase(std::unique(e.begin(), e.end()), e.end());

    // 2. compact original ids to 0..n-1 (sorted by original id).
    std::vector<long long> ids;
    ids.reserve(e.size() * 2);
    for (const auto& p : e) { ids.push_back(p.first); ids.push_back(p.second); }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    const int n = (int)ids.size();
    auto idx = [&](long long x) {
        return (int)(std::lower_bound(ids.begin(), ids.end(), x) - ids.begin());
    };

    // 3. degrees in the undirected graph.
    std::vector<int> deg(n, 0);
    std::vector<std::pair<int, int>> ce(e.size());
    for (size_t k = 0; k < e.size(); ++k) {
        int u = idx(e[k].first), v = idx(e[k].second);
        ce[k] = {u, v};
        ++deg[u]; ++deg[v];
    }

    // 4. rank: lowest degree first, ties by (compacted == original order) id.
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        return deg[a] != deg[b] ? deg[a] < deg[b] : a < b;
    });
    std::vector<int> rank(n);
    for (int r = 0; r < n; ++r) rank[order[r]] = r;

    // 5. CSR of higher-rank neighbours only.
    g.n = n;
    g.m = e.size();
    g.fullDegree.assign(n, 0);
    for (int v = 0; v < n; ++v) g.fullDegree[rank[v]] = deg[v];

    g.offset.assign(n + 1, 0);
    for (const auto& p : ce) {
        int a = rank[p.first], b = rank[p.second];
        ++g.offset[std::min(a, b) + 1];
    }
    for (int v = 0; v < n; ++v) g.offset[v + 1] += g.offset[v];
    g.adj.assign(g.m, 0);
    std::vector<size_t> pos(g.offset.begin(), g.offset.end() - 1);
    for (const auto& p : ce) {
        int a = rank[p.first], b = rank[p.second];
        g.adj[pos[std::min(a, b)]++] = std::max(a, b);
    }
    for (int v = 0; v < n; ++v)
        std::sort(g.adj.begin() + g.offset[v], g.adj.begin() + g.offset[v + 1]);
}

bool load_graph(const std::string& path, Graph& g) {
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) {
        std::fprintf(stderr, "cannot open %s\n", path.c_str());
        return false;
    }
    EdgeList edges;
    char line[512];
    while (std::fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        long long u, v;
        if (std::sscanf(line, "%lld %lld", &u, &v) == 2) edges.emplace_back(u, v);
    }
    std::fclose(f);
    build_graph(edges, g);
    return true;
}
