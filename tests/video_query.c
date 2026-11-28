#include <asm-generic/errno-base.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>
#include "video_query.h"

int main(int argc, char *argv[])
{
    int fd;
    int ret = EXIT_FAILURE;
    int enumcount = 0;

    struct v4l2_capability cap = {0};
    unsigned int caps;

    struct v4l2_fmtdesc fmt = {0};
    fmt.index = 0;
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;       

    char pixel[5] = {0};
    
    // 检查命令行参数
    if(argc != 2)
    {
        fprintf(stderr, "Usage: %s <video_device>\n", argv[0]);
        return EXIT_FAILURE;
    }
    // 打开视频设备
    fd = open(argv[1],O_RDWR);
    if(fd < 0)
    {
        perror("failed to open device\n");
        return -1;
    }
    // 调用ioctl查询设备能力
    if(ioctl(fd,VIDIOC_QUERYCAP,&cap) < 0)
    {
        if(errno != EINVAL)
        {
        perror("failed to ioctl");
        goto ioctl_error;
        }
    }
    // 打印设备基本信息
    printf("driver:%s\ndevice:%s\nbus info:%s\n",cap.driver,cap.card,cap.bus_info);
    // 确定使用capabilities还是device_caps
    if (cap.capabilities & V4L2_CAP_DEVICE_CAPS) 
    {
        caps = cap.device_caps;
    }
    else
    {
        caps = cap.capabilities;
    }

    // 判断设备支持的功能
    if (caps & V4L2_CAP_VIDEO_CAPTURE)
    {
        printf("support video capture\n");
        
    }
    if (caps & V4L2_CAP_VIDEO_OUTPUT)
    {
        printf("support video output\n");
    }

    if (caps & V4L2_CAP_STREAMING)
    {
        printf("support streaming\n");
    }

    //如果设备支持采集，就打印格式编号、FourCC、description，以及是否为压缩格式，没有就跳过
    if(caps & V4L2_CAP_VIDEO_CAPTURE)
    {
        printf("support video formats:\n");
        while(ioctl(fd,VIDIOC_ENUM_FMT,&fmt) == 0)
        {
            enumcount++;    
            getfourcc(fmt.pixelformat, pixel);
            printf("[%u]%s\n",fmt.index,pixel);
            printf("    Description:%s\n",fmt.description);
            if(fmt.flags&V4L2_FMT_FLAG_COMPRESSED)
            {
                printf("    Compressed:yes\n");
            }
            else
            {
                printf("    Compressed:no\n"); 
            }
            if(enum_framesizes(fd,fmt.pixelformat) < 0)
            {
                perror("something wrong when enum frame size or interval\n");
                goto ioctl_error;        
            }
            fmt.index++;
        }
        if(errno != EINVAL)
        {
            perror("something wrong when enum formats\n");
            goto ioctl_error;
        }
        if((errno == EINVAL) && (!enumcount))
        {
            printf("no enum result\n");
        }

    }
    else
    {
        printf("not support video formats.\n");
    }

    // 关闭设备
    ret = EXIT_SUCCESS;

ioctl_error:
    close(fd);
    return ret;
}