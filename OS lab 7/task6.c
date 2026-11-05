#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>

/*
 * Task 6: Kernel Coordination via Condition Variables
 * Objective: Construct a synchronized producer-consumer queue handling boundary checks
 *            and spurious wakeups via pthread_cond_wait, pthread_cond_signal.
 */

#define CAPACITY 5
#define TOTAL_ITEMS 15

int buffer[CAPACITY];
int count = 0;
int in = 0;
int out = 0;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;
pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;

void producer_enqueue(int item) {
    pthread_mutex_lock(&mutex);
    while (count == CAPACITY) {
        printf("[Producer] Buffer FULL. Waiting for space...\n");
        pthread_cond_wait(&not_full, &mutex); // Atomically releases mutex and sleeps
    }
    buffer[in] = item;
    in = (in + 1) % CAPACITY;
    count++;
    printf("[Producer] Enqueued item: %d (Count: %d/%d)\n", item, count, CAPACITY);
    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&mutex);
}

int consumer_dequeue(void) {
    pthread_mutex_lock(&mutex);
    while (count == 0) {
        printf("[Consumer] Buffer EMPTY. Waiting for item...\n");
        pthread_cond_wait(&not_empty, &mutex);
    }
    int item = buffer[out];
    out = (out + 1) % CAPACITY;
    count--;
    printf("[Consumer] Dequeued item: %d (Count: %d/%d)\n", item, count, CAPACITY);
    pthread_cond_signal(&not_full);
    pthread_mutex_unlock(&mutex);
    return item;
}

void* producer_thread(void* arg) {
    for (int i = 1; i <= TOTAL_ITEMS; i++) {
        producer_enqueue(i);
        usleep(30000); // 30ms simulation delay
    }
    return NULL;
}

void* consumer_thread(void* arg) {
    for (int i = 1; i <= TOTAL_ITEMS; i++) {
        int item = consumer_dequeue();
        (void)item;
        usleep(50000); // 50ms simulation delay
    }
    return NULL;
}

int main() {
    pthread_t prod, cons;

    printf("Starting Producer-Consumer Bounded Buffer with Condition Variables...\n");

    pthread_create(&prod, NULL, producer_thread, NULL);
    pthread_create(&cons, NULL, consumer_thread, NULL);

    pthread_join(prod, NULL);
    pthread_join(cons, NULL);

    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&not_full);
    pthread_cond_destroy(&not_empty);

    printf("Producer-Consumer coordination completed successfully.\n");
    return 0;
}
