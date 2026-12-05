// partition.h - load-balancing schemes for MPI AOP (paper Section 5.2, Table 3).
// OWNER: Navaira.
//
// The nodes are already ranked by degree (0..n-1). A scheme gives every node a
// cost f(v); the order is then cut into p contiguous ranges of about equal total
// cost. partition() returns p+1 boundaries: rank i counts nodes [b[i], b[i+1]).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../common/graph.h"

// Cost functions from Table 3 of the paper (d = full degree, dh = |N^(v)|):
//   N   : 1                         equal number of nodes
//   D   : d(v)                      equal number of edges
//   DH  : dh(v)                     equal number of intersections
//   DDH : d(v) * dh(v)
//   DH2 : dh(v)^2
//   DPD : sum over u in N^(v) of (dh(v) + dh(u))   exact merge work of NodeIteratorN at v
enum class Scheme { N, D, DH, DDH, DH2, DPD };

// "N", "D", "DH", "DDH", "DH2", "DPD" -> Scheme. Returns false if unknown.
bool parse_scheme(const std::string& name, Scheme& s);
const char* scheme_name(Scheme s);

// Cost f(v) of one node under scheme s.
uint64_t node_cost(const Graph& g, int v, Scheme s);

// Exact work of NodeIteratorN at node v (same as the DPD cost). Used to measure
// how balanced a partition really is, independent of timing noise.
uint64_t node_work(const Graph& g, int v);

// Cuts the degree order into p contiguous ranges of about equal total cost.
// Returns p+1 boundaries with b[0] = 0, b[p] = n and b[i] <= b[i+1].
std::vector<int> partition(const Graph& g, int p, Scheme s);
