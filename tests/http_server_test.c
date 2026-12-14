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

    int i = 1; 
    char reque[1024] = {0};   


    const char response[] =
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: text/plain\r\n"
    "Content-Length: 12\r\n"
    "Connection: close\r\n"
    "\r\n"
    "Hello World!";
    printf("%u\n",sizeof(response));

    char header[256];
    ssize_t image_size = 0;
    FILE* fp;
    int fd;
    struct stat stat;
    char *buffer;

    fp = fopen("/root/frame.jpg","rb");
    if (!fp)
	{
        perror("fopen");
        return -1;
    }
    fd = fileno(fp);
    fstat(fd,&stat);
    image_size = stat.st_size;
    int n = 0;
    int readn = 0;

    int header_size = snprintf(
        header,
        sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: image/jpeg\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "\r\n",
        image_size
    );
    if(header_size < 0 || header_size > 256)
    {
        fprintf(stderr,"set header error\n");
        fclose(fp);
        close(listen_fd);
        return -1;
    }

    buffer = calloc(1,(size_t)image_size);
    if(buffer == NULL)
    {
        perror("calloc");
        //应该也进行其他资源释放，但我这里先不写了
        return -1;    
    }

    while((size_t)readn < image_size)
    {
        n = fread(buffer + readn, 1, image_size - readn, fp);
        if(n == 0)
        {
            perror("fread");
            return -1;
        }
        readn += n;
    }

    while(1)
    {   client_fd = accept(listen_fd, NULL, NULL);

        if (client_fd < 0)
        {
            perror("accept");
            close(listen_fd);
            return 1;
        }
        //printf("connect %d time\n",i);
        i++;
        recv_all(client_fd, reque, 200);
        printf("%s",reque);

    
        send_all(client_fd,header,header_size,0);
        send_all(client_fd, buffer, image_size, 0);
    }

    close(client_fd);
    close(listen_fd);

    return 0;

}

