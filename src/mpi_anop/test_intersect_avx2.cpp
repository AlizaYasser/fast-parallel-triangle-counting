// test_intersect_avx2: unit test (and micro-benchmark) of the AVX2 intersect. OWNER: Madiha.
// Usage: ./bin/test_avx2            -> compares AVX2 and scalar on many random list pairs
//        ./bin/test_avx2 --bench    -> also prints time per intersection (csv), lengths 8..4096
// No MPI needed.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

#include "intersect_avx2.h"

static std::mt19937_64 rng(12345);

// Strictly ascending list of length n from values in [0, universe).
static std::vector<int> make_list(size_t n, size_t universe) {
    std::vector<int> v;
    if (n > universe) n = universe;
    // pick n distinct values by partial shuffle of a candidate range
    std::vector<int> pool(universe);
    for (size_t i = 0; i < universe; ++i) pool[i] = (int)i;
    for (size_t i = 0; i < n; ++i) {
        size_t j = i + rng() % (universe - i);
        std::swap(pool[i], pool[j]);
    }
    v.assign(pool.begin(), pool.begin() + n);
    std::sort(v.begin(), v.end());
    return v;
}

int main(int argc, char** argv) {
    bool bench = argc > 1 && std::strcmp(argv[1], "--bench") == 0;
    std::printf("cpu_has_avx2 = %d\n", cpu_has_avx2() ? 1 : 0);

    const size_t lens[] = {0, 1, 2, 3, 7, 8, 9, 15, 16, 17, 23, 24, 25, 31, 32, 33, 63, 64, 65, 100, 255, 256, 257, 1000, 4096, 5000};
    const size_t universes[] = {64, 300, 5000, 100000};
    long checked = 0, failed = 0;
    for (size_t la : lens)
        for (size_t lb : lens)
            for (size_t u : universes) {
                if (la > u || lb > u) continue;
                for (int rep = 0; rep < 3; ++rep) {
                    std::vector<int> a = make_list(la, u), b = make_list(lb, u);
                    size_t want = intersect(a.data(), a.size(), b.data(), b.size());
                    size_t got = intersect_avx2(a.data(), a.size(), b.data(), b.size());
                    size_t got2 = intersect_avx2(b.data(), b.size(), a.data(), a.size());
                    size_t gal = a.size() <= b.size() ? intersect_gallop(a.data(), a.size(), b.data(), b.size())
                                                      : intersect_gallop(b.data(), b.size(), a.data(), a.size());
                    size_t ker = want;
#ifdef ANOP_HAVE_X86
                    if (cpu_has_avx2()) ker = intersect_avx2_kernel(a.data(), a.size(), b.data(), b.size());
#endif
                    ++checked;
                    if (got != want || got2 != want || gal != want || ker != want) {
                        if (failed < 10)
                            std::printf("FAIL la=%zu lb=%zu universe=%zu want=%zu avx2=%zu swapped=%zu gallop=%zu kernel=%zu\n",
                                        la, lb, u, want, got, got2, gal, ker);
                        ++failed;
                    }
                }
            }
    // identical lists and disjoint lists
    for (size_t n : {0, 1, 8, 9, 64, 1000}) {
        std::vector<int> a = make_list(n, 100000);
        std::vector<int> d(a.size());
        for (size_t i = 0; i < a.size(); ++i) d[i] = a[i] + 100000;  // disjoint copy
        ++checked;
        if (intersect_avx2(a.data(), a.size(), a.data(), a.size()) != a.size()) { ++failed; std::printf("FAIL identical n=%zu\n", n); }
        ++checked;
        if (intersect_avx2(a.data(), a.size(), d.data(), d.size()) != 0) { ++failed; std::printf("FAIL disjoint n=%zu\n", n); }
    }
    std::printf("checked %ld pairs, failed %ld\n", checked, failed);
    if (failed) { std::printf("AVX2 TEST FAILED\n"); return 1; }
    std::printf("AVX2 TEST PASSED\n");

    if (bench) {
        std::printf("len,scalar_ns,avx2_ns\n");
        for (size_t len = 8; len <= 4096; len *= 2) {
            std::vector<int> a = make_list(len, len * 2), b = make_list(len, len * 2);
            int reps = (int)(4000000 / len) + 1;
            volatile size_t sink = 0;
            auto t0 = std::chrono::steady_clock::now();
            for (int r = 0; r < reps; ++r) sink = sink + intersect(a.data(), len, b.data(), len);
            auto t1 = std::chrono::steady_clock::now();
            for (int r = 0; r < reps; ++r) sink = sink + intersect_avx2(a.data(), len, b.data(), len);
            auto t2 = std::chrono::steady_clock::now();
            double s = std::chrono::duration<double, std::nano>(t1 - t0).count() / reps;
            double v = std::chrono::duration<double, std::nano>(t2 - t1).count() / reps;
            std::printf("%zu,%.1f,%.1f\n", len, s, v);
        }
    }
    return 0;
}
