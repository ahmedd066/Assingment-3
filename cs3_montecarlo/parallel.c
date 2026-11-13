#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <time.h>
#include <string.h>
#include <omp.h>

#define DEFAULT_M    100000000LL
#define DEFAULT_S0   100.0
#define DEFAULT_K    100.0
#define DEFAULT_R    0.05
#define DEFAULT_SIG  0.2
#define DEFAULT_TT   1.0
#define SEED         42ULL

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

static double runParallelCorrect(long long M, double S0, double K, double r,
                                  double sig, double T, uint64_t seed,
                                  int nThreads, double *seOut) {
    double drift = (r - 0.5 * sig * sig) * T;
    double vol   = sig * sqrt(T);
    double disc  = exp(-r * T);

    double totalSum = 0.0, totalSq = 0.0;

    #pragma omp parallel num_threads(nThreads) reduction(+:totalSum,totalSq)
    {
        int tid = omp_get_thread_num();
        int nt  = omp_get_num_threads();

        PcgState rng;
        pcgSeed(&rng, seed + (uint64_t)tid, (uint64_t)(tid + 1));

        long long lo = (long long)tid * (M / nt) + (tid < M % nt ? tid : M % nt);
        long long hi = lo + M / nt + (tid < M % nt ? 1 : 0);

        double localSum = 0.0, localSq = 0.0;
        for (long long i = lo; i < hi; i++) {
            double z  = boxMuller(&rng);
            double ST = S0 * exp(drift + vol * z);
            double pay = ST > K ? ST - K : 0.0;
            localSum += pay;
            localSq  += pay * pay;
        }
        totalSum += localSum;
        totalSq  += localSq;
    }

    double price = disc * totalSum / M;
    double var   = totalSq / M - (totalSum / M) * (totalSum / M);
    *seOut = disc * sqrt(var / M);
    return price;
}

static double runSharedRng(long long M, double S0, double K, double r,
                            double sig, double T, uint64_t seed, int nThreads) {
    double drift = (r - 0.5 * sig * sig) * T;
    double vol   = sig * sqrt(T);
    double disc  = exp(-r * T);

    PcgState sharedRng;
    pcgSeed(&sharedRng, seed, 1ULL);
    double totalSum = 0.0;

    #pragma omp parallel num_threads(nThreads) reduction(+:totalSum)
    {
        long long share = M / nThreads;
        double localSum = 0.0;
        for (long long i = 0; i < share; i++) {
            double z;
            #pragma omp critical
            { z = boxMuller(&sharedRng); }
            double ST  = S0 * exp(drift + vol * z);
            double pay = ST > K ? ST - K : 0.0;
            localSum  += pay;
        }
        totalSum += localSum;
    }
    return disc * totalSum / M;
}

int main(int argc, char **argv) {
    long long M  = DEFAULT_M;
    double S0    = DEFAULT_S0;
    double K     = DEFAULT_K;
    double r     = DEFAULT_R;
    double sig   = DEFAULT_SIG;
    double T     = DEFAULT_TT;
    uint64_t seed = SEED;
    int nThreads = 0;
    int demoShared = 0;

    for (int i = 1; i < argc; i++) {
        if      (strcmp(argv[i], "-m")      == 0) M        = atoll(argv[++i]);
        else if (strcmp(argv[i], "-s0")     == 0) S0       = atof(argv[++i]);
        else if (strcmp(argv[i], "-k")      == 0) K        = atof(argv[++i]);
        else if (strcmp(argv[i], "-r")      == 0) r        = atof(argv[++i]);
        else if (strcmp(argv[i], "-sig")    == 0) sig      = atof(argv[++i]);
        else if (strcmp(argv[i], "-t")      == 0) T        = atof(argv[++i]);
        else if (strcmp(argv[i], "-seed")   == 0) seed     = (uint64_t)atoll(argv[++i]);
        else if (strcmp(argv[i], "-nt")     == 0) nThreads = atoi(argv[++i]);
        else if (strcmp(argv[i], "-shared") == 0) demoShared = 1;
    }

    if (nThreads <= 0) nThreads = omp_get_max_threads();

    double bsRef = blackScholes(S0, K, r, sig, T);

    if (demoShared) {
        double t0 = omp_get_wtime();
        double priceShared = runSharedRng(M / 10, S0, K, r, sig, T, seed, nThreads);
        double t1 = omp_get_wtime();
        printf("[shared RNG demo] price=%.6f  time=%.4fs\n",
               priceShared, t1 - t0);
        printf("[note: serialized by omp critical — slow; also correlated streams]\n");
        return 0;
    }

    double t0 = omp_get_wtime();
    double se;
    double price = runParallelCorrect(M, S0, K, r, sig, T, seed, nThreads, &se);
    double t1 = omp_get_wtime();
    double elapsed = t1 - t0;

    printf("M=%lld S0=%.1f K=%.1f r=%.3f sig=%.3f T=%.1f seed=%lu nthreads=%d\n",
           M, S0, K, r, sig, T, (unsigned long)seed, nThreads);
    printf("MC_price=%.6f  stderr=%.6f  BS_price=%.6f  err=%.6f\n",
           price, se, bsRef, fabs(price - bsRef));
    printf("time=%.4fs  throughput=%.2f Mpaths/s\n",
           elapsed, M / elapsed / 1e6);

    FILE *fp = fopen("parallel_result.txt", "w");
    if (fp) { fprintf(fp, "%.10f\n", price); fclose(fp); }

    return 0;
}
