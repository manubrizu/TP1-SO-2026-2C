#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <sys/select.h>

#include "game.h"

typedef enum {
    SCHED_RR,
    SCHED_WRR,
    SCHED_LOTTERY,
    SCHED_STRIDE
} sched_type_t;

typedef struct {
    sched_type_t type;

    int last_served_player;

    unsigned int tickets[MAX_PLAYERS];

    long long current_weight[MAX_PLAYERS];

    unsigned int stride[MAX_PLAYERS];
    unsigned long pass[MAX_PLAYERS];

    unsigned int lottery_seed;
} sched_t;

void scheduler_init(sched_t *scheduler, sched_type_t type, int num_players, const unsigned int *tickets);
int scheduler_select_player(sched_t *scheduler, int num_players, int *player_read_fds, bool *players_blocked, fd_set *read_fds);
const char *scheduler_name(sched_type_t type);

#endif