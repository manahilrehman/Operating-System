#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
#include <ucontext.h>

/*
 * Task 13: User-Space Producer-Consumer Pipeline
 * Objective: Coordinate producer and consumer tasks relying entirely on user-level scheduler primitives.
 * Concept: Sleep/wake abstractions and event notifications managed inside a single kernel execution thread.
 */

#define STACK_SIZE 16384
#define BUFFER_CAPACITY 5
#define MAX_PRODUCTION 12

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
    } else {
        current_thread->state = BLOCKED;
        enqueue(&mutex->wait_queue, current_thread);
        swapcontext(&current_thread->context, &scheduler_context);
    }
}

void user_mutex_unlock(UserMutex *mutex) {
    assert(mutex->owner == current_thread);
    if (!is_queue_empty(&mutex->wait_queue)) {
        ULT_TCB *next_thread = dequeue(&mutex->wait_queue);
        next_thread->state = READY;
        enqueue(&ready_queue, next_thread);
        mutex->owner = next_thread;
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
            free(current_thread->stack);
            free(current_thread);
            current_thread = NULL;
        }
    }
}

int user_buffer[BUFFER_CAPACITY];
int user_items = 0;
UserMutex queue_lock;
int produced_count = 0;
int consumed_count = 0;

void user_producer(void) {
    while (produced_count < MAX_PRODUCTION) {
        user_mutex_lock(&queue_lock);
        if (user_items < BUFFER_CAPACITY) {
            user_items++;
            produced_count++;
            printf("[Producer] Produced item #%d. Buffer items: %d/%d\n",
                   produced_count, user_items, BUFFER_CAPACITY);
            user_mutex_unlock(&queue_lock);
            my_thread_yield();
        } else {
            // Buffer full: cooperative backoff
            user_mutex_unlock(&queue_lock);
            my_thread_yield();
        }
    }
    printf("[Producer] Finished producing %d items.\n", MAX_PRODUCTION);
}

void user_consumer(void) {
    while (consumed_count < MAX_PRODUCTION) {
        user_mutex_lock(&queue_lock);
        if (user_items > 0) {
            user_items--;
            consumed_count++;
            printf("  [Consumer] Consumed item #%d. Buffer items: %d/%d\n",
                   consumed_count, user_items, BUFFER_CAPACITY);
            user_mutex_unlock(&queue_lock);
            my_thread_yield();
        } else {
            // Buffer empty: cooperative backoff
            user_mutex_unlock(&queue_lock);
            my_thread_yield();
        }
    }
    printf("  [Consumer] Finished consuming %d items.\n", MAX_PRODUCTION);
}

int main(void) {
    printf("Starting User-Space Producer-Consumer Pipeline...\n");
    user_mutex_init(&queue_lock);

    my_thread_create(1, user_producer);
    my_thread_create(2, user_consumer);

    scheduler_loop();

    printf("Producer-Consumer pipeline completed successfully. (Total: %d)\n", consumed_count);
    return 0;
}
