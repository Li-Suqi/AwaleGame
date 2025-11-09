#ifndef AWALE_H
#define AWALE_H

#define HOLES 6
#define TOTAL_HOLES 12
#define INITIAL_SEEDS 4

typedef struct Game
{
  int board[TOTAL_HOLES]; // 0~5 是玩家1，6~11 是玩家2
  int scores[2];          // 玩家1 和 玩家2 的得分
  int current_player;     // 当前轮到谁，0 或 1
} Game;

void init_game(Game *game);
void print_board(const Game *game);
int is_valid_move(const Game *game, int hole_index);
int play_move(Game *game, int hole_index); // 返回1表示继续游戏，0表示游戏结束
int check_game_over(const Game *game);
int get_winner(const Game *game); // 0 / 1 / -1（平局）

#endif
