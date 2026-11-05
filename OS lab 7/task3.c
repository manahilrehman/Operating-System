#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sched.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/types.h>

/*
 * Task 3: Direct Low-Level Thread Creation via clone()
 * Objective: Instantiate a kernel thread using the underlying Linux clone() system call
 *            without relying on POSIX wrappers.
 */

#define STACK_SIZE 65536 // 64 KB

int child_execution(void* arg) {
    printf("Inside child clone thread. Kernel TID: %ld\n", syscall(SYS_gettid));
    return 0;
}

int main() {
    // Stacks grow downwards on x86 architectures
    char *child_stack = (char *)malloc(STACK_SIZE);
    if (!child_stack) {
        perror("Failed to allocate stack memory");
        exit(EXIT_FAILURE);
    }
    char *stack_top = child_stack + STACK_SIZE;

    int clone_flags = CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD;

    pid_t tid = clone(child_execution, stack_top, clone_flags, NULL);
    if (tid == -1) {
        perror("Clone creation failed");
        free(child_stack);
        exit(EXIT_FAILURE);
    }

    printf("Spawned kernel thread with TID: %d\n", tid);
    sleep(1); // Wait for detached clone thread execution
    free(child_stack);

    printf("Clone thread finished and stack freed cleanly.\n");
    return 0;
}
