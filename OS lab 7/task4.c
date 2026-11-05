#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include <math.h>

/*
 * Task 4: Multi-Core Hardware Parallelism & CPU Pinning
 * Objective: Enforce thread affinity to map individual kernel threads directly
 *            to distinct physical CPU cores via pthread_setaffinity_np.
 */

volatile int keep_running = 1;

void* compute_heavy_work(void* arg) {
    long core_id = (long)arg;
    printf("[Core %ld] Worker thread pinned to CPU core %ld, executing heavy compute...\n", core_id, core_id);

    long long iterations = 0;
    while (keep_running) {
        double result = sqrt((double)(rand() % 10000 + 1)) * sin((double)(rand() % 1000 + 1));
        (void)result;
        iterations++;
        // Limit iterations to allow clean exit after demonstrating 100% CPU pinning
        if (iterations >= 30000000LL) {
            break;
        }
    }

    printf("[Core %ld] Worker finished compute loop (%lld iterations).\n", core_id, iterations);
    return NULL;
}

int main() {
    int num_cores = sysconf(_SC_NPROCESSORS_ONLN);
    if (num_cores <= 0) num_cores = 4;
    printf("Detected %d CPU core(s). Pinning one worker thread per core.\n", num_cores);

    pthread_t *threads = (pthread_t *)malloc(num_cores * sizeof(pthread_t));
    if (!threads) {
        perror("Failed to allocate memory for threads");
        exit(EXIT_FAILURE);
    }

    for (long i = 0; i < num_cores; i++) {
        cpu_set_t cpuset;
        CPU_ZERO(&cpuset);
        CPU_SET(i, &cpuset);

        pthread_create(&threads[i], NULL, compute_heavy_work, (void*)i);
        pthread_setaffinity_np(threads[i], sizeof(cpu_set_t), &cpuset);
    }

    // Join all threads
    for (int i = 0; i < num_cores; i++) {
        pthread_join(threads[i], NULL);
    }

    free(threads);
    printf("All multicore pinned worker threads completed successfully.\n");
    return 0;
}
