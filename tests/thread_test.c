#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

void* Thread1(void * arg)
{
    for(int i = 0; i < 5;i++)
    {
        printf("%s:%d\n",(char *)arg,i);
        sleep(1);
        
    }
    return NULL;
}

int main()
{   
    pthread_t tid;
    int ret;
    ret = pthread_create(&tid, NULL, Thread1,"Thread1");
    if(ret < 0)
    {
        fprintf(stderr,"pthread creat:%s",strerror(ret));
        return 1;
    }
    ret = pthread_create(&tid, NULL, Thread1,"Thread2");
    if(ret < 0)
    {
        fprintf(stderr,"pthread creat:%s",strerror(ret));
        return 1;
    }
    for(int i = 0; i < 5;i++)
    {
        printf("Main:%d\n",i);
        sleep(1);
        
    }
/*   
    ret = pthread_join(tid,NULL);        
    if (ret != 0)
    {
        fprintf(stderr, "pthread_join: %s\n",
                strerror(ret));
        return 1;
    }
*/ 
/*
    struct timespec start;
    struct timespec time;
    struct timespec end;
    double cost_time_total = 0;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for(int i = 0;i < 1000000;i++)
    {
        clock_gettime(CLOCK_MONOTONIC, &time);    
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    cost_time_total = (end.tv_sec - start.tv_sec) * 1000.0 + (end.tv_nsec - start.tv_nsec) / 1e6;
    printf("Time cost:%.2f(ms)\n",cost_time_total);
*/



    return 0;
}