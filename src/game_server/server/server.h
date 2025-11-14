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

#define MAX_GAMES 100
#define MAX_PENDING_CHALLENGES 100

#include "client.h"           // Include Client struct definition
#include "../../game/awale.h" // Include Awale game logic definitions

typedef struct GameSession
{
  int player1_idx; // Index in clients[]
  int player2_idx;
  Game game;  // One Awalé game state
  int active; // 1 means active, 0 means empty

  int observer_count;                // Number of clients observing this game
  int observer_indices[MAX_CLIENTS]; // Indices of observing clients
} GameSession;

typedef struct Challenge
{
  int challenger_idx; // Index in clients[]
  int target_idx;     // Index in clients[]
} PendingChallenge;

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

// Command handling logic
static void handle_client_command(char *buffer, Client *clients, int actual_clients, int sender_idx, GameSession *games);
static void handle_login(Client *clients, int actual_clients, int sender_idx, const char *username);
static void handle_list(Client *clients, int actual_clients, int sender_idx);
static void handle_challenge(Client *clients, int actual_clients, int sender_idx, const char *target_name);
static void handle_accept(Client *clients, int sender_idx, GameSession *games);
static void handle_move(Client *clients, int sender_idx, GameSession *games, int move_index);
static void handle_help(Client *clients, int sender_idx);
static void handle_list_games(Client *clients, int sender_idx, GameSession *games);
static void handle_observe(Client *clients, int observer_idx, GameSession *games, int game_id);
static void handle_unobserve(Client *clients, int observer_idx, GameSession *games);
static void handle_msgto(Client *clients, int actual_clients, int sender_idx, const char *arg);

// Format game board as an ASCII string
static void format_board_ascii(const Game *game, char *output, size_t output_size);

// Remove a client from the online list
static void remove_client(Client *clients, int to_remove, int *actual_clients);

// Close all online client connections
static void clear_clients(Client *clients, int actual_clients);

// Persist server event logs
static void log_event(const char *event);

#endif /* guard */
