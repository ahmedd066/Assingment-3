#!/usr/bin/env bash
set -e

make clean && make

DATA="../data/web-Google.txt"
CSV="results_cs4.csv"

echo "version,threads,run,time" > "$CSV"

run_bench() {
    local ver=$1
    local th=$2
    for r in 1 2 3; do
        if [ "$ver" == "serial" ]; then
            out=$(./serial "$DATA")
        elif [ "$ver" == "pull" ]; then
            out=$(OMP_NUM_THREADS=$th ./pull "$DATA")
        elif [ "$ver" == "push" ]; then
            out=$(OMP_NUM_THREADS=$th ./push "$DATA")
        fi
        t=$(echo "$out" | grep -i "time" | head -n 1 | sed -E 's/.*time[:=][ ]*([0-9.]+) s.*/\1/')
        if [ -z "$t" ]; then
            echo "Error running $ver thread $th run $r"
            echo "$out"
            exit 1
        fi
        echo "$ver,$th,$r,$t" >> "$CSV"
    done
}

echo "Benchmarking Serial..."
run_bench "serial" 1

for th in 1 2 4 8; do
    echo "Benchmarking Pull (p=$th)..."
    run_bench "pull" "$th"
    echo "Benchmarking Push (p=$th)..."
    run_bench "push" "$th"
done

echo "Done running benchmarks."
