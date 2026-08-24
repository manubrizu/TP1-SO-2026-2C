#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <limits.h>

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
            int added_players = 0;
            
            while (i + 1 < argc && argv[i + 1][0] != '-') {
                if (config->num_players >= MAX_PLAYERS) {
                    fprintf(stderr, "Error: Se permiten como maximo %d jugadores\n", MAX_PLAYERS);
                    exit(EXIT_FAILURE);
                }

                config->players[config->num_players++] = argv[++i];
                added_players++;
            }

            if (added_players == 0) {
                fprintf(stderr, "Error: -p requiere al menos un jugador\n");
                exit(EXIT_FAILURE);
            }
        } else if (strcmp(argv[i], "-w") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -w\n");
                exit(EXIT_FAILURE);
            }

            config->width = parse_int(argv[++i], "-w");

            if (config->width < 10) {
                config->width = 10;                 // TODO: NO TIENE QUE TIRAR ERROR?
            }
        } else if (strcmp(argv[i], "-h") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -h\n");
                exit(EXIT_FAILURE);
            }

            config->height = parse_int(argv[++i], "-h");

            if (config->height < 10) {
                config->height = 10;                // TODO: NO TIENE QUE TIRAR ERROR?
            }
        } else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -t\n");
                exit(EXIT_FAILURE);
            }

            config->timeout = parse_int(argv[++i], "-t");

            if (config->timeout <= 0) {
                config->timeout = 10;
            }
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -s\n");
                exit(EXIT_FAILURE);
            }

            config->seed = parse_int(argv[++i], "-s");

            if (config->seed <= 0) {
                config->seed = time(NULL);
            }
        } else if (strcmp(argv[i], "-d") == 0 && i + 1 < argc) {
            if (argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -d\n");
                exit(EXIT_FAILURE);
            }

            config->delay = parse_int(argv[++i], "-d");

            if (config->delay <= 0) {
                config->delay = 200;
            }
        } else if (strcmp(argv[i], "-v") == 0) {
            if (i + 1 >= argc || argv[i + 1][0] == '-') {
                fprintf(stderr, "Error: Falta la ruta para -v\n");
                exit(EXIT_FAILURE);
            }

            config->view = argv[++i];
        } else {
            fprintf(stderr, "Error: Argumento desconocido: %s\n", argv[i]);
            exit(EXIT_FAILURE);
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