#ifndef AWALE_H
#define AWALE_H

#define HOLES 6
#define TOTAL_HOLES 12
#define INITIAL_SEEDS 4
typedef struct Game
{
  int board[TOTAL_HOLES]; // Indices 0–5 are Player 1, 6–11 are Player 2
  int scores[2];          // Scores for Player 1 and Player 2
  int current_player;     // Current player: 0 or 1
} Game;

void init_game(Game *game);
void print_board(const Game *game);
int is_valid_move(const Game *game, int hole_index);
int play_move(Game *game, int hole_index); // Return 1 to continue, 0 when game ends
int check_game_over(const Game *game);
int get_winner(const Game *game); // 0 / 1 / -1 (draw)

#endif
