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

    /* 4. the counting loop (THIS is what you time) */
    t0 = omp_get_wtime();
        #pragma omp parallel for
    for (uint64_t s = 0; s < L - k + 1; s++) {
        uint64_t idx = 0;
        for (int j = 0; j < k; j++) idx = ((idx << 2) | seq[s + j]) & mask;
   #pragma omp atomic
 hist[idx]++;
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
    return 0;
}
