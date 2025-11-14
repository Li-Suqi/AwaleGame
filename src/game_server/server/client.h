#ifndef CLIENT_SERVER_CLIENT_H
#define CLIENT_SERVER_CLIENT_H

#include "server.h"

// Represents a connected client: stores its socket and nickname
typedef struct
{
   SOCKET sock;         // Client socket for sending/receiving data
   char name[BUF_SIZE]; // Client nickname, sent after connection
   int logged_in;       // 1 means logged in, 0 means not logged in
} Client;

#endif /* guard */
