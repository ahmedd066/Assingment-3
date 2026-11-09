#!/usr/bin/env bash
set -e

make clean && make

N=100000000
RAW_CSV="results_cs5_raw.csv"

echo "type,dist,p,N,run,total,local_sort,sample,comm,final_sort,max_mean,verified" > "$RAW_CSV"

echo "Running Serial Baseline (N=$N)..."
for r in 1 2 3; do
    out=$(./serial "$N")
    t=$(echo "$out" | grep "CS5_SERIAL" | cut -d',' -f3 | cut -d'=' -f2)
    echo "serial,0,1,$N,$r,$t,0,0,0,0,1.0,PASSED" >> "$RAW_CSV"
done

for dist in 0 1; do
    dist_label="Uniform"
    if [ "$dist" -eq 1 ]; then dist_label="Skewed"; fi
    
    for p in 1 2 4 8; do
        echo "Benchmarking MPI Sample Sort ($dist_label distribution, p=$p)..."
        for r in 1 2 3; do
            out=$(mpirun --oversubscribe -np $p ./cs5_samplesort "$N" "$dist")
            line=$(echo "$out" | grep "CS5_RESULT")
            
            tot=$(echo "$line" | cut -d',' -f5 | cut -d'=' -f2)
            lsort=$(echo "$line" | cut -d',' -f6 | cut -d'=' -f2)
            samp=$(echo "$line" | cut -d',' -f7 | cut -d'=' -f2)
            comm=$(echo "$line" | cut -d',' -f8 | cut -d'=' -f2)
            fsort=$(echo "$line" | cut -d',' -f9 | cut -d'=' -f2)
            mm=$(echo "$line" | cut -d',' -f10 | cut -d'=' -f2)
            ver=$(echo "$line" | cut -d',' -f11 | cut -d'=' -f2)
            
            echo "parallel,$dist,$p,$N,$r,$tot,$lsort,$samp,$comm,$fsort,$mm,$ver" >> "$RAW_CSV"
        done
    done
done

echo "Done running CS5 benchmarks."
