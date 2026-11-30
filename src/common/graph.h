// graph.h - shared CSR graph used by every member's code.
// OWNER: Aliza. Do not edit without messaging Aliza.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Undirected simple graph, nodes renamed 0..n-1 by degree rank
// (lowest degree first, ties broken by original id).
// Stores ONLY higher-rank neighbours of each node, sorted ascending
// (the paper's N-hat(v)). So every undirected edge appears exactly once.
struct Graph {
    int n = 0;                       // number of nodes
    size_t m = 0;                    // number of undirected edges
    std::vector<size_t> offset;      // size n+1; N-hat(v) = adj[offset[v] .. offset[v+1])
    std::vector<int> adj;            // size m
    std::vector<int> fullDegree;     // size n; degree d(v) in the undirected graph

    const int* nbrs(int v) const { return adj.data() + offset[v]; }
    size_t hatDeg(int v) const { return offset[v + 1] - offset[v]; }
};

// Reads a SNAP edge list (u v per line, '#' comment lines), treats it as
// undirected, removes self-loops and duplicate edges, ranks by degree, builds CSR.
// Returns false (and prints to stderr) if the file cannot be opened.
bool load_graph(const std::string& path, Graph& g);

// Builds the same CSR from an in-memory edge list (used by tests/generators).
// Node ids may be arbitrary non-negative ints.
void build_graph(const std::vector<std::pair<long long, long long>>& edges, Graph& g);
