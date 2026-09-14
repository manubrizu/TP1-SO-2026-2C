#ifndef PROCESS_H
#define PROCESS_H

#include "game.h"

int create_player(const char *path, int player_id, int width, int height, int *master_read_fd,
				  game_state_t *game_state);
int create_view(const char *path, int width, int height);

#endif