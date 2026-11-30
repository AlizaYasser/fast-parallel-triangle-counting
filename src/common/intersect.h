// intersect.h - scalar intersection of two sorted int lists.
// OWNER: Aliza. Madiha adds an AVX2 version with the SAME signature
// in src/mpi_anop/intersect_avx2.h.
#pragma once
#include <cstddef>

// Returns how many values the two strictly ascending lists share.
inline size_t intersect(const int* a, size_t na, const int* b, size_t nb) {
    size_t i = 0, j = 0, c = 0;
    while (i < na && j < nb) {
        int x = a[i], y = b[j];
        if (x == y) { ++c; ++i; ++j; }
        else if (x < y) ++i;
        else ++j;
    }
    return c;
}
