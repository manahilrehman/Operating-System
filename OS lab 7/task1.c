#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <assert.h>

void* worker_routine(void* arg) {
    int thread_arg = *(int*)arg;
    pthread_t tid = pthread_self();
    printf("Worker executing with Arg: %d, POSIX TID: %lu\n", thread_arg, (unsigned long)tid);
    
    // Light computation simulation
    usleep(100000);
    pthread_exit(NULL);
}

int main() {
    pthread_t threads[4];
    int args[4] = {1, 2, 3, 4};
    int status;

    // 4 threads create kar rahe hain
    for (int i = 0; i < 4; i++) {
        status = pthread_create(&threads[i], NULL, worker_routine, &args[i]);
        assert(status == 0);
    }

    // Threads ke complete hone ka wait kar rahe hain
    for (int i = 0; i < 4; i++) {
        pthread_join(threads[i], NULL);
    }

    printf("All kernel worker threads completed successfully.\n");
    return 0;
}