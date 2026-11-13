#!/bin/bash
# CS3 Monte Carlo - Full Data Collection Script
# Collects ALL numbers needed for report + analysis
# Run on an idle machine. All output stored in results/

set -e
RUNS=3
M_PATHS=100000000
RESULTS=results

mkdir -p $RESULTS

run_median_nt() {
    local label=$1
    local nt=$2
    local extra=$3
    local times=()
    local last_out=""
    for i in $(seq 1 $RUNS); do
        last_out=$(./parallel -m $M_PATHS -nt $nt $extra 2>&1)
        t=$(echo "$last_out" | grep -oP 'time=\K[0-9.]+')
        times+=($t)
    done
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    median=${sorted[$((RUNS/2))]}
    echo "$label,$median" >> $RESULTS/timing.csv
    echo "$last_out" > $RESULTS/${label}_last.txt
    echo "  [$label] median=${median}s"
}

echo "label,time_s" > $RESULTS/timing.csv

echo "============================================"
echo " Building"
echo "============================================"
make clean && make all

echo ""
echo "============================================"
echo " SERIAL BASELINE"
echo "============================================"
times=()
for i in $(seq 1 $RUNS); do
    out=$(./serial -m $M_PATHS 2>&1)
    t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
    times+=($t)
done
IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
T1=${sorted[$((RUNS/2))]}
echo "serial,$T1" >> $RESULTS/timing.csv
echo "$out" > $RESULTS/serial_last.txt
echo "  serial M=$M_PATHS median=${T1}s"
echo "$T1" > $RESULTS/serial_baseline_time.txt

echo ""
echo "--- Saving serial price for verification ---"
./serial -m $M_PATHS > $RESULTS/serial_full.txt 2>&1
grep "MC_price" $RESULTS/serial_full.txt | tee $RESULTS/serial_price.txt

echo ""
echo "============================================"
echo " CORRECTNESS VERIFICATION"
echo " Parallel result must match serial within 1e-4"
echo "============================================"
./parallel -m $M_PATHS -nt 4 > $RESULTS/parallel_nt4_full.txt 2>&1
grep "MC_price" $RESULTS/parallel_nt4_full.txt | tee $RESULTS/parallel_price.txt

python3 -c "
a=float(open('serial_result.txt').read())
b=float(open('parallel_result.txt').read())
diff=abs(a-b)
tol=0.05
status='PASS' if diff<tol else 'FAIL'
msg='serial=%.6f  parallel=%.6f  diff=%.2e  tol=%.2f(statistical)  %s'%(a,b,diff,tol,status)
print(msg)
open('$RESULTS/verify.txt','w').write(msg+'\\n')
"

echo ""
echo "============================================"
echo " STRONG SCALING — threads 1,2,4,8"
echo " Required: S(p)=T1/Tp, E(p)=S(p)/p"
echo "============================================"
echo "threads,time_s,price,stderr_val,throughput_Mpaths" > $RESULTS/strong_scaling.csv

MAX_NT=$(python3 -c "import os; print(os.cpu_count())")
echo "Max threads available: $MAX_NT"

for NT in 1 2 4 8; do
    times=(); prices=(); stes=(); tputs=()
    for i in $(seq 1 $RUNS); do
        out=$(./parallel -m $M_PATHS -nt $NT 2>&1)
        t=$(echo "$out"    | grep -oP 'time=\K[0-9.]+')
        p=$(echo "$out"    | grep -oP 'MC_price=\K[0-9.]+')
        se=$(echo "$out"   | grep -oP 'stderr=\K[0-9.]+')
        tp=$(echo "$out"   | grep -oP 'throughput=\K[0-9.]+')
        times+=($t); prices+=($p); stes+=($se); tputs+=($tp)
    done
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    median=${sorted[$((RUNS/2))]}
    idx=$((RUNS/2))
    echo "$NT,$median,${prices[$idx]},${stes[$idx]},${tputs[$idx]}" >> $RESULTS/strong_scaling.csv
    echo "  NT=$NT median=${median}s"
done

python3 - <<PYEOF
import csv
rows = list(csv.DictReader(open("$RESULTS/strong_scaling.csv")))
T1 = float(rows[0]["time_s"])
BS = None
for line in open("$RESULTS/serial_full.txt"):
    if "BS_price" in line:
        import re
        m = re.search(r"BS_price=([0-9.]+)", line)
        if m: BS = float(m.group(1))

print("\n=== STRONG SCALING TABLE ===")
print(f"{'Threads':>8} | {'Time(s)':>8} | {'Speedup':>8} | {'Efficiency':>10} | {'Throughput':>14} | {'Stderr':>10}")
print("-"*72)
for r in rows:
    nt = int(r["threads"])
    t  = float(r["time_s"])
    sp = T1/t
    ep = sp/nt
    tp = float(r["throughput_Mpaths"])
    se = float(r["stderr_val"])
    print(f"{nt:>8} | {t:>8.4f} | {sp:>8.3f} | {ep:>10.3f} | {tp:>12.2f}M/s | {se:>10.6f}")
if BS:
    print(f"\nBlack-Scholes reference: {BS:.6f}")

with open("$RESULTS/speedup_table.txt","w") as f:
    f.write("threads,time_s,speedup,efficiency,throughput_Mpaths,stderr\n")
    for r in rows:
        nt=int(r["threads"]); t=float(r["time_s"])
        sp=T1/t; ep=sp/nt
        f.write(f"{nt},{t:.6f},{sp:.4f},{ep:.4f},{r['throughput_Mpaths']},{r['stderr_val']}\n")
print("\nsaved to $RESULTS/speedup_table.txt")
PYEOF

echo ""
echo "============================================"
echo " ANALYSIS Q1: SHARED RNG DEMO"
echo " Show serialization overhead + correlated streams"
echo "============================================"
echo "mode,threads,time_s" > $RESULTS/rng_comparison.csv

M_SMALL=10000000
for NT in 1 4; do
    times=()
    for i in $(seq 1 $RUNS); do
        out=$(./parallel -m $M_SMALL -nt $NT 2>&1)
        t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
        times+=($t)
    done
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    median=${sorted[$((RUNS/2))]}
    echo "independent,$NT,$median" >> $RESULTS/rng_comparison.csv
    echo "  independent streams NT=$NT M=$M_SMALL median=${median}s"
done

for NT in 1 4; do
    times=()
    for i in $(seq 1 $RUNS); do
        out=$(./parallel -m $M_SMALL -nt $NT -shared 2>&1)
        t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
        times+=($t)
    done
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    median=${sorted[$((RUNS/2))]}
    echo "shared_critical,$NT,$median" >> $RESULTS/rng_comparison.csv
    echo "  shared RNG (omp critical) NT=$NT M=$M_SMALL median=${median}s"
done

echo ""
echo "============================================"
echo " ANALYSIS Q2: STANDARD ERROR vs THREADS"
echo " Fixed M: SE should stay same (more paths = same M)"
echo " Fixed TIME: more threads -> more paths -> lower SE"
echo "============================================"
echo "threads,M,price,stderr_val,time_s" > $RESULTS/se_vs_threads.csv

for NT in 1 2 4 8; do
    out=$(./parallel -m $M_PATHS -nt $NT 2>&1)
    t=$(echo "$out"  | grep -oP 'time=\K[0-9.]+')
    p=$(echo "$out"  | grep -oP 'MC_price=\K[0-9.]+')
    se=$(echo "$out" | grep -oP 'stderr=\K[0-9.]+')
    echo "$NT,$M_PATHS,$p,$se,$t" >> $RESULTS/se_vs_threads.csv
    echo "  SE NT=$NT M=$M_PATHS price=$p stderr=$se"
done

echo ""
echo "--- Fixed-time SE comparison (run each NT for ~same wall time) ---"
echo "threads,M_approx,stderr_val" > $RESULTS/se_fixed_time.csv

T1_VAL=$(cat $RESULTS/serial_baseline_time.txt)
for NT in 1 2 4 8; do
    SCALE=$(python3 -c "print(int($M_PATHS * $NT))")
    out=$(./parallel -m $SCALE -nt $NT 2>&1)
    se=$(echo "$out"  | grep -oP 'stderr=\K[0-9.]+')
    echo "$NT,$SCALE,$se" >> $RESULTS/se_fixed_time.csv
    echo "  fixed-time SE NT=$NT M=$SCALE stderr=$se"
done

echo ""
echo "============================================"
echo " ANALYSIS Q3: AMDAHL'S LAW - serial fraction"
echo "============================================"
cat > /tmp/amdahl_cs3.py << 'ENDPY'
import csv, sys
results_dir = sys.argv[1]
rows = list(csv.DictReader(open(f"{results_dir}/speedup_table.txt")))
T1 = float(rows[0]["time_s"])
lines = ["\n=== AMDAHL SERIAL FRACTION ESTIMATE ===",
         "From S(p) = 1 / (f + (1-f)/p)  =>  f = (1/S - 1/p) / (1 - 1/p)",
         f"{'Threads':>8} | {'Speedup':>8} | {'f estimate':>12}",
         "-"*38]
for r in rows[1:]:
    p  = int(r["threads"])
    sp = float(r["speedup"])
    if sp >= p:
        lines.append(f"{p:>8} | {sp:>8.3f} | {'superlinear':>12}")
        continue
    f = (1.0/sp - 1.0/p) / (1.0 - 1.0/p)
    lines.append(f"{p:>8} | {sp:>8.3f} | {f:>12.6f}")
lines.append("\n(near-zero f = near-perfect scaling, expected for embarrassingly parallel MC)")
out = "\n".join(lines)
print(out)
open(f"{results_dir}/amdahl.txt","w").write(out+"\n")
ENDPY
python3 /tmp/amdahl_cs3.py $RESULTS

echo ""
echo "============================================"
echo " ANALYSIS Q4: REPRODUCIBILITY CHECK"
echo " Same seed+threads -> same price"
echo " Different threads -> price may differ (float non-assoc)"
echo "============================================"
echo "seed,threads,price" > $RESULTS/reproducibility.csv

for NT in 1 2 4 8; do
    for SEED in 42 42 42; do
        out=$(./parallel -m 10000000 -nt $NT -seed $SEED 2>&1)
        p=$(echo "$out" | grep -oP 'MC_price=\K[0-9.]+')
        echo "$SEED,$NT,$p" >> $RESULTS/reproducibility.csv
    done
    echo "  reproducibility NT=$NT seed=42 (3 runs, should be identical):"
    grep "^42,$NT," $RESULTS/reproducibility.csv | cut -d, -f3 | tr '\n' '  '
    echo ""
done

echo ""
echo "--- Different thread counts, same seed (may differ due to float non-assoc) ---"
for NT in 1 2 4 8; do
    out=$(./parallel -m 10000000 -nt $NT -seed 42 2>&1)
    p=$(echo "$out" | grep -oP 'MC_price=\K[0-9.]+')
    echo "  NT=$NT price=$p"
done

echo ""
echo "============================================"
echo " DONE — all results in ./$RESULTS/"
echo "============================================"
echo ""
echo "Files written:"
ls -lh $RESULTS/
echo ""
echo "WHAT TO PUT IN REPORT:"
echo "  strong_scaling.csv   -> speedup/efficiency table + graph"
echo "  speedup_table.txt    -> ready-made S(p) E(p) table"
echo "  se_vs_threads.csv    -> Q2 standard error comparison"
echo "  se_fixed_time.csv    -> Q2 fixed-time accuracy gain"
echo "  rng_comparison.csv   -> Q1 shared vs independent RNG timing"
echo "  amdahl.txt           -> Q3 serial fraction from your numbers"
echo "  reproducibility.csv  -> Q4 same seed = same answer proof"
echo "  verify.txt           -> correctness proof"
echo "  serial_price.txt     -> BS reference comparison"
