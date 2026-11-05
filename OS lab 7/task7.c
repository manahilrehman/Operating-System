#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <string.h>

/*
 * Task 7: Thread-Specific Data & Thread-Local Storage (TLS)
 * Objective: Provide independent variables across threads without synchronization
 *            via compiler-level TLS (__thread) and POSIX keys (pthread_key_t).
 */

// Compiler-level Thread Local Storage
__thread int private_counter = 0;

// POSIX thread-specific data key
pthread_key_t tls_key;

void* worker(void* arg) {
    long id = (long)arg;

    // Modify thread-local variable
    private_counter += (int)id;

    // Allocate memory for POSIX thread-specific storage
    char *buffer = (char *)malloc(256);
    if (!buffer) {
        perror("malloc failed");
        pthread_exit(NULL);
    }
    snprintf(buffer, 256, "Log entry for thread %ld", id);
    pthread_setspecific(tls_key, buffer);

    // Simulate work
    usleep(20000);

    // Retrieve and verify thread-specific data
    char *retrieved_buf = (char *)pthread_getspecific(tls_key);
    printf("Thread: %ld | TLS Data: \"%s\" | Private Counter: %d\n",
           id, retrieved_buf, private_counter);

    free(retrieved_buf);
    return NULL;
}

int main() {
    pthread_t threads[4];

    // Create POSIX TLS key
    if (pthread_key_create(&tls_key, NULL) != 0) {
        perror("pthread_key_create failed");
        exit(EXIT_FAILURE);
    }

    // Spawn 4 threads
    for (long i = 1; i <= 4; i++) {
        pthread_create(&threads[i - 1], NULL, worker, (void*)i);
    }

    // Join 4 threads
    for (int i = 0; i < 4; i++) {
        pthread_join(threads[i], NULL);
    }

    // Clean up POSIX TLS key
    pthread_key_delete(tls_key);

    printf("Thread-Local Storage operations completed successfully.\n");
    return 0;
}
