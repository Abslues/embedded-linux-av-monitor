#include "video_query.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>



void getfourcc(unsigned int pixelformat,char *pixel)
    {
        pixel[0] = pixelformat & 0xff;
        pixel[1] = pixelformat>>8 & 0xff;
        pixel[2] = pixelformat>>16 & 0xff;
        pixel[3] = pixelformat>>24 & 0xff;
    }