#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <omp.h>

uint32_t *hist;

int main(int argc, char *argv[]) {
    size_t L = 100000000;
    int k = 8;
    if (argc > 1) k = atoi(argv[1]);

    size_t num_bins = 1UL << (2 * k);
    hist = (uint32_t *)calloc(num_bins, sizeof(uint32_t));

    char *seq = (char *)malloc(L);
    uint32_t seed = 1337;
    for (size_t i = 0; i < L; i++) {
        seed = seed * 1664525 + 1013904223;
        seq[i] = "ACGT"[seed % 4];
    }

    double t0 = omp_get_wtime();

    #pragma omp parallel
    {
        int tid = omp_get_thread_num();
        int num_th = omp_get_num_threads();
        size_t chunk = L / num_th;
        size_t start = tid * chunk;
        size_t end = (tid == num_th - 1) ? L : (tid + 1) * chunk;

        if (start < (size_t)(k - 1)) start = k - 1;

        uint64_t mask = (1UL << (2 * k)) - 1;
        uint64_t val = 0;

        size_t init_start = (start >= (size_t)(k - 1)) ? start - (k - 1) : 0;
        for (size_t i = init_start; i < start; i++) {
            char base = seq[i];
            uint64_t code = (base == 'A') ? 0 : (base == 'C') ? 1 : (base == 'G') ? 2 : 3;
            val = ((val << 2) | code) & mask;
        }

        for (size_t i = start; i < end; i++) {
            char base = seq[i];
            uint64_t code = (base == 'A') ? 0 : (base == 'C') ? 1 : (base == 'G') ? 2 : 3;
            val = ((val << 2) | code) & mask;
            #pragma omp atomic
            hist[val]++;
        }
    }

    double elapsed = omp_get_wtime() - t0;
    uint64_t total = 0;
    for (size_t i = 0; i < num_bins; i++) total += hist[i];

    printf("Version B2 (Rolling Atomic, k=%d): time = %.4f s, total = %lu\n", k, elapsed, total);

    free(seq);
    free(hist);
    return 0;
}
