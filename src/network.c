#include "network.h"

int send_all(int fd, const void *buf, size_t size, int flags)
{   
    const unsigned char *p = buf;
    size_t sendn = 0;
    ssize_t n = 0;
    while(sendn < size)
    {   
        n = send(fd, p + sendn, size - sendn, flags | MSG_NOSIGNAL);
        if(n < 0)
        {
            return -1;
        }
         if (n == 0)
        {
            errno = EIO;
            return 1;
        }
        sendn += n;
    }
    return 0;    
}

int recv_all(int fd, void *buf, size_t length)
{
    
    size_t recvn = 0;
    ssize_t n = 0;
    while(recvn < length)
    {   
        n = recv(fd, buf + recvn, length - recvn, 0);
        if(n < 0)
        {   
            perror("recv");
            return -1;
        }
         if (recvn == 0 && n == 0)
        {
            errno = EIO;
            return 1;
        }
        if(recvn != 0 && n == 0)
        {   
            fprintf(stderr,"disconnect when recv\n");
            return -1;
        }
        recvn += n;
    }
    
    return 0;

}

int http_send_frame(int fd,const void *data,size_t length)
{    
    char header[256];

    int n = snprintf(
        header,
        sizeof(header),
        "--frame\r\n"
        "Content-Type: image/jpeg\r\n"
        "Content-Length: %zu\r\n"
        "\r\n",
        length
    );

    if (n < 0 || (size_t)n >= sizeof(header))
        return -1;

    if (send_all(fd, header, (size_t)n, 0) < 0)
        return -1;

    if (send_all(fd, data, length, 0) < 0)
        return -1;

    if (send_all(fd, "\r\n", 2, 0) < 0)
        return -1;

    return 0;
}