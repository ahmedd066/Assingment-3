#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>

int main(int argc, char *argv[]) {
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (size < 2) {
        if (rank == 0) printf("Ping-pong requires at least 2 ranks.\n");
        MPI_Finalize();
        return 1;
    }

    int trials = 1000;
    // 0-byte ping pong for latency alpha
    char dummy = 0;
    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();
    for (int i = 0; i < trials; i++) {
        if (rank == 0) {
            MPI_Send(&dummy, 0, MPI_BYTE, 1, 0, MPI_COMM_WORLD);
            MPI_Recv(&dummy, 0, MPI_BYTE, 1, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        } else if (rank == 1) {
            MPI_Recv(&dummy, 0, MPI_BYTE, 0, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Send(&dummy, 0, MPI_BYTE, 0, 0, MPI_COMM_WORLD);
        }
    }
    double alpha = (MPI_Wtime() - t0) / (2.0 * trials);

    // 4MB payload for bandwidth beta
    size_t bytes = 4 * 1024 * 1024;
    char *buf = (char *)malloc(bytes);
    trials = 100;
    MPI_Barrier(MPI_COMM_WORLD);
    double t1 = MPI_Wtime();
    for (int i = 0; i < trials; i++) {
        if (rank == 0) {
            MPI_Send(buf, bytes, MPI_BYTE, 1, 0, MPI_COMM_WORLD);
            MPI_Recv(buf, bytes, MPI_BYTE, 1, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        } else if (rank == 1) {
            MPI_Recv(buf, bytes, MPI_BYTE, 0, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Send(buf, bytes, MPI_BYTE, 0, 0, MPI_COMM_WORLD);
        }
    }
    double t_4mb = (MPI_Wtime() - t1) / (2.0 * trials);
    double beta = (t_4mb - alpha) / bytes;

    if (rank == 0) {
        printf("PINGPONG: alpha=%.8e s, beta=%.8e s/byte (Bandwidth=%.2f MB/s)\n",
               alpha, beta, (1.0 / beta) / (1024.0 * 1024.0));
    }

    free(buf);
    MPI_Finalize();
    return 0;
}
