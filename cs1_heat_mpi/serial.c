#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <string.h>

#define ALPHA 0.1
#define DEFAULT_N 1024
#define DEFAULT_T 500
#define DEFAULT_K 50

static void initGrid(double *g, int n) {
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            g[i * n + j] = 0.0;
    for (int j = 0; j < n; j++) {
        g[0 * n + j] = 100.0;
        g[(n - 1) * n + j] = 100.0;
    }
    for (int i = 0; i < n; i++) {
        g[i * n + 0] = 100.0;
        g[i * n + (n - 1)] = 100.0;
    }
}

static double stepGrid(double *cur, double *nxt, int n) {
    double maxDelta = 0.0;
    for (int i = 1; i < n - 1; i++) {
        for (int j = 1; j < n - 1; j++) {
            double val = cur[i * n + j] + ALPHA * (
                cur[(i - 1) * n + j] +
                cur[(i + 1) * n + j] +
                cur[i * n + (j - 1)] +
                cur[i * n + (j + 1)] -
                4.0 * cur[i * n + j]);
            nxt[i * n + j] = val;
            double d = fabs(val - cur[i * n + j]);
            if (d > maxDelta) maxDelta = d;
        }
    }
    for (int j = 0; j < n; j++) {
        nxt[0 * n + j] = cur[0 * n + j];
        nxt[(n - 1) * n + j] = cur[(n - 1) * n + j];
    }
    for (int i = 0; i < n; i++) {
        nxt[i * n + 0] = cur[i * n + 0];
        nxt[i * n + (n - 1)] = cur[i * n + (n - 1)];
    }
    return maxDelta;
}

int main(int argc, char **argv) {
    int N = DEFAULT_N;
    int T = DEFAULT_T;
    int K = DEFAULT_K;
    if (argc >= 2) N = atoi(argv[1]);
    if (argc >= 3) T = atoi(argv[2]);
    if (argc >= 4) K = atoi(argv[3]);

    double *cur = (double *)malloc(N * N * sizeof(double));
    double *nxt = (double *)malloc(N * N * sizeof(double));
    if (!cur || !nxt) { fprintf(stderr, "malloc failed\n"); return 1; }

    initGrid(cur, N);
    initGrid(nxt, N);

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    for (int t = 0; t < T; t++) {
        double delta = stepGrid(cur, nxt, N);
        double *tmp = cur; cur = nxt; nxt = tmp;
        if ((t + 1) % K == 0)
            printf("step %d maxDelta=%.6e\n", t + 1, delta);
    }

    clock_gettime(CLOCK_MONOTONIC, &t1);
    double elapsed = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;
    printf("N=%d T=%d time=%.4fs\n", N, T, elapsed);

    FILE *fp = fopen("serial_output.bin", "wb");
    if (fp) { fwrite(cur, sizeof(double), N * N, fp); fclose(fp); }

    free(cur); free(nxt);
    return 0;
}
