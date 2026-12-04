#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>
#include "video_query.h"

int main(int argc, char *argv[])
{
    int fd;
    FILE *fp;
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
    req.count = 4;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    struct v4l2_buffer buf = {0};
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    int map_count = -1;

    struct v4l2_buffer qbuf = {0};
    qbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    qbuf.memory = V4L2_MEMORY_MMAP;

    struct v4l2_buffer dqbuf = {0};
    dqbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    dqbuf.memory = V4L2_MEMORY_MMAP;

    enum v4l2_buf_type type;
    type = V4L2_BUF_TYPE_VIDEO_CAPTURE;


    struct video_buffer {
    void *start;
    size_t length;
    };
    struct video_buffer *video_buffers;

    ssize_t written = 0;
    ssize_t n = 0;

    // 检查命令行参数
    if(argc != 2)
    {
        fprintf(stderr, "Usage: %s <video_device>\n", argv[0]);
        goto exit;
    }

    // 打开视频设备
    fd = open(argv[1],O_RDWR);
    if(fd < 0)
    {
        perror("failed to open device");
        goto exit;
    }
    // 调用VIDIOC_QUERYCAP查询设备能力
    if(ioctl(fd,VIDIOC_QUERYCAP,&cap) < 0)
    {
        perror("failed to query capability");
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
       perror("failed to get format");
       goto out_close; 
    }
    getfourcc(fmt.fmt.pix.pixelformat, pixel);
    printf("\n\nCurrent format:\n    Pixelformat: %s\n    Resoulution: %ux%u\n    Bytes per line: %u\n    Image size: %u\n",pixel,fmt.fmt.pix.width,fmt.fmt.pix.height,fmt.fmt.pix.bytesperline,fmt.fmt.pix.sizeimage);

    //调用VIDIOC_G_PARM查询视频帧率
    if(xioctl(fd, VIDIOC_G_PARM, &parm) < 0)
    {
       perror("failed to get parameter");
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
       perror("failed to set format");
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
            perror("failed to set parameter");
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
        perror("failed to request buffer");
        goto out_close; 
    }
    printf("Requested buffers: 4\n");
    printf("Allocated buffers: %u\n",req.count);

    //用calloc申请一块区域保存管理缓冲区信息的数组
    video_buffers = calloc(req.count, sizeof(*video_buffers));
    if (video_buffers == NULL)
    {
        perror("failed to calloc");
        goto out_freealloc;
    }

    //调用VIDIOC_QUERYBUF查询申请到的缓冲区的信息，并用mmap进行映射
    for(buf.index = 0;buf.index < req.count;buf.index++)
    {
        if(xioctl(fd,VIDIOC_QUERYBUF,&buf) < 0)
        {
            perror("failed to query buffer");
            goto out_unmap; 
        }
        void *start = mmap(NULL,buf.length,PROT_READ | PROT_WRITE,MAP_SHARED,fd,buf.m.offset);
        if (start == MAP_FAILED)
        {
            perror("failed to mmap");
            goto out_unmap;
        }
        map_count++;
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
            perror("failed to queue buffer");
            goto out_unmap;               
        }
        printf("queue buffer%u\n",qbuf.index);
    }

    if(xioctl(fd,VIDIOC_STREAMON,&type) < 0)
    {
        perror("failed to streamon");
        goto out_unmap;               
    }
    printf("start stream...\n");

    sleep(5);
    printf("wait for 5 seconds...\n");

    if(xioctl(fd,VIDIOC_DQBUF,&dqbuf) < 0)
    {
        perror("failed to dequeue buffer");
        goto out_unmap;               
    }
    printf("dequeue buffer\n");

    if(dqbuf.flags & V4L2_BUF_FLAG_ERROR)
    {
        perror("dequeue buffer was wrong");
        goto out_unmap; 
    }
    printf("Dequeue buffer's:\nIndex:%u\nBytesused:%u\nSequence:%u\nTimestamp:%ld\n",dqbuf.index,dqbuf.bytesused,dqbuf.sequence,dqbuf.timestamp.tv_sec);

    fp = fopen("/root/frame.jpg","wb");
    if (!fp)
	{
        perror("failed to fopen");
        goto out_fclose;
    }

    while((size_t)written < dqbuf.bytesused)
    {
        n = fwrite(video_buffers[dqbuf.index].start,1,dqbuf.bytesused-written,fp);
        if(n == 0)
        {
            perror("failed to fwrite");
            goto out_fclose;
        }
        written += n;
    }

    if(xioctl(fd, VIDIOC_STREAMOFF, &type) < 0)
    {
        perror("failed to streamoff");
        goto out_close; 
    }

    //最后统一释放资源并退出
    ret = EXIT_SUCCESS;
out_fclose:
    fclose(fp);
out_unmap:
    while(map_count >= 0)
    {
        munmap(video_buffers[map_count].start,video_buffers[map_count].length);    
        map_count--;
    }
out_freealloc:
    free(video_buffers);
out_freebuf:
    req.count = 0;
    ioctl(fd, VIDIOC_REQBUFS, &req);    
out_close:
    close(fd);
exit: 
    printf("Resources released.\n");
    return ret;
}