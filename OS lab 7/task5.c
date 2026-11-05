#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

/*
 * Task 5: Synchronization Primitives: Futex-Based Mutex vs. Spinlock
 * Objective: Benchmark high-contention access to shared variables comparing
 *            blocking mutexes (kernel futex) vs. user-space spinlocks (busy wait).
 */

#define NUM_THREADS 8
#define ITERATIONS 500000

long long counter = 0;
pthread_mutex_t mutex_lock;
pthread_spinlock_t spin_lock;

void* thread_increment_mutex(void* arg) {
    long iters = (long)arg;
    for (long i = 0; i < iters; i++) {
        pthread_mutex_lock(&mutex_lock);
        counter = counter + 1;
        pthread_mutex_unlock(&mutex_lock);
    }
    return NULL;
}

void* thread_increment_spin(void* arg) {
    long iters = (long)arg;
    for (long i = 0; i < iters; i++) {
        pthread_spin_lock(&spin_lock);
        counter = counter + 1;
        pthread_spin_unlock(&spin_lock);
    }
    return NULL;
}

static inline double get_elapsed_seconds(struct timespec start, struct timespec end) {
    return (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
}

int main() {
    pthread_t threads[NUM_THREADS];
    struct timespec start, end;

    pthread_mutex_init(&mutex_lock, NULL);
    pthread_spin_init(&spin_lock, PTHREAD_PROCESS_PRIVATE);

    // --- Benchmark 1: Futex-Based Mutex ---
    counter = 0;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, thread_increment_mutex, (void*)ITERATIONS);
    }
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double mutex_time = get_elapsed_seconds(start, end);
    printf("Mutex Execution Elapsed: %.6f seconds (Counter: %lld)\n", mutex_time, counter);

    // --- Benchmark 2: User-Space Spinlock ---
    counter = 0;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, thread_increment_spin, (void*)ITERATIONS);
    }
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double spin_time = get_elapsed_seconds(start, end);
    printf("Spinlock Execution Elapsed: %.6f seconds (Counter: %lld)\n", spin_time, counter);

    pthread_mutex_destroy(&mutex_lock);
    pthread_spin_destroy(&spin_lock);

    return 0;
}
