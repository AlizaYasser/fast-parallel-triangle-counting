// intersect_avx2.h - AVX2 intersection of two strictly ascending int lists.
// OWNER: Madiha (Member 3). Same signature as intersect() in ../common/intersect.h.
//
// How it works (blocks of 8 ints, "all pairs by rotation"):
//   1. load 8 ints of a and 8 ints of b into two 256-bit registers;
//   2. compare a against b, then against b rotated by one lane, ... 8 rotations in total.
//      OR-ing the 8 compare results marks every lane of a that also occurs in b's block;
//   3. movemask + popcount gives the number of common values in this pair of blocks;
//   4. advance the block whose last value is smaller (both if equal), so every pair of
//      blocks is compared at most once and (lists have no duplicates) every common
//      value is counted exactly once;
//   5. the last (fewer than 8) values are finished with the scalar merge.
// If one list is more than ANOP_SKEW_RATIO times longer than the other, block compares
// waste work, so the short list is searched in the long one instead (galloping search).
// The kernel uses a per-function target("avx2,popcnt") attribute, so no -mavx2 flag is
// needed, and intersect_avx2() checks the CPU at run time and falls back to the scalar
// function on a CPU without AVX2.
#pragma once
#include <algorithm>
#include <cstddef>

#include "../common/intersect.h"

#if defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#define ANOP_HAVE_X86 1
#endif

#ifndef ANOP_SKEW_RATIO
#define ANOP_SKEW_RATIO 32  // tuned in experiment E7
#endif

// True if this CPU can run the AVX2 kernel.
inline bool cpu_has_avx2() {
#ifdef ANOP_HAVE_X86
    __builtin_cpu_init();
    static const bool ok = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("popcnt");
    return ok;
#else
    return false;
#endif
}

// Short list s searched in long list l (both strictly ascending).
inline size_t intersect_gallop(const int* s, size_t ns, const int* l, size_t nl) {
    size_t c = 0;
    const int* p = l;
    const int* end = l + nl;
    for (size_t i = 0; i < ns && p < end; ++i) {
        p = std::lower_bound(p, end, s[i]);
        if (p < end && *p == s[i]) { ++c; ++p; }
    }
    return c;
}

#ifdef ANOP_HAVE_X86
// The block kernel alone (no skew switch). Only call it if cpu_has_avx2().
__attribute__((target("avx2,popcnt")))
inline size_t intersect_avx2_kernel(const int* a, size_t na, const int* b, size_t nb) {
    const __m256i rot1 = _mm256_setr_epi32(1, 2, 3, 4, 5, 6, 7, 0);  // lane l takes lane l+1
    size_t i = 0, j = 0, c = 0;
    const size_t na8 = na & ~(size_t)7, nb8 = nb & ~(size_t)7;
    while (i < na8 && j < nb8) {
        __m256i va = _mm256_loadu_si256((const __m256i*)(a + i));
        __m256i vb = _mm256_loadu_si256((const __m256i*)(b + j));
        __m256i m = _mm256_cmpeq_epi32(va, vb);
        for (int r = 1; r < 8; ++r) {                    // the other 7 rotations of b
            vb = _mm256_permutevar8x32_epi32(vb, rot1);
            m = _mm256_or_si256(m, _mm256_cmpeq_epi32(va, vb));
        }
        c += (size_t)__builtin_popcount((unsigned)_mm256_movemask_ps(_mm256_castsi256_ps(m)));
        int amax = a[i + 7], bmax = b[j + 7];
        if (amax <= bmax) i += 8;
        if (bmax <= amax) j += 8;
    }
    while (i < na && j < nb) {                           // scalar tail
        int x = a[i], y = b[j];
        if (x == y) { ++c; ++i; ++j; }
        else if (x < y) ++i;
        else ++j;
    }
    return c;
}
#endif

// Drop-in replacement for intersect(): AVX2 kernel + skew switch + CPU check.
inline size_t intersect_avx2(const int* a, size_t na, const int* b, size_t nb) {
    if (na == 0 || nb == 0) return 0;
    if (na * ANOP_SKEW_RATIO < nb) return intersect_gallop(a, na, b, nb);
    if (nb * ANOP_SKEW_RATIO < na) return intersect_gallop(b, nb, a, na);
#ifdef ANOP_HAVE_X86
    if (cpu_has_avx2()) return intersect_avx2_kernel(a, na, b, nb);
#endif
    return intersect(a, na, b, nb);
}
