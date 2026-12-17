#ifndef NETWORK_H
#define NETWORK_H 

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <frame_queue.h>

int send_all(int fd, const void *buf, size_t size, int flags);
int recv_all(int fd, void *buf, size_t length);
int http_send_frame(int fd,const void *data,size_t length);
int http_recv_request(int fd,char *buffer,size_t capacity);
int http_parse_request(int fd,const char *request);

struct session{
    int fd;
    struct frame_queue *queue;
    int session_close_request;    
};


#endif