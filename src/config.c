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
    char *end;
    errno = 0;

    long value = strtol(text, &end, 10);

    if (errno == ERANGE || value < INT_MIN || value > INT_MAX) {
        fprintf(stderr, "Error: Valor fuera de rango para %s: %s\n", option, text);
        exit(EXIT_FAILURE);
    }

    if (*text == '\0' || *end != '\0') {
        fprintf(stderr, "Error: Valor no numerico para %s: %s\n", option, text);
        exit(EXIT_FAILURE);
    }

    return (int)value;
}

static void add_player(master_config_t *config, char *player) {
    if (config->num_players >= MAX_PLAYERS) {
        fprintf(stderr, "Error: Se permiten como maximo %d jugadores\n", MAX_PLAYERS);
        exit(EXIT_FAILURE);
    }

    config->players[config->num_players++] = player;
}

static void validate_config(master_config_t *config) {
    if (config->width < 10 || config->height < 10) {
        fprintf(stderr, "Error: Minimal board dimensions: 10x10. Given %dx%d\n", config->width, config->height);
        exit(EXIT_FAILURE);
    }

    if (config->num_players == 0) {
        fprintf(stderr, "Error: Faltan jugadores\n");
        exit(EXIT_FAILURE);
    }

    if (config->tickets_provided && config->ticket_count != config->num_players) {
        fprintf(stderr, "Error: Debe haber un valor de tickets por jugador\n");
        fprintf(stderr, "Jugadores: %d | Tickets: %d\n", config->num_players, config->ticket_count);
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
            fprintf(stderr, "Error: Demasiados valores de tickets\n");
            free(copy);
            exit(EXIT_FAILURE);
        }

        int value = parse_int(token, "-k");

        if (value <= 0) {
            fprintf(stderr, "Error: Los tickets deben ser mayores a 0\n");
            free(copy);
            exit(EXIT_FAILURE);
        }

        config->tickets[config->ticket_count++] = (unsigned int)value;
        token = strtok(NULL, ",");
    }

    config->tickets_provided = true;

    free(copy);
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
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: Falta el valor para -w\n");
                    exit(EXIT_FAILURE);
                }

                config->width = parse_int(optarg, "-w");
                break;

            case 'h':
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: Falta el valor para -h\n");
                    exit(EXIT_FAILURE);
                }

                config->height = parse_int(optarg, "-h");
                break;

            case 't':
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: Falta el valor para -t\n");
                    exit(EXIT_FAILURE);
                }

                config->timeout = parse_int(optarg, "-t");

                if (config->timeout <= 0) {
                    config->timeout = 10;
                }

                break;

            case 's':
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: Falta el valor para -s\n");
                    exit(EXIT_FAILURE);
                }

                config->seed = parse_int(optarg, "-s");

                if (config->seed <= 0) {
                    config->seed = time(NULL);
                }

                break;

            case 'd':
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: Falta el valor para -d\n");
                    exit(EXIT_FAILURE);
                }

                config->delay = parse_int(optarg, "-d");

                if (config->delay <= 0) {
                    config->delay = 200;
                }

                break;

            case 'v':
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: Falta la ruta para -v\n");
                    exit(EXIT_FAILURE);
                }

                config->view = optarg;
                break;

            case 'p':
                if (optarg[0] == '-') {
                    fprintf(stderr, "Error: -p requiere al menos un jugador\n");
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
                } else if (strcmp(optarg, "lottery") == 0) {
                    config->scheduler = SCHED_LOTTERY;
                } else if (strcmp(optarg, "stride") == 0) {
                    config->scheduler = SCHED_STRIDE;
                } else {
                    fprintf(stderr, "Error: Scheduler invalido: %s\n", optarg);
                    fprintf(stderr, "Opciones validas: rr, lottery, stride\n");
                    exit(EXIT_FAILURE);
                }

                break;

            case 'k':
                parse_tickets(optarg, config);
                break;

            case ':':
                fprintf(stderr, "Error: Falta el valor para -%c\n", optopt);
                exit(EXIT_FAILURE);

            case '?':
                fprintf(stderr, "Error: Argumento desconocido: -%c\n", optopt);
                exit(EXIT_FAILURE);
        }
    }

    if (optind < argc) {
        fprintf(stderr, "Error: Argumento desconocido: %s\n", argv[optind]);
        exit(EXIT_FAILURE);
    }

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