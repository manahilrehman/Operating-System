#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/types.h>

/*
 * Task 2: Kernel Task ID vs. POSIX Thread Handle
 * Objective: Inspect and contrast internal Linux kernel thread identifiers (gettid)
 *            with library-level thread handles (pthread_t).
 */

void* thread_inspect(void* arg) {
    pthread_t posix_id = pthread_self();
    pid_t kernel_tid = syscall(SYS_gettid);
    pid_t process_pid = getpid();

    printf("PID: %d | POSIX ID: %lu | Kernel TID: %d\n",
           process_pid, (unsigned long)posix_id, kernel_tid);

    // Sleep allows manual inspection via 'ps -eLf' or 'htop'
    sleep(2);
    return NULL;
}

int main() {
    pthread_t threads[3];

    for (int i = 0; i < 3; i++) {
        pthread_create(&threads[i], NULL, thread_inspect, NULL);
    }

    for (int i = 0; i < 3; i++) {
        pthread_join(threads[i], NULL);
    }

    printf("All threads inspected and joined successfully.\n");
    return 0;
}
