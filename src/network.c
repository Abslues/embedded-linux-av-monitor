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

/**
 * @brief recv的包装函数，用于防止不能一次recv到length长度的内容
 * @param fd        已建立连接的套接字描述符
 * @param buf      用于接收的缓冲区的首地址
 * @param length 期望接收到内容的长度
 * @return 若正常接受了期望长度的内容，返回0  
 * 		   若还没有开始接收就断开连接，返回1        
 *		   若接收一些内容后断开连接，返回-1并向stderr输出错误原因         
 *		   若recv失败，返回-1                   
 */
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
/**
 * @brief 接收http的请求头，放到长度为capacity的buffer缓冲区中
 * @param fd 已建立连接的套接字描述符
 * @param buffer 缓冲区的首地址
 * @param capacity 缓冲区的长度
 * @return 若接收到了\r\n\r\n结尾的请求头，返回0
 *         若buffer为无效地址或缓冲区长度过小，返回-1并设置errno为EINVAL
 *         若recv因被打断而失败则重试，若不是因被打断而失败，返回-1
 *         若recv过程中关闭连接，则返回-1
 *         若直到最后都没找到\r\n\r\n，返回-1并设置errno为EMSGSIZE
 */

int http_recv_request(int fd,char *buffer,size_t capacity)
{
    size_t received = 0;

    if (buffer == NULL || capacity < 5)
    {
        errno = EINVAL;
        return -1;
    }

    while (received < capacity - 1)
    {
        ssize_t n = recv(fd,buffer + received,capacity - received - 1,0);

        if (n < 0)
        {
            if (errno == EINTR)
                continue;

            return -1;
        }

        if (n == 0)
            return -1;

        received += (size_t)n;

        buffer[received] = '\0';  //始终留出一个字节保存 \0，因为 strstr 操作的是 C 字符串。

        if (strstr(buffer, "\r\n\r\n") != NULL)
            return 0;
    }

    errno = EMSGSIZE;
    return -1;
}

/**
 * @brief 解析http请求头，判断请求行的方法和URI，虽然也取出了请求行中的协议版本，但并没有用到它。如果请求行的格式是正确的，并且是GET
 *        方法，URI为/或/stream（第一次解析时，应该为/），那么URI为/时将会返回一个简单的html界面，并让浏览器再次请求/stream。如果URI为/stream,
 *        那么将会向浏览器发送开始MJPEG视频流传输
 * @param  fd        已建立连接的套接字描述符
 * @param  request  指向请求头首地址的指针     
 * @return 若成功发送html界面，返回0，这时应再次接收请求头并解析是否请求/stream 
 * 		   若成功开始MJPEG视频流传输，返回1       
 *		   若接收一些内容后断开连接，返回-1并向stderr输出错误原因         
 *		   若请求行格式不对、方法不为GET、请求内容为/favicon.ico，或中间发生错误，则会返回-1                
 */

int http_parse_request(int fd,const char *request)
{   
    char method[16];
    char path[256];
    char version[16];
    char header[256];
    char html[] = 
    "<!DOCTYPE html>\n"
    "<html>\n"
    "<head>\n"
    "    <title>Embedded Linux Monitor</title>\n"
    "</head>\n"
    "<body>\n"
    "    <h1>i.MX6ULL Video Monitor</h1>\n"
    "    <img src=\"/stream\" width= 640 height= 480>\n"
    "</body>\n"
    "</html>\n";

    int ret = sscanf(
        request,
        "%15s %255s %15s",
        method,
        path,
        version);
    if (ret != 3)
    {   
        // 返回 400 Bad Request   
        ret = snprintf(
            header,
            sizeof(header),
            "HTTP/1.1 400 Bad Request\r\n"
            "Content-Type: text/plain; charset=utf-8\r\n"
            "Content-Length: 15\r\n"
            "Connection: close\r\n"
            "\r\n"
            "Invalid request"
        );
        if(ret < 0)
        {   
            perror("snprintf");
            return -1;
        }
        if(send_all(fd,header,ret,0) != 0)
        {
            return -1;
        }
    }
    else if (strcmp(method, "GET") != 0)
    {
        // 返回 405 Method Not Allowed
        ret = snprintf(
            header,
            sizeof(header),
            "HTTP/1.1 405 Method Not Allowed\r\n"
            "Content-Type: text/plain; charset=utf-8\r\n"
            "Content-Length: 18\r\n"
            "Connection: close\r\n"
            "\r\n"
            "Method Not Allowed"
        );
        if(ret < 0)
        {   
            perror("snprintf");
            return -1;
        }
        if(send_all(fd,header,ret,0) != 0)
        {
            return -1;
        }
    }
    else if (strcmp(path, "/favicon.ico") == 0)
    {
        // 返回 404 Not Found
        ret = snprintf(
            header,
            sizeof(header),
            "HTTP/1.1 404 Not Found\r\n"
            "Content-Type: text/plain; charset=utf-8\r\n"
            "Content-Length: 9\r\n"
            "Connection: close\r\n"
            "\r\n"
            "Not Found"
        );
        if(ret < 0)
        {   
            perror("snprintf");
            return -1;
        }
        if(send_all(fd,header,ret,0) != 0)
        {
            return -1;
        }
    }
    else if (strcmp(path, "/") == 0)
    {
        // 显示简单的 HTML 监控页面，并让浏览器请求/stream
        ret = snprintf(
            header,
            sizeof(header),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html; charset=utf-8\r\n"
            "Content-Length: %u\r\n"
            "Connection: close\r\n"
            "\r\n",
            strlen(html)            
        );
        if(ret < 0)
        {   
            perror("snprintf");
            return -1;
        }
        if(send_all(fd,header,ret,0) != 0)
        {
            return -1;
        }
        if(send_all(fd,html,sizeof(html) - 1,0) != 0)
        {
            return -1;
        }
        return 0;
    }
    else if (strcmp(path, "/stream") == 0)
    {
        // 发送 MJPEG 视频流
        ret = snprintf(
            header,
            sizeof(header),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: multipart/x-mixed-replace;"
            " boundary=frame\r\n"
            "Cache-Control: no-cache\r\n"
            "Connection: close\r\n"
            "\r\n"           
        );
        if(ret < 0)
        {   
            perror("snprintf");
            return -1;
        }
        if(send_all(fd,header,ret,0) != 0)
        {
            return -1;
        }
        return 1;
    }
    return -1;
}