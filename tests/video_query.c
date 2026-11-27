#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>

int main(int argc, char *argv[])
{
    int fd;
    
    struct v4l2_capability cap = {0};
    unsigned int caps;

    // 1. 检查命令行参数
    if(argc != 2)
    {
        fprintf(stderr, "Usage: %s <video_device>\n", argv[0]);
        return EXIT_FAILURE;
    }
    // 2. 打开视频设备
    fd = open(argv[1],O_RDWR);
    if(fd < 0)
    {
        perror("failed to open device");
        return -1;
    }
    // 3. 调用ioctl查询设备能力
    if(ioctl(fd,VIDIOC_QUERYCAP,&cap) < 0)
    {
        perror("failed to ioctl");
        close(fd);
        return -1;
    }
    // 4. 打印设备基本信息
    printf("driver:%s,device:%s,bus info:%s\n",cap.driver,cap.card,cap.bus_info);
    // 5. 确定使用capabilities还是device_caps
    if (cap.capabilities & V4L2_CAP_DEVICE_CAPS) 
    caps = cap.device_caps;
    else
    caps = cap.capabilities;

    // 6. 判断设备支持的功能
    if (caps & V4L2_CAP_VIDEO_CAPTURE)
    printf("support video capture\n");

    if (caps & V4L2_CAP_VIDEO_OUTPUT)
    printf("support video output\n");

    if (caps & V4L2_CAP_STREAMING)
    printf("support streaming\n");

    // 7. 关闭设备
    close(fd);
    return 0;
}