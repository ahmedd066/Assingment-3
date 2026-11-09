import pandas as pd
import matplotlib.pyplot as plt

df = pd.read_csv("results_cs4.csv")
med = df.groupby(["version", "threads"])["time"].median().reset_index()

t_serial = med[med["version"] == "serial"]["time"].values[0]

med["speedup"] = t_serial / med["time"]
med["efficiency"] = med["speedup"] / med["threads"]

med.to_csv("summary_cs4.csv", index=False)
print("=== CS4 Benchmark Summary ===")
print(med.to_string(index=False))

plt.figure(figsize=(8, 5))
threads = [1, 2, 4, 8]

for ver in ["pull", "push"]:
    sub = med[med["version"] == ver].sort_values("threads")
    plt.plot(sub["threads"], sub["speedup"], marker='o', label=f"{ver.upper()} Style")

plt.plot(threads, threads, 'k--', label="Ideal Linear")
plt.xlabel("Threads (p)")
plt.ylabel("Speedup (S = T_serial / T_p)")
plt.title("CS4 PageRank OpenMP Strong Scaling")
plt.xticks(threads)
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.savefig("cs4_speedup.png")
print("Saved cs4_speedup.png")
