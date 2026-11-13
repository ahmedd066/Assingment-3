#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: verify <serial.bin> <parallel.bin> <N>\n");
        return 1;
    }
    int N = atoi(argv[3]);
    long total = (long)N * N;

    double *a = (double *)malloc(total * sizeof(double));
    double *b = (double *)malloc(total * sizeof(double));

    FILE *fa = fopen(argv[1], "rb");
    FILE *fb = fopen(argv[2], "rb");
    if (!fa || !fb) { fprintf(stderr, "cannot open files\n"); return 1; }

    if (fread(a, sizeof(double), total, fa) != (size_t)total) {
        fprintf(stderr, "Error: Failed to read expected elements from file A\n");
        return 1;
    }

    if (fread(b, sizeof(double), total, fb) != (size_t)total) {
        fprintf(stderr, "Error: Failed to read expected elements from file B\n");
        return 1;
    }


    fclose(fa); fclose(fb);

    double maxErr = 0.0, sumErr = 0.0;
    for (long i = 0; i < total; i++) {
        double d = fabs(a[i] - b[i]);
        if (d > maxErr) maxErr = d;
        sumErr += d;
    }
    printf("max_abs_err=%.3e  mean_abs_err=%.3e  tol=1e-10  PASS=%s\n",
           maxErr, sumErr / total, maxErr < 1e-10 ? "YES" : "NO");
    free(a); free(b);
    return (maxErr < 1e-10) ? 0 : 1;
}
