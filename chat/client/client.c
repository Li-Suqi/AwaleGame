#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#include "client.h"

static void init(void)
{
#ifdef WIN32
   WSADATA wsa;
   int err = WSAStartup(MAKEWORD(2, 2), &wsa);
   if (err < 0)
   {
      puts("WSAStartup failed !");
      exit(EXIT_FAILURE);
   }
#endif
}

static void end(void)
{
#ifdef WIN32
   WSACleanup();
#endif
}

// 客户端：连接服务器后，发送昵称并进入主循环，使用 select 同时监听键盘与套接字
static void app(const char *address, const char *name)
{
   SOCKET sock = init_connection(address);
   char buffer[BUF_SIZE];

   fd_set rdfs; // 读集合：由 FD_ZERO/FD_SET 管理，用于 select

   /* send our name */ // 第一次发送昵称，服务器用它作为显示前缀
   write_server(sock, name);

   while (1) // 主循环：select 让我们同时处理键盘和网络事件
   {
      FD_ZERO(&rdfs);

      /* add STDIN_FILENO */ // 把标准输入加入监视，用于读取键盘输入
      FD_SET(STDIN_FILENO, &rdfs);

      /* add the socket */ // 把与服务器的套接字加入监视，用于接收消息
      FD_SET(sock, &rdfs);

      if (select(sock + 1, &rdfs, NULL, NULL, NULL) == -1) // 等待任一文件描述符可读
      {
         perror("select()");
         exit(errno);
      }

      /* something from standard input : i.e keyboard */ // 键盘输入就绪：读取一行并发送给服务器
      if (FD_ISSET(STDIN_FILENO, &rdfs))
      {
         fgets(buffer, BUF_SIZE - 1, stdin);
         {
            char *p = NULL;
            p = strstr(buffer, "\n");
            if (p != NULL)
            {
               *p = 0;
            }
            else
            {
               /* fclean */
               buffer[BUF_SIZE - 1] = 0;
            }
         }
         write_server(sock, buffer); // 把用户输入作为消息发出
      }
      else if (FD_ISSET(sock, &rdfs)) // 套接字就绪：来自服务器的消息
      {
         int n = read_server(sock, buffer);
         /* server down */ // n==0 表示服务器关闭连接
         if (n == 0)
         {
            printf("Server disconnected !\n");
            break;
         }
         puts(buffer); // 打印服务器广播的文本
      }
   }

   end_connection(sock); // 关闭套接字，结束会话
}

// 建立到服务器的 TCP 连接：解析地址，配置 SOCKADDR_IN 并调用 connect
static int init_connection(const char *address)
{
   SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
   SOCKADDR_IN sin = {0};
   struct hostent *hostinfo;

   if (sock == INVALID_SOCKET)
   {
      perror("socket()");
      exit(errno);
   }

   hostinfo = gethostbyname(address); // 解析主机名或 IP 字符串
   if (hostinfo == NULL)
   {
      fprintf(stderr, "Unknown host %s.\n", address);
      exit(EXIT_FAILURE);
   }

   sin.sin_addr = *(IN_ADDR *)hostinfo->h_addr;
   sin.sin_port = htons(PORT);
   sin.sin_family = AF_INET;

   if (connect(sock, (SOCKADDR *)&sin, sizeof(SOCKADDR)) == SOCKET_ERROR)
   {
      perror("connect()");
      exit(errno);
   }

   return sock; // 返回已连接的套接字
}

// 关闭连接（跨平台：在非 Windows 上等价于 close）
static void end_connection(int sock)
{
   closesocket(sock);
}

// 从服务器读取一条消息，返回字节数；返回 0 表示对端已关闭
static int read_server(SOCKET sock, char *buffer)
{
   int n = 0;

   if ((n = recv(sock, buffer, BUF_SIZE - 1, 0)) < 0)
   {
      perror("recv()");
      exit(errno);
   }

   buffer[n] = 0; // 保证以 0 结尾，便于作为字符串使用

   return n;
}

// 向服务器发送一条文本消息
static void write_server(SOCKET sock, const char *buffer)
{
   if (send(sock, buffer, strlen(buffer), 0) < 0)
   {
      perror("send()");
      exit(errno);
   }
}

// 程序入口：argv[1] 为服务器地址，argv[2] 为昵称
int main(int argc, char **argv)
{
   if (argc < 2)
   {
      printf("Usage : %s [address] [pseudo]\n", argv[0]);
      return EXIT_FAILURE;
   }

   init();

   app(argv[1], argv[2]); // 进入主循环

   end();

   return EXIT_SUCCESS;
}
