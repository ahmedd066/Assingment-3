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
    if (argc < 3) { printf("usage: %s L k\n", argv[0]); return 1; }
    uint64_t L = strtoull(argv[1], NULL, 10);
    int k = atoi(argv[2]);

    /* 1. allocate sequence: L bytes, each 0..3 */
    uint8_t *seq = malloc(L);
    if (seq == NULL) { printf("malloc failed\n"); return 1; }

    /* 2. generate sequence (timed, but NOT part of the main timing) */
    double t0 = omp_get_wtime();
    for (uint64_t i = 0; i < L; i++) seq[i] = next_rand() & 3;
    double gen_time = omp_get_wtime() - t0;

    /* 3. allocate histogram: 4^k bins, zeroed */
    uint64_t bins = 1ULL << (2 * k);
    uint32_t *hist = calloc(bins, sizeof(uint32_t));
    if (hist == NULL) { printf("calloc failed\n"); return 1; }
    uint64_t mask = bins - 1;
    int nthreads = omp_get_max_threads();
    uint32_t *priv = calloc((size_t)nthreads * bins, sizeof(uint32_t));
    if (priv == NULL) { printf("calloc priv failed\n"); return 1; }
    /* 4. the counting loop (THIS is what you time) */
    t0 = omp_get_wtime();
    uint64_t n = L - k + 1;               /* number of k-mers = number of start positions */

    #pragma omp parallel
    {
        int tid = omp_get_thread_num();
        int nt  = omp_get_num_threads();
        uint64_t begin = (uint64_t)tid * n / nt;
        uint64_t end   = (uint64_t)(tid + 1) * n / nt;
        uint32_t *my_hist = priv + (size_t)tid * bins;
        uint64_t idx = 0;

        /* warm-up: load the first k-1 bases of this chunk, NO counting */
        for (uint64_t i = begin; i < begin + k - 1; i++)
            idx = ((idx << 2) | seq[i]) & mask;

        /* main loop: each s is a start position owned by exactly this thread */
        for (uint64_t s = begin; s < end; s++) {
                        idx = ((idx << 2) | seq[s + k - 1]) & mask;
            my_hist[idx]++;
        }
    }

    /* merge the private histograms into hist (this is timed: it is a real cost) */
    #pragma omp parallel for
    for (uint64_t i = 0; i < bins; i++) {
        uint32_t sum = 0;
        for (int t = 0; t < nthreads; t++) sum += priv[(size_t)t * bins + i];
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
