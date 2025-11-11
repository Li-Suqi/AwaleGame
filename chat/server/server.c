#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#include "server.h"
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

// 服务器主循环：监听新连接与所有已连接客户端，用 select 同步处理并广播消息
static void app(void)
{
   SOCKET sock = init_connection();
   printf("server is running on port %d\n", PORT);
   char buffer[BUF_SIZE];
   /* the index for the array */
   int actual = 0;
   int max = sock;
   /* an array for all clients */
   Client clients[MAX_CLIENTS]; // 简单数组保存所有在线客户端信息

   fd_set rdfs; // 读集合：监视键盘、监听套接字及各客户端套接字

   while (1)
   {
      int i = 0;
      FD_ZERO(&rdfs);

      /* add STDIN_FILENO */ // 把标准输入加入监视；按键可让服务优雅退出
      FD_SET(STDIN_FILENO, &rdfs);

      /* add the connection socket */ // 监听套接字；有新连接时就绪
      FD_SET(sock, &rdfs);

      /* add socket of each client */ // 把每个已连接客户端的套接字加入监视
      for (i = 0; i < actual; i++)
      {
         FD_SET(clients[i].sock, &rdfs);
      }

      if (select(max + 1, &rdfs, NULL, NULL, NULL) == -1) // 等待任一 fd 可读
      {
         perror("select()");
         exit(errno);
      }

      /* something from standard input : i.e keyboard */ // 键盘输入：用于停止服务器
      if (FD_ISSET(STDIN_FILENO, &rdfs))
      {
         /* stop process when type on keyboard */
         break;
      }
      else if (FD_ISSET(sock, &rdfs)) // 有新连接到来
      {
         /* new client */
         SOCKADDR_IN csin = {0}; // 存放新连接的对端地址
         socklen_t sinsize = sizeof csin;
         int csock = accept(sock, (SOCKADDR *)&csin, &sinsize);
         if (csock == SOCKET_ERROR)
         {
            perror("accept()");
            continue;
         }

         /* after connecting the client sends its name */ // 新客户连接后先发送昵称
         if (read_client(csock, buffer) == -1)
         {
            /* disconnected */
            continue;
         }

         /* what is the new maximum fd ? */ // 更新 select 的最大 fd 范围
         max = csock > max ? csock : max;

         FD_SET(csock, &rdfs);

         Client c = (Client){.sock = csock, .name = ""}; // 保存新客户端信息
         strncpy(c.name, buffer, BUF_SIZE - 1);
         clients[actual] = c;
         actual++;
      }
      else // 现有某个客户端发送了数据
      {
         int i = 0;
         for (i = 0; i < actual; i++)
         {
            /* a client is talking */
            if (FD_ISSET(clients[i].sock, &rdfs))
            {
               Client client = clients[i];
               int c = read_client(clients[i].sock, buffer);
               /* client disconnected */ // 返回 0 表示该客户端已断开
               if (c == 0)
               {
                  closesocket(clients[i].sock);
                  remove_client(clients, i, &actual); // 从数组中移除
                  strncpy(buffer, client.name, BUF_SIZE - 1);
                  strncat(buffer, " disconnected !", BUF_SIZE - strlen(buffer) - 1);
                  send_message_to_all_clients(clients, client, actual, buffer, 1); // 广播断开通知
               }
               else
               {
                  send_message_to_all_clients(clients, client, actual, buffer, 0); // 广播普通消息
               }
               break; // 处理完当前事件后跳出，重新 select
            }
         }
      }
   }

   clear_clients(clients, actual); // 关闭所有剩余连接
   end_connection(sock);           // 关闭监听套接字
}

// 给所有其他客户端发送消息；from_server=0 时加上 “name : ” 前缀
static void send_message_to_all_clients(Client *clients, Client sender, int actual, const char *buffer, char from_server)
{
   int i = 0;
   char message[BUF_SIZE];
   message[0] = 0;
   for (i = 0; i < actual; i++)
   {
      /* we don't send message to the sender */
      if (sender.sock != clients[i].sock)
      {
         if (from_server == 0)
         {
            strncpy(message, sender.name, BUF_SIZE - 1);
            strncat(message, " : ", sizeof message - strlen(message) - 1);
         }
         strncat(message, buffer, sizeof message - strlen(message) - 1);
         write_client(clients[i].sock, message);
      }
   }
}

// 创建监听套接字并绑定到 PORT，随后开始监听
static int init_connection(void)
{
   SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
   SOCKADDR_IN sin = {0};

   if (sock == INVALID_SOCKET)
   {
      perror("socket()");
      exit(errno);
   }

   sin.sin_addr.s_addr = htonl(INADDR_ANY);
   sin.sin_port = htons(PORT);
   sin.sin_family = AF_INET;

   if (bind(sock, (SOCKADDR *)&sin, sizeof sin) == SOCKET_ERROR)
   {
      perror("bind()");
      exit(errno);
   }

   if (listen(sock, MAX_CLIENTS) == SOCKET_ERROR)
   {
      perror("listen()");
      exit(errno);
   }

   return sock; // 返回监听中的套接字
}

// 从数组中移除一个客户端，并把后面的元素前移覆盖
static void remove_client(Client *clients, int to_remove, int *actual)
{
   /* we remove the client in the array */
   memmove(clients + to_remove, clients + to_remove + 1, (*actual - to_remove - 1) * sizeof(Client));
   /* number client - 1 */
   (*actual)--;
}

static int read_client(SOCKET sock, char *buffer)
{
   int n = 0;

   if ((n = recv(sock, buffer, BUF_SIZE - 1, 0)) < 0)
   {
      perror("recv()");
      /* if recv error we disonnect the client */
      n = 0;
   }

   buffer[n] = 0;

   return n;
}

static void write_client(SOCKET sock, const char *buffer)
{
   if (send(sock, buffer, strlen(buffer), 0) < 0)
   {
      perror("send()");
      exit(errno);
   }
}

// 关闭所有客户端连接
static void clear_clients(Client *clients, int actual)
{
   int i = 0;
   for (i = 0; i < actual; i++)
   {
      closesocket(clients[i].sock);
   }
}

static void end_connection(int sock)
{
   closesocket(sock);
}

int main(int argc, char **argv)
{
   (void)argc;
   (void)argv;

   init();

   app();

   end();

   return EXIT_SUCCESS;
}
