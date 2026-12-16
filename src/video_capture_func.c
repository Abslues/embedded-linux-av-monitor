#include <asm-generic/errno-base.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <limits.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>
#include "video_capture.h"
#include "video_query.h"

int video_init(struct video_device *dev,const char *device_name,const struct video_config *config)
{   
    if(dev->state & INIT_SUCCESS)
    {
        goto init_success;
    }
    int fd;
    struct v4l2_capability cap = {0};
    unsigned int caps;

    struct v4l2_format fmt = {0};
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.pixelformat = config->pixelformat;
    fmt.fmt.pix.width =config->width;
    fmt.fmt.pix.height = config->height;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;
    fmt.fmt.pix.bytesperline = 0;
    fmt.fmt.pix.sizeimage = 0;

    struct v4l2_streamparm parm = {0}; 
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    parm.parm.capture.timeperframe.numerator = 1;
    parm.parm.capture.timeperframe.denominator = config->fps;
    double fps;

    struct v4l2_requestbuffers req= {0};
    req.count = config->buffer_count;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    struct v4l2_buffer buf = {0};
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    int mmap_count = -1;

    fd = open(device_name,O_RDWR | O_NONBLOCK);
    if(fd <0)
    {
        perror("open");
        goto init_fail_exit;   
    }
    dev->fd = fd;

    if(xioctl(fd,VIDIOC_QUERYCAP,&cap) < 0)
    {
        perror("query capability");
        goto init_fail_close;    
    }
    if(cap.capabilities & V4L2_CAP_DEVICE_CAPS)
    {
        caps = cap.device_caps;
    }
    else
    {
        caps = cap.capabilities;
    }
    printf("Driver:%s\nDevice:%s\n",cap.driver,cap.card);
    if(!(caps & V4L2_CAP_VIDEO_CAPTURE) || !(caps & V4L2_CAP_STREAMING))
    {
        fprintf(stderr,"Unsupported video device\n");
        goto init_fail_close;
    }

    if(xioctl(fd,VIDIOC_S_FMT,&fmt) < 0)
    {
        perror("set format");
        goto init_fail_close;    
    }
    dev->pixelformat = fmt.fmt.pix.pixelformat;
    dev->width = fmt.fmt.pix.width;
    dev->height = fmt.fmt.pix.height;

    if(xioctl(fd,VIDIOC_S_PARM,&parm) < 0)
    {
        perror("set parameter");
        goto init_fail_close;     
    }
    fps = ((parm.parm.capture.timeperframe.denominator > 0) && (parm.parm.capture.timeperframe.numerator > 0)) ? (double)parm.parm.capture.timeperframe.denominator/parm.parm.capture.timeperframe.numerator  : -1;
    dev->fps = fps;

    if(xioctl(fd,VIDIOC_REQBUFS,&req) < 0)
    {
        perror("request buffers");
        goto init_fail_close;     
    }
    dev->buffer_count = req.count;

    dev->buffers = calloc(req.count,sizeof(struct video_buffer));
    if (dev->buffers == NULL)
    {
        perror("calloc");
        goto init_fail_release_buf;
    }

    for(buf.index = 0;buf.index < req.count;buf.index++)
    {
        if(xioctl(fd,VIDIOC_QUERYBUF,&buf) < 0)
        {
            perror("query buffer");
            goto init_fail_unmap; 
        }
        dev->buffer_longest_length = buf.length > dev->buffer_longest_length ? buf.length : dev->buffer_longest_length; 
        void *start = mmap(NULL,buf.length,PROT_READ | PROT_WRITE,MAP_SHARED,fd,buf.m.offset);
        if(start == MAP_FAILED)
        {
            perror("mmap");
            goto init_fail_unmap;    
        }
        dev->buffers[buf.index].length = buf.length;
        dev->buffers[buf.index].start = start;
        mmap_count++;
    }
    dev->mapped_count = mmap_count;

init_success:
    dev->state |= INIT_SUCCESS;
    return EXIT_SUCCESS;

init_fail_unmap:
    while(mmap_count >= 0)
    {
        munmap(dev->buffers[mmap_count].start,dev->buffers[mmap_count].length);
        mmap_count--;
    }
init_fail_free:
    free(dev->buffers);
init_fail_release_buf:
    req.count = 0;
    if(xioctl(fd,VIDIOC_REQBUFS,&req) < 0)
    {
        perror("release buffers");
    }
init_fail_close:
    close(fd);
init_fail_exit:
    memset(dev,0,sizeof(*dev));
    dev->fd = -1;
    dev->buffers = NULL;
    return EXIT_FAILURE;    
}

int video_start_stream(struct video_device *dev)
{
    if(dev->state & STREAM_SUCCESS)
    {
        goto stream_success;
    }
    struct v4l2_buffer qbuf = {0};
    qbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    qbuf.memory = V4L2_MEMORY_MMAP;

    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    for(qbuf.index = 0;qbuf.index < (dev->buffer_count);qbuf.index++)
    {
        if(xioctl(dev->fd,VIDIOC_QBUF,&qbuf) < 0)
        {
            perror("qbuf when stream on");
            goto stream_fail;    
        }
    }
    if(xioctl(dev->fd,VIDIOC_STREAMON,&type) < 0)
    {
        perror("stream on");
        goto stream_fail;     
    }
stream_success:
    dev->state |= STREAM_SUCCESS;
    return EXIT_SUCCESS;
stream_fail:
    return EXIT_FAILURE;
}

/**
 * @brief 用poll等待从dev的fd成员对应的设备的驱动缓冲区取出一帧，取出的缓冲区的信息放在dqbuf中  
 * @param  dev 记录摄像头设备信息的结构体       
 * @param  dqbuf  指向用于记录取出的缓冲区信息的结构体的指针
 * @param  timeout_ms 期望的poll等待的时间    
 * @return 若成功取出缓冲区，返回EXIT_SUCCESS 
 * 		   若中途失败，返回EXIT_FAILURE       
 *		   调用者应该检查dqbuf中的flags标志位		         			               
 */
int video_get_frame(struct video_device *dev, struct v4l2_buffer *dqbuf,int timeout_ms)
{
    struct pollfd pfd = {0};
    pfd.fd = dev->fd;
    pfd.events = POLLIN;
    int poll_ret = 0;

    poll_ret = poll(&pfd,1,timeout_ms);
    if (poll_ret < 0)
        {
            perror("poll");
            goto get_frame_fail;
        }

    if (poll_ret == 0)
    {
        fprintf(stderr, "Capture timeout\n");
        goto get_frame_fail;
    }

    if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
    {
        fprintf(stderr, "Camera poll error: 0x%x\n",(unsigned int)pfd.revents);
        goto get_frame_fail;
    }

    if (!(pfd.revents & POLLIN))
    {
        fprintf(stderr, "No readable event\n");
        goto get_frame_fail;
    }
    if(xioctl(dev->fd,VIDIOC_DQBUF,dqbuf) < 0)
    {
        perror("dqbuf");
        goto get_frame_fail;
    }
    /*标志位的检查应由调用者进行
    if(dqbuf->flags & V4L2_BUF_FLAG_ERROR)
    {
        fprintf(stderr,"dequeue buffer was wrong\n");
        goto get_frame_fail; 
    }
    */
get_frame_success:
    return EXIT_SUCCESS;
get_frame_fail:
    return EXIT_FAILURE;
}

int video_put_frame(struct video_device *dev, struct v4l2_buffer *dqbuf)
{
    if(xioctl(dev->fd,VIDIOC_QBUF,dqbuf) < 0)
    {
        perror("qbuf when put frame");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int video_stop_stream(struct video_device *dev)
{
    if(!(dev->state & STREAM_SUCCESS))
    {
        goto stream_off_fail; 
    }
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if(xioctl(dev->fd,VIDIOC_STREAMOFF,&type) < 0)
    {
        perror("stream off");
        goto stream_off_fail; 
    }
    dev->state &= ~STREAM_SUCCESS;
    return EXIT_SUCCESS;
stream_off_fail:
    return EXIT_FAILURE;    
}

int video_deinit(struct video_device *dev)
{   
    if(!(dev->state & INIT_SUCCESS))
    {
        goto deinit_fail;
    }
    struct v4l2_requestbuffers req = {0};
    req.count = 0;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    if(dev->state & STREAM_SUCCESS)
    {
        if(xioctl(dev->fd,VIDIOC_STREAMOFF,&type) < 0)
        {
            perror("stream off");
        }     
    }    

    while(dev->buffer_count > 0)
    {   
        dev->buffer_count--;
        munmap(dev->buffers[dev->buffer_count].start,dev->buffers[dev->buffer_count].length);    
    }
    free(dev->buffers);
    if(xioctl(dev->fd,VIDIOC_REQBUFS,&req) < 0)
    {
        perror("release buffers");
    }
    close(dev->fd);    
deinit_success:
    dev->state &= ~INIT_SUCCESS;
    dev->state &= ~STREAM_SUCCESS;
    memset(dev,0,sizeof(*dev));
    dev->fd = -1;
    dev->buffers = NULL;
    return EXIT_SUCCESS;
deinit_fail:
    return EXIT_FAILURE;
}

double elapsed_ms(struct timespec start,struct timespec end)
{
    return (end.tv_sec - start.tv_sec) * 1000.0 + (end.tv_nsec - start.tv_nsec) / 1e6;
}