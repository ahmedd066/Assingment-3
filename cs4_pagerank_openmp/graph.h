#ifndef GRAPH_H
#define GRAPH_H
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    uint32_t n;          /* number of nodes (max id + 1) */
    uint64_t m;          /* number of edges */
    uint64_t *out_off;   /* size n+1 */
    uint32_t *out_adj;   /* size m: destinations, grouped by source */
    uint64_t *in_off;    /* size n+1 */
    uint32_t *in_adj;    /* size m: sources, grouped by destination */
    uint32_t *outdeg;    /* size n */
} Graph;

static Graph load_graph(const char *path) {
    Graph g;
    FILE *f = fopen(path, "r");
    if (!f) { printf("cannot open %s\n", path); exit(1); }

    /* pass 1: read edges, skip '#' lines, find max id */
    uint64_t cap = 6000000, m = 0;
    uint32_t *src = malloc(cap * sizeof(uint32_t));
    uint32_t *dst = malloc(cap * sizeof(uint32_t));
    char line[256];
    uint32_t maxid = 0;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        unsigned a, b;
        if (sscanf(line, "%u %u", &a, &b) != 2) continue;
        if (m == cap) {
            cap *= 2;
            src = realloc(src, cap * sizeof(uint32_t));
            dst = realloc(dst, cap * sizeof(uint32_t));
        }
        src[m] = a; dst[m] = b; m++;
        if (a > maxid) maxid = a;
        if (b > maxid) maxid = b;
    }
    fclose(f);

    g.n = maxid + 1;
    g.m = m;
    g.out_off = calloc(g.n + 1, sizeof(uint64_t));
    g.in_off  = calloc(g.n + 1, sizeof(uint64_t));
    g.out_adj = malloc(m * sizeof(uint32_t));
    g.in_adj  = malloc(m * sizeof(uint32_t));
    g.outdeg  = calloc(g.n, sizeof(uint32_t));
    uint64_t *pos = malloc((g.n + 1) * sizeof(uint64_t));

    /* ---- OUT-CSR (counting sort by source) ---- */
    /* TODO 1: count: for each edge e, out_off[src[e] + 1]++ */
    for (uint64_t e = 0; e < m; e++) g.out_off[src[e] + 1]++;
    /* TODO 2: prefix sum: for i in 0..n-1, out_off[i+1] += out_off[i] */
for (uint32_t i = 0; i < g.n; i++) g.out_off[i+1] += g.out_off[i];
    /* TODO 3: fill: copy out_off into pos[]; for each edge e,
               out_adj[pos[src[e]]++] = dst[e] */
memcpy(pos, g.out_off, (g.n + 1) * sizeof(uint64_t));
for (uint64_t e = 0; e < m; e++) g.out_adj[ pos[src[e]]++ ] = dst[e];
    /* ---- IN-CSR (same idea, swap roles of src and dst) ---- */
    /* TODO 4: do the count, prefix sum and fill for in_off / in_adj:
               count in_off[dst[e] + 1]++ ; in_adj[pos[dst[e]]++] = src[e] */
    for (uint64_t e = 0; e < m; e++) g.in_off[dst[e] + 1]++;

    for (uint32_t i = 0; i < g.n; i++) g.in_off[i + 1] += g.in_off[i];

    memcpy(pos, g.in_off, (g.n + 1) * sizeof(uint64_t));
    for (uint64_t e = 0; e < m; e++) g.in_adj[pos[dst[e]]++] = src[e];
    for (uint32_t u = 0; u < g.n; u++)
        g.outdeg[u] = (uint32_t)(g.out_off[u + 1] - g.out_off[u]);

    free(pos); free(src); free(dst);
    return g;
}
#endif
