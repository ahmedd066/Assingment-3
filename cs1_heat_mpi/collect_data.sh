#!/bin/bash
# CS1 Heat Diffusion - Full Data Collection Script
# Collects ALL numbers needed for report + analysis
# Run on an idle machine. All output stored in results/

set -e
RUNS=3
N_SMALL=${N_SMALL:-1024}
N_LARGE=${N_LARGE:-4096}
T_STEPS=${T_STEPS:-500}
K_CONV=${K_CONV:-50}
RESULTS=results

mkdir -p $RESULTS

# helper: run N times, extract time= field, pick median
# usage: run_and_median <outfile_label> <extra_note> <cmd...>
run_median() {
    local label=$1
    local note=$2
    shift 2
    local times=()
    local last_out=""
    for i in $(seq 1 $RUNS); do
        last_out=$("$@" 2>&1)
        t=$(echo "$last_out" | grep -oP 'time=\K[0-9.]+')
        times+=($t)
    done
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    median=${sorted[$((RUNS/2))]}
    echo "$label,$median,$note" >> $RESULTS/timing.csv
    echo "$last_out" >> $RESULTS/${label}_last.txt
    echo "  [$label] median=${median}s  (${times[*]})"
}

echo "label,time_s,note" > $RESULTS/timing.csv

echo "============================================"
echo " Building"
echo "============================================"
make clean && make all

echo ""
echo "============================================"
echo " CORRECTNESS VERIFICATION"
echo "============================================"

echo "--- Serial N=$N_SMALL ---"
./serial $N_SMALL $T_STEPS $K_CONV > $RESULTS/serial_${N_SMALL}_run.txt 2>&1
cat $RESULTS/serial_${N_SMALL}_run.txt

echo "--- Parallel 1D np=4 N=$N_SMALL ---"
mpirun --allow-run-as-root --oversubscribe -np 4 ./parallel -n $N_SMALL -t $T_STEPS -k $K_CONV \
    > $RESULTS/parallel_1d_np4_${N_SMALL}.txt 2>&1
cat $RESULTS/parallel_1d_np4_${N_SMALL}.txt

echo "--- Verify 1D ---"
./verify serial_output.bin parallel_output.bin $N_SMALL | tee $RESULTS/verify_1d.txt

echo "--- Parallel CART np=4 N=$N_SMALL ---"
mpirun --allow-run-as-root --oversubscribe -np 4 ./parallel -n $N_SMALL -t $T_STEPS -k $K_CONV -cart \
    > $RESULTS/parallel_cart_np4_${N_SMALL}.txt 2>&1
cat $RESULTS/parallel_cart_np4_${N_SMALL}.txt

echo "--- Verify CART ---"
./verify serial_output.bin parallel_output.bin $N_SMALL | tee $RESULTS/verify_cart.txt

echo "--- Parallel NONBLOCKING np=4 N=$N_SMALL ---"
mpirun --allow-run-as-root --oversubscribe -np 4 ./parallel -n $N_SMALL -t $T_STEPS -k $K_CONV -nonblocking \
    > $RESULTS/parallel_nonblock_np4_${N_SMALL}.txt 2>&1
./verify serial_output.bin parallel_output.bin $N_SMALL | tee $RESULTS/verify_nonblock.txt

echo ""
echo "============================================"
echo " STRONG SCALING — N=$N_LARGE T=$T_STEPS"
echo " Required: S(p)=T1/Tp, E(p)=S(p)/p table"
echo "============================================"
echo "p,time_s,variant" > $RESULTS/strong_scaling.csv

for P in 1 2 4 8; do
    for VARIANT in "" "-cart" "-nonblocking"; do
        label="1D"; [ "$VARIANT" = "-cart" ] && label="cart"; [ "$VARIANT" = "-nonblocking" ] && label="nonblock"
        times=()
        for i in $(seq 1 $RUNS); do
            out=$(mpirun --allow-run-as-root --oversubscribe -np $P ./parallel -n $N_LARGE -t $T_STEPS -k $K_CONV $VARIANT 2>&1)
            t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
            times+=($t)
        done
        IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
        median=${sorted[$((RUNS/2))]}
        echo "$P,$median,$label" >> $RESULTS/strong_scaling.csv
        echo "  strong N=$N_LARGE p=$P $label median=${median}s"
    done
done

echo ""
echo "--- Compute T1 for speedup table ---"
T1_1D=$(grep   "^1," $RESULTS/strong_scaling.csv | grep ",1D"      | cut -d, -f2)
T1_CART=$(grep "^1," $RESULTS/strong_scaling.csv | grep ",cart"    | cut -d, -f2)
T1_NB=$(grep   "^1," $RESULTS/strong_scaling.csv | grep ",nonblock"| cut -d, -f2)

echo "" >> $RESULTS/strong_scaling.csv
echo "# SPEEDUP TABLE (paste into report)" >> $RESULTS/strong_scaling.csv
echo "# S(p)=T1/Tp   E(p)=S(p)/p" >> $RESULTS/strong_scaling.csv

cat > /tmp/speedup_cs1.py << 'ENDPY'
import csv, sys
rd = sys.argv[1]
rows = list(csv.reader(open(f"{rd}/strong_scaling.csv")))
data = [r for r in rows if len(r)==3 and r[0].isdigit()]
variants = ["1D","cart","nonblock"]
t1 = {}
for r in data:
    p,t,v = int(r[0]),float(r[1]),r[2]
    if p==1: t1[v]=t
print("\n=== STRONG SCALING SPEEDUP TABLE ===")
header = "   p | " + " | ".join(f"{v:>22}" for v in variants)
print(header)
print("-"*len(header))
for r in data:
    p,t,v = int(r[0]),float(r[1]),r[2]
    sp = t1[v]/t; ep = sp/p
    print(f"{p:>4} | {v:>8} T={t:.4f}s  S={sp:.2f}  E={ep:.2f}")
with open(f"{rd}/speedup_table.txt","w") as f:
    f.write("p,variant,time_s,speedup,efficiency\n")
    for r in data:
        p,t,v = int(r[0]),float(r[1]),r[2]
        sp=t1[v]/t; ep=sp/p
        f.write(f"{p},{v},{t:.6f},{sp:.4f},{ep:.4f}\n")
print(f"saved to {rd}/speedup_table.txt")
ENDPY
python3 /tmp/speedup_cs1.py $RESULTS

echo ""
echo "============================================"
echo " WEAK SCALING — N^2 proportional to p"
echo " Required: at least for CS1"
echo "============================================"
echo "p,N,time_s" > $RESULTS/weak_scaling.csv

declare -A WEAK_N=([1]=1024 [4]=2048 [16]=4096)
for P in 1 4 16; do
    WN=${WEAK_N[$P]}
    times=()
    for i in $(seq 1 $RUNS); do
        out=$(mpirun --allow-run-as-root --oversubscribe -np $P ./parallel -n $WN -t $T_STEPS -k $K_CONV 2>&1)
        t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
        times+=($t)
    done
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    median=${sorted[$((RUNS/2))]}
    echo "$P,$WN,$median" >> $RESULTS/weak_scaling.csv
    echo "  weak p=$P N=$WN median=${median}s"
done
echo "(ideal weak scaling: all times equal)"

echo ""
echo "============================================"
echo " ANALYSIS Q2: BLOCKING vs NON-BLOCKING"
echo " Report: how much comm overlap was hidden"
echo "============================================"
echo "p,variant,time_s" > $RESULTS/block_vs_nonblock.csv

for P in 1 2 4 8; do
    for VARIANT in "" "-nonblocking"; do
        label="blocking"; [ "$VARIANT" = "-nonblocking" ] && label="nonblocking"
        times=()
        for i in $(seq 1 $RUNS); do
            out=$(mpirun --allow-run-as-root --oversubscribe -np $P ./parallel -n $N_LARGE -t $T_STEPS -k $K_CONV $VARIANT 2>&1)
            t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
            times+=($t)
        done
        IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
        median=${sorted[$((RUNS/2))]}
        echo "$P,$label,$median" >> $RESULTS/block_vs_nonblock.csv
        echo "  block_vs_nonblock p=$P $label median=${median}s"
    done
done

echo ""
echo "============================================"
echo " ANALYSIS Q4: CONVERGENCE CHECK COST"
echo " K=1 (allreduce every step) vs K=50"
echo "============================================"
echo "p,K,time_s" > $RESULTS/convergence_cost.csv

for K_VAL in 1 50; do
    times=()
    for i in $(seq 1 $RUNS); do
        out=$(mpirun --allow-run-as-root --oversubscribe -np 4 ./parallel -n $N_LARGE -t $T_STEPS -k $K_VAL 2>&1)
        t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
        times+=($t)
    done
    IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
    median=${sorted[$((RUNS/2))]}
    echo "4,$K_VAL,$median" >> $RESULTS/convergence_cost.csv
    echo "  convergence p=4 K=$K_VAL median=${median}s"
done

echo ""
echo "============================================"
echo " SERIAL BASELINE (for speedup T1 baseline)"
echo " Use ./serial not parallel -np 1"
echo "============================================"
times=()
for i in $(seq 1 $RUNS); do
    out=$(./serial $N_LARGE $T_STEPS $K_CONV 2>&1)
    t=$(echo "$out" | grep -oP 'time=\K[0-9.]+')
    times+=($t)
done
IFS=$'\n' sorted=($(sort -n <<<"${times[*]}")); unset IFS
median=${sorted[$((RUNS/2))]}
echo "$median" > $RESULTS/serial_baseline_time.txt
echo "  serial N=$N_LARGE T=$T_STEPS median=${median}s"

echo ""
echo "============================================"
echo " ANALYSIS Q1 HELPER: surface-to-volume"
echo " Halo cells vs interior cells per rank"
echo "============================================"
cat > /tmp/surf_vol.py << 'ENDPY'
import math, sys
N = int(sys.argv[1]); rd = sys.argv[2]
lines = [f"\n=== SURFACE-TO-VOLUME ANALYSIS (N={N}) ===",
         f"{'p':>4} | {'1D rows/rank':>12} | {'1D halo/step':>12} | {'2D block':>14} | {'2D halo/step':>12} | {'ratio1D':>8} | {'ratio2D':>8}",
         "-"*90]
for p in [1,2,4,8,16]:
    rows_1d = N // p
    halo_1d = 2 * N
    s = int(math.sqrt(p)); s2 = p//s
    rows_2d = N // s; cols_2d = N // s2
    halo_2d = 2*cols_2d + 2*rows_2d
    r1d = halo_1d / (rows_1d * N)
    r2d = halo_2d / (rows_2d * cols_2d)
    lines.append(f"{p:>4} | {rows_1d:>12} | {halo_1d:>12} | {rows_2d}x{cols_2d:>10} | {halo_2d:>12} | {r1d:>8.4f} | {r2d:>8.4f}")
out = "\n".join(lines)
print(out)
open(f"{rd}/surface_volume.txt","w").write(out+"\n")
ENDPY
python3 /tmp/surf_vol.py $N_LARGE $RESULTS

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
echo "  speedup_table.txt    -> ready-made table rows"
echo "  weak_scaling.csv     -> weak scaling graph"
echo "  block_vs_nonblock.csv-> Q2 blocking vs non-blocking comparison"
echo "  convergence_cost.csv -> Q4 K=1 vs K=50 numbers"
echo "  surface_volume.txt   -> Q1 surface-to-volume derivation"
echo "  serial_baseline_time.txt -> T1 for Amdahl's law"
echo "  verify_*.txt         -> correctness proof"
