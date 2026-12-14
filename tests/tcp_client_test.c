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

int main(int argc,char *argv[])
{
    if(argc != 2)
    {
        fprintf(stderr, "Usage: %s <ip address> \n", argv[0]);
        return -1;
    }

    int sockfd = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in addr = {0};

    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);

    inet_pton(AF_INET, argv[1], &addr.sin_addr);

    connect(sockfd,(struct sockaddr *)&addr,sizeof(addr));

    char *buffer;
    buffer = calloc(1,(size_t)2 * 1024 * 1024);
    size_t net_bytesused;
    size_t bytesused;
    size_t i = 0;
    ssize_t chunk = 1024;
    
    
    char filename[64] = {0};
    FILE *fp;
    if(buffer == NULL)
    {
        perror("calloc");
        return -1;
    }
   
    while(i < 300)
    {   
        recv_all(sockfd,&net_bytesused,4);          
        printf("picture:%lu\n",i);   
        bytesused = ntohl(net_bytesused);
        
        

        printf("length:%lu\n",bytesused);

/*
        ssize_t remaining = bytesused;
        while(remaining > 0)
        {
            ssize_t recv_len = chunk < remaining ? chunk : remaining;
            if(recv_all(sockfd,buffer,recv_len) != 0)
            {
                close(sockfd);
                free(buffer);
                return -1;       
            }
            remaining -= recv_len;
        }
*/
        if(recv_all(sockfd,buffer,bytesused) != 0)
        {
            close(sockfd);
            free(buffer);
            return -1;       
        }   
        snprintf(filename, sizeof(filename), "./frame_%03lu.jpg",i);
        fp = fopen(filename,"wb");
        if(fp == NULL)
        {
            close(sockfd);
            free(buffer);
            return -1;    
        }
        size_t written = 0;
        size_t n = 0;
        while((size_t)written < bytesused)
        {
            n = fwrite(buffer+written,1,bytesused-written,fp);
            if(n == 0)
            {
                perror("fwrite");
                fclose(fp);
                close(sockfd);
                free(buffer);
                return -1;
            }
            written += n;
            printf("picture%lu wirrten%lu\n",i+1,written);
        }
        i++;       
    }    

    fclose(fp);
    close(sockfd);
    free(buffer);
    return 0;    
}