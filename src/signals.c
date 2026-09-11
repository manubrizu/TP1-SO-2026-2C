// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
    sa.sa_flags = SA_RESTART;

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

void handle_shutdown(game_state_t *gs, game_sync_t *sync, int num_players) {
    sem_wait(&sync->writer_gate);
    sem_wait(&sync->state_mutex);
    gs->is_finished = true;
    sem_post(&sync->state_mutex);
    sem_post(&sync->writer_gate);

    // liberar a jugadores y vista si estan esperando en semaforos
    // para que puedan chequear is_finished y salir solos
    for (int i = 0; i < num_players; i++) {
        sem_post(&sync->player_turn[i]);
    }
    sem_post(&sync->view_changed);

    typedef struct {
        pid_t pid;
        int status;
        int player_id; // -1 si es la vista
    } exited_process_t; //struct para procesos terminados

    exited_process_t results[10]; 
    int exited_count = 0;

    int status;
    pid_t pid;

    while ((pid = wait(&status)) > 0) {
        int id = -1;
        for (int i = 0; i < num_players; i++) {
            if (gs->players[i].pid == pid) {
                id = i;
                break;
            }
        }
        results[exited_count].pid = pid;
        results[exited_count].status = status;
        results[exited_count].player_id = id;
        exited_count++;
    }

    for (int i = 0; i < exited_count; i++) {
        pid_t p = results[i].pid;
        int st = results[i].status;
        int id = results[i].player_id;

        if (WIFEXITED(st)) {
            if (id != -1) {
                printf("Player player (%d) exited (%d) with a score of %u / %u / %u\n", id, WEXITSTATUS(st), gs->players[id].score, gs->players[id].cont_valid_moves, gs->players[id].cont_inv_moves);
            } else {
                printf("View process (PID %d) exited (%d)\n", p, WEXITSTATUS(st));
            }
        } else if (WIFSIGNALED(st)) {
            if (id != -1) {
                printf("Player player (%d) terminated by signal (%d) with a score of %u / %u / %u\n", id, WTERMSIG(st), gs->players[id].score, gs->players[id].cont_valid_moves, gs->players[id].cont_inv_moves);
            } else {
                printf("View process (PID %d) terminated by signal (%d)\n", p, WTERMSIG(st));
            }
        }
    }
}