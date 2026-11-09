#include "graph.h"
#include <math.h>
#include <omp.h>

int main(int argc, char **argv) {
    if (argc < 2) { printf("usage: %s graphfile\n", argv[0]); return 1; }
    Graph g = load_graph(argv[1]);
    uint32_t n = g.n;
    const double d = 0.85, eps = 1e-8;
    const int maxit = 200;

    double *r       = malloc(n * sizeof(double));
    double *rnew    = malloc(n * sizeof(double));
    double *contrib = malloc(n * sizeof(double));
    for (uint32_t i = 0; i < n; i++) r[i] = 1.0 / n;

    double t0 = omp_get_wtime();
    int it;
    double diff = 0.0;
    for (it = 0; it < maxit; it++) {
        /* 1. contrib[u] = r[u]/outdeg[u]; total rank on dangling nodes */
        double dangling = 0.0;
        #pragma omp parallel for reduction(+:dangling) schedule(static)
        for (uint32_t u = 0; u < n; u++) {
            if (g.outdeg[u] == 0) { contrib[u] = 0.0; dangling += r[u]; }
            else contrib[u] = r[u] / g.outdeg[u];
        }

        /* 2. pull: each thread owns a set of destination vertices v, no write conflicts */
        #pragma omp parallel for schedule(runtime)
        for (uint32_t v = 0; v < n; v++) {
            double sum = 0.0;
            for (uint64_t e = g.in_off[v]; e < g.in_off[v + 1]; e++)
                sum += contrib[g.in_adj[e]];
            rnew[v] = (1.0 - d) / n + d * (sum + dangling / n);
        }

        /* 3. convergence */
        diff = 0.0;
        #pragma omp parallel for reduction(+:diff) schedule(static)
        for (uint32_t v = 0; v < n; v++) diff += fabs(rnew[v] - r[v]);
        double *tmp = r; r = rnew; rnew = tmp;
        if (diff < eps) { it++; break; }
    }
    double t = omp_get_wtime() - t0;

    double total = 0.0;
    for (uint32_t v = 0; v < n; v++) total += r[v];
    printf("threads=%d\n", omp_get_max_threads());
    printf("n=%u m=%llu\n", n, (unsigned long long)g.m);
    printf("iterations=%d diff=%.3e\n", it, diff);
    printf("sum_of_ranks=%.10f\n", total);
    printf("time=%.4f s\n", t);

    /* top 5 nodes (output only) */
    for (int k = 0; k < 5; k++) {
        uint32_t best = 0; double bv = -1.0;
        for (uint32_t v = 0; v < n; v++) if (r[v] > bv) { bv = r[v]; best = v; }
        printf("top%d: node %u rank %.8e\n", k + 1, best, bv);
        r[best] = -2.0;
    }
    return 0;
}
