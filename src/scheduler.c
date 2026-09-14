// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <stdlib.h>
#include <limits.h>
#include <time.h>
#include <unistd.h>

#include "scheduler.h"

#define STRIDE_LARGE_NUMBER 100000

void scheduler_init(sched_t *scheduler, sched_type_t type, int num_players, const unsigned int *tickets) {
    scheduler->type = type;
    scheduler->last_served_player = -1;

    struct timespec ts;
    timespec_get(&ts, TIME_UTC);

    scheduler->lottery_seed = (unsigned int)(ts.tv_nsec ^ ts.tv_sec ^ getpid());

    for (int i = 0; i < num_players; i++) {
        scheduler->tickets[i] = tickets[i];
        scheduler->current_weight[i] = 0;
        scheduler->stride[i] = STRIDE_LARGE_NUMBER / scheduler->tickets[i];
        scheduler->pass[i] = 0;
    }
}

static bool is_ready(int player_id, int *player_read_fds, bool *players_blocked, fd_set *read_fds) {
    return !players_blocked[player_id] && FD_ISSET(player_read_fds[player_id], read_fds);
}

static int select_round_robin(sched_t *scheduler, int num_players, int *player_read_fds, bool *players_blocked, fd_set *read_fds) {
    int start_idx = (scheduler->last_served_player + 1) % num_players;

    for (int step = 0; step < num_players; step++) {
        int player_id = (start_idx + step) % num_players;

        if (is_ready(player_id, player_read_fds, players_blocked, read_fds)) {
            scheduler->last_served_player = player_id;
            return player_id;
        }
    }

    return -1;
}

static int select_weighted_round_robin(sched_t *scheduler, int num_players, int *player_read_fds, bool *players_blocked, fd_set *read_fds) {
    int selected_player = -1;
    long long total_weight = 0;

    for (int i = 0; i < num_players; i++) {
        if (!is_ready(i, player_read_fds, players_blocked, read_fds)) {
            continue;
        }

        scheduler->current_weight[i] += scheduler->tickets[i];
        total_weight += scheduler->tickets[i];

        if (selected_player == -1 || scheduler->current_weight[i] > scheduler->current_weight[selected_player]) {
            selected_player = i;
        }
    }

    if (selected_player != -1) {
        scheduler->current_weight[selected_player] -= total_weight;
        scheduler->last_served_player = selected_player;
    }

    return selected_player;
}

static int select_lottery(sched_t *scheduler, int num_players, int *player_read_fds, bool *players_blocked, fd_set *read_fds) {
    unsigned int total_tickets = 0;

    for (int i = 0; i < num_players; i++) {
        if (is_ready(i, player_read_fds, players_blocked, read_fds)) {
            total_tickets += scheduler->tickets[i];
        }
    }

    if (total_tickets == 0) {
        return -1;
    }

    unsigned int winner = rand_r(&scheduler->lottery_seed) % total_tickets;
    unsigned int counter = 0;

    for (int i = 0; i < num_players; i++) {
        if (!is_ready(i, player_read_fds, players_blocked, read_fds)) {
            continue;
        }

        counter += scheduler->tickets[i];

        if (counter > winner) {
            scheduler->last_served_player = i;
            return i;
        }
    }

    return -1;
}

static int select_stride(sched_t *scheduler, int num_players, int *player_read_fds, bool *players_blocked, fd_set *read_fds) {
    int selected_player = -1;
    unsigned long min_pass = ULONG_MAX;

    for (int i = 0; i < num_players; i++) {
        if (!is_ready(i, player_read_fds, players_blocked, read_fds)) {
            continue;
        }

        if (scheduler->pass[i] < min_pass) {
            min_pass = scheduler->pass[i];
            selected_player = i;
        }
    }

    if (selected_player != -1) {
        scheduler->pass[selected_player] += scheduler->stride[selected_player];
        scheduler->last_served_player = selected_player;
    }

    return selected_player;
}

int scheduler_select_player(sched_t *scheduler, int num_players, int *player_read_fds, bool *players_blocked, fd_set *read_fds) {
    switch (scheduler->type) {
        case SCHED_RR:
            return select_round_robin(scheduler, num_players, player_read_fds, players_blocked, read_fds);

        case SCHED_WRR:
            return select_weighted_round_robin(scheduler, num_players, player_read_fds, players_blocked, read_fds);

        case SCHED_LOTTERY:
            return select_lottery(scheduler, num_players, player_read_fds, players_blocked, read_fds);

        case SCHED_STRIDE:
            return select_stride(scheduler, num_players, player_read_fds, players_blocked, read_fds);

        default:
            return -1;
    }
}

const char * scheduler_name(sched_type_t type) {
    switch (type) {
        case SCHED_RR:
            return "Round Robin";
        
        case SCHED_WRR:
            return "Weighted Round Robin";

        case SCHED_LOTTERY:
            return "Lottery";

        case SCHED_STRIDE:
            return "Stride";

        default:
            return "Unknown";
    }
}