# Case Study 1 — Heat Diffusion (MPI)

## Build

```bash
make all
```

Requirements: `gcc`, `mpicc` (OpenMPI or MPICH), `libm`.

## Run

### Serial baseline
```bash
./serial [N] [T] [K]
# default: N=1024 T=500 K=50
./serial 1024 500 50
./serial 4096 500 50
```
Writes `serial_output.bin` (N×N doubles, row-major).

### Parallel — 1-D row decomposition (blocking halo)
```bash
mpirun -np <P> ./parallel -n 1024 -t 500 -k 50
```

### Parallel — 2-D Cartesian decomposition (blocking halo)
```bash
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -cart
```

### Parallel — non-blocking halo exchange (overlaps interior compute)
```bash
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -nonblocking
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -cart -nonblocking
```

### Verify correctness
```bash
./serial 1024 500 50
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50
./verify serial_output.bin parallel_output.bin 1024
```
Expected: `PASS=YES`, max_abs_err < 1e-10.

## Scaling runs (strong)

```bash
for P in 1 2 4 8; do
  mpirun -np $P ./parallel -n 4096 -t 500 -k 50
done
```

Run each at least 3 times; take the median of the reported times.

## Scaling runs (weak) — N² ∝ P, so N ∝ √P

```bash
mpirun -np 1  ./parallel -n 1024  -t 500 -k 50
mpirun -np 4  ./parallel -n 2048  -t 500 -k 50
mpirun -np 16 ./parallel -n 4096  -t 500 -k 50
```

## Convergence check cost: K=1 vs K=50

```bash
mpirun -np 4 ./parallel -n 4096 -t 500 -k 1
mpirun -np 4 ./parallel -n 4096 -t 500 -k 50
```

## Flags summary

| Flag | Meaning |
|------|---------|
| `-n N` | Grid size N×N (default 1024) |
| `-t T` | Time steps (default 500) |
| `-k K` | Allreduce every K steps (default 50) |
| `-cart` | Use 2-D MPI_Cart_create decomposition |
| `-nonblocking` | Overlap interior compute with halo comms |
