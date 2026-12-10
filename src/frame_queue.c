#include <asm-generic/errno-base.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <frame_queue.h>

int frame_queue_init(struct frame_queue *queue,unsigned int capacity,size_t frame_length)
{   
    int ret;
    memset(queue,0,sizeof(struct frame_queue));

    queue->capacity = capacity;

    queue->buffer_manager = calloc(capacity,sizeof(buffer_manager));
    for(int i = 0;i < capacity;i++)
    {
        queue->buffer_manager[i].buffer = calloc(1,frame_length);
        queue->buffer_manager[i].length = frame_length;
    }
    if(queue->buffer_manager == NULL)
    {
        perror("calloc");
        return -1;
    }
    ret = pthread_mutex_init(&(queue->mutex),NULL);
    if(ret != 0)
    {
        fprintf(stderr,"mutex init:%s\n",strerror(ret));
        
        
    }

    ret = pthread_cond_init(&(queue->not_empty),NULL);
    if(ret != 0)
    {
        fprintf(stderr,"cond init:%s\n",strerror(ret));
        
        
    }
    return 0;  
}

int frame_queue_push(struct frame_queue *queue,const void *data,struct v4l2_buffer *dqbuf)
{
    pthread_mutex_lock(&(queue->mutex));
    if(queue->closed == 1)
    {
        pthread_mutex_unlock(&(queue->mutex));
        fprintf(stderr, "queue has been closed\n");
        return -1;    
    }
   

    memcpy(queue->buffer_manager[queue->tail].buffer,data,dqbuf->bytesused);
    
    
    queue->buffer_manager[queue->tail].bytesused = dqbuf->bytesused;
    
    queue->buffer_manager[queue->tail].sequence = dqbuf->sequence;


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

int frame_queue_pop(struct frame_queue *queue,buffer_manager *work_frame_manager)
{   
    void* temp;
    pthread_mutex_lock(&(queue->mutex));
    while((queue->count == 0) && (queue->closed == 0))
    {
        pthread_cond_wait(&(queue->not_empty),&(queue->mutex));
    }
    if(queue->closed == 1)
    {   
        if(queue->count > 0)      
        {   
            work_frame_manager->buffer = queue->buffer_manager[queue->head].buffer;
            work_frame_manager->bytesused = queue->buffer_manager[queue->head].bytesused;
            queue->head = (queue->head+1)%queue->capacity;
            queue->count--;
            pthread_mutex_unlock(&(queue->mutex));                   
            return 1;
        }
        if(queue->count == 0)
        {
            fprintf(stderr, "queue has been closed and no frame left\n");
            pthread_mutex_unlock(&(queue->mutex));
            return -1;     
        }    
    }
    work_frame_manager->bytesused = queue->buffer_manager[queue->head].bytesused;
    work_frame_manager->sequence = queue->buffer_manager[queue->head].sequence;
    temp = work_frame_manager->buffer;
    work_frame_manager->buffer = queue->buffer_manager[queue->head].buffer;
    queue->buffer_manager[queue->head].buffer = temp;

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
        fprintf(stderr, "queue has not been closed\n");
        return -1;    
    }
    for(int i = 0;i < queue->capacity;i++)
    {
        free(queue->buffer_manager[i].buffer);
    }
    free(queue->buffer_manager);
    
    pthread_mutex_destroy(&(queue->mutex));
    pthread_cond_destroy(&(queue->not_empty));
    return 0;
}