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
typedef int SOCKET;                     // 统一套接字类型为 int（Unix 系）
typedef struct sockaddr_in SOCKADDR_IN; // IPv4 地址结构体
typedef struct sockaddr SOCKADDR;
typedef struct in_addr IN_ADDR;

#else

#error not defined for this platform

#endif

#define CRLF "\r\n" // 网络消息换行符（兼容 Windows 文本行）
#define PORT 1977   // 服务器默认端口

#define BUF_SIZE 1024 // 缓冲区大小：收发消息的最大长度

// 初始化/反初始化平台（Windows 需 WSAStartup/WSACleanup）
static void init(void);
static void end(void);

// 客户端主逻辑：连接到 address，登录 name，进入 select 循环
static void app(const char *address, const char *name);

// 建立到服务器的 TCP 连接
static int init_connection(const char *address);

// 关闭到服务器的连接
static void end_connection(int sock);

// 从服务器读取一条消息；返回 -1 表示连接关闭
static int read_server(SOCKET sock, char *buffer);

// 把缓冲区内容写到服务器套接字
static void write_server(SOCKET sock, const char *buffer);

#endif /* guard */
