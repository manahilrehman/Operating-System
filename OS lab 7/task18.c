#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

/*
 * Task 18: Multi-Core Scalability on CPU-Bound Workloads
 * Objective: Quantify wall-clock speedup of compute-intensive tasks across 1:N versus 1:1 models.
 * Concept: Amdahl's Law and the inability of a single kernel process (1:N) to utilize multiple CPU cores.
 */

#define MATRIX_DIM 400
#define NUM_WORKERS 4

static double A[MATRIX_DIM][MATRIX_DIM];
static double B[MATRIX_DIM][MATRIX_DIM];
static double C_ult[MATRIX_DIM][MATRIX_DIM];
static double C_klt[MATRIX_DIM][MATRIX_DIM];

typedef struct {
    int start_row;
    int end_row;
    int is_klt;
} MatrixTaskArg;

static inline double get_elapsed_seconds(struct timespec start, struct timespec end) {
    return (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
}

void init_matrices(void) {
    for (int i = 0; i < MATRIX_DIM; i++) {
        for (int j = 0; j < MATRIX_DIM; j++) {
            A[i][j] = (double)(i + j) * 0.001;
            B[i][j] = (double)(i - j) * 0.001;
        }
    }
}

void matrix_multiply_subsegment(int start_row, int end_row, double out[MATRIX_DIM][MATRIX_DIM]) {
    for (int i = start_row; i < end_row; i++) {
        for (int j = 0; j < MATRIX_DIM; j++) {
            double sum = 0.0;
            for (int k = 0; k < MATRIX_DIM; k++) {
                sum += A[i][k] * B[k][j];
            }
            out[i][j] = sum;
        }
    }
}

void* klt_worker(void* arg) {
    MatrixTaskArg *task = (MatrixTaskArg*)arg;
    matrix_multiply_subsegment(task->start_row, task->end_row, C_klt);
    return NULL;
}

void run_experiment(void) {
    struct timespec start, end;
    MatrixTaskArg tasks[NUM_WORKERS];
    int rows_per_worker = MATRIX_DIM / NUM_WORKERS;

    for (int i = 0; i < NUM_WORKERS; i++) {
        tasks[i].start_row = i * rows_per_worker;
        tasks[i].end_row = (i == NUM_WORKERS - 1) ? MATRIX_DIM : (i + 1) * rows_per_worker;
    }

    // --- Test Case A: 4 ULTs running in 1 KLT (1:N model) ---
    // In a 1:N model, all ULT fibers execute on a single OS thread (no hardware parallelism)
    printf("Executing Test Case A: 4 ULT fibers scheduled on 1 OS Kernel Thread (1:N)...\n");
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int i = 0; i < NUM_WORKERS; i++) {
        matrix_multiply_subsegment(tasks[i].start_row, tasks[i].end_row, C_ult);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double ult_time = get_elapsed_seconds(start, end);
    printf("ULT Completion Wall-Clock: %.4f seconds\n\n", ult_time);

    // --- Test Case B: 4 KLTs (pthreads) distributed across hardware cores (1:1 model) ---
    printf("Executing Test Case B: 4 KLTs (pthreads) distributed across CPU cores (1:1)...\n");
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_t threads[NUM_WORKERS];
    for (int i = 0; i < NUM_WORKERS; i++) {
        pthread_create(&threads[i], NULL, klt_worker, &tasks[i]);
    }
    for (int i = 0; i < NUM_WORKERS; i++) {
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double klt_time = get_elapsed_seconds(start, end);
    printf("KLT Completion Wall-Clock: %.4f seconds\n\n", klt_time);

    // Speedup
    double speedup = ult_time / klt_time;
    printf("====================================================\n");
    printf(" Performance Comparison Summary:\n");
    printf("   ULT (1:N) Wall-Clock Time: %.4f s\n", ult_time);
    printf("   KLT (1:1) Wall-Clock Time: %.4f s\n", klt_time);
    printf("   Observed Multicore Speedup: %.2fx\n", speedup);
    printf("====================================================\n");
}

int main(void) {
    printf("Initializing %dx%d matrices...\n", MATRIX_DIM, MATRIX_DIM);
    init_matrices();
    run_experiment();
    return 0;
}
