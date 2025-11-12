#ifndef SERVER_SERVER_H
#define SERVER_SERVER_H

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

#define CRLF "\r\n"     // 网络消息换行符（兼容 Windows 文本行）
#define PORT 1977       // 服务器监听端口
#define MAX_CLIENTS 100 // 支持的最大同时连接数

#define BUF_SIZE 1024 // 收发消息缓冲区大小

#define MAX_GAMES 100
#define MAX_PENDING_CHALLENGES 100

#include "client.h"           // 引入 Client 结构体定义
#include "../../game/awale.h" // 引入 Awale 游戏逻辑结构体定义

typedef struct
{
  int player1_idx; // clients[] 中的索引
  int player2_idx;
  Game game;  // 一局 Awalé 游戏状态
  int active; // 1 表示正在进行，0 表示空
} GameSession;

typedef struct Challenge
{
  int challenger_idx; // clients[] 中的索引
  int target_idx;     // clients[] 中的索引
} PendingChallenge;

// 初始化/反初始化平台（Windows 需 WSAStartup/WSACleanup）
static void init(void);
static void end(void);

// 服务器主循环：select 监听键盘、监听套接字与各客户端套接字
static void app(void);

// 创建、绑定并监听套接字
static int init_connection(void);

// 关闭监听套接字
static void end_connection(int sock);

// 从客户端读取数据；返回 0 表示断开，>0 表示读到字节数
static int read_client(SOCKET sock, char *buffer);

// 向客户端写入一条消息
static void write_client(SOCKET sock, const char *buffer);

// 向所有其他客户端广播消息；from_server=1 表示系统通知
static void send_message_to_all_clients(Client *clients, Client client, int actual, const char *buffer, char from_server);

// 指令处理逻辑
static void handle_client_command(char *buffer, Client *clients, int actual_clients, int sender_idx, GameSession *games);
static void handle_login(Client *clients, int actual_clients, int sender_idx, const char *username);
static void handle_list(Client *clients, int actual_clients, int sender_idx);
static void handle_challenge(Client *clients, int actual_clients, int sender_idx, const char *target_name);
static void handle_accept(Client *clients, int sender_idx, GameSession *games);
static void handle_move(Client *clients, int sender_idx, GameSession *games, int move_index);
static void handle_help(Client *clients, int sender_idx);

// 格式化游戏板为 ASCII 字符串
static void format_board_ascii(const Game *game, char *output, size_t output_size);

// 从在线列表移除某个客户端
static void remove_client(Client *clients, int to_remove, int *actual_clients);

// 关闭所有在线客户端连接
static void clear_clients(Client *clients, int actual_clients);

#endif /* guard */
