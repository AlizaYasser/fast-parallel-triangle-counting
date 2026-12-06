#!/bin/bash
# Checks ANOP (direct and surrogate, scalar and AVX2, 1 and 2 threads, p = 1,2,4,8)
# against the known answers on the tiny graphs. Extra graph files given as arguments are
# checked against ./bin/baseline instead. OWNER: Madiha.
# Usage: bash scripts/test_anop.sh [bigger_graph.txt ...]   (run from repo root, after `make`)
cd "$(dirname "$0")/.." || exit 1
MPIRUN=${MPIRUN:-"mpirun --oversubscribe --bind-to none"}
if [ ! -x bin/anop ]; then echo "bin/anop not built (needs mpicxx): run 'make' first"; exit 1; fi
fail=0; runs=0
run() {  # graph expected
    for p in 1 2 4 8; do for mode in direct surrogate; do for th in 1 2; do for k in scalar avx2; do
        got=$($MPIRUN -np $p ./bin/anop "$1" $mode $th $k 2>/dev/null | awk '/^triangles/{print $2}')
        runs=$((runs+1))
        if [ "$got" != "$2" ]; then echo "FAIL $1 [anop p=$p $mode threads=$th $k]: got '$got', expected $2"; fail=1; fi
    done; done; done; done
}
check() { run "data/tiny/$1" "$2"; }
check triangle.txt 1
check k4.txt 4
check star.txt 0
check bowtie.txt 2
check dirty.txt 1
for g in "$@"; do
    want=$(./bin/baseline "$g" | awk '/^triangles/{print $2}')
    run "$g" "$want"
done
[ $fail -eq 0 ] && echo "ALL ANOP TESTS PASSED ($runs runs)"
exit $fail
