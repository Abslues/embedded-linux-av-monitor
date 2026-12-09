#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <frame_queue.h>

int frame_queue_init(struct frame_queue *queue,unsigned int capacity)
{
    queue->head = 0;
    queue->tail = 0;
    queue->count = 0;
    queue->capacity = capacity;
    queue->dropped = 0;
    queue->closed = 0;

    queue->data = calloc(sizeof(int),capacity);
    if(queue->data == NULL)
    {
        perror("calloc");
        return -1;
    }
    pthread_mutex_init(&(queue->mutex),NULL);

    if(pthread_cond_init(&(queue->not_empty),NULL) != 0)
    {
        perror("cond init");
        free(queue->data);
        return -1;
    }
    return 0;  
}

int frame_queue_push(struct frame_queue *queue,int item)
{
    pthread_mutex_lock(&(queue->mutex));
    if(queue->closed == 1)
    {
        pthread_mutex_unlock(&(queue->mutex));
        fprintf(stderr, "queue has been closed\n");
        return -1;    
    }
    queue->data[queue->tail] = item;
    queue->tail = (queue->tail+1)%queue->capacity;
    if(queue->count == queue->capacity)
    {
        queue->dropped++;
        queue->head = (queue->head+1)%queue->capacity;    
    }
    else
    {
        queue->count++;    
    }
    pthread_cond_signal(&(queue->not_empty));
    pthread_mutex_unlock(&(queue->mutex));
    return 0;
}

int frame_queue_pop(struct frame_queue *queue,int *item)
{
    pthread_mutex_lock(&(queue->mutex));
    while((queue->count == 0) & (queue->closed == 0))
    {
        pthread_cond_wait(&(queue->not_empty),&(queue->mutex));
    }
    if(queue->closed == 1)
    {   
        while(queue->count > 0)
        {   
            (*item)++;
            queue->head = (queue->head+1)%queue->capacity;
            queue->count--;   
        }
        pthread_mutex_unlock(&(queue->mutex));
        fprintf(stderr, "queue has been closed\n");
        return -1;    
    }
    (*item)++;
    queue->head = (queue->head+1)%queue->capacity;
    queue->count--;

    pthread_mutex_unlock(&(queue->mutex));
    return 0;   
}

int frame_queue_close(struct frame_queue *queue)
{
    pthread_mutex_lock(&(queue->mutex));
    queue->closed = 1;
    pthread_cond_broadcast(&(queue->not_empty));
    pthread_mutex_unlock(&(queue->mutex));
    return 0;
}

int frame_queue_deinit(struct frame_queue *queue)
{
    if(queue->closed == 0)
    {
        pthread_mutex_unlock(&(queue->mutex));
        fprintf(stderr, "queue has not been closed\n");
        return -1;    
    }
    queue->head = 0;
    queue->tail = 0;
    queue->count = 0;
    queue->capacity = 0;
    queue->dropped = 0;
    queue->closed = 0;
    free(queue->data);
    pthread_mutex_destroy(&(queue->mutex));
    pthread_cond_destroy(&(queue->not_empty));
    return 0;
}