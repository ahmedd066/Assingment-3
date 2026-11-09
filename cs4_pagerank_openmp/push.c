#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <omp.h>
#include "graph.h"

typedef struct {
    int node;
    double rank;
} NodeRank;

int compare_nodes(const void *a, const void *b) {
    NodeRank *na = (NodeRank *)a;
    NodeRank *nb = (NodeRank *)b;
    if (nb->rank > na->rank) return 1;
    if (nb->rank < na->rank) return -1;
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <path_to_web-Google.txt>\n", argv[0]);
        return 1;
    }

    Graph g = load_graph(argv[1]);

    int n = g.n;
    double d = 0.85;
    double eps = 1e-8;
    double inv_n = 1.0 / n;
    double base_score = (1.0 - d) / n;

    double *rold = (double *)malloc(n * sizeof(double));
    double *rnew = (double *)malloc(n * sizeof(double));

    #pragma omp parallel for schedule(static)
    for (int i = 0; i < n; i++) {
        rold[i] = inv_n;
    }

    int iter = 0;
    double diff = 1.0;
    double t_start = omp_get_wtime();

    while (diff > eps && iter < 500) {
        iter++;
        
        double dangling_sum = 0.0;
        
        #pragma omp parallel for schedule(static) reduction(+:dangling_sum)
        for (int u = 0; u < n; u++) {
            rnew[u] = base_score;
            if (g.outdeg[u] == 0) {
                dangling_sum += rold[u];
            }
        }

        double dangling_contrib = (d * dangling_sum) / n;

        #pragma omp parallel for schedule(static)
        for (int u = 0; u < n; u++) {
            int deg = g.outdeg[u];
            if (deg > 0) {
                double contrib = d * (rold[u] / deg);
                int start = g.out_off[u];
                int end = g.out_off[u + 1];
                for (int j = start; j < end; j++) {
                    int v = g.out_adj[j];
                    #pragma omp atomic
                    rnew[v] += contrib;
                }
            }
        }

        diff = 0.0;
        #pragma omp parallel for schedule(static) reduction(+:diff)
        for (int i = 0; i < n; i++) {
            rnew[i] += dangling_contrib;
            diff += fabs(rnew[i] - rold[i]);
            rold[i] = rnew[i];
        }
    }

    double t_end = omp_get_wtime();
    double elapsed = t_end - t_start;

    double total_sum = 0.0;
    for (int i = 0; i < n; i++) total_sum += rold[i];

    printf("Push OpenMP finished in %d iterations, time: %.4f s\n", iter, elapsed);
    printf("Sum of ranks: %.10f\n", total_sum);

    NodeRank *ranks = (NodeRank *)malloc(n * sizeof(NodeRank));
    for (int i = 0; i < n; i++) {
        ranks[i].node = i;
        ranks[i].rank = rold[i];
    }
    qsort(ranks, n, sizeof(NodeRank), compare_nodes);

    printf("Top 5 nodes:\n");
    for (int i = 0; i < 5; i++) {
        printf("  Rank %d: Node %d (%.4e)\n", i + 1, ranks[i].node, ranks[i].rank);
    }

    free(rold);
    free(rnew);
    free(ranks);
    return 0;
}
