# CS2: Genomics — Parallel k-mer Counting (OpenMP)

## Build Commands
make clean && make

## Run Commands
./serial 8
./serial 12
OMP_NUM_THREADS=8 ./version_c 8
OMP_NUM_THREADS=8 ./version_c 12

## Parameters
- Sequence length: L = 10^8 characters
- Seeds: 88172645463325252 / 1337
- k values: 8 and 12
