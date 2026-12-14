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

int main(void)
{
    int listen_fd;
    int client_fd;

    struct sockaddr_in addr = {0};

    listen_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (listen_fd < 0)
    {
        perror("socket");
        return 1;
    }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listen_fd,(struct sockaddr *)&addr,sizeof(addr)) < 0)
    {
        perror("bind");
        close(listen_fd);
        return 1;
    }

    if (listen(listen_fd, 5) < 0)
    {
        perror("listen");
        close(listen_fd);
        return 1;
    }

    printf("Waiting for client...\n");

    client_fd = accept(listen_fd, NULL, NULL);

    if (client_fd < 0)
    {
        perror("accept");
        close(listen_fd);
        return 1;
    }

    printf("Client connected\n");

    const char message[] = "Hello from i.MX6ULL\n";

    //send(client_fd, message,sizeof(message) - 1, 0);

    int fd;
    FILE* fp;
    int n = 0;
    int readn = 0;
    struct stat stat;    
    size_t size;
    size_t net_size;
    char *buffer;
    
    //可以直接通过fileno(fp)取得 FILE 流对应的文件描述符
    fd = open("/root/frame.jpg",O_RDONLY);
    if(fd < 0)
    {
        perror("open");
        return -1;    
    }
    fstat(fd,&stat);
    size = stat.st_size;
    close(fd);

    net_size = htonl(size);

    buffer = calloc(1,(size_t)size);
    if(buffer == NULL)
    {
        perror("calloc");
        return -1;    
    }

    fp = fopen("/root/frame.jpg","rb");
    if (!fp)
	{
        perror("fopen");
        return -1;
    }
    
    while((size_t)readn < size)
    {
        n = fread(buffer + readn, 1, size - readn, fp);
        if(n == 0)
        {
            perror("fread");
            return -1;
        }
        readn += n;
        printf("total size:%u,this time readn:%d,total readn:%d\n",size,n,readn);
    }
    for(int i = 0;i < 10;i++)
    {
        if(send_all(client_fd,&net_size,sizeof(net_size),0) < 0)
        {
            perror("send");
            return -1;
        }
        

        if(send_all(client_fd,buffer,size,0) < 0)
        {
            perror("send");
            return -1;
        }
        printf("send %u picture\n",i+1);
        printf("send head length:%u\n",sizeof(net_size));
        printf("send body length:%u\n",size);
    }    
    fclose(fp);
    free(buffer);

    close(client_fd);
    close(listen_fd);

    return 0;
}