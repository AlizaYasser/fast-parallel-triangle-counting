#!/bin/bash
# Load-balancing experiments for MPI AOP. OWNER: Navaira.
# Usage (from the repo root, after `make`):
#   bash scripts/run_experiments.sh                 # default graphs below
#   bash scripts/run_experiments.sh G1.txt G2.txt   # your own list
# Env: SCHEMES="N D DPD" (default), PS="1 2 4 8" (default), RUNS=5.
#
# Writes:
#   results/balance.csv        graph,scheme,p,triangles,median_ms,seq_ms,speedup,efficiency
#   results/balance_ranks.csv  graph,scheme,p,rank,lo,hi,triangles,time_ms   (one run, p = 4 and 8)
#   results/balance_work.csv   graph,scheme,p,part_ms,imbalance,max_share,rank_work
# Every run is checked against sequential NodeIteratorN; the script stops on any mismatch.
cd "$(dirname "$0")/.." || exit 1
SCHEMES=${SCHEMES:-"N D DPD"}
PS=${PS:-"1 2 4 8"}
RUNS=${RUNS:-5}
MPIRUN=${MPIRUN:-"mpirun --oversubscribe --bind-to none"}

[ -x bin/baseline ] && [ -x bin/aop ] && [ -x bin/balance ] || { echo "run make first"; exit 1; }

if [ $# -gt 0 ]; then
    GRAPHS="$*"
else
    mkdir -p data/gen/out
    [ -f data/gen/out/gnp_200k_20.txt ] || python3 data/gen/gen_graph.py gnp 200000 20 1 data/gen/out/gnp_200k_20.txt
    [ -f data/gen/out/pa_200k_20.txt ]  || python3 data/gen/gen_graph.py pa  200000 20 1 data/gen/out/pa_200k_20.txt
    GRAPHS="data/snap/email-Enron.txt data/snap/web-Google.txt data/snap/web-BerkStan.txt data/gen/out/gnp_200k_20.txt data/gen/out/pa_200k_20.txt"
fi

mkdir -p results
OUT=results/balance.csv
RANKS=results/balance_ranks.csv
WORK=results/balance_work.csv
echo "graph,scheme,p,triangles,median_ms,seq_ms,speedup,efficiency" > $OUT
echo "graph,scheme,p,rank,lo,hi,triangles,time_ms" > $RANKS
echo "graph,scheme,p,part_ms,imbalance,max_share,rank_work" > $WORK

median() { sort -g | awk '{a[NR]=$1} END{print (NR%2) ? a[(NR+1)/2] : (a[NR/2]+a[NR/2+1])/2}'; }
field() { awk -v k="$1" '$1==k{print $2}'; }

# run "<cmd>" -> sets TRI and median MS (1 warm-up + RUNS runs)
measure() {
    eval "$1" > /dev/null
    local times=""
    for i in $(seq "$RUNS"); do
        local out; out=$(eval "$1")
        local t; t=$(echo "$out" | field triangles)
        if [ "$t" != "$EXPECT" ]; then echo "MISMATCH: '$1' gave $t, expected $EXPECT"; exit 1; fi
        times="$times $(echo "$out" | field time_ms)"
    done
    MS=$(echo $times | tr ' ' '\n' | median)
}

for G in $GRAPHS; do
    [ -f "$G" ] || { echo "missing $G (run data/gen/download_snap.sh)"; continue; }
    name=$(basename "$G" .txt)
    echo "== $name"
    EXPECT=$(./bin/baseline "$G" | field triangles)
    measure "./bin/baseline $G"
    SEQ=$MS
    echo "   sequential: $EXPECT triangles, $SEQ ms"

    ./bin/balance "$G" $PS | tail -n +2 | sed "s/^/$name,/" >> $WORK

    for s in $SCHEMES; do
        for p in $PS; do
            measure "$MPIRUN -np $p ./bin/aop $G $s"
            awk -v g="$name" -v s="$s" -v p="$p" -v t="$EXPECT" -v ms="$MS" -v seq="$SEQ" \
                'BEGIN{sp=(ms>0)?seq/ms:0; printf "%s,%s,%d,%s,%.3f,%.3f,%.3f,%.3f\n", g,s,p,t,ms,seq,sp,sp/p}' >> $OUT
            echo "   $s p=$p: $MS ms"
            if [ "$p" = 4 ] || [ "$p" = 8 ]; then
                AOP_VERBOSE=1 $MPIRUN -np $p ./bin/aop "$G" "$s" 2>&1 >/dev/null | grep '^rank ' |
                    sed -E 's/rank ([0-9]+) nodes \[([0-9]+),([0-9]+)\) local=([0-9]+) time_ms=([0-9.]+)/\1,\2,\3,\4,\5/' |
                    sort -t, -k1,1n | sed "s/^/$name,$s,$p,/" >> $RANKS
            fi
        done
    done
done
echo "done: $OUT, $RANKS, $WORK"
