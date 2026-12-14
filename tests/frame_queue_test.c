#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <frame_queue.h>


void *producer(void *arg)
{
    struct frame_queue *queue = arg;

    for (int i = 0; i < 300; i++)
    {
        frame_queue_push(queue,i);
        usleep(33000);
    }

    frame_queue_close(queue);

    return NULL;
}

void *consumer(void *arg)
{
    struct frame_queue *queue = arg;
    int frame = 0;

    while (1)
    {
        int ret = frame_queue_pop(queue, &frame);

        if (ret != 0)
            break;

        printf("Consume frame: %d\n", frame);

        usleep(10000);
    }
    printf("total frame:%d\n",frame);
    return NULL;
}
int main()
{   
    struct frame_queue container1;
    pthread_t tid1;
    pthread_t tid2;
    int ret;
    frame_queue_init(&container1, 4);

    ret = pthread_create(&tid1,NULL,producer,&container1);
    if(ret != 0)
    {
        fprintf(stderr,"pthread creat:%s",strerror(ret));
        return 1;
    }
    ret = pthread_create(&tid2,NULL,consumer,&container1);
    if(ret != 0)
    {
        fprintf(stderr,"pthread creat:%s",strerror(ret));
        return 1;
    }
    ret = pthread_join(tid1,NULL);        
    if (ret != 0)
    {
        fprintf(stderr, "pthread_join: %s\n",strerror(ret));
        return 1;
    }
    ret = pthread_join(tid2,NULL);        
    if (ret != 0)
    {
        fprintf(stderr, "pthread_join: %s\n",strerror(ret));
        return 1;
    }
    printf("dropped frame:%u\n",container1.dropped);
    frame_queue_deinit(&container1);    
    

    return 0;
}