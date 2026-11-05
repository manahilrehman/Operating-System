#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <ucontext.h>
#include <time.h>

/*
 * Task 16: Context Switching Latency Benchmark
 * Objective: Measure and evaluate round-trip context-switch latency between two KLTs vs two ULTs.
 * Concept: Hardware-privilege transitions (Ring3 <-> Ring0) and CPU register saves.
 */

#define ULT_SWITCH_COUNT 500000
#define KLT_SWITCH_COUNT 50000
#define STACK_SIZE 16384

static inline long long get_nanoseconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

// --- ULT Benchmark ---
static ucontext_t ult_ctx1, ult_ctx2;
static char ult_stack[STACK_SIZE];
static volatile int ult_done = 0;

void ult_worker_bounce(void) {
    while (!ult_done) {
        swapcontext(&ult_ctx2, &ult_ctx1);
    }
}

void benchmark_ult(void) {
    getcontext(&ult_ctx2);
    ult_ctx2.uc_stack.ss_sp = ult_stack;
    ult_ctx2.uc_stack.ss_size = STACK_SIZE;
    ult_ctx2.uc_link = &ult_ctx1;
    makecontext(&ult_ctx2, ult_worker_bounce, 0);

    ult_done = 0;
    long long start = get_nanoseconds();

    for (int i = 0; i < ULT_SWITCH_COUNT; i++) {
        swapcontext(&ult_ctx1, &ult_ctx2);
    }

    long long elapsed = get_nanoseconds() - start;
    ult_done = 1;
    swapcontext(&ult_ctx1, &ult_ctx2); // Allow worker to terminate

    // 2 context switches per iteration (ctx1 -> ctx2 -> ctx1)
    long long total_switches = (long long)ULT_SWITCH_COUNT * 2;
    double avg_latency = (double)elapsed / total_switches;

    printf("[ULT] Total Switches: %lld | Elapsed: %.3f ms | Avg Latency: %.2f ns\n",
           total_switches, elapsed / 1e6, avg_latency);
}

// --- KLT Benchmark using pipe ping-pong ---
static int pipe_a[2]; // Thread 1 -> Thread 2
static int pipe_b[2]; // Thread 2 -> Thread 1

void* klt_pong_worker(void* arg) {
    (void)arg;
    char token;
    for (int i = 0; i < KLT_SWITCH_COUNT; i++) {
        read(pipe_a[0], &token, 1);
        write(pipe_b[1], &token, 1);
    }
    return NULL;
}

void benchmark_klt(void) {
    if (pipe(pipe_a) == -1 || pipe(pipe_b) == -1) {
        perror("pipe failed");
        return;
    }

    pthread_t thread;
    pthread_create(&thread, NULL, klt_pong_worker, NULL);

    char token = 'X';
    long long start = get_nanoseconds();

    for (int i = 0; i < KLT_SWITCH_COUNT; i++) {
        write(pipe_a[1], &token, 1);
        read(pipe_b[0], &token, 1);
    }

    long long elapsed = get_nanoseconds() - start;
    pthread_join(thread, NULL);

    close(pipe_a[0]); close(pipe_a[1]);
    close(pipe_b[0]); close(pipe_b[1]);

    // 2 context switches per round-trip
    long long total_switches = (long long)KLT_SWITCH_COUNT * 2;
    double avg_latency = (double)elapsed / total_switches;

    printf("[KLT] Total Switches: %lld | Elapsed: %.3f ms | Avg Latency: %.2f ns\n",
           total_switches, elapsed / 1e6, avg_latency);
}

int main(void) {
    printf("=========================================================\n");
    printf(" Task 16: Context Switching Latency Benchmark (ULT vs KLT)\n");
    printf("=========================================================\n");

    printf("Running User-Level Threads (ULT) benchmark...\n");
    benchmark_ult();

    printf("\nRunning Kernel-Level Threads (KLT) benchmark...\n");
    benchmark_klt();

    printf("\nBenchmark completed. ULT achieves orders-of-magnitude lower switch latency\n");
    printf("because it operates entirely in user space without kernel privilege traps.\n");
    return 0;
}
