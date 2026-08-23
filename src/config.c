#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "config.h"

void init_master_config(master_config_t *config) {
    config->width = 10;
    config->height = 10;
    config->seed = time(NULL);
    config->timeout = 10;
    config->delay = 200;
    config->view = NULL;
    config->num_players = 0;
}

void parse_master_args(int argc, char *argv[], master_config_t *config) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-p") == 0) {
            while (i + 1 < argc && argv[i + 1][0] != '-' && config->num_players < MAX_PLAYERS) {
                config->players[config->num_players] = argv[i + 1];
                config->num_players++;
                i++;
            }
        } else if (strcmp(argv[i], "-w") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -w\n");
                exit(EXIT_FAILURE);
            }

            config->width = atoi(argv[++i]);

            if (config->width < 10) {
                config->width = 10;
            }
        } else if (strcmp(argv[i], "-h") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -h\n");
                exit(EXIT_FAILURE);
            }

            config->height = atoi(argv[++i]);

            if (config->height < 10) {
                config->height = 10;
            }
        } else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -t\n");
                exit(EXIT_FAILURE);
            }

            config->timeout = atoi(argv[++i]);

            if (config->timeout <= 0) {
                config->timeout = 10;
            }
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -s\n");
                exit(EXIT_FAILURE);
            }

            config->seed = atoi(argv[++i]);

            if (config->seed <= 0) {
                config->seed = time(NULL);
            }
        } else if (strcmp(argv[i], "-d") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -d\n");
                exit(EXIT_FAILURE);
            }

            config->delay = atoi(argv[++i]);

            if (config->delay <= 0) {
                config->delay = 200;
            }
        } else if (strcmp(argv[i], "-v") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta la ruta para -v\n");
                exit(EXIT_FAILURE);
            }

            config->view = argv[++i];
        }
    }

    if (config->num_players == 0) {
        fprintf(stderr, "Error: Faltan jugadores\n");
        exit(EXIT_FAILURE);
    }
}

void print_master_config(const master_config_t *config) {
    printf("Todos los argumentos recibidos correctamente\n");

    printf("Tablero: %dx%d | Delay: %dms | Timeout: %ds | Seed: %d\n", config->width, config->height, config->delay, config->timeout, config->seed);

    printf("Vista: %s\n", config->view ? config->view : "Sin vista");

    printf("Jugadores (%d): ", config->num_players);

    for (int i = 0; i < config->num_players; i++) {
        printf("%s ", config->players[i]);
    }

    printf("\n");
}