#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <time.h>

#include "server.h"
#include "client.h"

GameSession games[MAX_GAMES];            // Manage up to 100 concurrent game sessions
static volatile sig_atomic_t g_stop = 0; // Capture signals for graceful shutdown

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
PendingChallenge pending_challenges[MAX_PENDING_CHALLENGES]; // Track up to 100 pending challenges
int pending_challenges_count = 0;                            // Current count of pending challenges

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

// Server main loop: monitor new connections and clients; use select to handle events and broadcast
static void app(void)
{
   SOCKET sock = init_connection();
   printf("server is running on port %d\n", PORT);
   char buffer[BUF_SIZE];
   /* the index for the array */
   int actual_clients = 0;
   int max = sock;
   /* an array for all clients */
   Client clients[MAX_CLIENTS]; // Simple array to store all connected clients

   fd_set rdfs; // Read set: monitor keyboard, listening socket, and client sockets

   setup_signals();
   while (!g_stop)
   {
      int i = 0;
      FD_ZERO(&rdfs);

      /* add STDIN_FILENO */ // Add standard input to monitor; keystroke triggers graceful exit
      FD_SET(STDIN_FILENO, &rdfs);

      /* add the connection socket */ // Listening socket; ready when new connection arrives
      FD_SET(sock, &rdfs);

      /* add socket of each client */ // Add each connected client's socket to monitor set
      for (i = 0; i < actual_clients; i++)
      {
         FD_SET(clients[i].sock, &rdfs);
      }

      if (select(max + 1, &rdfs, NULL, NULL, NULL) == -1) // Wait until any fd is readable
      {
         perror("select()");
         exit(errno);
      }

      /* something from standard input : i.e keyboard */ // Keyboard input: used to stop the server
      if (FD_ISSET(STDIN_FILENO, &rdfs))
      {
         /* stop process when type on keyboard */
         break;
      }
      else if (FD_ISSET(sock, &rdfs)) // New connection incoming
      {
         /* new client */
         SOCKADDR_IN csin = {0}; // Remote address for the new connection
         socklen_t sinsize = sizeof csin;
         int csock = accept(sock, (SOCKADDR *)&csin, &sinsize);
         if (csock == SOCKET_ERROR)
         {
            perror("accept()");
            continue;
         }

         /* after connecting the client sends its name */ // After connecting, client sends its nickname
         if (read_client(csock, buffer) == -1)
         {
            /* disconnected */
            continue;
         }

         /* what is the new maximum fd ? */ // Update the max fd range for select
         max = csock > max ? csock : max;

         FD_SET(csock, &rdfs);

         Client c = (Client){.sock = csock, .name = ""}; // Save new client info
         write_client(csock, "Welcome to the Awale Game Server! \nYou can use HELP command to get available commands. \n");
         printf("new client : %s\n", buffer);
         // strncpy(c.name, buffer, BUF_SIZE - 1);
         c.logged_in = 0;
         clients[actual_clients] = c;
         actual_clients++;
      }
      else // An existing client sent data via its socket
      {
         int i = 0;
         for (i = 0; i < actual_clients; i++)
         {
            /* a client is talking */
            if (FD_ISSET(clients[i].sock, &rdfs))
            {
               Client client = clients[i];
               int c = read_client(clients[i].sock, buffer);
               /* client disconnected */ // Return 0 means the client disconnected
               if (c == 0)
               {
                  closesocket(clients[i].sock);
                  remove_client(clients, i, &actual_clients); // Remove from array
                  strncpy(buffer, client.name, BUF_SIZE - 1);
                  strncat(buffer, " disconnected !", BUF_SIZE - strlen(buffer) - 1);
                  send_message_to_all_clients(clients, client, actual_clients, buffer, 1); // Broadcast disconnect notice
               }
               else
               {
                  handle_client_command(buffer, clients, actual_clients, i, games);
               }
               break; // Handle one event, then loop back to select
            }
         }
      }
   }

   clear_clients(clients, actual_clients); // Close all remaining connections
   end_connection(sock);                   // Close listening socket
}

// Send message to other clients; when from_server=0 add "name : " prefix
static void send_message_to_all_clients(Client *clients, Client sender, int actual_clients, const char *buffer, char from_server)
{
   char log_msg[BUF_SIZE];
   snprintf(log_msg, BUF_SIZE, "%s", buffer);
   log_event(log_msg);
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
            // strncpy(message, sender.name, BUF_SIZE - 1);
            // strncat(message, " : ", sizeof message - strlen(message) - 1);
         }
         strncat(message, buffer, sizeof message - strlen(message) - 1);
         write_client(clients[i].sock, message);
      }
   }
}

// Handle LOGIN: check if username is taken; log in otherwise
void handle_login(Client *clients, int actual_clients, int sender_idx, const char *username)
{
   if (clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "You are already logged in.\n");
      return;
   }

   // Check if username is already in use
   for (int i = 0; i < actual_clients; ++i)
   {
      if (clients[i].logged_in && strcmp(clients[i].name, username) == 0)
      {
         write_client(clients[sender_idx].sock, "LOGIN_FAIL Username already taken.\n");
         return;
      }
   }

   // Login successful
   strncpy(clients[sender_idx].name, username, BUF_SIZE - 1);
   clients[sender_idx].logged_in = 1;
   write_client(clients[sender_idx].sock, "LOGIN_OK\n");
   printf("Client %s logged in.\n", username);

   // Optional: broadcast join notice
   char message[BUF_SIZE];
   snprintf(message, BUF_SIZE, "[Server] %s joined the server.\n", username);
   send_message_to_all_clients(clients, clients[sender_idx], actual_clients, message, 1);

   char log_msg[BUF_SIZE];
   snprintf(log_msg, BUF_SIZE, "LOGIN: %s", username);
   log_event(log_msg);
}

// Handle LIST: send currently online users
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

// Handle CHALLENGE: verify target is online and notify them
void handle_challenge(Client *clients, int actual_clients, int challenger_idx, const char *target_name)
{
   // Ensure requester is logged in
   if (!clients[challenger_idx].logged_in)
   {
      write_client(clients[challenger_idx].sock, "Please LOGIN first.\n");
      return;
   }

   // Prevent challenging yourself
   if (strcmp(clients[challenger_idx].name, target_name) == 0)
   {
      write_client(clients[challenger_idx].sock, "You cannot challenge yourself.\n");
      return;
   }
   // Prevent challenging a user who are already in a game
   for (int i = 0; i < MAX_GAMES; i++)
   {
      if (games[i].active && (games[i].player1_idx == challenger_idx || games[i].player2_idx == challenger_idx))
      {
         write_client(clients[challenger_idx].sock, "You are already in a game.\n");
         return;
      }
   }

   // Search target username among online users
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
   for (int i = 0; i < MAX_GAMES; i++)
   {
      if (games[i].active && (games[i].player1_idx == target_idx || games[i].player2_idx == target_idx))
      {
         write_client(clients[challenger_idx].sock, "User is already in a game.\n");
         return;
      }
   }

   // Record pending challenge (challenger → target) for ACCEPT
   pending_challenges[pending_challenges_count].challenger_idx = challenger_idx;
   pending_challenges[pending_challenges_count].target_idx = target_idx;
   pending_challenges_count++;

   // Notify target user of the challenge
   char msg_to_target[BUF_SIZE];
   snprintf(msg_to_target, BUF_SIZE, "CHALLENGE FROM %s, enter ACCEPT to accept.\n", clients[challenger_idx].name);
   write_client(clients[target_idx].sock, msg_to_target);

   // Inform challenger
   char msg_to_challenger[BUF_SIZE];
   snprintf(msg_to_challenger, BUF_SIZE, "Challenge sent to %s.\n", target_name);
   write_client(clients[challenger_idx].sock, msg_to_challenger);

   char log_msg[BUF_SIZE];
   snprintf(log_msg, BUF_SIZE, "CHALLENGE: %s -> %s.", clients[challenger_idx].name, target_name);
   log_event(log_msg);
}

// Handle ACCEPT: check pending challenges and start a game
void handle_accept(Client *clients, int sender_idx, GameSession *games)
{
   // Ensure requester is logged in
   if (!clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "Please LOGIN first.\n");
      return;
   }
   // Find who challenged the requester
   int chanllenger_idx = -1;
   for (int i = 0; i < pending_challenges_count; i++)
   {
      if (strcmp(clients[pending_challenges[i].target_idx].name, clients[sender_idx].name) == 0)
      {
         chanllenger_idx = pending_challenges[i].challenger_idx;
         // Remove this challenge from pending list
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

   char log_msg[BUF_SIZE];
   snprintf(log_msg, BUF_SIZE, "Game started: %s vs %s.", clients[sender_idx].name, clients[chanllenger_idx].name);
   log_event(log_msg);

   // Find an available game slot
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

   // Initialize game session
   games[game_idx].active = 1;
   games[game_idx].player1_idx = chanllenger_idx;
   games[game_idx].player2_idx = sender_idx;
   init_game(&games[game_idx].game);

   // Randomly decide first player (0: player1, 1: player2)
   int first = rand() % 2;
   games[game_idx].game.current_player = first;

   // Fixed assignment: challenger is player1, acceptor is player2
   write_client(clients[games[game_idx].player1_idx].sock, "GAME STARTED. YOU ARE PLAYER 1.\n");
   write_client(clients[games[game_idx].player2_idx].sock, "GAME STARTED. YOU ARE PLAYER 2.\n");

   // Send initial board state to both players
   char board_msg[BUF_SIZE];
   snprintf(board_msg, BUF_SIZE, "Game started. It's Player %d's turn.\n", games[game_idx].game.current_player + 1);
   write_client(clients[games[game_idx].player1_idx].sock, board_msg);
   write_client(clients[games[game_idx].player2_idx].sock, board_msg);
   char board_msg_ascii[BUF_SIZE];
   format_board_ascii(&games[game_idx].game, board_msg_ascii, BUF_SIZE);
   write_client(clients[games[game_idx].player1_idx].sock, board_msg_ascii);
   write_client(clients[games[game_idx].player2_idx].sock, board_msg_ascii);
}

// Format board as ASCII string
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

// Handle MOVE: ensure it's player's turn; run play_move() and update state
void handle_move(Client *clients, int sender_idx, GameSession *games, int move_index)
{
   // Ensure requester is logged in
   if (!clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "Please LOGIN first.\n");
      return;
   }
   // Step 1: find the game session the player is in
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
   // Step 2: verify it's the player's turn
   int current_turn = game->current_player;
   int expected_idx = current_turn == 0 ? session->player1_idx : session->player2_idx;
   if (sender_idx != expected_idx)
   {
      write_client(clients[sender_idx].sock, "It's not your turn.\n");
      return;
   }
   // Step 3: validate the move
   if (!is_valid_move(game, move_index))
   {
      write_client(clients[sender_idx].sock, "Invalid move. Please try again.\n");
      return;
   }
   // Step 4: execute the move
   int game_continues = play_move(game, move_index);
   // Log player's move
   char log_msg[BUF_SIZE];
   snprintf(log_msg, BUF_SIZE, "MOVE: Player %s played at %d.", clients[sender_idx].name, move_index);
   log_event(log_msg);
   // Step 5: update game state and send board to both
   char board_msg[BUF_SIZE];
   snprintf(board_msg, BUF_SIZE, "Board updated: %s played at %d.\n", clients[sender_idx].name, move_index);
   write_client(clients[session->player1_idx].sock, board_msg);
   write_client(clients[session->player2_idx].sock, board_msg);
   // Output formatted board
   char board_msg_ascii[BUF_SIZE];
   format_board_ascii(game, board_msg_ascii, BUF_SIZE);
   write_client(clients[session->player1_idx].sock, board_msg_ascii);
   write_client(clients[session->player2_idx].sock, board_msg_ascii);
   // Send board state to all observers
   for (int i = 0; i < session->observer_count; i++)
   {
      int observer_idx = session->observer_indices[i];
      write_client(clients[observer_idx].sock, board_msg);
      write_client(clients[observer_idx].sock, board_msg_ascii);
   }
   snprintf(log_msg, BUF_SIZE, "BOARD: %s", board_msg_ascii);
   log_event(log_msg);
   // Step 6: check game over; announce winner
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
      // Send winner message to all observers
      for (int i = 0; i < session->observer_count; i++)
      {
         int observer_idx = session->observer_indices[i];
         write_client(clients[observer_idx].sock, winner_msg);
      }

      session->active = 0;

      // Log game over
      snprintf(log_msg, BUF_SIZE, "GAME OVER: %s vs %s. Winner: %s", clients[session->player1_idx].name, clients[session->player2_idx].name, winner == -1 ? "Draw" : clients[(winner == 0) ? session->player1_idx : session->player2_idx].name);
      log_event(log_msg);
   }
}
// Handle LISTGAMES: send list of active games
void handle_list_games(Client *clients, int sender_idx, GameSession *games)
{
   if (!clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "Please LOGIN first.\n");
      return;
   }
   int found = 0;
   char games_msg[BUF_SIZE] = "Active games:\n";
   for (int i = 0; i < MAX_GAMES; i++)
   {
      if (games[i].active)
      {
         char game_info[BUF_SIZE];
         snprintf(game_info, BUF_SIZE, "Game %d: %s vs %s\n", i, clients[games[i].player1_idx].name, clients[games[i].player2_idx].name);
         strcat(games_msg, game_info);
         found = 1;
      }
   }
   if (found == 0)
   {
      write_client(clients[sender_idx].sock, "No active games.\n");
   }
   else
      write_client(clients[sender_idx].sock, games_msg);
}

void handle_observe(Client *clients, int observer_idx, GameSession *games, int game_id)
{
   if (!clients[observer_idx].logged_in)
   {
      write_client(clients[observer_idx].sock, "Please LOGIN first.\n");
      return;
   }
   // Validate game exists and is active
   if (game_id < 0 || game_id >= MAX_GAMES || !games[game_id].active)
   {
      write_client(clients[observer_idx].sock, "Invalid game index or game not active.\n");
      return;
   }

   GameSession *session = &games[game_id];

   // Already observing?
   for (int i = 0; i < session->observer_count; i++)
   {
      if (session->observer_indices[i] == observer_idx)
      {
         write_client(clients[observer_idx].sock, "You are already observing this game.\n");
         return;
      }
   }
   if (session->observer_count >= MAX_CLIENTS)
   {
      write_client(clients[observer_idx].sock, "Game already reached maximum clients.\n");
      return;
   }
   // Add to observer list
   session->observer_indices[session->observer_count++] = observer_idx;
   char log_msg[BUF_SIZE];
   snprintf(log_msg, BUF_SIZE, "OBSERVER JOINED: %s", clients[observer_idx].name);
   log_event(log_msg);
   write_client(clients[session->player1_idx].sock, log_msg);
   write_client(clients[session->player2_idx].sock, log_msg);
   // Confirmation message
   char confirm_msg[BUF_SIZE];
   snprintf(confirm_msg, BUF_SIZE, "You are now observing game %d. %s vs %s.\n", game_id, clients[session->player1_idx].name, clients[session->player2_idx].name);
   write_client(clients[observer_idx].sock, confirm_msg);
   // Send current board state
   char board_msg_ascii[BUF_SIZE];
   format_board_ascii(&session->game, board_msg_ascii, BUF_SIZE);
   write_client(clients[observer_idx].sock, board_msg_ascii);
}
// Handle UNOBSERVE: remove client from observers
void handle_unobserve(Client *clients, int observer_idx, GameSession *games)
{
   if (!clients[observer_idx].logged_in)
   {
      write_client(clients[observer_idx].sock, "Please LOGIN first.\n");
      return;
   }
   // Check if in observer list
   for (int game_id = 0; game_id < MAX_GAMES; game_id++)
   {
      if (!games[game_id].active)
         continue;
      for (int i = 0; i < games[game_id].observer_count; i++)
      {
         if (games[game_id].observer_indices[i] == observer_idx)
         {
            // Remove from observer list
            for (int j = i; j < games[game_id].observer_count - 1; j++)
               games[game_id].observer_indices[j] = games[game_id].observer_indices[j + 1];
            games[game_id].observer_count--;

            char log_msg[BUF_SIZE];
            snprintf(log_msg, BUF_SIZE, "OBSERVER LEFT: %s", clients[observer_idx].name);
            log_event(log_msg);
            write_client(clients[games[game_id].player1_idx].sock, log_msg);
            write_client(clients[games[game_id].player2_idx].sock, log_msg);
            write_client(clients[observer_idx].sock, "You have left the game.\n");
            return;
         }
      }
   }
}

// Handle HELP: send available commands
void handle_help(Client *clients, int sender_idx)
{
   const char *help_msg =
       "Available commands:\n"
       "  LOGIN <username>        - Log in with a unique name\n"
       "  LIST                    - Show list of online users\n"
       "  CHALLENGE <username>    - Challenge a user to a game\n"
       "  ACCEPT                  - Accept a pending challenge\n"
       "  MOVE <index>            - Make a move (0 to 11)\n"
       "  LISTGAMES               - Show list of active games\n"
       "  OBSERVE <index>         - Observe a game (0 to 11)\n"
       "  UNOBSERVE               - Stop observing a game\n"
       "  MSG <text>              - Send a global chat message\n"
       "  MSGTO <username> <text> - Send a private chat message\n"
       "  HELP                    - Show this help message\n";

   write_client(clients[sender_idx].sock, help_msg);
}

void handle_msgto(Client *clients, int actual_clients, int sender_idx, const char *arg)
{
   if (!clients[sender_idx].logged_in)
   {
      write_client(clients[sender_idx].sock, "Please LOGIN first.\n");
      return;
   }

   // tokenize the argument
   char target_name[BUF_SIZE];
   const char *message_start = strchr(arg, ' ');
   if (!message_start)
   {
      write_client(clients[sender_idx].sock, "Usage: MSGTO <username> <message>\n");
      return;
   }

   int name_len = message_start - arg;
   if (name_len >= BUF_SIZE)
      name_len = BUF_SIZE - 1;
   strncpy(target_name, arg, name_len);
   target_name[name_len] = '\0';

   message_start++; // skip the space between username and message

   // find the target user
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
      write_client(clients[sender_idx].sock, "User not found or not online.\n");
      return;
   }

   // send private message to the target user
   char msg[BUF_SIZE];
   snprintf(msg, BUF_SIZE, "[Private] %s: %s\n", clients[sender_idx].name, message_start);
   write_client(clients[target_idx].sock, msg);

   // confirm the message to the sender
   snprintf(msg, BUF_SIZE, "[To %s] Message sent.\n", clients[target_idx].name);
   write_client(clients[sender_idx].sock, msg);

   // write log
   char log_msg[BUF_SIZE];
   snprintf(log_msg, BUF_SIZE, "MSGTO: %s -> %s : %s", clients[sender_idx].name, target_name, message_start);
   log_event(log_msg);
}

// Command routing: parse and dispatch client commands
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
   else if (strcmp(command, "LISTGAMES") == 0)
   {
      handle_list_games(clients, sender_idx, games);
      return;
   }
   else if (strcmp(command, "OBSERVE") == 0 && arg != NULL)
   {
      int game_idx = atoi(arg);
      handle_observe(clients, sender_idx, games, game_idx);
      return;
   }
   else if (strcmp(command, "UNOBSERVE") == 0)
   {
      handle_unobserve(clients, sender_idx, games);
      return;
   }
   else if (strcmp(command, "HELP") == 0)
   {
      handle_help(clients, sender_idx);
      return;
   }
   else if (strcmp(command, "MSG") == 0 && arg != NULL)
   {
      char msg[BUF_SIZE];
      snprintf(msg, BUF_SIZE, "%s: %s", clients[sender_idx].name, arg);
      send_message_to_all_clients(clients, clients[sender_idx], actual_clients, msg, 0);
      return;
   }
   else if (strcmp(command, "MSGTO") == 0 && arg != NULL)
   {
      handle_msgto(clients, actual_clients, sender_idx, arg);
      return;
   }
   else
   {
      handle_help(clients, sender_idx);
   }
}

// Create listening socket, bind to PORT, and start listening
static int init_connection(void)
{
   SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
   SOCKADDR_IN sin = {0};

   if (sock == INVALID_SOCKET)
   {
      perror("socket()");
      exit(errno);
   }

   // Allow fast restart and port reuse to avoid TIME_WAIT issues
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

   return sock; // Return listening socket
}

// Remove a client from the array; shift subsequent items left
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

// Close all client connections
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

void log_event(const char *event)
{
   FILE *log_file = fopen("server.log", "a"); // Open log file in append mode
   if (!log_file)
      return;
   time_t now = time(NULL);
   struct tm *tm = localtime(&now);
   char time_str[20];
   strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm);
   fprintf(log_file, "[%s] %s\n", time_str, event);
   fclose(log_file);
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
