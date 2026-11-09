import matplotlib.pyplot as plt
from collections import Counter

in_deg = Counter()
out_deg = Counter()

with open("../data/web-Google.txt", "r") as f:
    for line in f:
        if line.startswith("#"):
            continue
        parts = line.split()
        if len(parts) >= 2:
            u, v = int(parts[0]), int(parts[1])
            out_deg[u] += 1
            in_deg[v] += 1

in_counts = Counter(in_deg.values())
out_counts = Counter(out_deg.values())

plt.figure(figsize=(9, 4.5))

plt.subplot(1, 2, 1)
x_in, y_in = zip(*sorted(in_counts.items()))
plt.loglog(x_in, y_in, 'b.', alpha=0.6)
plt.title("In-Degree Distribution (Log-Log)")
plt.xlabel("In-Degree")
plt.ylabel("Frequency")
plt.grid(True, which="both", ls="--")

plt.subplot(1, 2, 2)
x_out, y_out = zip(*sorted(out_counts.items()))
plt.loglog(x_out, y_out, 'r.', alpha=0.6)
plt.title("Out-Degree Distribution (Log-Log)")
plt.xlabel("Out-Degree")
plt.ylabel("Frequency")
plt.grid(True, which="both", ls="--")

plt.tight_layout()
plt.savefig("degree_dist.png")
print("Saved degree_dist.png")
