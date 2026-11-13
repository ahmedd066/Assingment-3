#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <time.h>
#include <string.h>

#define DEFAULT_M   100000000LL
#define DEFAULT_S0  100.0
#define DEFAULT_K   100.0
#define DEFAULT_R   0.05
#define DEFAULT_SIG 0.2
#define DEFAULT_TT  1.0
#define SEED        42ULL

typedef struct { uint64_t state; uint64_t inc; } PcgState;

static void pcgSeed(PcgState *rng, uint64_t initState, uint64_t initSeq) {
    rng->state = 0u;
    rng->inc = (initSeq << 1u) | 1u;
    rng->state += initState;
    rng->state = rng->state * 6364136223846793005ULL + rng->inc;
}

static uint32_t pcgNext(PcgState *rng) {
    uint64_t old = rng->state;
    rng->state = old * 6364136223846793005ULL + rng->inc;
    uint32_t xor = (uint32_t)(((old >> 18u) ^ old) >> 27u);
    uint32_t rot = (uint32_t)(old >> 59u);
    return (xor >> rot) | (xor << ((-rot) & 31));
}

static double pcgDouble(PcgState *rng) {
    return (pcgNext(rng) >> 11) * (1.0 / (1ULL << 21));
}

static double boxMuller(PcgState *rng) {
    double u1, u2;
    do { u1 = pcgDouble(rng); } while (u1 == 0.0);
    u2 = pcgDouble(rng);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static double blackScholes(double S0, double K, double r, double sig, double T) {
    double d1 = (log(S0 / K) + (r + 0.5 * sig * sig) * T) / (sig * sqrt(T));
    double d2 = d1 - sig * sqrt(T);
    double nd1 = 0.5 * erfc(-d1 / sqrt(2.0));
    double nd2 = 0.5 * erfc(-d2 / sqrt(2.0));
    return S0 * nd1 - K * exp(-r * T) * nd2;
}

int main(int argc, char **argv) {
    long long M  = DEFAULT_M;
    double S0    = DEFAULT_S0;
    double K     = DEFAULT_K;
    double r     = DEFAULT_R;
    double sig   = DEFAULT_SIG;
    double T     = DEFAULT_TT;
    uint64_t seed = SEED;

    for (int i = 1; i < argc; i++) {
        if      (strcmp(argv[i], "-m")   == 0) M   = atoll(argv[++i]);
        else if (strcmp(argv[i], "-s0")  == 0) S0  = atof(argv[++i]);
        else if (strcmp(argv[i], "-k")   == 0) K   = atof(argv[++i]);
        else if (strcmp(argv[i], "-r")   == 0) r   = atof(argv[++i]);
        else if (strcmp(argv[i], "-sig") == 0) sig = atof(argv[++i]);
        else if (strcmp(argv[i], "-t")   == 0) T   = atof(argv[++i]);
        else if (strcmp(argv[i], "-seed")== 0) seed = (uint64_t)atoll(argv[++i]);
    }

    PcgState rng;
    pcgSeed(&rng, seed, 1ULL);

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    double sumPayoff = 0.0, sumSq = 0.0;
    double drift = (r - 0.5 * sig * sig) * T;
    double vol   = sig * sqrt(T);
    double disc  = exp(-r * T);

    for (long long i = 0; i < M; i++) {
        double z  = boxMuller(&rng);
        double ST = S0 * exp(drift + vol * z);
        double pay = ST > K ? ST - K : 0.0;
        sumPayoff += pay;
        sumSq     += pay * pay;
    }

    clock_gettime(CLOCK_MONOTONIC, &t1);
    double elapsed = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;

    double price = disc * sumPayoff / M;
    double var   = (sumSq / M - (sumPayoff / M) * (sumPayoff / M));
    double se    = disc * sqrt(var / M);
    double bsRef = blackScholes(S0, K, r, sig, T);

    printf("M=%lld S0=%.1f K=%.1f r=%.3f sig=%.3f T=%.1f seed=%lu\n",
           M, S0, K, r, sig, T, (unsigned long)seed);
    printf("MC_price=%.6f  stderr=%.6f  BS_price=%.6f  err=%.6f\n",
           price, se, bsRef, fabs(price - bsRef));
    printf("time=%.4fs  throughput=%.2f Mpaths/s\n",
           elapsed, M / elapsed / 1e6);

    FILE *fp = fopen("serial_result.txt", "w");
    if (fp) { fprintf(fp, "%.10f\n", price); fclose(fp); }

    return 0;
}
