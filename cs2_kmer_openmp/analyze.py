import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

df = pd.read_csv("results.csv")
med = df.groupby(["version", "k", "threads"])["time"].median().reset_index()

rows = []
for k in (8, 12):
    t_serial = med[(med.version == "serial") & (med.k == k)]["time"].iloc[0]
    for v in ("version_b", "version_c"):
        for _, r in med[(med.version == v) & (med.k == k)].iterrows():
            p = int(r.threads)
            S = t_serial / r.time
            rows.append((v, k, p, r.time, S, S / p))
out = pd.DataFrame(rows, columns=["version", "k", "threads", "median_time_s", "speedup", "efficiency"])
out.to_csv("summary.csv", index=False)
print(out.round(4).to_string(index=False))

fig, axes = plt.subplots(1, 2, figsize=(10, 4))
for ax, k in zip(axes, (8, 12)):
    for v in ("version_b", "version_c"):
        d = out[(out.version == v) & (out.k == k)]
        ax.plot(d.threads, d.speedup, marker="o", label=v)
    ax.plot([1, 2, 4, 8], [1, 2, 4, 8], "--", color="gray", label="ideal")
    ax.axhline(1, color="black", lw=0.5)
    ax.set_xscale("log", base=2)
    ax.set_xticks([1, 2, 4, 8]); ax.set_xticklabels([1, 2, 4, 8])
    ax.set_xlabel("threads"); ax.set_ylabel("speedup vs serial (median of 3 runs)")
    ax.set_title(f"k = {k}, L = 1e8"); ax.legend()
plt.tight_layout()
plt.savefig("cs2_speedup.png", dpi=150)
