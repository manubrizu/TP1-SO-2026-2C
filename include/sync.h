#ifndef SYNC_H
#define SYNC_H

#include "game.h"

int init_sync_memory(game_sync_t *sync);
void sync_sems_destroy(game_sync_t *sync);

void start_read(game_sync_t *sync);
void end_read(game_sync_t *sync);

int wait_player_turn(game_sync_t *sync, unsigned char player_id);
int wait_view_change(game_sync_t *sync);
int wait_view_done(game_sync_t *sync);
int notify_view_done(game_sync_t *sync);

void master_wait_sems(game_sync_t *sync);
int master_post_sems(game_sync_t *sync);

#endif