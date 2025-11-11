#ifndef CLIENT_SERVER_CLIENT_H
#define CLIENT_SERVER_CLIENT_H

#include "server.h"

// 表示一个已连接的客户端：保存其套接字与昵称
typedef struct
{
   SOCKET sock;         // 客户端套接字，用于收发数据
   char name[BUF_SIZE]; // 客户端昵称，建立连接后由客户端发送
} Client;

#endif /* guard */
