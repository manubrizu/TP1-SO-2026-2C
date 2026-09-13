// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <string.h>
 
#include "master_loop.h"
#include "game.h"
#include "shared_memory.h"
#include "sync.h"
#include "process.h"
#include "game_logic.h"
#include "signals.h"
#include "config.h"
 
static bool handle_pending_signals(master_loop_state_t *st, game_sync_t *sync, game_state_t *state) {
    if (take_sigterm()) {
        return true;
    }
 
    if (take_sigusr1()) {
        if(handle_pause(state, sync, &st->last_valid_move_time) == -1){
            return true;
        }
 
        if (st->has_view) {
            if(sem_post(&sync->view_changed) == -1){
                perror("Error en sem_post");
                return true; 
            }
 
            if (wait_view_done(sync) == -1) {
                perror("Error esperando a la vista");
                return true;
            }
        }
    }
 
    return false;
}
 

static int build_player_fd_set(master_loop_state_t *st, game_state_t *state, fd_set *read_fds, int *active_players) {
    FD_ZERO(read_fds);

    int max_fd = -1;
    *active_players = 0;

    for (int i = 0; i < st->num_players; i++) {
        if (!st->players_blocked[i]) {
            (*active_players)++;

            if (!state->is_paused) {
                FD_SET(st->player_read_fds[i], read_fds);

                if (st->player_read_fds[i] > max_fd) {
                    max_fd = st->player_read_fds[i];
                }
            }
        }
    }

    return max_fd;
}
 
static bool check_move_timeout(game_state_t *state, master_loop_state_t *st, time_t now) {
    return !state->is_paused && (now - st->last_valid_move_time >= st->timeout);
}

static bool apply_player_movement(game_state_t *state, game_sync_t *sync, master_loop_state_t *st, int player_idx, unsigned char movement) {

    master_wait_sems(sync);

    bool was_valid = validate_movement(state, player_idx, movement);

    if(master_post_sems(sync) == -1){
        return false;
    }

    if (st->has_view) {
        if(sem_post(&sync->view_changed) == -1){
            perror("Error en sem_post");
            return false;
        }

        if (wait_view_done(sync) == -1) {
            perror("Error esperando a la vista");
            sem_post(&sync->player_turn[player_idx]);
            return false;
        }

        usleep(st->delay * 1000);
    }

    if (was_valid) {
        st->last_valid_move_time = time(NULL);
    }

    if(sem_post(&sync->player_turn[player_idx]) == -1){
        perror("Error en sem_post");
        return false;
    }

    return true;
}
 
static int mark_player_blocked(game_state_t *state, game_sync_t *sync, master_loop_state_t *st, int player_idx) {

    master_wait_sems(sync);

    state->players[player_idx].is_blocked = true;
 
    if(master_post_sems(sync) == -1){
        return -1;
    }
 
    st->players_blocked[player_idx] = true;

    return 0;
}
 

static int process_player_input(int player_idx, master_loop_state_t *st, game_sync_t *sync, game_state_t *state) {
    unsigned char movement;

    ssize_t bytes_read = read(st->player_read_fds[player_idx], &movement, sizeof(unsigned char));

    if (bytes_read > 0) {
        if (!apply_player_movement(state, sync, st, player_idx, movement)) {
            return -1;
        }

        st->last_served_player = player_idx;
        return 1;
    }

    if (bytes_read == 0) {
        if(mark_player_blocked(state, sync, st, player_idx) == -1){
            return -1;
        }
    }

    return 0;
}
 
void master_loop_state_init(master_loop_state_t *st, int num_players, int *player_read_fds, int timeout, int delay, bool has_view) {
    st->num_players = num_players;
    st->player_read_fds = player_read_fds;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        st->players_blocked[i] = false;
    }
    st->last_served_player = -1;
    st->last_valid_move_time = time(NULL);
    st->timeout = timeout;
    st->delay = delay;
    st->has_view = has_view;
}
 
int run_master_loop(master_loop_state_t *st, game_sync_t *game_sync, game_state_t *game_state) {
    sigset_t block_mask, empty_mask;
    build_signal_masks(&block_mask, &empty_mask);
 
    if (setup_game_signals() == -1) {
        //handle_shutdown(game_state, game_sync, st->num_players);
        return -1;
    }
 
    game_state->is_finished = false;
    game_state->is_paused = false;
    st->last_valid_move_time = time(NULL);
 
    while (1) {
        
        if(sigprocmask(SIG_BLOCK, &block_mask, NULL) == -1){
            perror("Error bloqueando señales");
            //handle_shutdown(game_state, game_sync, st->num_players);
            //break;
            return -1;
        }
 
        if (handle_pending_signals(st, game_sync, game_state)) {
            //break;
            return -1;
        }
 
        if (game_state->is_finished) return 0;
 
        fd_set read_fds;
        int active_players;
        int max_fd = build_player_fd_set(st, game_state, &read_fds, &active_players);
 
        if (active_players == 0) {
            printf("Todos los jugadores están bloqueados\n");
            //handle_shutdown(game_state, game_sync, st->num_players);
            //break;
            return 0;
        }
 
        struct timespec ts;
        ts.tv_sec = 0;
        ts.tv_nsec = 100 * 1000000; // 100ms (trade-off entre baja latencia y chequeo frecuente)
 
        int ready = pselect(max_fd + 1, &read_fds, NULL, NULL, &ts, &empty_mask);
        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("pselect");
            //break;
            return -1;
        }
 
        if(sigprocmask(SIG_UNBLOCK, &block_mask, NULL) == -1){
            perror("Error desbloqueando señales");
            //handle_shutdown(game_state, game_sync, st->num_players);
            //break;
            return -1;
        }

        if (game_state->is_paused) {
            continue;
        }
 
        if (check_move_timeout(game_state, st, time(NULL))) {
            //handle_shutdown(game_state, game_sync, st->num_players);
            printf("\n[Master] Timeout sin movimientos válidos. Terminando...\n");
            //break;
            return 0;
        }
 
        if (ready > 0) {
            int start_idx = (st->last_served_player + 1) % st->num_players;
 
            for (int step = 0; step < st->num_players; step++) {
                int i = (start_idx + step) % st->num_players;
 
                if (!st->players_blocked[i] && FD_ISSET(st->player_read_fds[i], &read_fds)) {
                    int ret_value = process_player_input(i, st, game_sync, game_state);
                    if (ret_value == 1) {
                        break;
                    }
                    else if(ret_value == -1){
                        //handle_shutdown(game_state, game_sync, st->num_players);
                        return -1;
                    }
                }
            }
        }
    }
}
 