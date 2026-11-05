#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>

/*
 * Task 17: Thread Creation and Scalability Limits
 * Objective: Compare maximum concurrent thread allocation capacity and stack memory consumption.
 * Concept: Virtual memory exhaustion, kernel limits (threads-max / vm.max_map_count),
 *          versus lightweight user-space heap allocation.
 */

#define MAX_SAFE_KLT 10000
#define TARGET_ULT_COUNT 250000
#define FIBER_STACK_SIZE 4096 // 4 KB

static volatile int klt_keep_alive = 1;

void* dummy_idle_routine(void* arg) {
    (void)arg;
    while (klt_keep_alive) {
        usleep(10000);
    }
    return NULL;
}

void stress_test_klt(void) {
    printf("[KLT] Starting kernel thread allocation stress test...\n");
    pthread_t *threads = (pthread_t *)malloc(MAX_SAFE_KLT * sizeof(pthread_t));
    if (!threads) {
        perror("Failed to allocate thread array");
        return;
    }

    int created = 0;
    while (created < MAX_SAFE_KLT) {
        int status = pthread_create(&threads[created], NULL, dummy_idle_routine, NULL);
        if (status != 0) {
            printf("[KLT] Allocation stopped at OS limit: %d threads (status code: %d)\n", created, status);
            break;
        }
        created++;
        if (created % 1000 == 0) {
            printf("  -> Created %d KLT kernel threads...\n", created);
        }
    }

    if (created == MAX_SAFE_KLT) {
        printf("[KLT] Reached safety benchmark cap of %d active kernel threads.\n", created);
    }

    // Clean up created threads
    klt_keep_alive = 0;
    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);
    }
    free(threads);
    printf("[KLT] All %d kernel threads terminated and reaped cleanly.\n\n", created);
}

typedef struct FiberNode {
    int id;
    char stack[FIBER_STACK_SIZE];
    struct FiberNode *next;
} FiberNode;

void stress_test_ult(void) {
    printf("[ULT] Starting user-level fiber allocation stress test...\n");
    int created = 0;
    FiberNode *head = NULL;

    while (created < TARGET_ULT_COUNT) {
        FiberNode *fiber = (FiberNode *)malloc(sizeof(FiberNode));
        if (!fiber) {
            printf("[ULT] Heap allocation reached limit at %d fibers.\n", created);
            break;
        }
        fiber->id = created;
        fiber->next = head;
        head = fiber;

        created++;
        if (created % 50000 == 0) {
            printf("  -> Successfully allocated %d ULT fibers in heap...\n", created);
        }
    }

    printf("[ULT] Completed: Successfully allocated %d ULT fibers in user heap!\n", created);

    // Free all allocated ULT fibers
    while (head != NULL) {
        FiberNode *temp = head;
        head = head->next;
        free(temp);
    }
    printf("[ULT] Freed all allocated user fibers from heap.\n");
}

int main(void) {
    printf("====================================================\n");
    printf(" Task 17: Thread Creation and Scalability Limits\n");
    printf("====================================================\n");

    stress_test_klt();
    stress_test_ult();

    printf("\nScalability Analysis:\n");
    printf("- KLTs consume 2-8 MB default stack + kernel task_struct, hitting OS pid limits quickly.\n");
    printf("- ULTs are lightweight heap allocations (~4 KB), scaling to hundreds of thousands easily.\n");
    return 0;
}
