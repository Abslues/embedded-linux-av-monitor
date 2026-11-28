#include <asm-generic/errno-base.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "video_query.h"
#include <linux/videodev2.h>
#include <sys/ioctl.h>



/*
	功能：将u32形式的像素格式表示转为字符串形式
	参数：pixelformat为v4l2_fmtdesc结构体的pixelformat成员，pixel为长度5的字符数组
*/
void getfourcc(unsigned int pixelformat,char *pixel)
    {
        pixel[0] = pixelformat & 0xff;
        pixel[1] = pixelformat>>8 & 0xff;
        pixel[2] = pixelformat>>16 & 0xff;
        pixel[3] = pixelformat>>24 & 0xff;
        pixel[4] = '\0';
    }

/*

	功能：枚举出给定的像素格式下的离散分辨率，步进分辨率
		然后调用enum_frameintervals枚举出分辨率对应下的帧率		  
		没有枚举连续分辨率，官方的文档中v4l2_frmsizeenum结构体中也没有描述连续分辨率的结构体
		对于步进分辨率，显示它的最小最大长宽，步进距离
	参数：fd为open该设备得到的文件描述符，pixelformat为像素格式，由v4l2_fmtdesc结构体的pixelformat成员得到

*/

int enum_framesizes(int fd,unsigned int pixelformat)
    {   
        struct v4l2_frmsizeenum frmsize = {0};
        frmsize.index = 0;
        frmsize.pixel_format = pixelformat;
        errno = 0;
        while(ioctl(fd, VIDIOC_ENUM_FRAMESIZES, &frmsize) == 0)
        {   
            printf("\n");
            printf("\n");
            switch(frmsize.type){
                case V4L2_FRMSIZE_TYPE_DISCRETE:
                printf("    Resolution: %u x %u\n",frmsize.discrete.width,frmsize.discrete.height);
                if(enum_frameintervals(fd,pixelformat,frmsize.discrete.width,frmsize.discrete.height) < 0)
                {
                    return -1;
                }
                break;
                case V4L2_FRMSIZE_TYPE_STEPWISE:
                printf("    Resolution: %u:%u:%u x %u:%u:%u\n",frmsize.stepwise.min_width,frmsize.stepwise.max_width,frmsize.stepwise.step_width,frmsize.stepwise.min_height,frmsize.stepwise.max_height,frmsize.stepwise.step_height);
                break;
                case V4L2_FRMSIZE_TYPE_CONTINUOUS:
                printf("    Resolution: continuous\n");
                break;
            }   
            frmsize.index++; 
        }
        if(errno != EINVAL)
        {
            perror("something wrong when enum framesize\n");
            close(fd);
            return -1;
        }
        return 0;
    }

/*

	功能：枚举出给定的像素格式和分辨率下的帧率
		暂时只显示了离散分辨率对应的帧率
	参数：fd为open该设备得到的文件描述符，pixelformat为像素格式，width，height为指定的分辨率

*/

int enum_frameintervals(int fd,unsigned int pixelformat,unsigned int width,unsigned int height)
    {
        struct v4l2_frmivalenum frmival = {0};
        frmival.index = 0;
        frmival.pixel_format = pixelformat;
        frmival.width = width;
        frmival.height = height;
        errno = 0;
        double fps;
        while(ioctl(fd,VIDIOC_ENUM_FRAMEINTERVALS,&frmival) == 0)
        {
            switch(frmival.type){
                case V4L2_FRMIVAL_TYPE_DISCRETE:
                fps = (double)frmival.discrete.denominator/frmival.discrete.numerator;
                printf("        FPS: %.2f",fps);
                break;
                case V4L2_FRMIVAL_TYPE_STEPWISE:
                break;
                case V4L2_FRMIVAL_TYPE_CONTINUOUS:
                break;
            }
            frmival.index++;
        }
        if(errno != EINVAL)
        {
            perror("something wrong when enum frameintervals\n");
            close(fd);
            return -1;
        }
        return 0;
    }