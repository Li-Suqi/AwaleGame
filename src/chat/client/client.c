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

// Client: after connecting to the server, send nickname and enter main loop; use select to monitor keyboard and socket simultaneously
static void app(const char *address, const char *name)
{
   SOCKET sock = init_connection(address);
   char buffer[BUF_SIZE];

   fd_set rdfs; // Read set: managed by FD_ZERO/FD_SET, used with select

   /* send our name */ // First send nickname; server uses it as display prefix
   write_server(sock, name);

   while (1) // Main loop: select lets us handle keyboard and network events simultaneously
   {
      FD_ZERO(&rdfs);

      /* add STDIN_FILENO */ // Add standard input to monitor for keyboard input
      FD_SET(STDIN_FILENO, &rdfs);

      /* add the socket */ // Add the server socket to monitor for incoming messages
      FD_SET(sock, &rdfs);

      if (select(sock + 1, &rdfs, NULL, NULL, NULL) == -1) // Wait for any file descriptor to be readable
      {
         perror("select()");
         exit(errno);
      }

      /* something from standard input : i.e keyboard */ // Keyboard input ready: read a line and send to server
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
         write_server(sock, buffer); // Send user input as a message
      }
      else if (FD_ISSET(sock, &rdfs)) // Socket ready: message from server
      {
         int n = read_server(sock, buffer);
         /* server down */ // n==0 indicates server closed the connection
         if (n == 0)
         {
            printf("Server disconnected !\n");
            break;
         }
         puts(buffer); // Print text broadcast from server
      }
   }

   end_connection(sock); // Close socket and end session
}

// Establish TCP connection: resolve address, configure SOCKADDR_IN, and connect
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

   hostinfo = gethostbyname(address); // Resolve hostname or IP string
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

   return sock; // Return connected socket
}

// Close connection (cross-platform: equivalent to close on non-Windows)
static void end_connection(int sock)
{
   closesocket(sock);
}

// Read a message from server, return bytes; 0 indicates peer closed
static int read_server(SOCKET sock, char *buffer)
{
   int n = 0;

   if ((n = recv(sock, buffer, BUF_SIZE - 1, 0)) < 0)
   {
      perror("recv()");
      exit(errno);
   }

   buffer[n] = 0; // Ensure null-termination for string usage

   return n;
}

// Send a text message to server
static void write_server(SOCKET sock, const char *buffer)
{
   if (send(sock, buffer, strlen(buffer), 0) < 0)
   {
      perror("send()");
      exit(errno);
   }
}

// Program entry: argv[1] is server address, argv[2] is nickname
int main(int argc, char **argv)
{
   if (argc < 2)
   {
      printf("Usage : %s [address] [pseudo]\n", argv[0]);
      return EXIT_FAILURE;
   }

   init();

   app(argv[1], argv[2]); // Enter main loop

   end();

   return EXIT_SUCCESS;
}
