#include "awale.h"
#include <stdio.h>

int main()
{
  Game game;
  init_game(&game);

  int move;
  while (1)
  {
    print_board(&game);
    printf("Player %d, choose a hole: ", game.current_player + 1);
    fflush(stdout);
    if (scanf("%d", &move) != 1)
    {
      printf("\nExiting...\n");
      break;
    }

    if (!play_move(&game, move))
    {
      print_board(&game);
      printf("Game Over!\n");
      int winner = get_winner(&game);
      if (winner == -1)
        printf("It's a draw!\n");
      else
        printf("Player %d wins!\n", winner + 1);
      break;
    }
  }

  return 0;
}
