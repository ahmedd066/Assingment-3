#include "graph.h"
int main(int argc, char **argv) {
    Graph g = load_graph(argv[1]);
    uint32_t maxout = 0, dangling = 0;
    uint64_t maxin = 0;
    for (uint32_t u = 0; u < g.n; u++) {
        if (g.outdeg[u] > maxout) maxout = g.outdeg[u];
        if (g.outdeg[u] == 0) dangling++;
        uint64_t d = g.in_off[u + 1] - g.in_off[u];
        if (d > maxin) maxin = d;
    }
    printf("n=%u m=%llu\n", g.n, (unsigned long long)g.m);
    printf("max_out=%u max_in=%llu dangling=%u\n", maxout, (unsigned long long)maxin, dangling);
    printf("out_off[n]=%llu in_off[n]=%llu\n",
           (unsigned long long)g.out_off[g.n], (unsigned long long)g.in_off[g.n]);
    return 0;
}
