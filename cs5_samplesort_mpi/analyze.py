import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

df = pd.read_csv("results_cs5_raw.csv")

# Compute medians across 3 runs
num_cols = ["total", "local_sort", "sample", "comm", "final_sort", "max_mean"]
med = df.groupby(["type", "dist", "p", "N"])[num_cols].median().reset_index()

t_serial = med[med["type"] == "serial"]["total"].values[0]

par = med[med["type"] == "parallel"].copy()
par["speedup"] = t_serial / par["total"]
par["efficiency"] = par["speedup"] / par["p"]

par.to_csv("summary_cs5.csv", index=False)
print("=== CS5 Benchmark Summary (N=10^8) ===")
print(par[["dist", "p", "total", "local_sort", "comm", "final_sort", "max_mean", "speedup", "efficiency"]].to_string(index=False))

# 1. Speedup Plot
plt.figure(figsize=(8, 5))
threads = [1, 2, 4, 8]
plt.plot(threads, threads, 'k--', label="Ideal Linear")

for dist, label, fmt in [(0, "Uniform", 'o-b'), (1, "Skewed", 's-r')]:
    sub = par[par["dist"] == dist].sort_values("p")
    plt.plot(sub["p"], sub["speedup"], fmt, label=f"{label} Dist")

plt.xlabel("MPI Ranks (p)")
plt.ylabel("Speedup (S = T_serial / T_p)")
plt.title("CS5 Distributed Sample Sort Strong Scaling (N=10^8)")
plt.xticks(threads)
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.savefig("cs5_speedup.png")
print("Saved cs5_speedup.png")

# 2. Stacked Phase Breakdown Plot (Uniform Distribution)
unif = par[par["dist"] == 0].sort_values("p")
p_vals = [str(p) for p in unif["p"]]

plt.figure(figsize=(8, 5))
plt.bar(p_vals, unif["local_sort"], label="Local Sort")
plt.bar(p_vals, unif["sample"], bottom=unif["local_sort"], label="Sampling & Splitters")
plt.bar(p_vals, unif["comm"], bottom=unif["local_sort"]+unif["sample"], label="Alltoallv Comm")
plt.bar(p_vals, unif["final_sort"], bottom=unif["local_sort"]+unif["sample"]+unif["comm"], label="Final Sort")

plt.xlabel("MPI Ranks (p)")
plt.ylabel("Time (seconds)")
plt.title("CS5 Sample Sort Phase Time Breakdown (Uniform Dist)")
plt.legend()
plt.grid(axis='y', ls='--')
plt.tight_layout()
plt.savefig("cs5_phase_breakdown.png")
print("Saved cs5_phase_breakdown.png")
