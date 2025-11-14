#ifndef SERVER_SERVER_H
#define SERVER_SERVER_H

#ifdef _WIN32

#include <winsock2.h>

#elif defined(__APPLE__) || defined(__unix__) || defined(__MACH__) || defined(linux)

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>     /* close, STDIN_FILENO */
#include <netdb.h>      /* gethostbyname */
#include <sys/select.h> /* fd_set, FD_* macros, select */
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#define closesocket(s) close(s)
typedef int SOCKET;                     // Unify socket type to int (Unix)
typedef struct sockaddr_in SOCKADDR_IN; // IPv4 address structure
typedef struct sockaddr SOCKADDR;
typedef struct in_addr IN_ADDR;

#else

#error not defined for this platform

#endif

#define CRLF "\r\n"     // Network message newline (Windows-compatible)
#define PORT 1977       // Server listening port
#define MAX_CLIENTS 100 // Maximum concurrent connections supported

#define BUF_SIZE 1024 // Buffer size for sending/receiving messages

#include "client.h" // Include Client struct definition

// Initialize/cleanup platform (Windows requires WSAStartup/WSACleanup)
static void init(void);
static void end(void);

// Server main loop: select monitors keyboard, listening socket, and client sockets
static void app(void);

// Create, bind, and listen on socket
static int init_connection(void);

// Close listening socket
static void end_connection(int sock);

// Read data from client; 0 means disconnected, >0 is bytes read
static int read_client(SOCKET sock, char *buffer);

// Write a message to client
static void write_client(SOCKET sock, const char *buffer);

// Broadcast to other clients; from_server=1 indicates system notice
static void send_message_to_all_clients(Client *clients, Client client, int actual, const char *buffer, char from_server);

// Remove a client from the online list
static void remove_client(Client *clients, int to_remove, int *actual);

// Close all online client connections
static void clear_clients(Client *clients, int actual);

#endif /* guard */
