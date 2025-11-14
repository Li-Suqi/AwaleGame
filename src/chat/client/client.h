#ifndef CLIENT_CLIENT_H
#define CLIENT_CLIENT_H

#ifdef WIN32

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

#define CRLF "\r\n" // Network message newline (Windows-compatible)
#define PORT 1977   // Default server port

#define BUF_SIZE 1024 // Buffer size: max length of messages

// Initialize/cleanup platform (Windows requires WSAStartup/WSACleanup)
static void init(void);
static void end(void);

// Client main logic: connect to address, send name, enter select loop
static void app(const char *address, const char *name);

// Establish TCP connection to server
static int init_connection(const char *address);

// Close the connection to the server
static void end_connection(int sock);

// Read a message from server; return -1 indicates connection closed
static int read_server(SOCKET sock, char *buffer);

// Write buffer contents to the server socket
static void write_server(SOCKET sock, const char *buffer);

#endif /* guard */
