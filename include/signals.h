#ifndef SIGNALS_H
#define SIGNALS_H

#include <signal.h>
#include <time.h>
#include <sys/wait.h>

#include "game.h"

int setup_game_signals(void);
void build_signal_masks(sigset_t *block_mask, sigset_t *empty_mask);

bool take_sigterm(void);
bool take_sigusr1(void);

void handle_pause(game_state_t *game_state, game_sync_t *game_sync, time_t *last_valid_move_time);
void handle_shutdown(game_state_t *gs, game_sync_t *sync, int num_players); 
#endif