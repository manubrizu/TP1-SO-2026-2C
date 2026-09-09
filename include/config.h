#ifndef CONFIG_H
#define CONFIG_H

#include "game.h"
#include "scheduler.h"
typedef struct {
    int width;
    int height;
    int seed;
    int timeout;
    int delay;

    char *view;

    char *players[MAX_PLAYERS];
    int num_players;

    sched_type_t scheduler;

    unsigned int tickets[MAX_PLAYERS];
    int ticket_count;
    bool tickets_provided;
} master_config_t;

void init_master_config(master_config_t *config);
void parse_master_args(int argc, char *argv[], master_config_t *config);
void print_master_config(const master_config_t *config);

#endif