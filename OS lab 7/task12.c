#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
#include <ucontext.h>

/*
 * Task 12: User-Level Mutex Primitives (Cooperative Locks)
 * Objective: Construct synchronization locks inside a user-level thread library
 *            without invoking OS system calls.
 * Concept: User-space waiting queues, state transitions (BLOCKED), and scheduler hand-offs.
 */

#define STACK_SIZE 16384 // 16 KB

typedef enum {
    READY,
    RUNNING,
    BLOCKED,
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

typedef struct {
    bool locked;
    ULT_TCB *owner;
    Queue wait_queue;
} UserMutex;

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
    if (q->head == NULL) q->tail = NULL;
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

void user_mutex_init(UserMutex *mutex) {
    mutex->locked = false;
    mutex->owner = NULL;
    mutex->wait_queue.head = NULL;
    mutex->wait_queue.tail = NULL;
}

void user_mutex_lock(UserMutex *mutex) {
    if (!mutex->locked) {
        mutex->locked = true;
        mutex->owner = current_thread;
        printf("[Thread %d] Acquired user-level mutex.\n", current_thread->id);
    } else {
        printf("[Thread %d] Mutex busy! Moving to BLOCKED state.\n", current_thread->id);
        current_thread->state = BLOCKED;
        enqueue(&mutex->wait_queue, current_thread);
        // Yield execution to scheduler without re-enqueueing to ready_queue
        swapcontext(&current_thread->context, &scheduler_context);
    }
}

void user_mutex_unlock(UserMutex *mutex) {
    assert(mutex->owner == current_thread);
    printf("[Thread %d] Releasing user-level mutex.\n", current_thread->id);

    if (!is_queue_empty(&mutex->wait_queue)) {
        ULT_TCB *next_thread = dequeue(&mutex->wait_queue);
        next_thread->state = READY;
        enqueue(&ready_queue, next_thread);
        mutex->owner = next_thread;
        printf("[Thread %d] Handed lock to BLOCKED Thread %d (now READY).\n",
               current_thread->id, next_thread->id);
    } else {
        mutex->locked = false;
        mutex->owner = NULL;
    }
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

        if (current_thread->state == TERMINATED) {
            printf("[Scheduler] Thread %d completed.\n", current_thread->id);
            free(current_thread->stack);
            free(current_thread);
            current_thread = NULL;
        }
    }
}

UserMutex shared_lock;
int critical_counter = 0;

void worker(void) {
    for (int i = 0; i < 2; i++) {
        user_mutex_lock(&shared_lock);

        int temp = critical_counter;
        my_thread_yield(); // Simulate context switch inside critical section
        critical_counter = temp + 1;
        printf("  -> [Thread %d] Critical counter updated to: %d\n", current_thread->id, critical_counter);

        user_mutex_unlock(&shared_lock);
        my_thread_yield();
    }
}

int main(void) {
    printf("Starting User-Level Mutex (Cooperative Locks) Demonstration...\n");
    user_mutex_init(&shared_lock);

    my_thread_create(1, worker);
    my_thread_create(2, worker);
    my_thread_create(3, worker);

    scheduler_loop();

    printf("All threads finished. Final critical counter value: %d (Expected: 6)\n", critical_counter);
    return 0;
}
