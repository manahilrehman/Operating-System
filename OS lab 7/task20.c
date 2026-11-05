#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>

/*
 * Task 20: Asynchronous Signal Routing in ULT vs. KLT
 * Objective: Contrast process-wide signal interception with directed thread-level signal masking.
 * Concept: POSIX signal delivery semantics via pthread_sigmask versus process-wide interruption of ULT contexts.
 */

static sigset_t monitored_signals;
static volatile int worker_done = 0;

void* dedicated_signal_handler_thread(void* arg) {
    (void)arg;
    int received_signal = 0;

    printf("[Signal Handler Thread] Dedicated thread blocked on sigwait() awaiting signals...\n");

    while (!worker_done) {
        // Explicitly block and synchronously await signal delivery
        int status = sigwait(&monitored_signals, &received_signal);
        if (status == 0) {
            printf("[Signal Handler Thread] >> Signal %d intercepted cleanly by designated KLT! <<\n", received_signal);
            if (received_signal == SIGUSR1 || received_signal == SIGINT) {
                break;
            }
        }
    }

    printf("[Signal Handler Thread] Exiting cleanly.\n");
    return NULL;
}

void* regular_worker_routine(void* arg) {
    (void)arg;
    printf("[Worker Thread] Started normal computational workload (signals masked/inherited).\n");

    for (int i = 1; i <= 5; i++) {
        printf("  [Worker Thread] Performing uninterrupted work step %d/5...\n", i);
        usleep(150000); // 150ms
    }

    printf("[Worker Thread] Workload completed uninterrupted by asynchronous signals.\n");
    worker_done = 1;
    return NULL;
}

int main(void) {
    printf("====================================================\n");
    printf(" Task 20: Asynchronous Signal Routing (ULT vs KLT)\n");
    printf("====================================================\n");

    // Initialize signal set with SIGINT and SIGUSR1
    sigemptyset(&monitored_signals);
    sigaddset(&monitored_signals, SIGINT);
    sigaddset(&monitored_signals, SIGUSR1);

    // Block signals on the main thread so newly spawned workers inherit the mask
    pthread_sigmask(SIG_BLOCK, &monitored_signals, NULL);
    printf("[Main] Masked SIGINT and SIGUSR1 on calling thread (inherited by children).\n");

    pthread_t sig_thread, worker_thread;
    pthread_create(&sig_thread, NULL, dedicated_signal_handler_thread, NULL);
    pthread_create(&worker_thread, NULL, regular_worker_routine, NULL);

    // Give worker time to start
    usleep(250000);

    // Direct a signal to the process / thread
    printf("[Main] Sending SIGUSR1 to dedicated signal handler thread...\n");
    pthread_kill(sig_thread, SIGUSR1);

    // Join all threads
    pthread_join(sig_thread, NULL);
    pthread_join(worker_thread, NULL);

    printf("\nArchitecture Comparison Note:\n");
    printf("- In KLT (1:1): pthread_sigmask allows specific threads to mask or synchronously handle signals\n");
    printf("  without corrupting other executing threads.\n");
    printf("- In ULT (1:N): Signals arrive at the OS process level and interrupt whatever user fiber happens\n");
    printf("  to be running indiscriminately, potentially inducing non-reentrant state corruption.\n");

    return 0;
}
