#!/bin/bash
# Timing runs for Aliza's part. 1 warm-up + median of 5. Appends to results/baseline.csv.
# Usage (from repo root, after `make`):  bash src/baseline/run_baseline.sh data/snap/email-Enron.txt [more graphs...]
# Skips MPI rows if bin/aop or mpirun is missing. Stops if any count disagrees with NodeIteratorN.
cd "$(dirname "$0")/../.." || exit 1
OUT=results/baseline.csv
mkdir -p results
[ -f $OUT ] || echo "graph,algo,procs,threads,schedule,triangles,median_ms,speedup,efficiency" > $OUT

median5() {  # args: command... ; warm-up once, run 5, print "count median_ms"
    "$@" >/dev/null 2>&1
    local cnt="" ts=()
    for i in 1 2 3 4 5; do
        out=$("$@" 2>/dev/null)
        cnt=$(echo "$out" | awk '/^triangles/{print $2}')
        ts+=($(echo "$out" | awk '/^time_ms/{print $2}'))
    done
    med=$(printf '%s\n' "${ts[@]}" | sort -g | sed -n 3p)
    echo "$cnt $med"
}

HAVE_MPI=0; command -v mpirun >/dev/null && [ -x bin/aop ] && HAVE_MPI=1

for G in "$@"; do
    name=$(basename "$G" .txt)
    read REF T1 <<< "$(median5 ./bin/baseline "$G" nodeiter)"
    echo "$name,nodeiter,1,1,-,$REF,$T1,1.000,1.000" >> $OUT
    echo "$name nodeiter: $REF triangles, $T1 ms"
    row() {  # algo procs threads sched cnt ms
        sp=$(awk -v a="$T1" -v b="$6" 'BEGIN{printf "%.3f", (b>0)? a/b : 0}')
        P=$(( $2 * $3 )); ef=$(awk -v s="$sp" -v p="$P" 'BEGIN{printf "%.3f", s/p}')
        echo "$name,$1,$2,$3,$4,$5,$6,$sp,$ef" >> $OUT
        echo "  $1 p=$2 t=$3 $4: $5 triangles, $6 ms, speedup $sp"
        [ "$5" != "$REF" ] && { echo "COUNT MISMATCH on $name ($1): $5 vs $REF"; exit 2; }
    }
    read c m <<< "$(median5 ./bin/baseline "$G" nodeiterpp)"; row nodeiterpp 1 1 - $c $m
    for t in 1 2 4 8; do for s in static dynamic guided; do
        read c m <<< "$(median5 ./bin/baseline "$G" omp $t $s)"; row omp 1 $t $s $c $m
    done; done
    if [ $HAVE_MPI = 1 ]; then
        # --bind-to none: OpenMPI otherwise pins each rank to one core when p <= 2,
        # which would trap OpenMP threads on a single core.
        MPI="mpirun --oversubscribe --bind-to none"
        for sch in N D DPD; do
            for p in 1 2 4 8; do
                read c m <<< "$(median5 $MPI -np $p ./bin/aop "$G" $sch 1)"; row aop_$sch $p 1 - $c $m
            done
            for cfg in "2 2" "2 4" "4 2"; do set -- $cfg
                read c m <<< "$(median5 $MPI -np $1 ./bin/aop "$G" $sch $2 dynamic)"; row aop_omp_$sch $1 $2 dynamic $c $m
            done
        done
    fi
done
echo "done -> $OUT"
