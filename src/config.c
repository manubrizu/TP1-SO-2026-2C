// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>
#include <getopt.h>

#include "config.h"

static int parse_int(const char *text, const char *option) {
    (void)option;
    char *end;
    errno = 0;

    long value = strtol(text, &end, 10);

    if (errno == ERANGE || value < INT_MIN || value > INT_MAX) {
        errno = ERANGE;
        perror("strtol");
        exit(EXIT_FAILURE);
    }

    if (*text == '\0' || *end != '\0') {
        fprintf(stderr, "Invalid integer %s\n", text);
        exit(EXIT_FAILURE);
    }

    return (int)value;
}

static void add_player(master_config_t *config, char *player) {
    if (config->num_players >= MAX_PLAYERS) {
        fprintf(stderr, "Error: At most %d players can be specified using -p.\n", MAX_PLAYERS);
        exit(EXIT_FAILURE);
    }

    config->players[config->num_players++] = player;
}

static void validate_config(master_config_t *config) {
    if (config->num_players == 0) {
        fprintf(stderr, "Error: At least one player must be specified using -p.\n");
        exit(EXIT_FAILURE);
    }

    if (config->width < 10 || config->height < 10) {
        fprintf(stderr, "Error: Minimal board dimensions: 10x10. Given %dx%d\n", config->width, config->height);
        exit(EXIT_FAILURE);
    }

    if (config->tickets_provided && config->ticket_count != config->num_players) {
        fprintf(stderr, "Error: There must be one ticket value per player.\n");
        fprintf(stderr, "Players: %d | Tickets: %d\n", config->num_players, config->ticket_count);
        exit(EXIT_FAILURE);
    }
}

static void parse_tickets(const char *text, master_config_t *config) {
    char *copy = strdup(text);

    if (copy == NULL) {
        perror("strdup");
        exit(EXIT_FAILURE);
    }

    config->ticket_count = 0;

    char *token = strtok(copy, ",");

    while (token != NULL) {
        if (config->ticket_count >= MAX_PLAYERS) {
            fprintf(stderr, "Error: Too many ticket values.\n");
            free(copy);
            exit(EXIT_FAILURE);
        }

        int value = parse_int(token, "-k");

        if (value <= 0) {
            fprintf(stderr, "Error: Tickets must be greater than 0.\n");
            free(copy);
            exit(EXIT_FAILURE);
        }

        config->tickets[config->ticket_count++] = (unsigned int)value;
        token = strtok(NULL, ",");
    }

    config->tickets_provided = true;

    free(copy);
}

static void print_usage(const char *prog_name) {
    fprintf(stderr, "Usage: %s [-w width] [-h height] [-d delay] [-s seed] [-v view] [-t timeout] -p player1 player2 ...\n", prog_name);
}

static void require_value(const char *optarg, char opt) {
    if (optarg[0] == '-' && (optarg[1] < '0' || optarg[1] > '9')) {
        fprintf(stderr, "Error: Missing value for -%c.\n", opt);
        exit(EXIT_FAILURE);
    }
}

void init_master_config(master_config_t *config) {
    config->width = 10;
    config->height = 10;
    config->seed = time(NULL);
    config->timeout = 10;
    config->delay = 200;
    config->view = NULL;
    config->num_players = 0;
        
    config->scheduler = SCHED_RR;
    config->ticket_count = 0;
    config->tickets_provided = false;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        config->tickets[i] = 100;
    }
}

void parse_master_args(int argc, char *argv[], master_config_t *config) {
    int option;

    opterr = 0;

    while ((option = getopt(argc, argv, ":w:h:t:s:d:v:p:a:k:")) != -1) {
        switch (option) {
            case 'w':
                require_value(optarg, 'w');
                config->width = parse_int(optarg, "-w");
                break;

            case 'h':
                require_value(optarg, 'h');
                config->height = parse_int(optarg, "-h");
                break;

            case 't':
                require_value(optarg, 't');
                config->timeout = parse_int(optarg, "-t");
                if (config->timeout <= 0) {
                    config->timeout = 10;
                }

                break;

            case 's':
                require_value(optarg, 's');
                config->seed = parse_int(optarg, "-s");
                if (config->seed <= 0) {
                    config->seed = time(NULL);
                }

                break;

            case 'd':
                require_value(optarg, 'd');
                config->delay = parse_int(optarg, "-d");

                if (config->delay <= 0) {
                    config->delay = 200;
                }

                break;

            case 'v':
                require_value(optarg, 'v');
                config->view = optarg;
                break;

            case 'p':
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: At least one player must be specified using -p.\n");
                    exit(EXIT_FAILURE);
                }

                add_player(config, optarg);

                while (optind < argc && argv[optind][0] != '-') {
                    add_player(config, argv[optind]);
                    optind++;
                }

                break;
            
            case 'a':
                if (strcmp(optarg, "rr") == 0) {
                    config->scheduler = SCHED_RR;
                } 
                else if (strcmp(optarg, "wrr") == 0) {
                    config->scheduler = SCHED_WRR;
                } else if (strcmp(optarg, "lottery") == 0) {
                    config->scheduler = SCHED_LOTTERY;
                } else if (strcmp(optarg, "stride") == 0) {
                    config->scheduler = SCHED_STRIDE;
                } else {
                    fprintf(stderr, "Error: Invalid scheduler: %s\n", optarg);
                    fprintf(stderr, "Valid options: rr, wrr, lottery, stride\n");
                    exit(EXIT_FAILURE);
                }

                break;

            case 'k':
                parse_tickets(optarg, config);
                break;

            case ':':
                fprintf(stderr, "%s: option requires an argument -- '%c'\n", argv[0], optopt);
                print_usage(argv[0]);
                exit(EXIT_FAILURE);

            case '?':
                fprintf(stderr, "%s: invalid option -- '%c'\n", argv[0], optopt);
                print_usage(argv[0]);
                exit(EXIT_FAILURE);
        }
    }

    if (optind < argc) {
        fprintf(stderr, "Error: Unknown argument: %s\n", argv[optind]);
        exit(EXIT_FAILURE);
    }

    config->width = (unsigned short)config->width;
    config->height = (unsigned short)config->height;

    validate_config(config);
}

void print_master_config(const master_config_t *config) {
    printf("width: %d\n", config->width);
    printf("height: %d\n", config->height);
    printf("delay: %d\n", config->delay);
    printf("timeout: %d\n", config->timeout);
    printf("seed: %d\n", config->seed);
    printf("view: %s\n", config->view ? config->view : "Sin vista");
    printf("num_players: %d\n", config->num_players);

    for (int i = 0; i < config->num_players; i++) {
        printf("  %s\n", config->players[i]);
    }

    printf("Scheduler: %s\n", scheduler_name(config->scheduler));

    printf("Tickets: ");

    for (int i = 0; i < config->num_players; i++) {
        printf("%u ", config->tickets[i]);
    }

    printf("\n");
}