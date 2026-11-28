#include "video_query.h"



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