#!/bin/bash
# Checks every load-balancing scheme: valid ranges, and AOP count = baseline count.
# Usage: bash scripts/test_partition.sh   (from the repo root, after `make`)   OWNER: Navaira.
cd "$(dirname "$0")/.." || exit 1
MPIRUN=${MPIRUN:-"mpirun --oversubscribe --bind-to none"}
mkdir -p data/gen/out
[ -f data/gen/out/pa_test.txt ] || python3 data/gen/gen_graph.py pa 5000 10 7 data/gen/out/pa_test.txt
fail=0
for G in data/tiny/*.txt data/gen/out/pa_test.txt; do
    want=$(./bin/baseline "$G" | awk '/^triangles/{print $2}')
    ./bin/balance "$G" 1 2 4 8 > /dev/null || { echo "FAIL invalid ranges on $G"; fail=1; }
    for s in N D DH DDH DH2 DPD; do
        for p in 1 2 4 8; do
            got=$($MPIRUN -np $p ./bin/aop "$G" $s | awk '/^triangles/{print $2}')
            [ "$got" = "$want" ] || { echo "FAIL $G [$s p=$p]: got $got, expected $want"; fail=1; }
        done
    done
done
[ $fail -eq 0 ] && echo "ALL PARTITION TESTS PASSED"
exit $fail
