#include "graph.h"
#include <math.h>
#include <omp.h>

#define PAD 8   /* 8 doubles = 64 bytes, so each thread's timer sits on its own cache line */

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

    double tthr[64 * PAD] = {0};   /* accumulated pull-loop time per thread */

    double t0 = omp_get_wtime();
    int it;
    double diff = 0.0;
    for (it = 0; it < maxit; it++) {
        double dangling = 0.0;
        #pragma omp parallel for reduction(+:dangling) schedule(static)
        for (uint32_t u = 0; u < n; u++) {
            if (g.outdeg[u] == 0) { contrib[u] = 0.0; dangling += r[u]; }
            else contrib[u] = r[u] / g.outdeg[u];
        }

        /* pull loop with per-thread timing; nowait so each thread's end time is its own */
        #pragma omp parallel
        {
            double ts = omp_get_wtime();
            #pragma omp for schedule(static) nowait
            for (uint32_t v = 0; v < n; v++) {
                double sum = 0.0;
                for (uint64_t e = g.in_off[v]; e < g.in_off[v + 1]; e++)
                    sum += contrib[g.in_adj[e]];
                rnew[v] = (1.0 - d) / n + d * (sum + dangling / n);
            }
            tthr[omp_get_thread_num() * PAD] += omp_get_wtime() - ts;
        }

        diff = 0.0;
        #pragma omp parallel for reduction(+:diff) schedule(static)
        for (uint32_t v = 0; v < n; v++) diff += fabs(rnew[v] - r[v]);
        double *tmp = r; r = rnew; rnew = tmp;
        if (diff < eps) { it++; break; }
    }
    double t = omp_get_wtime() - t0;

    double total = 0.0;
    for (uint32_t v = 0; v < n; v++) total += r[v];
    int nt = omp_get_max_threads();
    printf("threads=%d\n", nt);
    printf("iterations=%d diff=%.3e\n", it, diff);
    printf("sum_of_ranks=%.10f\n", total);
    printf("time=%.4f s\n", t);

    double mx = 0.0, sumt = 0.0;
    for (int i = 0; i < nt; i++) {
        double x = tthr[i * PAD];
        printf("thread %d pull time = %.4f s\n", i, x);
        if (x > mx) mx = x;
        sumt += x;
    }
    printf("R = max/mean = %.3f\n", mx / (sumt / nt));
    return 0;
}
