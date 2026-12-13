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
#include "video_capture.h"
#include "video_query.h"

int main(int argc,char *argv[])
{   
    struct video_config config = {
    .pixelformat = V4L2_PIX_FMT_MJPEG,
    .width = 680,
    .height = 480,
    .fps = 30,
    .buffer_count =4,
    };

    struct video_device dev = {0};
    dev.fd = -1;

    struct v4l2_buffer dqbuf = {0};
    dqbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    dqbuf.memory = V4L2_MEMORY_MMAP;

    int frame_count = -1;
    char pixel[5] = {0};

    struct timespec start;
    struct timespec end;
    double cost_time_total = 0;

    int ret = EXIT_FAILURE;

    if(argc != 2)
    {
        fprintf(stderr, "Usage: %s <video_device> [delay_ms]\n", argv[0]);
        goto out_exit;
    }

    if(video_init(&dev, argv[1], &config) == EXIT_FAILURE)
    {
        goto out_exit; 
    }

    getfourcc(dev.pixelformat, pixel);
    printf("Pixelformat:%s\nResoulution:%ux%u\nFps:%.2f\nBuffercount:%u\n",pixel,dev.width,dev.height,dev.fps,dev.buffer_count);
    if(video_start_stream(&dev) == EXIT_FAILURE)
    {
        goto out_deinit;
    }

    while(frame_count < 300)
    {
        if (video_get_frame(&dev, &dqbuf, 5000)!= EXIT_SUCCESS)
        {
            goto out_deinit;
        }
        
        frame_count++;
        if(frame_count == 0)
        {
            clock_gettime(CLOCK_MONOTONIC, &start);
        }
        printf("Frame %d: index=%u,sequence=%u,bytesused=%u\n",frame_count,dqbuf.index,dqbuf.sequence,dqbuf.bytesused);
        if (video_put_frame(&dev, &dqbuf)!= EXIT_SUCCESS)
        {
            goto out_deinit;
        }
        

    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    cost_time_total = elapsed_ms(start, end);
    printf("Total frame: %d,Time cost:%.2f,Fps:%.2f\n",frame_count+1,cost_time_total/1000,(frame_count+1)/cost_time_total*1000);

    video_stop_stream(&dev);

    ret = EXIT_SUCCESS;

out_deinit:
    video_deinit(&dev);

out_exit:
    return ret;
}