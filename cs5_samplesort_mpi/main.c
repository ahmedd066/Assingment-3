#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <mpi.h>

int cmp_uint32(const void *a, const void *b) {
    uint32_t va = *(const uint32_t *)a;
    uint32_t vb = *(const uint32_t *)b;
    if (va < vb) return -1;
    if (va > vb) return 1;
    return 0;
}

// Simple xorshift generator for fast deterministic key generation
uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

void generate_data(uint32_t *arr, size_t n_local, int rank, int dist_type) {
    uint32_t seed = 1337 + rank * 997;
    for (size_t i = 0; i < n_local; i++) {
        uint32_t val = xorshift32(&seed);
        if (dist_type == 1) { // Skewed / Heavy duplicates distribution
            val = val % 10000;
        }
        arr[i] = val;
    }
}

int main(int argc, char *argv[]) {
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    size_t N = 100000000; // 10^8 elements default
    int dist_type = 0;   // 0: Uniform, 1: Skewed

    if (argc > 1) N = atol(argv[1]);
    if (argc > 2) dist_type = atoi(argv[2]);

    size_t n_local = N / size;
    uint32_t *local_data = (uint32_t *)malloc(n_local * sizeof(uint32_t));
    generate_data(local_data, n_local, rank, dist_type);

    MPI_Barrier(MPI_COMM_WORLD);
    double t_total_start = MPI_Wtime();

    // PHASE 1: Local Sort
    double t0 = MPI_Wtime();
    qsort(local_data, n_local, sizeof(uint32_t), cmp_uint32);
    double t_local_sort = MPI_Wtime() - t0;

    // PHASE 2: Sampling & Splitter Selection
    double t1 = MPI_Wtime();
    uint32_t *local_samples = (uint32_t *)malloc((size - 1) * sizeof(uint32_t));
    for (int i = 0; i < size - 1; i++) {
        size_t idx = (size_t)(i + 1) * n_local / size;
        local_samples[i] = local_data[idx];
    }

    uint32_t *all_samples = NULL;
    if (rank == 0) {
        all_samples = (uint32_t *)malloc(size * (size - 1) * sizeof(uint32_t));
    }

    MPI_Gather(local_samples, size - 1, MPI_UINT32_T,
               all_samples, size - 1, MPI_UINT32_T,
               0, MPI_COMM_WORLD);

    uint32_t *splitters = (uint32_t *)malloc((size - 1) * sizeof(uint32_t));
    if (rank == 0) {
        qsort(all_samples, size * (size - 1), sizeof(uint32_t), cmp_uint32);
        for (int i = 0; i < size - 1; i++) {
            splitters[i] = all_samples[(i + 1) * (size - 1)];
        }
        free(all_samples);
    }
    free(local_samples);

    MPI_Bcast(splitters, size - 1, MPI_UINT32_T, 0, MPI_COMM_WORLD);
    double t_sampling = MPI_Wtime() - t1;

    // PHASE 3: Bucket Partitioning
    double t2 = MPI_Wtime();
    int *send_counts = (int *)calloc(size, sizeof(int));
    int *send_displs = (int *)calloc(size, sizeof(int));

    size_t curr_bucket = 0;
    for (size_t i = 0; i < n_local; i++) {
        while (curr_bucket < (size_t)(size - 1) && local_data[i] > splitters[curr_bucket]) {
            curr_bucket++;
        }
        send_counts[curr_bucket]++;
    }
    free(splitters);

    send_displs[0] = 0;
    for (int i = 1; i < size; i++) {
        send_displs[i] = send_displs[i - 1] + send_counts[i - 1];
    }

    // PHASE 4: MPI_Alltoall & MPI_Alltoallv Communication
    int *recv_counts = (int *)malloc(size * sizeof(int));
    int *recv_displs = (int *)malloc(size * sizeof(int));

    MPI_Alltoall(send_counts, 1, MPI_INT, recv_counts, 1, MPI_INT, MPI_COMM_WORLD);

    recv_displs[0] = 0;
    for (int i = 1; i < size; i++) {
        recv_displs[i] = recv_displs[i - 1] + recv_counts[i - 1];
    }

    size_t total_recv = recv_displs[size - 1] + recv_counts[size - 1];
    uint32_t *recv_buf = (uint32_t *)malloc((total_recv > 0 ? total_recv : 1) * sizeof(uint32_t));

    MPI_Alltoallv(local_data, send_counts, send_displs, MPI_UINT32_T,
                  recv_buf, recv_counts, recv_displs, MPI_UINT32_T,
                  MPI_COMM_WORLD);
    double t_comm = MPI_Wtime() - t2;

    free(local_data);
    free(send_counts);
    free(send_displs);
    free(recv_counts);
    free(recv_displs);

    // PHASE 5: Final Local Sort
    double t3 = MPI_Wtime();
    qsort(recv_buf, total_recv, sizeof(uint32_t), cmp_uint32);
    double t_final_sort = MPI_Wtime() - t3;

    MPI_Barrier(MPI_COMM_WORLD);
    double t_total = MPI_Wtime() - t_total_start;

    // Phase max reduced times across ranks
    double max_t_total, max_t_local, max_t_sample, max_t_comm, max_t_final;
    MPI_Reduce(&t_total, &max_t_total, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t_local_sort, &max_t_local, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t_sampling, &max_t_sample, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t_comm, &max_t_comm, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&t_final_sort, &max_t_final, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    // Load Imbalance Verification
    double recv_count_d = (double)total_recv;
    double max_recv, sum_recv;
    MPI_Reduce(&recv_count_d, &max_recv, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&recv_count_d, &sum_recv, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);

    // Correctness Neighbor Verification
    uint32_t local_min = (total_recv > 0) ? recv_buf[0] : UINT32_MAX;
    uint32_t local_max = (total_recv > 0) ? recv_buf[total_recv - 1] : 0;
    uint32_t prev_max = 0;

    if (rank > 0) {
        MPI_Recv(&prev_max, 1, MPI_UINT32_T, rank - 1, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }
    if (rank < size - 1) {
        MPI_Send(&local_max, 1, MPI_UINT32_T, rank + 1, 0, MPI_COMM_WORLD);
    }

    int local_order_ok = 1;
    if (rank > 0 && total_recv > 0 && prev_max > local_min) {
        local_order_ok = 0;
    }
    int global_order_ok = 0;
    MPI_Reduce(&local_order_ok, &global_order_ok, 1, MPI_INT, MPI_BAND, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        double mean_recv = sum_recv / size;
        double max_mean_ratio = max_recv / mean_recv;
        printf("CS5_RESULT,dist=%d,p=%d,N=%lu,total=%.5f,local_sort=%.5f,sample=%.5f,comm=%.5f,final_sort=%.5f,max_mean=%.4f,verified=%s\n",
               dist_type, size, N, max_t_total, max_t_local, max_t_sample, max_t_comm, max_t_final,
               max_mean_ratio, (global_order_ok && (size_t)sum_recv == N) ? "PASSED" : "FAILED");
    }

    free(recv_buf);
    MPI_Finalize();
    return 0;
}
