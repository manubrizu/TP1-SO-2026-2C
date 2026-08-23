#include <signal.h>
#include <stdio.h>
#include <time.h>

#include "signals.h"

static volatile sig_atomic_t flag_sigterm = 0;
static volatile sig_atomic_t flag_sigusr1 = 0;

static time_t pause_started_at = 0;

static void signal_handler(int signum) {
    if (signum == SIGTERM) {
        flag_sigterm = 1;
    } else if (signum == SIGUSR1) {
        flag_sigusr1 = 1;
    }
}

int setup_game_signals(void) {
    struct sigaction sa;

    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGTERM, &sa, NULL) == -1) {
        perror("Error configurando SIGTERM");
        return -1;
    }

    if (sigaction(SIGUSR1, &sa, NULL) == -1) {
        perror("Error configurando SIGUSR1");
        return -1;
    }

    return 0;
}

void build_signal_masks(sigset_t *block_mask, sigset_t *empty_mask) {
    sigemptyset(block_mask);
    sigaddset(block_mask, SIGTERM);
    sigaddset(block_mask, SIGUSR1);

    sigemptyset(empty_mask);
}

bool take_sigterm(void) {
    if (!flag_sigterm) {
        return false;
    }

    flag_sigterm = 0;
    return true;
}

bool take_sigusr1(void) {
    if (!flag_sigusr1) {
        return false;
    }

    flag_sigusr1 = 0;
    return true;
}

void handle_pause(game_state_t *game_state, game_sync_t *game_sync, time_t *last_valid_move_time) {
    sem_wait(&game_sync->writer_gate);
    sem_wait(&game_sync->state_mutex);

    game_state->is_paused = !game_state->is_paused;

    if (game_state->is_paused) {
        pause_started_at = time(NULL);
    } else {
        time_t paused_duration = time(NULL) - pause_started_at;
        *last_valid_move_time += paused_duration;
    }

    sem_post(&game_sync->state_mutex);
    sem_post(&game_sync->writer_gate);
}