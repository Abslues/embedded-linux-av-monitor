#ifndef FRAME_QUEUE_H
#define FRAME_QUEUE_H
#include <pthread.h>
struct frame_queue {
    int *data;

    unsigned int capacity;
    unsigned int head;
    unsigned int tail;
    unsigned int count;

    unsigned int dropped;
    int closed;

    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
};

int frame_queue_init(struct frame_queue *queue,unsigned int capacity);

int frame_queue_push(struct frame_queue *queue,int item);

int frame_queue_pop(struct frame_queue *queue,int *item);

int frame_queue_close(struct frame_queue *queue);

int frame_queue_deinit(struct frame_queue *queue);

#endif