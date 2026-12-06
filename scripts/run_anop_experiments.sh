#!/bin/bash
# E6 (direct vs surrogate) and E7 (scalar vs AVX2, ranks x threads) for ANOP. OWNER: Madiha.
# Usage:  bash scripts/run_anop_experiments.sh [graph.txt ...]
#   With no arguments it makes two graphs (skewed preferential-attachment + balanced Gnp) in data/gen/.
#   Extra graph files (for example SNAP web-BerkStan) are added to the list.
# Method: for every setting 1 warm-up run (not recorded) + REPS timed runs (default 5); the
# summary uses the median. Every run is appended to results/anop_runs.csv (one file per person).
# Environment: MPIRUN (default "mpirun --oversubscribe --bind-to none"), REPS, RUN_TIMEOUT seconds (default 300).
# Keep the laptop plugged in and close other programs while it runs.
cd "$(dirname "$0")/.." || exit 1
MPIRUN=${MPIRUN:-"mpirun --oversubscribe --bind-to none"}
REPS=${REPS:-5}
RUN_TIMEOUT=${RUN_TIMEOUT:-300}
OUT=results/anop_runs.csv
mkdir -p results data/gen
[ -x bin/anop ] && [ -x bin/baseline ] && [ -x bin/test_avx2 ] || { echo "run 'make' first"; exit 1; }

GRAPHS=("$@")
if [ ${#GRAPHS[@]} -eq 0 ]; then
    [ -f data/gen/pa_50k.txt ]  || python3 scripts/gen_test_graph.py pa 50000 8 1 > data/gen/pa_50k.txt
    [ -f data/gen/gnp_4k.txt ]  || python3 scripts/gen_test_graph.py gnp 4000 0.005 2 > data/gen/gnp_4k.txt
    GRAPHS=(data/gen/pa_50k.txt data/gen/gnp_4k.txt)
fi

echo "graph,program,variant,ranks,threads,run,triangles,kernel_ms,messages,bytes" > "$OUT"
declare -A WANT   # graph -> baseline triangle count (for the correctness check)

# record graph program variant ranks threads cmd...   (1 warm-up + REPS runs)
record() {
    local g=$1 prog=$2 var=$3 p=$4 th=$5; shift 5
    local name; name=$(basename "$g" .txt)
    for r in $(seq 0 "$REPS"); do
        local err; err=$(mktemp)
        local out; out=$(ANOP_VERBOSE=1 timeout "$RUN_TIMEOUT" "$@" 2>"$err")
        local tri ms msgs bytes
        tri=$(echo "$out" | awk '/^triangles/{print $2}')
        ms=$(echo "$out" | awk '/^time_ms/{print $2}')
        msgs=$(grep -o 'messages=[0-9]*' "$err" | head -1 | cut -d= -f2)
        bytes=$(grep -o 'bytes=[0-9]*' "$err" | head -1 | cut -d= -f2)
        rm -f "$err"
        if [ -z "$tri" ]; then echo "  !! no result (timeout or crash): $name $prog $var p=$p t=$th" >&2; return; fi
        if [ -n "${WANT[$g]}" ] && [ "$tri" != "${WANT[$g]}" ]; then
            echo "  !! WRONG COUNT $name $prog $var p=$p t=$th: got $tri, baseline ${WANT[$g]}" >&2
        fi
        [ "$r" -gt 0 ] && echo "$name,$prog,$var,$p,$th,$r,$tri,$ms,$msgs,$bytes" >> "$OUT"
    done
}

for g in "${GRAPHS[@]}"; do
    echo "== $g"
    WANT[$g]=$(./bin/baseline "$g" | awk '/^triangles/{print $2}')
    echo "baseline count ${WANT[$g]}"
    record "$g" baseline nodeiter 1 1 ./bin/baseline "$g"
    # E6: direct vs surrogate, plain scalar kernel, one thread per rank
    for p in 1 2 4 8; do for mode in direct surrogate; do
        echo "E6 $mode p=$p"
        record "$g" anop "$mode-scalar" $p 1 $MPIRUN -np $p ./bin/anop "$g" $mode 1 scalar
    done; done
    # E7: scalar vs AVX2 inside ANOP surrogate
    for p in 1 4 8; do
        echo "E7 surrogate-avx2 p=$p"
        record "$g" anop "surrogate-avx2" $p 1 $MPIRUN -np $p ./bin/anop "$g" surrogate 1 avx2
    done
    # E7 hybrid grid: ranks x threads with the same number of workers (8)
    for pt in "8 1" "4 2" "2 4" "1 8"; do
        set -- $pt
        echo "E7 hybrid p=$1 t=$2"
        record "$g" anop "hybrid-avx2" $1 $2 $MPIRUN -np $1 ./bin/anop "$g" surrogate $2 avx2
    done
done

echo "E7 kernel micro-benchmark"
./bin/test_avx2 --bench | grep -E '^[0-9]+,' > results/anop_kernel_bench.csv
sed -i '1i len,scalar_ns,avx2_ns' results/anop_kernel_bench.csv
python3 scripts/summarize_anop.py
