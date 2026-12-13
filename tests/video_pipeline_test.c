#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <linux/videodev2.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include "frame_queue.h"
#include "video_capture.h"

int listen_fd;
int client_fd;


int send_all(int fd, const void *buf, size_t size, int flags)
{   
    const unsigned char *p = buf;
    size_t sendn = 0;
    ssize_t n = 0;
    while(sendn < size)
    {   
        n = send(fd, p + sendn, size - sendn, flags | MSG_NOSIGNAL);
        if(n < 0)
        {
            return -1;
        }
         if (n == 0)
        {
            errno = EIO;
            return 1;
        }
        sendn += n;
    }
    return 0;    
}

struct video_device dev = {
    .fd = -1,
};


struct v4l2_buffer dqbuf = {
    .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
    .memory = V4L2_MEMORY_MMAP,
};

struct timespec pstart;
struct timespec pend;
struct timespec cstart;
struct timespec cend;


void *producer(void *arg)
{      
    int last_sequence = -1;
    int lost_total_sequence = 0;   
    int capture_frame = 0;   
    struct frame_queue* queue = arg;
    clock_gettime(CLOCK_MONOTONIC, &pstart);   
    video_start_stream(&dev);
    printf("start stream\n");
    while(capture_frame < 300)
    {    
        video_get_frame(&dev,&dqbuf,5000);
        
        lost_total_sequence += dqbuf.sequence-last_sequence-1;
        last_sequence = dqbuf.sequence;
        frame_queue_push(queue,dev.buffers[dqbuf.index].start,&dqbuf);
        
        video_put_frame(&dev,&dqbuf);
              
        capture_frame++;
    }
    video_stop_stream(&dev);
    clock_gettime(CLOCK_MONOTONIC, &pend);
    frame_queue_close(queue);
    printf("capture frame:%d,ropped frame:%d,lost frame:%d\n",capture_frame,queue->dropped,lost_total_sequence);
    return NULL;
}

void *consumer(void *arg)
{           
    int ret = 0;
    int consume_frame = 0;
    buffer_manager work_frame_manager = {0};
    work_frame_manager.length = dev.buffer_longest_length;
    ssize_t net_bytesused;
    
    work_frame_manager.buffer = calloc(1,work_frame_manager.length);

    struct frame_queue* queue = arg;
    clock_gettime(CLOCK_MONOTONIC, &cstart);
    while(ret >= 0)
    {
        ret = frame_queue_pop(queue,&work_frame_manager);
        if(ret < 0)
        {
            break;
        }
        consume_frame++;
        net_bytesused = htonl(work_frame_manager.bytesused);
        if(send_all(client_fd,&net_bytesused,sizeof(net_bytesused),0) < 0)
        {
            perror("send");
            return (void*)-1;
        }
        if(send_all(client_fd,work_frame_manager.buffer,work_frame_manager.bytesused,0) < 0)
        {
            perror("send");
            return (void*)-1;
        }    
        
    }
    clock_gettime(CLOCK_MONOTONIC, &cend);
    FILE* fp;
    int n = 0;
    int written = 0;

    fp = fopen("/root/frame.jpg","wb");
    if (!fp)
	{
        perror("fopen");
        return (void *)-1;
    }
    
    while((size_t)written < work_frame_manager.bytesused)
    {
        n = fwrite((unsigned char*)work_frame_manager.buffer+written,1,work_frame_manager.bytesused-written,fp);
        if(n == 0)
        {
            perror("fwrite");
            return (void *)-1;
        }
        written += n;
        printf("total size:%u,this time written:%d,total writen:%d\n",work_frame_manager.bytesused,n,written);
    }
    free(work_frame_manager.buffer);
    fclose(fp);

    printf("consumed frame:%d\n",consume_frame);
    return NULL;
}



int main(int argc,char *argv[])
{
    struct video_config config = {
    .pixelformat = V4L2_PIX_FMT_MJPEG,
    .width = 680,
    .height = 480,
    .fps = 30,
    .buffer_count =8,
    };
    
    struct frame_queue queue;

    char pixel[5] = {0};

    if(argc != 2)
    {
        fprintf(stderr, "Usage: %s <video_device> [delay_ms]\n", argv[0]);
        return -1;
    }

    video_init(&dev, argv[1], &config); 

    getfourcc(dev.pixelformat, pixel);
    printf("Pixelformat:%s\nResoulution:%ux%u\nFps:%.2f\nBuffercount:%u\n",pixel,dev.width,dev.height,dev.fps,dev.buffer_count);

    frame_queue_init(&queue,dev.buffer_count,dev.buffer_longest_length);
    printf("frame queue init\n");


    pthread_t tid1;
    pthread_t tid2;
    int ret;

    

    struct sockaddr_in addr = {0};

    listen_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (listen_fd < 0)
    {
        perror("socket");
        return 1;
    }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listen_fd,(struct sockaddr *)&addr,sizeof(addr)) < 0)
    {
        perror("bind");
        close(listen_fd);
        return 1;
    }

    if (listen(listen_fd, 5) < 0)
    {
        perror("listen");
        close(listen_fd);
        return 1;
    }

    printf("Waiting for client...\n");

    client_fd = accept(listen_fd, NULL, NULL);

    if (client_fd < 0)
    {
        perror("accept");
        close(listen_fd);
        return 1;
    }

    printf("Client connected\n");


    ret = pthread_create(&tid1,NULL,producer,&queue);
    if(ret != 0)
    {
        fprintf(stderr,"pthread creat:%s",strerror(ret));
        return 1;
    }
    ret = pthread_create(&tid2,NULL,consumer,&queue);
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
    printf("producer cost time:%.2f(ms)\n",elapsed_ms(pstart,pend));
    printf("consumer cost time%.2f(ms)\n",elapsed_ms(cstart,cend));
    video_deinit(&dev);
    frame_queue_deinit(&queue);
    return 0;

}