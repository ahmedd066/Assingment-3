# Parallel Case Studies with OpenMP and MPI

Five parallel-programming case studies covering heat diffusion (MPI), k-mer counting (OpenMP), Monte Carlo option pricing (OpenMP), PageRank (OpenMP), and distributed sample sort (MPI).

Each case study lives in its own directory with source, a `Makefile`, build/run scripts, data-collection scripts, and pre-generated results.

| Case Study | Directory | Paradigm | Problem |
|------------|-----------|----------|---------|
| CS1 | `cs1_heat_mpi/` | MPI | 2-D heat diffusion with 1-D and Cartesian decomposition; blocking vs non-blocking halo exchange |
| CS2 | `cs2_kmer_openmp/` | OpenMP | Parallel k-mer counting; shared vs private histogram; false-sharing analysis |
| CS3 | `cs3_montecarlo/` | OpenMP | Monte Carlo option pricing with thread-local PCG RNG streams |
| CS4 | `cs4_pagerank_openmp/` | OpenMP | PageRank pull vs push on the SNAP web-Google graph; schedule tuning |
| CS5 | `cs5_samplesort_mpi/` | MPI | Distributed sample sort with `MPI_Alltoallv`; ping-pong latency/bandwidth model |

## Table of Contents

1. [Prerequisites](#prerequisites)
2. [Quick Start](#quick-start)
3. [Case Study 1 — Heat Diffusion (MPI)](#case-study-1--heat-diffusion-mpi)
4. [Case Study 2 — k-mer Counting (OpenMP)](#case-study-2--k-mer-counting-openmp)
5. [Case Study 3 — Monte Carlo Option Pricing (OpenMP)](#case-study-3--monte-carlo-option-pricing-openmp)
6. [Case Study 4 — PageRank (OpenMP)](#case-study-4--pagerank-openmp)
7. [Case Study 5 — Distributed Sample Sort (MPI)](#case-study-5--distributed-sample-sort-mpi)
8. [Data Collection Scripts](#data-collection-scripts)
9. [Results](#results)
10. [Group Contributions](#group-contributions)
11. [Reports and Slides](#reports-and-slides)

## Prerequisites

| Tool | Purpose | Case Studies |
|------|---------|--------------|
| `gcc` / `g++` | C/C++ compiler | All |
| `mpicc` / `mpicxx` | MPI compiler wrapper (OpenMPI or MPICH) | CS1, CS5 |
| `libm` | math library (`-lm`) | CS1, CS3, CS4 |
| OpenMP | `-fopenmp` compiler flag | CS2, CS3, CS4 |
| Python 3 + `pandas`, `matplotlib` | Analysis scripts | CS2, CS4, CS5 |
| `bash` | `run_all.sh` / `collect_data.sh` | CS1, CS2, CS4, CS5 |

## Quick Start

Build and run every case study from the repository root:

```bash
# CS1
cd cs1_heat_mpi && make all && make run_serial && mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 && cd ..

# CS2
cd cs2_kmer_openmp && make clean && make && ./serial 100000000 8 && OMP_NUM_THREADS=8 ./version_c 100000000 8 && cd ..

# CS3
cd cs3_montecarlo && make all && ./serial -m 100000000 && ./parallel -m 100000000 -nt 8 && cd ..

# CS4 (requires ../data/web-Google.txt)
cd cs4_pagerank_openmp && make clean && make && OMP_NUM_THREADS=4 ./pull ../data/web-Google.txt && cd ..

# CS5
cd cs5_samplesort_mpi && make clean && make && mpirun --oversubscribe -np 4 ./cs5_samplesort 100000000 0 && cd ..
```

## Case Study 1 — Heat Diffusion (MPI)

`cs1_heat_mpi/`

Solves the 2-D heat equation with an explicit stencil on an N×N grid. Boundary cells are held at 100, interior at 0. Rank decomposition is either 1-D row strips or a 2-D MPI Cartesian grid. Halo exchange is either blocking (`MPI_Sendrecv`) or non-blocking (`MPI_Isend`/`MPI_Irecv` overlapped with interior compute). Results are gathered to rank 0 and written as `parallel_output.bin`.

### Build

```bash
make all
```

Targets: `serial`, `parallel`, `verify`.

Requirements: `gcc`, `mpicc`, `libm`.

### Run

Serial baseline:

```bash
./serial [N] [T] [K]
# default: N=1024 T=500 K=50
./serial 1024 500 50
./serial 4096 500 50
```

Writes `serial_output.bin` (N×N doubles, row-major).

Parallel — 1-D row decomposition (blocking halo):

```bash
mpirun -np <P> ./parallel -n 1024 -t 500 -k 50
```

Parallel — 2-D Cartesian decomposition (blocking halo):

```bash
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -cart
```

Parallel — non-blocking halo exchange (overlaps interior compute):

```bash
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -nonblocking
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -cart -nonblocking
```

Makefile convenience targets:

```bash
make run_serial
make run_parallel_1d
make run_parallel_cart
make run_parallel_nonblocking
```

### Verify correctness

```bash
./serial 1024 500 50
mpirun -np 4 ./parallel -n 1024 -t 500 -k 50
./verify serial_output.bin parallel_output.bin 1024
```

Expected: `PASS=YES`, max_abs_err < 1e-10.

Make target: `make run_verify`.

### Flags summary

| Flag | Meaning | Default |
|------|---------|---------|
| `-n N` | Grid size N×N | 1024 |
| `-t T` | Time steps | 500 |
| `-k K` | Allreduce every K steps | 50 |
| `-cart` | Use 2-D MPI_Cart_create decomposition | off |
| `-nonblocking` | Overlap interior compute with halo comms | off |

### Scaling runs

Strong scaling (N=4096):

```bash
for P in 1 2 4 8; do
  mpirun -np $P ./parallel -n 4096 -t 500 -k 50
done
```

Weak scaling (N² ∝ P):

```bash
mpirun -np 1  ./parallel -n 1024  -t 500 -k 50
mpirun -np 4  ./parallel -n 2048  -t 500 -k 50
mpirun -np 16 ./parallel -n 4096  -t 500 -k 50
```

Convergence-check cost (K=1 vs K=50):

```bash
mpirun -np 4 ./parallel -n 4096 -t 500 -k 1
mpirun -np 4 ./parallel -n 4096 -t 500 -k 50
```

### Data collection

```bash
./collect_data.sh
```

Writes `results/` with `timing.csv`, `strong_scaling.csv`, `weak_scaling.csv`, `block_vs_nonblock.csv`, `convergence_cost.csv`, `surface_volume.txt`, `speedup_table.txt`, `serial_baseline_time.txt`, and `verify_*.txt`.

## Case Study 2 — k-mer Counting (OpenMP)

`cs2_kmer_openmp/`

Counts k-mers (DNA bases A/C/G/T → 0..3) in a random sequence of length L = 10⁸ using a rolling-window hash over `4^k` bins. Five implementations:

| File | Description |
|------|-------------|
| `serial.c` | Serial baseline |
| `version_a.c` | Naive `#pragma omp parallel for` with shared histogram (data race) |
| `version_b.c` | `version_a` plus `#pragma omp atomic` (correct but contended) |
| `version_b2.c` | Rolling hash + atomic (alternate seed 1337) |
| `version_c.c` | Private per-thread histograms + timed merge (recommended) |
| `version_fs.c` | Private histograms padded by `stride` to eliminate false sharing |

### Build

```bash
make clean && make
```

Builds `serial` only (Makefile target `all`). Compile other versions manually:

```bash
gcc -O3 -fopenmp version_c.c -o version_c
gcc -O3 -fopenmp version_fs.c -o version_fs
```

Requirements: `gcc` with OpenMP.

### Run

```bash
./serial 100000000 8
./serial 100000000 12
OMP_NUM_THREADS=8 ./version_c 100000000 8
OMP_NUM_THREADS=8 ./version_c 100000000 12
OMP_NUM_THREADS=8 ./version_fs 100000000 8 65536
```

Usage: `<prog> L k [stride]` where stride applies only to `version_fs` (must be ≥ 4^k, e.g. 65536 for k=8).

### Parameters

- Sequence length: L = 10⁸ characters
- Seeds: 88172645463325252 / 1337
- k values: 8 and 12

### Full benchmark

```bash
./run_all.sh
```

Writes `results.csv` (serial + version_b/version_c across k=8,12 and threads=1,2,4,8, 3 runs each).

### Analysis

```bash
python3 analyze.py
```

Writes `summary.csv` (speedup/efficiency) and `cs2_speedup.png`.

## Case Study 3 — Monte Carlo Option Pricing (OpenMP)

`cs3_montecarlo/`

Prices a European call option via Monte Carlo with M = 10⁸ paths. Each thread owns an independent PCG-32 RNG stream seeded as `(seed + tid, tid+1)`, so there are no locks and no correlated streams. Results are compared against the Black-Scholes closed form (~10.4506).

### Model

OpenMP was chosen because the problem is embarrassingly parallel (each path independent), all data fits in registers per thread, and no inter-process communication is needed — giving near-zero overhead and near-perfect scaling up to the core count.

### Parameters used

| Parameter | Value |
|-----------|-------|
| S₀ (spot) | 100.0 |
| K (strike) | 100.0 |
| r (risk-free rate) | 0.05 |
| σ (volatility) | 0.20 |
| T (time to expiry) | 1.0 year |
| M (paths) | 10⁸ |
| Seed | 42 |

Black-Scholes reference: ~10.4506 (computed at runtime).

### RNG

Each thread gets its own PCG-32 generator seeded as `(seed + tid, tid+1)`, giving statistically independent streams with no locks.

A `-shared` demo uses a single PCG behind `#pragma omp critical` — intentionally slow and correlated — to illustrate why shared RNG is wrong.

### Build

```bash
make all
```

Targets: `serial`, `parallel`.

Requirements: `gcc` with OpenMP, `libm`.

### Run

Serial baseline:

```bash
./serial -m 100000000
# writes serial_result.txt
```

Parallel (auto-detect threads):

```bash
./parallel -m 100000000
# writes parallel_result.txt
```

Parallel with explicit thread count:

```bash
./parallel -m 100000000 -nt 4
./parallel -m 100000000 -nt 8
```

Demonstrate shared-RNG serialization (slow + correlated):

```bash
./parallel -m 10000000 -nt 4 -shared
```

### Verify

```bash
make verify
```

Compares `serial_result.txt` vs `parallel_result.txt` within statistical tolerance 1e-4.

### Flags

| Flag | Meaning | Default |
|------|---------|---------|
| `-m M` | Number of Monte Carlo paths | 10⁸ |
| `-s0 V` | Initial stock price | 100 |
| `-k V` | Strike price | 100 |
| `-r V` | Risk-free rate | 0.05 |
| `-sig V` | Volatility | 0.20 |
| `-t V` | Time to expiry in years | 1.0 |
| `-seed V` | Master seed | 42 |
| `-nt N` | Number of OpenMP threads | all |
| `-shared` | Demo bad shared-RNG mode (slow, analysis only) | off |

### Scaling runs (strong scaling)

```bash
for nt in 1 2 4 8; do
    ./parallel -m 100000000 -nt $nt
done
```

Run each 3 times; take the median time reported.

### Standard-error comparison (fixed time budget)

Run serial for 10 s, record paths completed and SE. Run parallel with 8 threads for 10 s, record paths and SE. Compare SE: parallel does ~8× more paths ⇒ SE shrinks by √8.

### Data collection

```bash
./collect_data.sh
```

Writes `results/` with `timing.csv`, `strong_scaling.csv`, `speedup_table.txt`, `rng_comparison.csv`, `se_vs_threads.csv`, `se_fixed_time.csv`, `amdahl.txt`, `reproducibility.csv`, `verify.txt`, and price files.

## Case Study 4 — PageRank (OpenMP)

`cs4_pagerank_openmp/`

Computes PageRank (damping d=0.85, eps=1e-8) on the SNAP web-Google graph (n = 916,428 nodes, m = 5,105,039 edges) loaded into CSR format (both out-CSR and in-CSR via `graph.h`). Variants:

| File | Description |
|------|-------------|
| `serial.c` | Serial pull-based PageRank |
| `pull.c` | Parallel pull (each thread owns destination vertices, no write conflicts) |
| `push.c` | Parallel push (scatter contributions with `#pragma omp atomic`) |
| `pull_timed.c` | Pull with per-thread timing and load-imbalance ratio R = max/mean |
| `pull_sched.c` | Pull with `schedule(runtime)` (OMP_SCHEDULE tunable) |
| `test_load.c` | Graph loader sanity check (max in/out degree, dangling count) |

### Build

```bash
make clean && make
```

Targets: `serial`, `pull`, `push`.

Requirements: `gcc` with OpenMP.

### Run

Dataset: SNAP web-Google graph (`../data/web-Google.txt`).

```bash
OMP_NUM_THREADS=4 ./pull ../data/web-Google.txt
OMP_NUM_THREADS=4 ./push ../data/web-Google.txt
OMP_NUM_THREADS=8 ./pull_timed ../data/web-Google.txt
OMP_SCHEDULE=dynamic,64 OMP_NUM_THREADS=8 ./pull_sched ../data/web-Google.txt
./test_load ../data/web-Google.txt
```

### Full benchmark

```bash
./run_all.sh
```

Benchmarks serial, pull, and push at threads = 1, 2, 4, 8 (3 runs each). Writes `results_cs4.csv`.

### Analysis

```bash
python3 analyze.py
```

Writes `summary_cs4.csv` and `cs4_speedup.png` (speedup vs serial).

Degree distribution plot:

```bash
python3 plot_degrees.py
```

Writes `degree_dist.png`.

## Case Study 5 — Distributed Sample Sort (MPI)

`cs5_samplesort_mpi/`

Distributed sample sort of N = 10⁸ 32-bit keys across P MPI ranks. Each rank generates its local chunk with a deterministic xorshift32 generator (uniform or skewed distribution), sorts locally, selects (P−1) splitters via sampling + `MPI_Gather`, partitions buckets, exchanges data with `MPI_Alltoallv`, and does a final local sort. Correctness is verified by a neighbor min/max exchange.

| File | Description |
|------|-------------|
| `main.c` | MPI distributed sample sort (uniform/skewed) |
| `serial.cpp` | Serial `std::sort` baseline |
| `pingpong.c` | MPI ping-pong latency (α) and bandwidth (β) model |
| `analyze.py` | Speedup summary + phase-breakdown plots |

### Build

```bash
make clean && make
```

Targets: `cs5_samplesort`, `pingpong`, `serial`.

Requirements: `mpicc`, `mpicxx`.

### Run

Ping-pong latency/bandwidth (2 ranks):

```bash
mpirun -np 2 ./pingpong
```

Distributed sample sort (uniform, 4 ranks):

```bash
mpirun --oversubscribe -np 4 ./cs5_samplesort 100000000 0
```

Distributed sample sort (skewed, 4 ranks):

```bash
mpirun --oversubscribe -np 4 ./cs5_samplesort 100000000 1
```

Serial baseline:

```bash
./serial 100000000
```

Usage: `./cs5_samplesort N dist_type` where `dist_type` = 0 (uniform) or 1 (skewed).

Output line (rank 0):

```
CS5_RESULT,dist=<0|1>,p=<P>,N=<N>,total=<s>,local_sort=<s>,sample=<s>,comm=<s>,final_sort=<s>,max_mean=<ratio>,verified=<PASSED|FAILED>
```

### Full benchmark

```bash
./run_all.sh
```

Benchmarks serial baseline + parallel at p = 1, 2, 4, 8 for uniform and skewed distributions (3 runs each). Writes `results_cs5_raw.csv`.

### Analysis

```bash
python3 analyze.py
```

Writes `summary_cs5.csv` (speedup/efficiency), `cs5_speedup.png`, and `cs5_phase_breakdown.png`.

## Data Collection Scripts

| Script | Directory | Output |
|--------|-----------|--------|
| `collect_data.sh` | `cs1_heat_mpi/` | `results/` — timing, strong/weak scaling, block vs nonblock, convergence cost, surface-to-volume, verification |
| `collect_data.sh` | `cs3_montecarlo/` | `results/` — timing, strong scaling, RNG comparison, SE vs threads, fixed-time SE, Amdahl, reproducibility, verification |
| `run_all.sh` | `cs2_kmer_openmp/` | `results.csv` — k-mer timing across versions/threads/k |
| `run_all.sh` | `cs4_pagerank_openmp/` | `results_cs4.csv` — pull/push/serial timing |
| `run_all.sh` | `cs5_samplesort_mpi/` | `results_cs5_raw.csv` — sample sort phase timings |

All scripts build fresh (`make clean && make`), run 3 repetitions, and report medians. Run on an idle machine for reproducible numbers.

## Results

Pre-generated results are committed under each case study directory:

- `cs1_heat_mpi/results/` — `strong_scaling.csv`, `weak_scaling.csv`, `timing.csv`, `block_vs_nonblock.csv`, `convergence_cost.csv`, `surface_volume.txt`, `speedup_table.txt`, `verify_*.txt`, `serial_baseline_time.txt`
- `cs2_kmer_openmp/` — `results.csv`, `summary.csv`, `cs2_speedup.png`
- `cs3_montecarlo/results/` — `strong_scaling.csv`, `speedup_table.txt`, `rng_comparison.csv`, `se_vs_threads.csv`, `se_fixed_time.csv`, `amdahl.txt`, `reproducibility.csv`, `verify.txt`, `serial_price.txt`, `parallel_price.txt`
- `cs4_pagerank_openmp/` — `results_cs4.csv`, `summary_cs4.csv`, `cs4_speedup.png`, `degree_dist.png`, `serial_output.txt`, `pull_output.txt`, `pull_timed_output.txt`, `sched_output.txt`
- `cs5_samplesort_mpi/` — `results_cs5_raw.csv`, `summary_cs5.csv`, `cs5_speedup.png`, `cs5_phase_breakdown.png`

## Group Contributions

See `CONTRIBUTIONS.md`.

| Member | Role | Lead | Reviewer |
|--------|------|------|----------|
| Zain | Member A | CS1, CS3 | CS2, CS4, CS5 |
| Ahmed | Member B | CS2, CS4, CS5 | CS1, CS3 |

## Reports and Slides

- `report/README.md` — place `Report.pdf` here before final submission (`report/Report.pdf` present).
- `slides/README.md` — presentation deck (`slides/Slides.pptx` present).
- `Problem Statements.pdf` — original assignment problem statements.
