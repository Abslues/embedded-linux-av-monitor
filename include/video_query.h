#ifndef VIDEO_QUERY_H
#define VIDEO_QUERY_H

void getfourcc(unsigned int pixelformat,char *pixel);
int enum_framesizes(int fd,unsigned int pixelformat);
int enum_frameintervals(int fd,unsigned int pixelformat,unsigned int width,unsigned int height);
int xioctl(int fd, int cmd, void *arg);

#endif
