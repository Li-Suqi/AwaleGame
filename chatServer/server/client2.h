#ifndef CLIENT2_SERVER_CLIENT_H
#define CLIENT2_SERVER_CLIENT_H

#include "server2.h"

typedef struct
{
   SOCKET sock;
   char name[BUF_SIZE];
} Client;

#endif /* guard */
