#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdbool.h>
#include <unistd.h>

/*
 * Task 19: Implementing a Hybrid M : N Threading Runtime
 * Objective: Implement an M : N hybrid threading architecture using a thread-safe task queue.
 * Concept: The design pattern behind Go goroutines and Java virtual threads.
 *          Maps N lightweight user-level tasks onto M OS kernel threads.
 */

#define M_WORKERS 4
#define TOTAL_TASKS 10000

typedef struct ULT_Task {
    int task_id;
    void (*task_func)(int);
    bool is_shutdown;
    struct ULT_Task *next;
} ULT_Task;

typedef struct {
    ULT_Task *head;
    ULT_Task *tail;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
    int size;
} ThreadSafeQueue;

ThreadSafeQueue task_queue;
static int completed_tasks = 0;
pthread_mutex_t stats_lock = PTHREAD_MUTEX_INITIALIZER;

void queue_init(ThreadSafeQueue *q) {
    q->head = q->tail = NULL;
    q->size = 0;
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->not_empty, NULL);
}

void queue_push(ThreadSafeQueue *q, ULT_Task *task) {
    pthread_mutex_lock(&q->lock);
    task->next = NULL;
    if (q->tail == NULL) {
        q->head = q->tail = task;
    } else {
        q->tail->next = task;
        q->tail = task;
    }
    q->size++;
    pthread_cond_signal(&q->not_empty);
    pthread_mutex_unlock(&q->lock);
}

ULT_Task* queue_pop(ThreadSafeQueue *q) {
    pthread_mutex_lock(&q->lock);
    while (q->head == NULL) {
        pthread_cond_wait(&q->not_empty, &q->lock);
    }
    ULT_Task *task = q->head;
    q->head = q->head->next;
    if (q->head == NULL) {
        q->tail = NULL;
    }
    q->size--;
    pthread_mutex_unlock(&q->lock);
    return task;
}

void task_routine(int id) {
    // Simulate user-level task computation
    volatile int x = 0;
    for (int i = 0; i < 50; i++) {
        x += (i ^ id);
    }
    (void)x;

    pthread_mutex_lock(&stats_lock);
    completed_tasks++;
    pthread_mutex_unlock(&stats_lock);
}

void* kernel_worker_loop(void* arg) {
    long worker_id = (long)arg;
    int worker_task_count = 0;

    while (true) {
        ULT_Task *task = queue_pop(&task_queue);
        if (task->is_shutdown) {
            free(task);
            break;
        }

        // Execute user task on this kernel worker thread
        task->task_func(task->task_id);
        worker_task_count++;
        free(task);
    }

    printf("Kernel Worker [%ld] shutting down. Executed %d user tasks.\n",
           worker_id, worker_task_count);
    return NULL;
}

ULT_Task* create_new_fiber(void (*func)(int), int id) {
    ULT_Task *task = (ULT_Task *)malloc(sizeof(ULT_Task));
    task->task_id = id;
    task->task_func = func;
    task->is_shutdown = false;
    task->next = NULL;
    return task;
}

int main(void) {
    printf("====================================================\n");
    printf(" Task 19: Hybrid M : N Threading Runtime\n");
    printf(" Enqueuing %d User Tasks onto %d OS Kernel Workers\n", TOTAL_TASKS, M_WORKERS);
    printf("====================================================\n");

    queue_init(&task_queue);

    pthread_t workers[M_WORKERS];
    for (long i = 0; i < M_WORKERS; i++) {
        pthread_create(&workers[i], NULL, kernel_worker_loop, (void*)i);
    }

    // Enqueue 10,000 lightweight user tasks
    for (int j = 1; j <= TOTAL_TASKS; j++) {
        queue_push(&task_queue, create_new_fiber(task_routine, j));
    }

    // Enqueue M shutdown signals
    for (int i = 0; i < M_WORKERS; i++) {
        ULT_Task *shutdown_task = (ULT_Task *)malloc(sizeof(ULT_Task));
        shutdown_task->is_shutdown = true;
        shutdown_task->task_func = NULL;
        queue_push(&task_queue, shutdown_task);
    }

    // Join all worker threads
    for (int i = 0; i < M_WORKERS; i++) {
        pthread_join(workers[i], NULL);
    }

    printf("\nAll %d kernel workers completed.\n", M_WORKERS);
    printf("Total User Tasks Completed: %d / %d\n", completed_tasks, TOTAL_TASKS);
    printf("Hybrid M:N scheduler demonstration successful!\n");
    return 0;
}
