#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <mpi.h>

#define ALPHA 0.1
#define DEFAULT_N 1024
#define DEFAULT_T 500
#define DEFAULT_K 50

typedef struct {
    int rank, nprocs;
    int N, T, K;
    int useCart;
    int useNonBlocking;
    MPI_Comm comm;
    int cartDims[2];
    int cartCoords[2];
    int neighbours[4];
    int rowStart, rowEnd, nLocalRows;
    int colStart, colEnd, nLocalCols;
} HeatCtx;

static void setupCart(HeatCtx *ctx) {
    int dims[2] = {0, 0};
    MPI_Dims_create(ctx->nprocs, 2, dims);
    int periods[2] = {0, 0};
    MPI_Cart_create(MPI_COMM_WORLD, 2, dims, periods, 1, &ctx->comm);
    MPI_Cart_coords(ctx->comm, ctx->rank, 2, ctx->cartCoords);
    ctx->cartDims[0] = dims[0];
    ctx->cartDims[1] = dims[1];
    MPI_Cart_shift(ctx->comm, 0, 1, &ctx->neighbours[0], &ctx->neighbours[1]);
    MPI_Cart_shift(ctx->comm, 1, 1, &ctx->neighbours[2], &ctx->neighbours[3]);
}

static void setup1D(HeatCtx *ctx) {
    ctx->comm = MPI_COMM_WORLD;
    ctx->cartDims[0] = ctx->nprocs;
    ctx->cartDims[1] = 1;
    ctx->cartCoords[0] = ctx->rank;
    ctx->cartCoords[1] = 0;
    ctx->neighbours[0] = (ctx->rank > 0) ? ctx->rank - 1 : MPI_PROC_NULL;
    ctx->neighbours[1] = (ctx->rank < ctx->nprocs - 1) ? ctx->rank + 1 : MPI_PROC_NULL;
    ctx->neighbours[2] = MPI_PROC_NULL;
    ctx->neighbours[3] = MPI_PROC_NULL;
}

static void computeLocalDomain(HeatCtx *ctx) {
    int baseRows = ctx->N / ctx->cartDims[0];
    int remRows  = ctx->N % ctx->cartDims[0];
    ctx->rowStart = ctx->cartCoords[0] * baseRows + (ctx->cartCoords[0] < remRows ? ctx->cartCoords[0] : remRows);
    ctx->nLocalRows = baseRows + (ctx->cartCoords[0] < remRows ? 1 : 0);
    ctx->rowEnd = ctx->rowStart + ctx->nLocalRows - 1;

    int baseCols = ctx->N / ctx->cartDims[1];
    int remCols  = ctx->N % ctx->cartDims[1];
    ctx->colStart = ctx->cartCoords[1] * baseCols + (ctx->cartCoords[1] < remCols ? ctx->cartCoords[1] : remCols);
    ctx->nLocalCols = baseCols + (ctx->cartCoords[1] < remCols ? 1 : 0);
    ctx->colEnd = ctx->colStart + ctx->nLocalCols - 1;
}

static void initLocalGrid(double *g, HeatCtx *ctx) {
    int rows = ctx->nLocalRows + 2;
    int cols = ctx->nLocalCols + 2;
    for (int i = 0; i < rows * cols; i++) g[i] = 0.0;
    for (int li = 1; li <= ctx->nLocalRows; li++) {
        int gi = ctx->rowStart + (li - 1);
        for (int lj = 1; lj <= ctx->nLocalCols; lj++) {
            int gj = ctx->colStart + (lj - 1);
            double v = 0.0;
            if (gi == 0 || gi == ctx->N - 1 || gj == 0 || gj == ctx->N - 1)
                v = 100.0;
            g[li * cols + lj] = v;
        }
    }
}

static void exchangeHalosBlocking(double *g, HeatCtx *ctx) {
    int cols = ctx->nLocalCols + 2;
    int rows = ctx->nLocalRows + 2;
    double *sendTop = (double *)malloc(cols * sizeof(double));
    double *sendBot = (double *)malloc(cols * sizeof(double));
    double *recvTop = (double *)malloc(cols * sizeof(double));
    double *recvBot = (double *)malloc(cols * sizeof(double));

    memcpy(sendTop, &g[1 * cols], cols * sizeof(double));
    memcpy(sendBot, &g[(rows - 2) * cols], cols * sizeof(double));

    MPI_Sendrecv(sendTop, cols, MPI_DOUBLE, ctx->neighbours[0], 0,
                 recvBot, cols, MPI_DOUBLE, ctx->neighbours[1], 0,
                 ctx->comm, MPI_STATUS_IGNORE);
    MPI_Sendrecv(sendBot, cols, MPI_DOUBLE, ctx->neighbours[1], 1,
                 recvTop, cols, MPI_DOUBLE, ctx->neighbours[0], 1,
                 ctx->comm, MPI_STATUS_IGNORE);

    if (ctx->neighbours[0] != MPI_PROC_NULL)
        memcpy(&g[0 * cols], recvTop, cols * sizeof(double));
    if (ctx->neighbours[1] != MPI_PROC_NULL)
        memcpy(&g[(rows - 1) * cols], recvBot, cols * sizeof(double));

    if (ctx->useCart) {
        double *sendLeft  = (double *)malloc(rows * sizeof(double));
        double *sendRight = (double *)malloc(rows * sizeof(double));
        double *recvLeft  = (double *)malloc(rows * sizeof(double));
        double *recvRight = (double *)malloc(rows * sizeof(double));
        for (int i = 0; i < rows; i++) {
            sendLeft[i]  = g[i * cols + 1];
            sendRight[i] = g[i * cols + (cols - 2)];
        }
        MPI_Sendrecv(sendLeft, rows, MPI_DOUBLE, ctx->neighbours[2], 2,
                     recvRight, rows, MPI_DOUBLE, ctx->neighbours[3], 2,
                     ctx->comm, MPI_STATUS_IGNORE);
        MPI_Sendrecv(sendRight, rows, MPI_DOUBLE, ctx->neighbours[3], 3,
                     recvLeft, rows, MPI_DOUBLE, ctx->neighbours[2], 3,
                     ctx->comm, MPI_STATUS_IGNORE);
        if (ctx->neighbours[2] != MPI_PROC_NULL)
            for (int i = 0; i < rows; i++) g[i * cols + 0] = recvLeft[i];
        if (ctx->neighbours[3] != MPI_PROC_NULL)
            for (int i = 0; i < rows; i++) g[i * cols + (cols - 1)] = recvRight[i];
        free(sendLeft); free(sendRight); free(recvLeft); free(recvRight);
    }
    free(sendTop); free(sendBot); free(recvTop); free(recvBot);
}

static double exchangeHalosNonBlocking(double *cur, double *nxt, HeatCtx *ctx) {
    int cols = ctx->nLocalCols + 2;
    int rows = ctx->nLocalRows + 2;
    MPI_Request reqs[8];
    int nReqs = 0;

    double *sendTop = (double *)malloc(cols * sizeof(double));
    double *sendBot = (double *)malloc(cols * sizeof(double));
    double *recvTop = (double *)malloc(cols * sizeof(double));
    double *recvBot = (double *)malloc(cols * sizeof(double));

    memcpy(sendTop, &cur[1 * cols], cols * sizeof(double));
    memcpy(sendBot, &cur[(rows - 2) * cols], cols * sizeof(double));

    if (ctx->neighbours[0] != MPI_PROC_NULL) {
        MPI_Isend(sendTop, cols, MPI_DOUBLE, ctx->neighbours[0], 0, ctx->comm, &reqs[nReqs++]);
        MPI_Irecv(recvTop, cols, MPI_DOUBLE, ctx->neighbours[0], 1, ctx->comm, &reqs[nReqs++]);
    }
    if (ctx->neighbours[1] != MPI_PROC_NULL) {
        MPI_Isend(sendBot, cols, MPI_DOUBLE, ctx->neighbours[1], 1, ctx->comm, &reqs[nReqs++]);
        MPI_Irecv(recvBot, cols, MPI_DOUBLE, ctx->neighbours[1], 0, ctx->comm, &reqs[nReqs++]);
    }

    double localMax = 0.0;
    for (int li = 2; li <= ctx->nLocalRows - 1; li++) {
        int gi = ctx->rowStart + (li - 1);
        for (int lj = 1; lj <= ctx->nLocalCols; lj++) {
            int gj = ctx->colStart + (lj - 1);
            if (gi == 0 || gi == ctx->N - 1 || gj == 0 || gj == ctx->N - 1) {
                nxt[li * cols + lj] = cur[li * cols + lj];
                continue;
            }
            double val = cur[li * cols + lj] + ALPHA * (
                cur[(li - 1) * cols + lj] +
                cur[(li + 1) * cols + lj] +
                cur[li * cols + (lj - 1)] +
                cur[li * cols + (lj + 1)] -
                4.0 * cur[li * cols + lj]);
            nxt[li * cols + lj] = val;
            double d = fabs(val - cur[li * cols + lj]);
            if (d > localMax) localMax = d;
        }
    }

    MPI_Waitall(nReqs, reqs, MPI_STATUSES_IGNORE);

    if (ctx->neighbours[0] != MPI_PROC_NULL)
        memcpy(&cur[0 * cols], recvTop, cols * sizeof(double));
    if (ctx->neighbours[1] != MPI_PROC_NULL)
        memcpy(&cur[(rows - 1) * cols], recvBot, cols * sizeof(double));

    free(sendTop); free(sendBot); free(recvTop); free(recvBot);

    for (int t = 0; t < 2; t++) {
        int li = (t == 0) ? 1 : ctx->nLocalRows;
        int gi = ctx->rowStart + (li - 1);
        for (int lj = 1; lj <= ctx->nLocalCols; lj++) {
            int gj = ctx->colStart + (lj - 1);
            if (gi == 0 || gi == ctx->N - 1 || gj == 0 || gj == ctx->N - 1) {
                nxt[li * cols + lj] = cur[li * cols + lj];
                continue;
            }
            double val = cur[li * cols + lj] + ALPHA * (
                cur[(li - 1) * cols + lj] +
                cur[(li + 1) * cols + lj] +
                cur[li * cols + (lj - 1)] +
                cur[li * cols + (lj + 1)] -
                4.0 * cur[li * cols + lj]);
            nxt[li * cols + lj] = val;
            double d = fabs(val - cur[li * cols + lj]);
            if (d > localMax) localMax = d;
        }
    }
    return localMax;
}

static double computeInterior(double *cur, double *nxt, HeatCtx *ctx) {
    int cols = ctx->nLocalCols + 2;
    double localMax = 0.0;
    for (int li = 1; li <= ctx->nLocalRows; li++) {
        int gi = ctx->rowStart + (li - 1);
        for (int lj = 1; lj <= ctx->nLocalCols; lj++) {
            int gj = ctx->colStart + (lj - 1);
            if (gi == 0 || gi == ctx->N - 1 || gj == 0 || gj == ctx->N - 1) {
                nxt[li * cols + lj] = cur[li * cols + lj];
                continue;
            }
            double val = cur[li * cols + lj] + ALPHA * (
                cur[(li - 1) * cols + lj] +
                cur[(li + 1) * cols + lj] +
                cur[li * cols + (lj - 1)] +
                cur[li * cols + (lj + 1)] -
                4.0 * cur[li * cols + lj]);
            nxt[li * cols + lj] = val;
            double d = fabs(val - cur[li * cols + lj]);
            if (d > localMax) localMax = d;
        }
    }
    return localMax;
}


int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);

    HeatCtx ctx;
    MPI_Comm_rank(MPI_COMM_WORLD, &ctx.rank);
    MPI_Comm_size(MPI_COMM_WORLD, &ctx.nprocs);

    ctx.N = DEFAULT_N;
    ctx.T = DEFAULT_T;
    ctx.K = DEFAULT_K;
    ctx.useCart = 0;
    ctx.useNonBlocking = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) ctx.N = atoi(argv[++i]);
        else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) ctx.T = atoi(argv[++i]);
        else if (strcmp(argv[i], "-k") == 0 && i + 1 < argc) ctx.K = atoi(argv[++i]);
        else if (strcmp(argv[i], "-cart") == 0) ctx.useCart = 1;
        else if (strcmp(argv[i], "-nonblocking") == 0) ctx.useNonBlocking = 1;
    }

    if (ctx.useCart) setupCart(&ctx);
    else setup1D(&ctx);

    computeLocalDomain(&ctx);

    int cols = ctx.nLocalCols + 2;
    int rows = ctx.nLocalRows + 2;
    double *cur = (double *)calloc(rows * cols, sizeof(double));
    double *nxt = (double *)calloc(rows * cols, sizeof(double));
    initLocalGrid(cur, &ctx);
    initLocalGrid(nxt, &ctx);

    MPI_Barrier(ctx.comm);
    double tStart = MPI_Wtime();

    for (int step = 0; step < ctx.T; step++) {
        double localMax, globalMax;

        if (ctx.useNonBlocking) {
            localMax = exchangeHalosNonBlocking(cur, nxt, &ctx);
        } else {
            exchangeHalosBlocking(cur, &ctx);
            localMax = computeInterior(cur, nxt, &ctx);
        }

        double *tmp = cur; cur = nxt; nxt = tmp;

        if ((step + 1) % ctx.K == 0) {
            MPI_Allreduce(&localMax, &globalMax, 1, MPI_DOUBLE, MPI_MAX, ctx.comm);
            if (ctx.rank == 0)
                printf("step %d maxDelta=%.6e\n", step + 1, globalMax);
        }
    }

    MPI_Barrier(ctx.comm);
    double tEnd = MPI_Wtime();

    double localTime = tEnd - tStart;
    double maxTime;
    MPI_Reduce(&localTime, &maxTime, 1, MPI_DOUBLE, MPI_MAX, 0, ctx.comm);

    if (ctx.rank == 0) {
        printf("N=%d T=%d nprocs=%d cart=%d nonblocking=%d time=%.4fs\n",
               ctx.N, ctx.T, ctx.nprocs, ctx.useCart, ctx.useNonBlocking, maxTime);
    }

    int meta[4] = {ctx.rowStart, ctx.colStart, ctx.nLocalRows, ctx.nLocalCols};
    int *allMeta = NULL;
    if (ctx.rank == 0) allMeta = (int *)malloc(4 * ctx.nprocs * sizeof(int));
    MPI_Gather(meta, 4, MPI_INT, allMeta, 4, MPI_INT, 0, ctx.comm);

    int sendCount = ctx.nLocalRows * ctx.nLocalCols;
    int *recvCounts = NULL, *displs = NULL;
    if (ctx.rank == 0) {
        recvCounts = (int *)malloc(ctx.nprocs * sizeof(int));
        displs     = (int *)malloc(ctx.nprocs * sizeof(int));
    }
    MPI_Gather(&sendCount, 1, MPI_INT, recvCounts, 1, MPI_INT, 0, ctx.comm);
    if (ctx.rank == 0) {
        displs[0] = 0;
        for (int i = 1; i < ctx.nprocs; i++)
            displs[i] = displs[i - 1] + recvCounts[i - 1];
    }

    double *allData = NULL;
    int totalSend = 0;
    if (ctx.rank == 0) {
        for (int i = 0; i < ctx.nprocs; i++) totalSend += recvCounts[i];
        allData = (double *)malloc(totalSend * sizeof(double));
    }

    double *localFlat = (double *)malloc(sendCount * sizeof(double));
    int idx = 0;
    for (int li = 1; li <= ctx.nLocalRows; li++)
        for (int lj = 1; lj <= ctx.nLocalCols; lj++)
            localFlat[idx++] = cur[li * cols + lj];

    MPI_Gatherv(localFlat, sendCount, MPI_DOUBLE,
                allData, recvCounts, displs, MPI_DOUBLE,
                0, ctx.comm);

    if (ctx.rank == 0) {
        double *gathered = (double *)malloc((long)ctx.N * ctx.N * sizeof(double));
        int offset = 0;
        for (int r = 0; r < ctx.nprocs; r++) {
            int rs = allMeta[r * 4 + 0];
            int cs = allMeta[r * 4 + 1];
            int nr = allMeta[r * 4 + 2];
            int nc = allMeta[r * 4 + 3];
            for (int i = 0; i < nr; i++)
                for (int j = 0; j < nc; j++)
                    gathered[(rs + i) * ctx.N + (cs + j)] = allData[offset + i * nc + j];
            offset += nr * nc;
        }
        FILE *fp = fopen("parallel_output.bin", "wb");
        if (fp) { fwrite(gathered, sizeof(double), ctx.N * ctx.N, fp); fclose(fp); }
        free(gathered); free(allData); free(allMeta); free(recvCounts); free(displs);
    }

    free(localFlat); free(cur); free(nxt);
    if (ctx.useCart) MPI_Comm_free(&ctx.comm);
    MPI_Finalize();
    return 0;
}
