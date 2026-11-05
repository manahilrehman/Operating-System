#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/epoll.h>
#include <ucontext.h>

/*
 * Task 15: Non-Blocking User-Space I/O with Event Polling
 * Objective: Implement an asynchronous I/O multiplexer so user threads can perform I/O
 *            without stalling other threads.
 * Concept: Integrating epoll with user-level scheduler event loops.
 */

#define STACK_SIZE 16384
#define MAX_EVENTS 10

typedef enum {
    READY,
    RUNNING,
    WAITING_IO,
    TERMINATED
} ThreadState;

typedef struct ULT_TCB {
    int id;
    ucontext_t context;
    void *stack;
    ThreadState state;
    int waiting_fd;
    struct ULT_TCB *next;
} ULT_TCB;

typedef struct {
    ULT_TCB *head;
    ULT_TCB *tail;
} Queue;

Queue ready_queue = {NULL, NULL};
ULT_TCB *current_thread = NULL;
ucontext_t scheduler_context;
int epoll_fd = -1;
int active_thread_count = 0;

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

void set_nonblocking_flag(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

ssize_t async_user_read(int fd, void *buf, size_t count) {
    set_nonblocking_flag(fd);
    ssize_t bytes = read(fd, buf, count);

    if (bytes == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        printf("[Thread %d] read would block (EAGAIN). Registering with epoll and yielding...\n", current_thread->id);

        struct epoll_event ev;
        ev.events = EPOLLIN | EPOLLONESHOT;
        ev.data.ptr = current_thread;

        current_thread->waiting_fd = fd;
        current_thread->state = WAITING_IO;

        epoll_ctl(epoll_fd, EPOLL_CTL_ADD, fd, &ev);

        // Yield to scheduler without enqueuing to ready_queue
        swapcontext(&current_thread->context, &scheduler_context);

        // Resumed once epoll notifies readability
        bytes = read(fd, buf, count);
    }
    return bytes;
}

void my_thread_exit(void) {
    current_thread->state = TERMINATED;
    active_thread_count--;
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
    tcb->waiting_fd = -1;
    tcb->stack = malloc(STACK_SIZE);

    getcontext(&tcb->context);
    tcb->context.uc_stack.ss_sp = tcb->stack;
    tcb->context.uc_stack.ss_size = STACK_SIZE;
    tcb->context.uc_link = &scheduler_context;

    makecontext(&tcb->context, (void (*)(void))my_thread_wrapper, 1, func);
    enqueue(&ready_queue, tcb);
    active_thread_count++;
}

void scheduler_event_loop(void) {
    struct epoll_event events[MAX_EVENTS];

    while (active_thread_count > 0) {
        // Poll I/O events
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, is_queue_empty(&ready_queue) ? 50 : 0);
        for (int i = 0; i < nfds; i++) {
            ULT_TCB *io_thread = (ULT_TCB *)events[i].data.ptr;
            epoll_ctl(epoll_fd, EPOLL_CTL_DEL, io_thread->waiting_fd, NULL);
            io_thread->state = READY;
            enqueue(&ready_queue, io_thread);
            printf("[Scheduler] epoll awakened Thread %d on FD %d (now READY)\n",
                   io_thread->id, io_thread->waiting_fd);
        }

        // Run runnable threads
        if (!is_queue_empty(&ready_queue)) {
            current_thread = dequeue(&ready_queue);
            current_thread->state = RUNNING;

            swapcontext(&scheduler_context, &current_thread->context);

            if (current_thread->state == TERMINATED) {
                printf("[Scheduler] Thread %d reaped.\n", current_thread->id);
                free(current_thread->stack);
                free(current_thread);
                current_thread = NULL;
            }
        }
    }
}

int async_pipe[2];

void reader_thread(void) {
    char buf[128];
    printf("[Reader Thread 1] Attempting async_user_read...\n");
    ssize_t n = async_user_read(async_pipe[0], buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        printf("[Reader Thread 1] Received data: \"%s\"\n", buf);
    }
}

void writer_thread(void) {
    for (int i = 1; i <= 3; i++) {
        printf("  [Worker Thread 2] Running heartbeat step %d (not stalled by reader!)\n", i);
        my_thread_yield();
    }
    printf("  [Worker Thread 2] Writing payload to pipe now...\n");
    const char *msg = "Hello from async non-blocking pipeline!";
    write(async_pipe[1], msg, strlen(msg));
}

int main(void) {
    printf("Starting Non-Blocking User-Space I/O with Event Polling (epoll)...\n");

    epoll_fd = epoll_create1(0);
    if (epoll_fd == -1) {
        perror("epoll_create1 failed");
        exit(EXIT_FAILURE);
    }

    if (pipe(async_pipe) == -1) {
        perror("pipe failed");
        exit(EXIT_FAILURE);
    }

    my_thread_create(1, reader_thread);
    my_thread_create(2, writer_thread);

    scheduler_event_loop();

    close(async_pipe[0]);
    close(async_pipe[1]);
    close(epoll_fd);

    printf("Non-blocking user-space I/O event loop finished successfully.\n");
    return 0;
}
