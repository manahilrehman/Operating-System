#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>

/*
 * Task 9: Fiber Creation and Stack Allocation with ucontext.h
 * Objective: Instantiate a full execution context with an explicitly mapped user-space stack.
 * Concept: Managing ucontext_t, stack allocation via malloc, and execution chaining with makecontext.
 */

#define FIBER_STACK_SIZE 16384 // 16 KB

ucontext_t ctx_main;
ucontext_t ctx_worker;

void fiber_entry(void) {
    printf("Inside fiber function execution.\n");
    printf("Switching back to main program...\n");
    // Implicit return to uc_link (&ctx_main)
}

int main(void) {
    printf("Configuring user-space fiber context...\n");

    if (getcontext(&ctx_worker) == -1) {
        perror("getcontext failed");
        exit(EXIT_FAILURE);
    }

    void *stack = malloc(FIBER_STACK_SIZE);
    if (!stack) {
        perror("Failed to allocate stack memory for fiber");
        exit(EXIT_FAILURE);
    }

    ctx_worker.uc_stack.ss_sp = stack;
    ctx_worker.uc_stack.ss_size = FIBER_STACK_SIZE;
    ctx_worker.uc_link = &ctx_main; // Automatically return to ctx_main upon termination

    makecontext(&ctx_worker, fiber_entry, 0);

    printf("Yielding execution to fiber...\n");
    swapcontext(&ctx_main, &ctx_worker);
    printf("Returned cleanly to main process.\n");

    free(stack);
    return 0;
}
