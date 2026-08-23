#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include "game.h"

bool validate_movement(game_state_t *game_state, int player_id, unsigned char movement);
void generate_board(game_state_t *game_state, int seed, int num_players);

#endif