#ifndef NETWORK_H
#define NETWORK_H 

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdint.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>

int send_all(int fd, const void *buf, size_t size, int flags);
int recv_all(int fd, void *buf, size_t length);
int http_send_frame(int fd,const void *data,size_t length);


#endif