#include "awale.h"
#include <stdio.h>
#include <string.h>

void init_game(Game *game)
{
  for (int i = 0; i < TOTAL_HOLES; ++i)
  {
    game->board[i] = INITIAL_SEEDS;
  }
  game->scores[0] = 0;
  game->scores[1] = 0;
  game->current_player = 0;
}

void print_board(const Game *game)
{
  printf("\n      ");
  for (int i = 11; i >= 6; --i)
    printf(" %2d ", game->board[i]);
  printf("\nP2[%2d]                         [%2d]P1\n", game->scores[1], game->scores[0]);
  printf("      ");
  for (int i = 0; i <= 5; ++i)
    printf(" %2d ", game->board[i]);
  printf("\n\n");
}

int is_valid_move(const Game *game, int hole_index)
{
  if (hole_index < 0 || hole_index >= TOTAL_HOLES)
    return 0;

  int side = game->current_player;
  if ((side == 0 && hole_index >= 0 && hole_index <= 5) ||
      (side == 1 && hole_index >= 6 && hole_index <= 11))
  {
    return game->board[hole_index] > 0;
  }

  return 0;
}

int play_move(Game *game, int hole_index)
{
  if (!is_valid_move(game, hole_index))
    return 1; // Invalid move does not terminate the game

  int seeds = game->board[hole_index];
  game->board[hole_index] = 0;

  int pos = hole_index;
  while (seeds > 0)
  {
    pos = (pos + 1) % TOTAL_HOLES;
    if (pos != hole_index)
    { // Skip the starting hole
      game->board[pos]++;
      seeds--;
    }
  }

  // Attempt capture: only opponent pits; last seed lands on their pit with 2 or 3
  int captured = 0;
  while (1)
  {
    int is_opponent = (game->current_player == 0 && pos >= 6) ||
                      (game->current_player == 1 && pos <= 5);

    if (!is_opponent || game->board[pos] < 2 || game->board[pos] > 3)
      break;

    captured += game->board[pos];
    game->board[pos] = 0;
    pos = (pos - 1 + TOTAL_HOLES) % TOTAL_HOLES;
  }

  game->scores[game->current_player] += captured;
  game->current_player = 1 - game->current_player;

  return !check_game_over(game);
}

int check_game_over(const Game *game)
{
  if (game->scores[0] > 24 || game->scores[1] > 24)
    return 1;

  int total_seeds = 0;
  for (int i = 0; i < TOTAL_HOLES; ++i)
    total_seeds += game->board[i];

  if (total_seeds == 0)
    return 1;

  // One side has no seeds
  int p1 = 0, p2 = 0;
  for (int i = 0; i < 6; ++i)
    p1 += game->board[i];
  for (int i = 6; i < 12; ++i)
    p2 += game->board[i];

  return (p1 == 0 || p2 == 0);
}

int get_winner(const Game *game)
{
  if (game->scores[0] > game->scores[1])
    return 0;
  if (game->scores[1] > game->scores[0])
    return 1;
  return -1;
}
