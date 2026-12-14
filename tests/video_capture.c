#include <asm-generic/errno-base.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <limits.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>
#include "video_query.h"

int main(int argc, char *argv[])
{
    int fd;
    int ret = EXIT_FAILURE;
    char pixel[5] = {0};

    struct v4l2_capability cap = {0};
    unsigned int caps;

    struct v4l2_format fmt = {0};
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    
    struct v4l2_streamparm parm = {0};
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    double fps;

    struct v4l2_requestbuffers req = {0};
    req.count = 8;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    struct v4l2_buffer buf = {0};
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    int last_mapped = -1;

    struct v4l2_buffer qbuf = {0};
    qbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    qbuf.memory = V4L2_MEMORY_MMAP;

    struct v4l2_buffer dqbuf = {0};
    dqbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    dqbuf.memory = V4L2_MEMORY_MMAP;

    int Frame_count = -1;
    uint64_t bytesused_total = 0;
    unsigned int bytesused_biggest = 0;
    unsigned int bytesused_smallest = UINT_MAX;
    double average_bytesused = 0;
    double biterate = 0;
    double total_time = 0;
    uint32_t last_sequence = -1;
    uint32_t drop_frame = 0;

    useconds_t delay_us;

    struct timespec start;
    struct timespec end;
    struct timespec cost_time1;
    struct timespec cost_time2;
    double cost_time_total = 0;


    enum v4l2_buf_type type;
    type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    struct video_buffer {
    void *start;
    size_t length;
    };
    struct video_buffer *video_buffers;

    struct pollfd pfd = {0};
    int poll_ret = 0;

#ifdef STORAGE_SINGLE_JPEG
    FILE *fp;
    ssize_t written = 0;
    ssize_t n = 0;
#endif
    // 检查命令行参数
    if((argc != 2) & (argc != 3))
    {
        fprintf(stderr, "Usage: %s <video_device> [delay_ms]\n", argv[0]);
        goto exit;
    }

    delay_us = argc == 3 ? (useconds_t)atoi(argv[2])*1000 : 0;
    

    printf("=================================================\n");

    // 打开视频设备
    fd = open(argv[1],O_RDWR | O_NONBLOCK);
    if(fd < 0)
    {
        perror("open");
        goto exit;
    }
    // 调用VIDIOC_QUERYCAP查询设备能力
    if(ioctl(fd,VIDIOC_QUERYCAP,&cap) < 0)
    {
        perror("query capability");
        goto out_close;
        
    }
    printf("Driver:%s\nDevice:%s\n",cap.driver,cap.card);

    if (cap.capabilities & V4L2_CAP_DEVICE_CAPS)
    {
        caps = cap.device_caps;
    }
    else
    {
        caps = cap.capabilities;
    }

    if (!(caps & V4L2_CAP_VIDEO_CAPTURE) || !(caps & V4L2_CAP_STREAMING))
    {
        fprintf(stderr, "Unsupported video device\n");
        goto out_close;
    }

    //调用VIDIOC_G_FMT查询视频格式
    if(xioctl(fd, VIDIOC_G_FMT, &fmt) < 0)
    {
       perror("get format");
       goto out_close; 
    }
    getfourcc(fmt.fmt.pix.pixelformat, pixel);
    printf("\n\nCurrent format:\n    Pixelformat: %s\n    Resoulution: %ux%u\n    Bytes per line: %u\n    Image size: %u\n",pixel,fmt.fmt.pix.width,fmt.fmt.pix.height,fmt.fmt.pix.bytesperline,fmt.fmt.pix.sizeimage);

    //调用VIDIOC_G_PARM查询视频帧率
    if(xioctl(fd, VIDIOC_G_PARM, &parm) < 0)
    {
       perror("get parameter");
       goto out_close; 
    }
    fps = ((parm.parm.capture.timeperframe.denominator > 0) && (parm.parm.capture.timeperframe.numerator > 0)) ? (double)parm.parm.capture.timeperframe.denominator/parm.parm.capture.timeperframe.numerator  : -1;
    printf("Current Fps: %.2f\n",fps);

    //调用VIDIOC_S_FMT将视频格式设置为MJPEG,640x480
    fmt.fmt.pix.width = 640;
    fmt.fmt.pix.height = 480;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_MJPEG;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;

    fmt.fmt.pix.bytesperline = 0;
    fmt.fmt.pix.sizeimage = 0;
    printf("\n\nRequest format:\n    Pixelformat: MJPEG\n    Resoulution: 640x480\n    Bytes per line: ...\n    Image size: ...\n");

    if(xioctl(fd, VIDIOC_S_FMT, &fmt) < 0)
    {
       perror("set format");
       goto out_close; 
    }
    getfourcc(fmt.fmt.pix.pixelformat, pixel);
    printf("Real format:\n    Pixelformat: %s\n    Resoulution: %ux%u\n    Bytes per line: %u\n    Image size: %u\n",pixel,fmt.fmt.pix.width,fmt.fmt.pix.height,fmt.fmt.pix.bytesperline,fmt.fmt.pix.sizeimage);

    //如果支持设置帧间隔，就调用VIDIOC_S_PARM将帧率设置为30
    if (parm.parm.capture.capability & V4L2_CAP_TIMEPERFRAME)
    {   
        parm.parm.capture.timeperframe.numerator = 1;
        parm.parm.capture.timeperframe.denominator = 30;
        printf("\n\nRequest Fps: 30.00\n");

        if(xioctl(fd, VIDIOC_S_PARM, &parm) < 0)
        {
            perror("set parameter");
            goto out_close;
        }
        fps = ((parm.parm.capture.timeperframe.denominator > 0) && (parm.parm.capture.timeperframe.numerator > 0)) ? (double)parm.parm.capture.timeperframe.denominator/parm.parm.capture.timeperframe.numerator  : -1;
        printf("Real Fps: %.2f\n",fps); 
    }
    else
    {
        printf("Not support configure fps\n");
    }

     //调用VIDIOC_REQBUFS申请四个缓冲区
    if(xioctl(fd,VIDIOC_REQBUFS,&req) < 0 || req.count ==0)
    {
        perror("request buffer");
        goto out_close; 
    }
    printf("Requested buffers: 8\n");
    printf("Allocated buffers: %u\n",req.count);

    //用calloc申请一块区域保存管理缓冲区信息的数组
    video_buffers = calloc(req.count, sizeof(*video_buffers));
    if (video_buffers == NULL)
    {
        perror("calloc");
        goto out_freealloc;
    }

    //调用VIDIOC_QUERYBUF查询申请到的缓冲区的信息，并用mmap进行映射
    for(buf.index = 0;buf.index < req.count;buf.index++)
    {
        if(xioctl(fd,VIDIOC_QUERYBUF,&buf) < 0)
        {
            perror("query buffer");
            goto out_unmap; 
        }
        void *start = mmap(NULL,buf.length,PROT_READ | PROT_WRITE,MAP_SHARED,fd,buf.m.offset);
        if (start == MAP_FAILED)
        {
            perror("mmap");
            goto out_unmap;
        }
        last_mapped++;
        video_buffers[buf.index].start = start;
        video_buffers[buf.index].length = buf.length;
        printf("\n\nBuffer[%u]:\n    Length:%u\n    Offset:%u\n    Address%p\n",buf.index,buf.length,buf.m.offset,video_buffers[buf.index].start);        
    }
    printf("All buffers mapped successfully.\n");

    /*
        接下来尝试获得一帧图像：先用VIDIOC_QBUF将缓冲区交给驱动，
        然后使用VIDIOC_STREAMON开始采集，然后VIDIOC_DQBUF取出一帧图像，目前只取一帧，
        检查取出的帧的标志位是否有错误，接着把它写入/root目录下的frame.jpg中，
        最后VIDIOC_STREAMOFF关闭图像采集
    */
    
    for(qbuf.index = 0;qbuf.index < req.count;qbuf.index++)
    {
        if(xioctl(fd,VIDIOC_QBUF,&qbuf) < 0)
        {
            perror("queue buffer");
            goto out_unmap;               
        }
        printf("queue buffer%u\n",qbuf.index);
    }

    pfd.fd = fd;
    pfd.events = POLLIN;

    if(xioctl(fd,VIDIOC_STREAMON,&type) < 0)
    {
        perror("streamon");
        goto out_unmap;               
    }
    printf("start stream...\n");

    while(Frame_count < 300)
    {
        poll_ret = poll(&pfd,1,5000);
        if (poll_ret < 0)
        {
            perror("poll");
            goto out_streamoff;
        }

        if (poll_ret == 0)
        {
            fprintf(stderr, "Capture timeout\n");
            goto out_streamoff;
        }

        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
        {
            fprintf(stderr, "Camera poll error: 0x%x\n",(unsigned int)pfd.revents);
            goto out_streamoff;
        }

        if (!(pfd.revents & POLLIN))
        {
            fprintf(stderr, "No readable event\n");
            goto out_streamoff;
        }
        while(xioctl(fd,VIDIOC_DQBUF,&dqbuf) == 0)
        {
            if(dqbuf.flags & V4L2_BUF_FLAG_ERROR)
            {
                fprintf(stderr,"dequeue buffer was wrong");
                goto out_streamoff; 
            }
            
            clock_gettime(CLOCK_MONOTONIC, &cost_time1);
            Frame_count++;
            switch(Frame_count){
                case 0:
                clock_gettime(CLOCK_MONOTONIC, &start);
                break;
                case 300:
                clock_gettime(CLOCK_MONOTONIC, &end);
                break;
                case 301:
                Frame_count--;
                goto capture_over;
            }
            drop_frame += (dqbuf.sequence-last_sequence-1);
            bytesused_biggest = dqbuf.bytesused > bytesused_biggest ? dqbuf.bytesused : bytesused_biggest;
            bytesused_smallest = dqbuf.bytesused < bytesused_smallest ? dqbuf.bytesused : bytesused_smallest;
            bytesused_total += dqbuf.bytesused;
            
            printf("Frame %d: index=%u,sequence=%u,bytesused=%u,dropframe=%u\n",Frame_count,dqbuf.index,dqbuf.sequence,dqbuf.bytesused,(dqbuf.sequence-last_sequence-1));
            last_sequence = dqbuf.sequence;

            usleep(delay_us);

            if(xioctl(fd,VIDIOC_QBUF,&dqbuf) < 0)
            {
                perror("queue buffer");
                goto out_streamoff;               
            }
            clock_gettime(CLOCK_MONOTONIC, &cost_time2);
            printf("handle this frame spend:%.2f(ms)\n",((double)cost_time2.tv_sec-cost_time1.tv_sec+(cost_time2.tv_nsec-cost_time1.tv_nsec)/1000000000.0)*1000);
            cost_time_total += ((double)cost_time2.tv_sec-cost_time1.tv_sec+(cost_time2.tv_nsec-cost_time1.tv_nsec)/1000000000.0)*1000; 
        }
        if(errno != EAGAIN)
        {
            perror("dqbuf");
            goto out_streamoff;
        }
    }
capture_over:
    total_time = (double)(end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec)/ 1000000000.0;
    fps = (Frame_count+1)/total_time;
    average_bytesused = (double)bytesused_total/(Frame_count+1);
    biterate = (double)(bytesused_total*8.0)/1000000/total_time;
    printf("\n\n\nnumber of buffer:%u,additional block time when handle 1 frame:%u(ms)\n",req.count,delay_us/1000);
    printf("Total frame: %d,Time cost:%.2f,Fps:%.2f,Average bytesused:%.2f,Biggest bytesused:%u,Smallest bytesused:%u,Average bitrate:%.2f(Mbps),Total drop frame:%u,Average time to handle 1 farme:%2f(ms)\n",Frame_count+1,total_time,fps,average_bytesused,bytesused_biggest,bytesused_smallest,biterate,drop_frame,cost_time_total/(double)(Frame_count+1));


#ifdef STORAGE_SINGLE_JPEG
    fp = fopen("/root/frame.jpg","wb");
    if (!fp)
	{
        perror("fopen");
        goto out_streamoff;
    }

    while((size_t)written < dqbuf.bytesused)
    {
        n = fwrite((unsigned char*)video_buffers[dqbuf.index].start+written,1,dqbuf.bytesused-written,fp);
        if(n == 0)
        {
            perror("fwrite");
            goto out_fclose;
        }
        written += n;
    }
#endif



    //最后统一释放资源并退出
    ret = EXIT_SUCCESS;
#ifdef STORAGE_SINGLE_JPEG    
out_fclose:
    if(fclose(fp) == EOF)
    {
        perror("fclose");
        ret = EXIT_FAILURE;
    }
#endif
out_streamoff:
    if(xioctl(fd, VIDIOC_STREAMOFF, &type) < 0)
    {
        perror("streamoff");
        ret = EXIT_FAILURE;
    }
out_unmap:
    while(last_mapped >= 0)
    {
        if(munmap(video_buffers[last_mapped].start,video_buffers[last_mapped].length) < 0) 
        {
            perror("munmap");
            ret = EXIT_FAILURE;
        }   
        last_mapped--;
    }
out_freealloc:
    free(video_buffers);

    req.count = 0;
    if(xioctl(fd,VIDIOC_REQBUFS,&req) < 0)
    {
        perror("release buffers");
        ret = EXIT_FAILURE;    
    } 
out_close:
    if(close(fd) < 0)
    {
        perror("close");
        ret = EXIT_FAILURE;    
    }
exit: 
    printf("Resources released.\n");
    printf("=================================================\n\n\n\n\n");
    return ret;
}