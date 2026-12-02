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
    char pixel[5] = {0};

    struct v4l2_capability cap = {0};

    struct v4l2_format fmt = {0};
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    
    struct v4l2_streamparm parm = {0};
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    double fps;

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
    fps = ((parm.parm.capture.timeperframe.denominator > 0) & (parm.parm.capture.timeperframe.numerator > 0)) ? (double)parm.parm.capture.timeperframe.denominator/parm.parm.capture.timeperframe.numerator  : -1;
    printf("Current Fps: %.2f\n",fps);

    //调用VIDIOC_S_FMT将视频格式设置为MJPEG,640x480
    fmt.fmt.pix.width = 640;
    fmt.fmt.pix.height = 480;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_MJPEG;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;

    fmt.fmt.pix.bytesperline = 0;
    fmt.fmt.pix.sizeimage = 0;
    printf("\n\nConfigured format:\n    Pixelformat: MJPEG\n    Resoulution: 640x480\n    Bytes per line: ...\n    Image size: ...\n");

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
        printf("\n\nConfigured Fps: 30.00\n");

        if(xioctl(fd, VIDIOC_S_PARM, &parm) < 0)
        {
            perror("failed to set parameter");
            goto out_close;
        }
        fps = ((parm.parm.capture.timeperframe.denominator > 0) & (parm.parm.capture.timeperframe.numerator > 0)) ? (double)parm.parm.capture.timeperframe.denominator/parm.parm.capture.timeperframe.numerator  : -1;
        printf("Real Fps: %.2f\n",fps); 
    }
    else
    {
        printf("Not support configure fps\n");
    }

    //最后统一释放资源并退出
    ret = EXIT_SUCCESS;
out_close:
    close(fd);
exit:    
    return ret;
}