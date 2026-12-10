#ifndef VIDEO_CAPTURE_H
#define VIDEO_CAPTURE_H
#include <stddef.h>

#define INIT_SUCCESS 1
#define STREAM_SUCCESS 2

struct video_config{
    unsigned int pixelformat;
    unsigned int width;
    unsigned int height;
    unsigned int fps;
    unsigned int buffer_count;
};

struct video_buffer {
    void *start;
    size_t length;
};

struct video_device {
    int fd;

    unsigned int width;
    unsigned int height;
    unsigned int pixelformat;

    double fps;
    unsigned int buffer_longest_length;
    unsigned int buffer_count;
    unsigned int mapped_count;

    struct video_buffer *buffers;

    int state;
};

int video_init(struct video_device *dev,const char *device_name,const struct video_config *config);

int video_start_stream(struct video_device *dev);

int video_get_frame(struct video_device *dev,struct v4l2_buffer *dqbuf,int timeout_ms);

int video_put_frame(struct video_device *dev, struct v4l2_buffer *dqbuf);

int video_stop_stream(struct video_device *dev);

int video_deinit(struct video_device *dev);

double elapsed_ms(struct timespec start,struct timespec end);


#endif
