#!/bin/bash
# Checks every tiny graph against its known answer, for all counters.
# Usage: bash scripts/test_tiny.sh   (run from repo root, after `make`)
cd "$(dirname "$0")/.." || exit 1
fail=0
check() {  # file expected
    for spec in "nodeiter 1" "nodeiterpp 1" "brute 1" "omp 4 static" "omp 4 dynamic" "omp 4 guided"; do
        got=$(./bin/baseline "data/tiny/$1" $spec | awk '/^triangles/{print $2}')
        if [ "$got" != "$2" ]; then echo "FAIL $1 [$spec]: got $got, expected $2"; fail=1; fi
    done
    if command -v mpirun >/dev/null 2>&1 && [ -x bin/aop ]; then
        for p in 1 2 4 8; do
            got=$(mpirun --oversubscribe -np $p ./bin/aop "data/tiny/$1" | awk '/^triangles/{print $2}')
            if [ "$got" != "$2" ]; then echo "FAIL $1 [aop p=$p]: got $got, expected $2"; fail=1; fi
        done
    fi
}
check triangle.txt 1
check k4.txt 4
check star.txt 0
check bowtie.txt 2
check dirty.txt 1
[ $fail -eq 0 ] && echo "ALL TINY TESTS PASSED"
exit $fail
