#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/time.h>
#include <ucontext.h>
#include <unistd.h>

/*
 * Task 11: Preemptive ULT Scheduler Using POSIX Interval Timers
 * Objective: Convert cooperative scheduler into preemptive scheduler using virtual interval timers.
 * Concept: Simulating OS timer interrupts inside user space via setitimer and SIGVTALRM.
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
struct itimerval timer_conf;
volatile int total_preemptions = 0;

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
    if (!current_thread) return;
    ULT_TCB *prev_thread = current_thread;
    prev_thread->state = READY;
    enqueue(&ready_queue, prev_thread);
    swapcontext(&prev_thread->context, &scheduler_context);
}

void timer_signal_handler(int signum) {
    (void)signum;
    total_preemptions++;
    printf("\n>>> [Timer Tick #%d] Preempting running ULT (Thread %d) <<<\n",
           total_preemptions, current_thread ? current_thread->id : -1);
    my_thread_yield();
}

void init_preemption(void) {
    struct sigaction sa;
    sa.sa_handler = timer_signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGVTALRM, &sa, NULL);

    // Fire timer every 20ms
    timer_conf.it_interval.tv_sec = 0;
    timer_conf.it_interval.tv_usec = 20000;
    timer_conf.it_value.tv_sec = 0;
    timer_conf.it_value.tv_usec = 20000;

    setitimer(ITIMER_VIRTUAL, &timer_conf, NULL);
}

void stop_preemption(void) {
    struct itimerval zero_timer = {0};
    setitimer(ITIMER_VIRTUAL, &zero_timer, NULL);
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

void compute_work_1(void) {
    volatile long sum = 0;
    printf("Thread 1 started heavy compute loop (NO explicit yields)...\n");
    for (long i = 0; i < 400000000L; i++) {
        sum += (i % 7);
    }
    printf("Thread 1 completed compute work.\n");
}

void compute_work_2(void) {
    volatile long sum = 0;
    printf("Thread 2 started heavy compute loop (NO explicit yields)...\n");
    for (long i = 0; i < 400000000L; i++) {
        sum += (i % 5);
    }
    printf("Thread 2 completed compute work.\n");
}

void scheduler_loop(void) {
    while (!is_queue_empty(&ready_queue)) {
        current_thread = dequeue(&ready_queue);
        current_thread->state = RUNNING;

        swapcontext(&scheduler_context, &current_thread->context);

        if (current_thread->state == TERMINATED) {
            printf("[Scheduler] Thread %d finished. Reaped.\n", current_thread->id);
            free(current_thread->stack);
            free(current_thread);
            current_thread = NULL;
        }
    }
}

int main(void) {
    printf("Starting Preemptive ULT Scheduler with SIGVTALRM interval timer...\n");

    my_thread_create(1, compute_work_1);
    my_thread_create(2, compute_work_2);

    init_preemption();
    scheduler_loop();
    stop_preemption();

    printf("Preemptive scheduling test finished with %d total preemptions.\n", total_preemptions);
    return 0;
}
