#ifndef FRAME_QUEUE_H
#define FRAME_QUEUE_H
#include <pthread.h>
#include <stdint.h>
#include <linux/videodev2.h>
typedef struct frame_queue_buffer_manager{
    char *buffer;
    unsigned int length;
    unsigned int bytesused;
    unsigned int sequence;
} buffer_manager;

struct frame_queue {
    buffer_manager *buffer_manager;

    unsigned int capacity;
    unsigned int head;
    unsigned int tail;
    unsigned int count;

    unsigned int dropped;
    int closed;

    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
};



int frame_queue_init(struct frame_queue *queue,unsigned int capacity,size_t frame_length);

int frame_queue_push(struct frame_queue *queue,const void *data,struct v4l2_buffer *dqbuf);

int frame_queue_pop(struct frame_queue *queue,buffer_manager *work_frame_manager,int *extra_condition);

int frame_queue_close(struct frame_queue *queue);

int frame_queue_deinit(struct frame_queue *queue);

#endif