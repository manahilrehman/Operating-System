#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <ucontext.h>
#include <sys/types.h>

/*
 * Task 14: Demonstrating the 1:N Blocking I/O Pitfall
 * Objective: Prove empirically that a blocking system call in one ULT suspends the entire process.
 * Concept: In a 1:N model, the OS kernel is unaware of user-level thread state.
 *          Contrast: In a KLT (1:1) model, other threads continue executing during blocking I/O.
 */

#define STACK_SIZE 16384

// --- ULT Setup ---
static ucontext_t ult_ctx_main, ult_ctx_blocking, ult_ctx_heartbeat;
static char ult_stack_blocking[STACK_SIZE];
static char ult_stack_heartbeat[STACK_SIZE];
static int blocking_pipe_fd[2];

void ult_thread_heartbeat(void) {
    for (int i = 1; i <= 3; i++) {
        printf("  [ULT 2] Heartbeat tick (active): %d\n", i);
        swapcontext(&ult_ctx_heartbeat, &ult_ctx_blocking);
    }
}

void ult_thread_blocking(void) {
    printf("[ULT 1] Preparing to invoke synchronous blocking system call (read)...\n");
    printf("[ULT 1] Observation: Entire OS process will halt; [ULT 2 Heartbeat] will NOT execute.\n");

    char buffer[100];
    // Synchronous blocking system call halts entire OS process
    ssize_t bytes = read(blocking_pipe_fd[0], buffer, sizeof(buffer));
    (void)bytes;

    printf("[ULT 1] Received I/O! Process resumed.\n");
    swapcontext(&ult_ctx_blocking, &ult_ctx_heartbeat);
}

// --- KLT (pthread) Comparison ---
static volatile int klt_running = 1;

void* klt_thread_heartbeat(void* arg) {
    (void)arg;
    int tick = 0;
    while (klt_running) {
        tick++;
        printf("  [KLT 2] Heartbeat tick (active): %d\n", tick);
        usleep(200000); // 200ms
    }
    return NULL;
}

void* klt_thread_blocking(void* arg) {
    int read_fd = *(int*)arg;
    char buffer[100];
    printf("[KLT 1] Blocking on read(). Notice [KLT 2] keeps ticking in parallel!\n");
    ssize_t bytes = read(read_fd, buffer, sizeof(buffer));
    (void)bytes;
    printf("[KLT 1] Received I/O and unblocked!\n");
    klt_running = 0;
    return NULL;
}

int main(void) {
    printf("====================================================\n");
    printf(" Part A: Demonstrating 1:N Blocking I/O Pitfall\n");
    printf("====================================================\n");

    if (pipe(blocking_pipe_fd) == -1) {
        perror("pipe failed");
        exit(EXIT_FAILURE);
    }

    // Spawn a child process to send byte after 1.5 seconds so process doesn't hang indefinitely
    if (fork() == 0) {
        close(blocking_pipe_fd[0]);
        usleep(1500000); // 1.5s delay
        write(blocking_pipe_fd[1], "A", 1);
        close(blocking_pipe_fd[1]);
        _exit(0);
    }
    close(blocking_pipe_fd[1]);

    // Setup ULT contexts
    getcontext(&ult_ctx_blocking);
    ult_ctx_blocking.uc_stack.ss_sp = ult_stack_blocking;
    ult_ctx_blocking.uc_stack.ss_size = STACK_SIZE;
    ult_ctx_blocking.uc_link = &ult_ctx_main;
    makecontext(&ult_ctx_blocking, ult_thread_blocking, 0);

    getcontext(&ult_ctx_heartbeat);
    ult_ctx_heartbeat.uc_stack.ss_sp = ult_stack_heartbeat;
    ult_ctx_heartbeat.uc_stack.ss_size = STACK_SIZE;
    ult_ctx_heartbeat.uc_link = &ult_ctx_main;
    makecontext(&ult_ctx_heartbeat, ult_thread_heartbeat, 0);

    // Run ULT 1 (which calls blocking read)
    swapcontext(&ult_ctx_main, &ult_ctx_blocking);
    close(blocking_pipe_fd[0]);

    printf("\n====================================================\n");
    printf(" Part B: Contrast with 1:1 Model (POSIX pthreads)\n");
    printf("====================================================\n");

    int klt_pipe[2];
    if (pipe(klt_pipe) == -1) {
        perror("pipe failed");
        exit(EXIT_FAILURE);
    }

    if (fork() == 0) {
        close(klt_pipe[0]);
        usleep(800000); // 800ms delay
        write(klt_pipe[1], "B", 1);
        close(klt_pipe[1]);
        _exit(0);
    }
    close(klt_pipe[1]);

    pthread_t klt1, klt2;
    pthread_create(&klt2, NULL, klt_thread_heartbeat, NULL);
    pthread_create(&klt1, NULL, klt_thread_blocking, &klt_pipe[0]);

    pthread_join(klt1, NULL);
    pthread_join(klt2, NULL);
    close(klt_pipe[0]);

    printf("\nConclusion: In 1:N ULT, blocking I/O freezes all threads.\n");
    printf("            In 1:1 KLT, other threads continue executing concurrently.\n");
    return 0;
}
