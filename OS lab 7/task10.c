#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>

/*
 * Task 10: Round-Robin Cooperative ULT Scheduler
 * Objective: Implement a round-robin green thread runtime with thread descriptors,
 *            a ready queue, and a non-preemptive yield.
 * Concept: Pure user-space TCB lifecycle management and ready-queue operations.
 */

#define STACK_SIZE 16384 // 16 KB

typedef enum {
    READY,
    RUNNING,
    TERMINATED
} ThreadState;

typedef struct ULT_TCB {
    int id;
    ucontext_t context;
    void *stack;
    ThreadState state;
    struct ULT_TCB *next;
} ULT_TCB;

typedef struct {
    ULT_TCB *head;
    ULT_TCB *tail;
} Queue;

Queue ready_queue = {NULL, NULL};
ULT_TCB *current_thread = NULL;
ucontext_t scheduler_context;

void enqueue(Queue *q, ULT_TCB *thread) {
    thread->next = NULL;
    if (q->tail == NULL) {
        q->head = q->tail = thread;
    } else {
        q->tail->next = thread;
        q->tail = thread;
    }
}

ULT_TCB* dequeue(Queue *q) {
    if (q->head == NULL) return NULL;
    ULT_TCB *thread = q->head;
    q->head = q->head->next;
    if (q->head == NULL) {
        q->tail = NULL;
    }
    thread->next = NULL;
    return thread;
}

int is_queue_empty(Queue *q) {
    return q->head == NULL;
}

void my_thread_yield(void) {
    ULT_TCB *prev_thread = current_thread;
    prev_thread->state = READY;
    enqueue(&ready_queue, prev_thread);
    swapcontext(&prev_thread->context, &scheduler_context);
}

void my_thread_exit(void) {
    current_thread->state = TERMINATED;
    swapcontext(&current_thread->context, &scheduler_context);
}

void my_thread_wrapper(void (*func)(void)) {
    func();
    my_thread_exit();
}

void my_thread_create(int id, void (*func)(void)) {
    ULT_TCB *tcb = (ULT_TCB *)malloc(sizeof(ULT_TCB));
    tcb->id = id;
    tcb->state = READY;
    tcb->stack = malloc(STACK_SIZE);

    getcontext(&tcb->context);
    tcb->context.uc_stack.ss_sp = tcb->stack;
    tcb->context.uc_stack.ss_size = STACK_SIZE;
    tcb->context.uc_link = &scheduler_context;

    makecontext(&tcb->context, (void (*)(void))my_thread_wrapper, 1, func);
    enqueue(&ready_queue, tcb);
}

void scheduler_loop(void) {
    while (!is_queue_empty(&ready_queue)) {
        current_thread = dequeue(&ready_queue);
        current_thread->state = RUNNING;

        swapcontext(&scheduler_context, &current_thread->context);

        // Thread resumes here when it yields or terminates
        if (current_thread->state == TERMINATED) {
            printf("[Scheduler] Thread %d has terminated. Reaping stack and TCB.\n", current_thread->id);
            free(current_thread->stack);
            free(current_thread);
            current_thread = NULL;
        }
    }
}

void worker_func1(void) {
    for (int i = 1; i <= 3; i++) {
        printf("  [Thread 1] iteration %d\n", i);
        my_thread_yield();
    }
}

void worker_func2(void) {
    for (int i = 1; i <= 3; i++) {
        printf("  [Thread 2] iteration %d\n", i);
        my_thread_yield();
    }
}

void worker_func3(void) {
    for (int i = 1; i <= 3; i++) {
        printf("  [Thread 3] iteration %d\n", i);
        my_thread_yield();
    }
}

int main(void) {
    printf("Starting User-Level Round-Robin Cooperative Scheduler...\n");

    my_thread_create(1, worker_func1);
    my_thread_create(2, worker_func2);
    my_thread_create(3, worker_func3);

    scheduler_loop();

    printf("All user-level threads completed successfully.\n");
    return 0;
}
