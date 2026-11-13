# Case Study 3 — Monte Carlo Option Pricing (OpenMP)

**Model chosen: OpenMP** — The problem is embarrassingly parallel (each path is independent),
all data fits in registers per thread, and no inter-process communication is needed.
OpenMP gives near-zero overhead and perfect scaling up to the core count.

## Parameters used

| Parameter | Value |
|-----------|-------|
| S₀ (spot) | 100.0 |
| K (strike) | 100.0 |
| r (risk-free rate) | 0.05 |
| σ (volatility) | 0.20 |
| T (time to expiry) | 1.0 year |
| M (paths) | 10⁸ |
| Seed | 42 |

Black-Scholes closed-form reference: ~10.4506 (computed at runtime).

## RNG

Each thread gets its own **PCG-32** generator seeded as `(seed + tid, tid+1)`,
giving statistically independent streams with no locks.

## Build

```bash
make all
```

Requirements: `gcc` with OpenMP, `libm`.

## Run

### Serial baseline
```bash
./serial -m 100000000
# writes serial_result.txt
```

### Parallel (auto-detect threads)
```bash
./parallel -m 100000000
# writes parallel_result.txt
```

### Parallel with explicit thread count
```bash
./parallel -m 100000000 -nt 4
./parallel -m 100000000 -nt 8
```

### Demonstrate shared-RNG serialization (slow + correlated)
```bash
./parallel -m 10000000 -nt 4 -shared
```
This uses a single PCG behind `#pragma omp critical`. It is intentionally slow
and produces correlated samples — illustrates why shared RNG is wrong.

### Verify serial ≈ parallel (statistical tolerance 1e-4)
```bash
make verify
```

## Scaling runs (strong scaling)

```bash
for nt in 1 2 4 8; do
    ./parallel -m 100000000 -nt $nt
done
```
Run each 3 times; take the median time reported.

## Standard-error comparison (fixed time budget)

Run serial for 10 s, record paths completed and SE.
Run parallel with 8 threads for 10 s, record paths and SE.
Compare SE: parallel does ~8× more paths ⇒ SE shrinks by √8.

## Flags

| Flag | Meaning |
|------|---------|
| `-m M` | Number of Monte Carlo paths (default 10⁸) |
| `-s0 V` | Initial stock price (default 100) |
| `-k V` | Strike price (default 100) |
| `-r V` | Risk-free rate (default 0.05) |
| `-sig V` | Volatility (default 0.20) |
| `-t V` | Time to expiry in years (default 1.0) |
| `-seed V` | Master seed (default 42) |
| `-nt N` | Number of OpenMP threads (default: all) |
| `-shared` | Demo bad shared-RNG mode (slow, for analysis only) |
