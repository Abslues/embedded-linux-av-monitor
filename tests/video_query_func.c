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
		   连续分辨率就是步长为1的步进分辨率，他们共用一个联合体成员struct v4l2_frmsize_stepwise stepwise描述。		  
		   对于步进/连续分辨率，显示它的最小最大长宽，步进距离
	参数：fd为open该设备得到的文件描述符，pixelformat为像素格式，由v4l2_fmtdesc结构体的pixelformat成员得到

*/

int enum_framesizes(int fd,unsigned int pixelformat)
    {   
        int enumcount = 0;
        struct v4l2_frmsizeenum frmsize = {0};
        frmsize.index = 0;
        frmsize.pixel_format = pixelformat;
        while(xioctl(fd, VIDIOC_ENUM_FRAMESIZES, &frmsize) == 0)
        {   
            enumcount++;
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
                case V4L2_FRMSIZE_TYPE_CONTINUOUS:
                printf("    Resolution: %u:%u:%u x %u:%u:%u\n",
                frmsize.stepwise.min_width,frmsize.stepwise.max_width,frmsize.stepwise.step_width,
                frmsize.stepwise.min_height,frmsize.stepwise.max_height,frmsize.stepwise.step_height);
                
                break;
            }   
            frmsize.index++; 
        }
        if(errno != EINVAL)
        {
            perror("something wrong when enum framesize");
            return -1;
        }
        if((errno == EINVAL) && (!enumcount))
        {
            printf("no enum result\n");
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
        int enumcount = 0;
        struct v4l2_frmivalenum frmival = {0};
        frmival.index = 0;
        frmival.pixel_format = pixelformat;
        frmival.width = width;
        frmival.height = height;
        double fps;
        while(xioctl(fd,VIDIOC_ENUM_FRAMEINTERVALS,&frmival) == 0)
        {
            enumcount++;
            switch(frmival.type){
                case V4L2_FRMIVAL_TYPE_DISCRETE:
                if((frmival.discrete.denominator > 0) && (frmival.discrete.numerator > 0))
                {
                    fps = (double)frmival.discrete.denominator/frmival.discrete.numerator;
                    printf("        FPS: %.2f\n",fps);
                }
                else
                {
                    printf("illegal frame interval data\n");
                }
                break;
                case V4L2_FRMIVAL_TYPE_STEPWISE:
                case V4L2_FRMIVAL_TYPE_CONTINUOUS:
                break;
            }
            frmival.index++;
        }
        if(errno != EINVAL)
        {
            perror("something wrong when enum frameintervals");
            return -1;
        }
        if((errno == EINVAL) && (!enumcount))
        {
            printf("no enum result\n");
        }
        return 0;
    }

int xioctl(int fd, unsigned long cmd, void *arg)
{
    int ret;

    do {
        ret = ioctl(fd, cmd, arg);
    } while (ret == -1 && errno == EINTR);

    return ret;
}