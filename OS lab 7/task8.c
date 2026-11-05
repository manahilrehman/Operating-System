#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>

/*
 * Task 8: Cooperative Context Switching with setjmp / longjmp
 * Objective: Alternate execution paths manually in user-space without kernel system calls.
 * Concept: Saving and restoring instruction pointers, stack pointers, and integer registers via jmp_buf.
 */

jmp_buf context_A;
jmp_buf context_B;
jmp_buf context_main;
int current_task = 1;

void task_A(void) {
    for (int step = 1; step <= 5; step++) {
        printf("Task A executing step: %d\n", step);
        if (setjmp(context_A) == 0) {
            current_task = 2;
            longjmp(context_B, 1); // Switch to Task B
        }
    }
    // Task A finished its 5 steps; return to main context
    longjmp(context_main, 1);
}

void task_B(void) {
    for (int step = 1; step <= 5; step++) {
        printf("Task B executing step: %d\n", step);
        if (setjmp(context_B) == 0) {
            current_task = 1;
            longjmp(context_A, 1); // Switch to Task A
        }
    }
    // Task B finished its 5 steps; return to main context
    longjmp(context_main, 1);
}

int main(void) {
    printf("Starting Cooperative Context Switching with setjmp/longjmp...\n");

    // Save main context so child tasks can return when finished
    if (setjmp(context_main) == 0) {
        // Initialize context_B so Task A can yield to Task B
        if (setjmp(context_B) == 0) {
            task_A();
        } else {
            task_B();
        }
    }

    printf("Both Task A and Task B completed cooperatively.\n");
    return 0;
}
