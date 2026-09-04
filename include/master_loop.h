#ifndef MASTER_LOOP_H
#define MASTER_LOOP_H
 
#include "game.h"
#include "sync.h"
 
typedef struct {
    int num_players;
    int *player_read_fds;
    bool players_blocked[MAX_PLAYERS];
    int last_served_player;
    time_t last_valid_move_time;
    int timeout;
    int delay;
    bool has_view;
} master_loop_state_t;
 
void master_loop_state_init(master_loop_state_t *st, int num_players, int *player_read_fds, int timeout, int delay, bool has_view);
 
void run_master_loop(master_loop_state_t *st, game_sync_t *game_sync, game_state_t *game_state);
 
#endif
 