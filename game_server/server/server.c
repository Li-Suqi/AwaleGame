#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <signal.h>

#include "server.h"
#include "client.h"

GameSession games[MAX_GAMES];            // 管理最多 100 场对局
static volatile sig_atomic_t g_stop = 0; // 捕获信号以优雅退出

static void on_signal(int sig)
{
   (void)sig;
   g_stop = 1;
}

static void setup_signals(void)
{
   signal(SIGINT, on_signal);
   signal(SIGTERM, on_signal);
}
PendingChallenge pending_challenges[MAX_PENDING_CHALLENGES]; // 管理最多 100 个待处理挑战
int pending_challenges_count = 0;                            // 当前待处理挑战数量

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
   int actual_clients = 0;
   int max = sock;
   /* an array for all clients */
   Client clients[MAX_CLIENTS]; // 简单数组保存所有在线客户端信息

   fd_set rdfs; // 读集合：监视键盘、监听套接字及各客户端套接字

   setup_signals();
   while (!g_stop)
   {
      int i = 0;
      FD_ZERO(&rdfs);

      /* add STDIN_FILENO */ // 把标准输入加入监视；按键可让服务优雅退出
      FD_SET(STDIN_FILENO, &rdfs);

      /* add the connection socket */ // 监听套接字；有新连接时就绪
      FD_SET(sock, &rdfs);

      /* add socket of each client */ // 把每个已连接客户端的套接字加入监视
      for (i = 0; i < actual_clients; i++)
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
         printf("new client : %s\n", buffer);
         // strncpy(c.name, buffer, BUF_SIZE - 1);
         c.logged_in = 0;
         clients[actual_clients] = c;
         actual_clients++;
      }
      else // 现有某个客户端通过socket发送了数据
      {
         int i = 0;
         for (i = 0; i < actual_clients; i++)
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
                  remove_client(clients, i, &actual_clients); // 从数组中移除
                  strncpy(buffer, client.name, BUF_SIZE - 1);
                  strncat(buffer, " disconnected !", BUF_SIZE - strlen(buffer) - 1);
                  send_message_to_all_clients(clients, client, actual_clients, buffer, 1); // 广播断开通知
               }
               else
               {
                  handle_client_command(buffer, clients, actual_clients, i, games);
               }
               break; // 处理完当前事件后跳出，重新 select，每次只处理一个客户端
            }
         }
      }
   }

   clear_clients(clients, actual_clients); // 关闭所有剩余连接
   end_connection(sock);                   // 关闭监听套接字
}

// 给所有其他客户端发送消息；from_server=0 时加上 “name : ” 前缀
static void send_message_to_all_clients(Client *clients, Client sender, int actual_clients, const char *buffer, char from_server)
{
   int i = 0;
   char message[BUF_SIZE];
   message[0] = 0;
   for (i = 0; i < actual_clients; i++)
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

// 处理登录指令：检查用户名是否已被使用，若未被使用则登录成功
void handle_login(Client *clients, int actual_clients, int sender_idx, const char *username)
{
   if (clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "You are already logged in.\n");
      return;
   }

   // 检查用户名是否已被其他人使用
   for (int i = 0; i < actual_clients; ++i)
   {
      if (clients[i].logged_in && strcmp(clients[i].name, username) == 0)
      {
         write_client(clients[sender_idx].sock, "LOGIN_FAIL Username already taken.\n");
         return;
      }
   }

   // 登录成功
   strncpy(clients[sender_idx].name, username, BUF_SIZE - 1);
   clients[sender_idx].logged_in = 1;
   write_client(clients[sender_idx].sock, "LOGIN_OK\n");
   printf("Client %s logged in.\n", username);

   // 可选：广播通知
   char message[BUF_SIZE];
   snprintf(message, BUF_SIZE, "[Server] %s joined the server.\n", username);
   send_message_to_all_clients(clients, clients[sender_idx], actual_clients, message, 1);
}

// 处理列表指令：发送当前在线用户列表
void handle_list(Client *clients, int actual_clients, int sender_idx)
{
   if (!clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "Please LOGIN first.\n");
      return;
   }

   char list[BUF_SIZE];
   strcpy(list, "Online users:\n");

   for (int i = 0; i < actual_clients; ++i)
   {
      if (clients[i].logged_in)
      {
         strncat(list, "- ", BUF_SIZE - strlen(list) - 1);
         strncat(list, clients[i].name, BUF_SIZE - strlen(list) - 1);
         strncat(list, "\n", BUF_SIZE - strlen(list) - 1);
      }
   }

   write_client(clients[sender_idx].sock, list);
}

// 处理挑战指令：检查目标用户是否在线，若在线则通知目标用户被挑战
void handle_challenge(Client *clients, int actual_clients, int challenger_idx, const char *target_name)
{
   // 检查自己是否已登录
   if (!clients[challenger_idx].logged_in)
   {
      write_client(clients[challenger_idx].sock, "Please LOGIN first.\n");
      return;
   }

   // 检查是否挑战自己
   if (strcmp(clients[challenger_idx].name, target_name) == 0)
   {
      write_client(clients[challenger_idx].sock, "You cannot challenge yourself.\n");
      return;
   }

   // 在在线用户中查找目标用户名
   int target_idx = -1;
   for (int i = 0; i < actual_clients; ++i)
   {
      if (clients[i].logged_in && strcmp(clients[i].name, target_name) == 0)
      {
         target_idx = i;
         break;
      }
   }

   if (target_idx == -1)
   {
      write_client(clients[challenger_idx].sock, "User not found.\n");
      return;
   }

   // 记录挑战状态（如 challenger → target）用于 ACCEPT 使用
   pending_challenges[pending_challenges_count].challenger_idx = challenger_idx;
   pending_challenges[pending_challenges_count].target_idx = target_idx;
   pending_challenges_count++;

   // 通知目标用户被挑战
   char msg_to_target[BUF_SIZE];
   snprintf(msg_to_target, BUF_SIZE, "CHALLENGE FROM %s, enter ACCEPT to accept.\n", clients[challenger_idx].name);
   write_client(clients[target_idx].sock, msg_to_target);

   // 提示发起人
   char msg_to_challenger[BUF_SIZE];
   snprintf(msg_to_challenger, BUF_SIZE, "Challenge sent to %s.\n", target_name);
   write_client(clients[challenger_idx].sock, msg_to_challenger);
}

// 处理接受指令：检查是否有未处理的挑战，若有则接受挑战
void handle_accept(Client *clients, int sender_idx, GameSession *games)
{
   // 检查自己是否已登录
   if (!clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "Please LOGIN first.\n");
      return;
   }
   // 查找是谁发起了挑战
   int chanllenger_idx = -1;
   for (int i = 0; i < pending_challenges_count; i++)
   {
      if (strcmp(clients[pending_challenges[i].target_idx].name, clients[sender_idx].name) == 0)
      {
         chanllenger_idx = pending_challenges[i].challenger_idx;
         // 从待处理挑战列表中移除该挑战
         pending_challenges[i] = pending_challenges[pending_challenges_count - 1];
         pending_challenges_count--;
         break;
      }
   }

   if (chanllenger_idx == -1)
   {
      write_client(clients[sender_idx].sock, "No pending challenge for you.\n");
      return;
   }

   // 找一个空的game slot
   int game_idx = -1;
   for (int i = 0; i < MAX_GAMES; i++)
   {
      if (!games[i].active)
      {
         game_idx = i;
         break;
      }
   }
   if (game_idx == -1)
   {
      write_client(clients[sender_idx].sock, "Server full, no available game slots.\n");
      return;
   }

   // 初始化游戏会话
   games[game_idx].active = 1;
   games[game_idx].player1_idx = chanllenger_idx;
   games[game_idx].player2_idx = sender_idx;
   init_game(&games[game_idx].game);

   // 随机决定先手（0 表示玩家1，1 表示玩家2）
   int first = rand() % 2;
   games[game_idx].game.current_player = first;

   // 固定编号提示：挑战者始终为玩家1，接受者始终为玩家2
   write_client(clients[games[game_idx].player1_idx].sock, "GAME STARTED. YOU ARE PLAYER 1.\n");
   write_client(clients[games[game_idx].player2_idx].sock, "GAME STARTED. YOU ARE PLAYER 2.\n");

   // 发送初始棋盘状态（广播给双方）
   char board_msg[BUF_SIZE];
   snprintf(board_msg, BUF_SIZE, "Game started. It's Player %d's turn.\n", games[game_idx].game.current_player + 1);
   write_client(clients[games[game_idx].player1_idx].sock, board_msg);
   write_client(clients[games[game_idx].player2_idx].sock, board_msg);
   char board_msg_ascii[BUF_SIZE];
   format_board_ascii(&games[game_idx].game, board_msg_ascii, BUF_SIZE);
   write_client(clients[games[game_idx].player1_idx].sock, board_msg_ascii);
   write_client(clients[games[game_idx].player2_idx].sock, board_msg_ascii);
}

// 格式化游戏板为 ASCII 字符串
void format_board_ascii(const Game *game, char *output, size_t output_size)
{
   snprintf(output, output_size,
            "\n      %2d  %2d  %2d  %2d  %2d  %2d\n"
            "P2[%2d]                      [%2d]P1\n"
            "      %2d  %2d  %2d  %2d  %2d  %2d\n",
            game->board[11], game->board[10], game->board[9], game->board[8], game->board[7], game->board[6],
            game->scores[1], game->scores[0],
            game->board[0], game->board[1], game->board[2], game->board[3], game->board[4], game->board[5]);
}

// 处理移动指令：检查是否是当前玩家的回合，若有效则执行移动，执行play_move()更新游戏状态
void handle_move(Client *clients, int sender_idx, GameSession *games, int move_index)
{
   // 检查自己是否已登录
   if (!clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "Please LOGIN first.\n");
      return;
   }
   // step1:找到玩家所在对局
   int game_idx = -1;
   for (int i = 0; i < MAX_GAMES; i++)
   {
      if (games[i].active && (games[i].player1_idx == sender_idx || games[i].player2_idx == sender_idx))
      {
         game_idx = i;
         break;
      }
   }
   if (game_idx == -1)
   {
      write_client(clients[sender_idx].sock, "You are not in any game.\n");
      return;
   }
   GameSession *session = &games[game_idx];
   Game *game = &session->game;
   // step2:确认当前回合是否是玩家的回合
   int current_turn = game->current_player;
   int expected_idx = current_turn == 0 ? session->player1_idx : session->player2_idx;
   if (sender_idx != expected_idx)
   {
      write_client(clients[sender_idx].sock, "It's not your turn.\n");
      return;
   }
   // step3:检查移动是否有效，是否是合法落子
   if (!is_valid_move(game, move_index))
   {
      write_client(clients[sender_idx].sock, "Invalid move. Please try again.\n");
      return;
   }
   // step4:执行移动
   int game_continues = play_move(game, move_index);
   // step5:更新游戏状态，发送新棋盘状态给双方
   char board_msg[BUF_SIZE];
   snprintf(board_msg, BUF_SIZE, "Board updated: %s played at %d.\n", clients[sender_idx].name, move_index);
   write_client(clients[session->player1_idx].sock, board_msg);
   write_client(clients[session->player2_idx].sock, board_msg);
   // 输出格式化游戏棋盘
   char board_msg_ascii[BUF_SIZE];
   format_board_ascii(game, board_msg_ascii, BUF_SIZE);
   write_client(clients[session->player1_idx].sock, board_msg_ascii);
   write_client(clients[session->player2_idx].sock, board_msg_ascii);
   // step6:检查游戏是否结束，若结束则宣布胜者
   if (!game_continues)
   {
      int winner = get_winner(game);
      char winner_msg[BUF_SIZE];
      if (winner == -1)
         sprintf(winner_msg, "Game over. It's a draw!\n");
      else
         sprintf(winner_msg, "Game over. %s wins!\n", clients[(winner == 0) ? session->player1_idx : session->player2_idx].name);

      write_client(clients[session->player1_idx].sock, winner_msg);
      write_client(clients[session->player2_idx].sock, winner_msg);

      session->active = 0;
   }
}

// 处理帮助指令：发送可用指令列表
void handle_help(Client *clients, int sender_idx)
{
   const char *help_msg =
       "Available commands:\n"
       "  LOGIN <username>      - Log in with a unique name\n"
       "  LIST                  - Show list of online users\n"
       "  CHALLENGE <username>  - Challenge a user to a game\n"
       "  ACCEPT                - Accept a pending challenge\n"
       "  MOVE <index>          - Make a move (0 to 11)\n"
       "  HELP                  - Show this help message\n"
       "  MSG <text>            - Send a chat message (optional)\n";

   write_client(clients[sender_idx].sock, help_msg);
}
// 指令处理逻辑：解析客户端发送的指令并执行相应操作
void handle_client_command(char *buffer, Client *clients, int actual_clients, int sender_idx, GameSession *games)
{
   char *command = strtok(buffer, " ");
   char *arg = strtok(NULL, "");

   if (command == NULL)
      return;

   if (strcmp(command, "LOGIN") == 0 && arg != NULL)
   {
      handle_login(clients, actual_clients, sender_idx, arg);
      return;
   }
   else if (strcmp(command, "LIST") == 0)
   {
      handle_list(clients, actual_clients, sender_idx);
      return;
   }
   else if (strcmp(command, "CHALLENGE") == 0 && arg != NULL)
   {
      handle_challenge(clients, actual_clients, sender_idx, arg);
      return;
   }
   else if (strcmp(command, "ACCEPT") == 0)
   {
      handle_accept(clients, sender_idx, games);
      return;
   }
   else if (strcmp(command, "MOVE") == 0 && arg != NULL)
   {
      int move_index = atoi(arg);
      handle_move(clients, sender_idx, games, move_index);
      return;
   }
   else if (strcmp(command, "HELP") == 0)
   {
      handle_help(clients, sender_idx);
      return;
   }
   else
   {
      // 保留聊天功能
      send_message_to_all_clients(clients, clients[sender_idx], actual_clients, buffer, 0);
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

   // 允许快速重启与端口复用：避免退出后端口短暂不可用
   int opt = 1;
   if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
   {
      perror("setsockopt(SO_REUSEADDR)");
   }
#ifdef SO_REUSEPORT
   if (setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt)) == -1)
   {
      perror("setsockopt(SO_REUSEPORT)");
   }
#endif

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
static void remove_client(Client *clients, int to_remove, int *actual_clients)
{
   /* we remove the client in the array */
   memmove(clients + to_remove, clients + to_remove + 1, (*actual_clients - to_remove - 1) * sizeof(Client));
   /* number client - 1 */
   (*actual_clients)--;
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
static void clear_clients(Client *clients, int actual_clients_ptr)
{
   int i = 0;
   for (i = 0; i < actual_clients_ptr; i++)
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
