// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <stdlib.h>

#include "game_logic.h"

bool validate_movement(game_state_t * game_state, int player_id, unsigned char movement){

    if(movement > 7){
        game_state->players[player_id].cont_inv_moves++;
        return false;
    }

    int dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    int dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

    int curr_x = game_state->players[player_id].x;
    int curr_y = game_state->players[player_id].y;

    int new_x = curr_x + dx[movement];
    int new_y = curr_y + dy[movement];

    if(new_x < 0 || new_x >= game_state->width || new_y < 0 || new_y >= game_state->height){
        game_state->players[player_id].cont_inv_moves++;
        return false;
    }

    int idx = new_y * game_state->width + new_x;
    int cell_value = game_state->board[idx];

    if(cell_value >= 1 && cell_value <= 9){
        game_state->players[player_id].score += cell_value;
        game_state->board[idx] = -player_id;
        game_state->players[player_id].x = new_x;
        game_state->players[player_id].y = new_y;
        game_state->players[player_id].cont_valid_moves++;
        return true;
    }
    else{
        game_state->players[player_id].cont_inv_moves++;
        return false;
    }
}

void generate_board(game_state_t *game_state, int seed, int num_players) {
    srand(seed);

    int total_cells = game_state->width * game_state->height;

    for (int i = 0; i < total_cells; i++) {
        game_state->board[i] = (rand() % 9) + 1;
    }

    for (int id = 0; id < num_players; id++) {
        int init_x = (game_state->width / (num_players + 1)) * (id + 1);
        int init_y = (game_state->height / (num_players + 1)) * (id + 1);

        int idx = init_y * game_state->width + init_x;

        game_state->board[idx] = -id;
        game_state->players[id].x = init_x;
        game_state->players[id].y = init_y;
    }
}