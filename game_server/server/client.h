#ifndef CLIENT_SERVER_CLIENT_H
#define CLIENT_SERVER_CLIENT_H

#include "server.h"

// 表示一个已连接的客户端：保存其套接字与昵称
typedef struct
{
   SOCKET sock;         // 客户端套接字，用于收发数据
   char name[BUF_SIZE]; // 客户端昵称，建立连接后由客户端发送
   int logged_in;       // 1 表示已登录，0 表示未登录
} Client;

#endif /* guard */
