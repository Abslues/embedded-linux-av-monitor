#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

static volatile int count = 0;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg)
{
    for (int i = 0; i < 1000000; i++)
    {
        pthread_mutex_lock(&mutex);
        count++;
        pthread_mutex_unlock(&mutex);
    }
    return NULL;
}

int main()
{
    pthread_t tid1;
    pthread_t tid2;
    int ret;
    struct timespec start;
    struct timespec end;
    double cost_time_total = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    ret = pthread_create(&tid1, NULL, worker,NULL);
    if(ret != 0)
    {
        fprintf(stderr,"pthread creat:%s",strerror(ret));
        return 1;
    }
        ret = pthread_create(&tid2, NULL, worker,NULL);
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
    clock_gettime(CLOCK_MONOTONIC, &end);
    cost_time_total = (end.tv_sec - start.tv_sec) * 1000.0 + (end.tv_nsec - start.tv_nsec) / 1e6;
    printf("count = %d,Time = %.2f(ms)\n",count,cost_time_total);

    char dst[32 * 1024] = {0};         
}