#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <linux/videodev2.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/eventfd.h>
#include <sys/poll.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/signalfd.h>
#include <stdatomic.h>
#include <video_query.h>
#include "frame_queue.h"
#include "video_capture.h"
#include "network.h"
atomic_bool stop_requested = false;


int listen_fd;
int client_fd;

int event_fd;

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

/*
    生产者线程：负责开启stream，关闭stream。
		      从驱动缓冲区队列中取出缓冲区，并把缓冲区复制到应用程序的缓冲区中，然后把缓冲区归还给驱动
*/
void *producer(void *arg)
{      
    int last_sequence = -1;
    int lost_total_sequence = 0;   
    int capture_frame = 0;   
    struct frame_queue* queue = arg;
    size_t broken_freame = 0;
    uint64_t value = 1;
      
    if(video_start_stream(&dev) != EXIT_SUCCESS)
    {
        goto device_error;
    }
    printf("start stream\n");
    while(!atomic_load(&stop_requested))
    {    
        if(video_get_frame(&dev,&dqbuf,5000) != EXIT_SUCCESS)
        {
            goto device_error;
        }
        if(dqbuf.flags & V4L2_BUF_FLAG_ERROR)
        {   
            broken_freame++;            
        }
        else
        {
            frame_queue_push(queue,dev.buffers[dqbuf.index].start,&dqbuf);
            lost_total_sequence += dqbuf.sequence-last_sequence-1;
            last_sequence = dqbuf.sequence;    
        }
                                
        if(video_put_frame(&dev,&dqbuf) != EXIT_SUCCESS)
        {
            goto device_error;
        }
              
        capture_frame++;
        //printf("frame:%d\n",capture_frame);
    }
    if(video_stop_stream(&dev) != EXIT_SUCCESS)
    {
        goto device_error;
    }
    printf("capture frame:%d,ropped frame:%d,lost frame:%d,broken frame:%zu\n",capture_frame,queue->dropped,lost_total_sequence,broken_freame);
    return NULL;
device_error:
    write(event_fd, &value, sizeof(value));    
    frame_queue_close(queue);   
    return (void*)-1;
}

void *consumer(void *arg)
{           
    int ret = 0;
    int consume_frame = 0;
    buffer_manager work_frame_manager = {0};
    work_frame_manager.length = dev.buffer_longest_length;
    //ssize_t net_bytesused;
    const char end[] = "--frame--\r\n";
    struct session* session = arg;
    
    work_frame_manager.buffer = calloc(1,work_frame_manager.length);
    if(work_frame_manager.buffer == NULL)
    {   
        send_all(session->fd, end, sizeof(end) - 1, 0);
        return (void *)-1;
    }
    
    while(ret >= 0 && session->session_close_request == 0)
    {
        ret = frame_queue_pop(session->queue,&work_frame_manager,&(session->session_close_request));
        if(ret < 0)
        {
            break;
        }
        consume_frame++;

        ret = http_send_frame(session->fd, work_frame_manager.buffer, work_frame_manager.bytesused);   
    }

    send_all(session->fd, end, sizeof(end) - 1, 0);
    free(work_frame_manager.buffer);

    printf("consumed frame:%d\n",consume_frame);
    return NULL;
}

int main(int argc,char *argv[])
{
    struct video_config config = {
    .pixelformat = V4L2_PIX_FMT_MJPEG,
    .width = 640,
    .height = 480,
    .fps = 30,
    .buffer_count =8,
    };
    
    struct frame_queue queue;

    char pixel[5] = {0};

    if(argc != 2)
    {
        fprintf(stderr, "Usage: %s <video_device>\n", argv[0]);
        return -1;
    }

    if(video_init(&dev, argv[1], &config) != EXIT_SUCCESS)
    {
        return -1;
    }
    if(frame_queue_init(&queue,dev.buffer_count,dev.buffer_longest_length) != 0) 
    {
        video_deinit(&dev);
        return -1;
    }
    getfourcc(dev.pixelformat, pixel);
    printf("Pixelformat:%s\nResoulution:%ux%u\nFps:%.2f\nBuffercount:%u\n",pixel,dev.width,dev.height,dev.fps,dev.buffer_count);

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
    int reuse = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) 
    {
        perror("setsockopt(SO_REUSEADDR) failed");
        close(listen_fd);
        return -1;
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


    char request[8192];    //为请求头留出足够大的空间，如果小了，比如一开始设置的256，就有可能接收不到完整的请求头
    uint64_t connect_time = 0;
    struct session session={
        .queue = &queue,
        .session_close_request = 1, 
    };

    event_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &mask, NULL);
    int signal_fd = signalfd(-1,&mask,SFD_NONBLOCK | SFD_CLOEXEC);
    if(signal_fd == -1)
    {
        perror("signalfd");
        return 1;
    }

    struct pollfd fds[] = {
            {
                .fd = listen_fd,
                .events = POLLIN,
            },
            {
                .fd = event_fd,
                .events = POLLIN,
            },
            {
                .fd = signal_fd,
                .events = POLLIN,
            },
        };
/*
主线程负责处理网络连接，解析http请求头。如果不是期望的请求，或连接失败或连接关闭，则重试。
如果http请求URI为/，则等待请求为/stream，只有请求为/stream时，才算网络连接成功，并开始MJPEG视频流传输
只有第一次网络连接成功时，开启生产者线程，在程序退出时关闭消费者线程
每次网络连接开始时，开启消费者线程传输MJEPG视频流，连接结束时关闭
*/

    while(1)
    {   
        
        ret = poll(fds,3,-1);
        if(ret < 0)
        {   
            perror("poll");
            return 1;
        }
        if((fds[1].revents & POLLIN) || (fds[2].revents & POLLIN))
        {   
            atomic_store(&stop_requested, true);  
            fprintf(stderr,"device error or program terminated\n");
            break;    
        }   
        
        client_fd = accept(listen_fd, NULL, NULL);

        if (client_fd < 0)
        {
            continue;
        }

        printf("Client connected\n");

        if(http_recv_request(client_fd,request,sizeof(request)) != 0)
        {   
            close(client_fd);
            continue;
        }
        //printf("%s\n",request);
        ret = http_parse_request(client_fd,request);
        if(ret < 0)
        {
            close(client_fd);
            continue;
        }
        if(ret == 0)
        {
            close(client_fd);
            continue;        
        }
        printf("start streaming\n");

        //connect_time用来统计开始stream传输的次数，只有第一次开始传输时，才开启生产者线程
        connect_time++;
        if(connect_time == 1)
        {
            ret = pthread_create(&tid1,NULL,producer,&queue);
            if(ret != 0)
            {
                fprintf(stderr,"pthread creat:%s",strerror(ret));
                return 1;
            }
        }

        if(session.session_close_request == 0)
        {      
            pthread_mutex_lock(&(queue.mutex));
            session.session_close_request = 1;   
            pthread_cond_broadcast(&(queue.not_empty));
            pthread_mutex_unlock(&(queue.mutex));
            shutdown(session.fd, SHUT_RDWR);
            //防止消费者阻塞在pop或send
            ret = pthread_join(tid2,NULL);        
            if (ret != 0)
            {
                fprintf(stderr, "pthread_join: %s\n",strerror(ret));
                return 1;            
            }
            close(session.fd);
        }
        session.fd = client_fd;
        session.session_close_request = 0;
        ret = pthread_create(&tid2,NULL,consumer,&session);
        if(ret != 0)
        {
            fprintf(stderr,"pthread creat:%s",strerror(ret));
            return 1;
        }
        
    }

    if(session.session_close_request == 0)
    {   
        pthread_mutex_lock(&(queue.mutex));
        session.session_close_request = 1;   
        pthread_cond_broadcast(&(queue.not_empty));
        pthread_mutex_unlock(&(queue.mutex));
        shutdown(session.fd, SHUT_RDWR);
        //防止消费者阻塞在pop或send
        ret = pthread_join(tid2,NULL);        
        if (ret != 0)
        {
            fprintf(stderr, "pthread_join: %s\n",strerror(ret));
            return 1;            
        }
        close(session.fd);
    }

    ret = pthread_join(tid1,NULL);        
    if(ret != 0)
    {
        fprintf(stderr, "pthread_join: %s\n",strerror(ret));
        return 1;
    }
     
    frame_queue_deinit(&queue);    
    video_deinit(&dev);    
    
    return 0;
}