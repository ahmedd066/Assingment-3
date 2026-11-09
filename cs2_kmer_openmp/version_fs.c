#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <omp.h>

/* ---- tiny random generator (xorshift64), fixed seed ---- */
static uint64_t state = 88172645463325252ULL;
static inline uint64_t next_rand(void) {
    uint64_t x = state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    state = x;
    return x;
}

int main(int argc, char **argv) {
    if (argc < 4) { printf("usage: %s L k stride\n", argv[0]); return 1; }
    uint64_t L = strtoull(argv[1], NULL, 10);
    int k = atoi(argv[2]);
    int stride = atoi(argv[3]);   /* uint32 entries between thread histograms */

    uint64_t bins = 1ULL << (2 * k);
    if ((uint64_t)stride < bins) { printf("stride must be >= 4^k (%llu)\n", (unsigned long long)bins); return 1; }

    /* 1. allocate sequence */
    uint8_t *seq = malloc(L);
    if (seq == NULL) { printf("malloc failed\n"); return 1; }

    /* 2. generate sequence (not part of the main timing) */
    double t0 = omp_get_wtime();
    for (uint64_t i = 0; i < L; i++) seq[i] = next_rand() & 3;
    double gen_time = omp_get_wtime() - t0;

    /* 3. final histogram + per-thread histograms laid out 'stride' entries apart */
    uint32_t *hist = calloc(bins, sizeof(uint32_t));
    if (hist == NULL) { printf("calloc failed\n"); return 1; }
    uint64_t mask = bins - 1;

    int nthreads = omp_get_max_threads();
    uint32_t *priv = NULL;
    if (posix_memalign((void **)&priv, 64, (size_t)nthreads * stride * sizeof(uint32_t)) != 0) {
        printf("alloc priv failed\n"); return 1;
    }
    for (size_t q = 0; q < (size_t)nthreads * stride; q++) priv[q] = 0;

    /* 4. the counting loop (THIS is what you time) */
    t0 = omp_get_wtime();
    uint64_t n = L - k + 1;

    #pragma omp parallel
    {
        int tid = omp_get_thread_num();
        int nt  = omp_get_num_threads();
        uint64_t begin = (uint64_t)tid * n / nt;
        uint64_t end   = (uint64_t)(tid + 1) * n / nt;
        uint32_t *my_hist = priv + (size_t)tid * stride;
        uint64_t idx = 0;

        /* warm-up: first k-1 bases of this chunk, no counting */
        for (uint64_t i = begin; i < begin + k - 1; i++)
            idx = ((idx << 2) | seq[i]) & mask;

        for (uint64_t s = begin; s < end; s++) {
            idx = ((idx << 2) | seq[s + k - 1]) & mask;
            my_hist[idx]++;
        }
    }

    /* merge (timed) */
    #pragma omp parallel for
    for (uint64_t i = 0; i < bins; i++) {
        uint32_t sum = 0;
        for (int t = 0; t < nthreads; t++) sum += priv[(size_t)t * stride + i];
        hist[i] = sum;
    }
    double count_time = omp_get_wtime() - t0;

    /* 5. checks */
    uint64_t total = 0, checksum = 0;
    for (uint64_t i = 0; i < bins; i++) {
        total += hist[i];
        checksum += (uint64_t)hist[i] * (i + 1);
    }

    printf("threads=%d\n", omp_get_max_threads());
    printf("stride=%d\n", stride);
    printf("L=%llu k=%d\n", (unsigned long long)L, k);
    printf("total=%llu expected=%llu\n", (unsigned long long)total,
           (unsigned long long)(L - k + 1));
    printf("checksum=%llu\n", (unsigned long long)checksum);
    printf("gen_time=%.4f s  count_time=%.4f s\n", gen_time, count_time);

    free(seq);
    free(hist);
    free(priv);
    return 0;
}
