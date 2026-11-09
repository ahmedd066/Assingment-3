#!/bin/bash
# usage: ./run_all.sh   -> writes results.csv
echo "version,k,threads,run,time" > results.csv
for k in 8 12; do
  for r in 1 2 3; do
    t=$(./serial 100000000 $k | grep -o 'count_time=[0-9.]*' | cut -d= -f2)
    echo "serial,$k,1,$r,$t" >> results.csv
  done
  for v in version_b version_c; do
    for p in 1 2 4 8; do
      for r in 1 2 3; do
        t=$(OMP_NUM_THREADS=$p OMP_PROC_BIND=close ./$v 100000000 $k | grep -o 'count_time=[0-9.]*' | cut -d= -f2)
        echo "$v,$k,$p,$r,$t" >> results.csv
      done
    done
  done
done
