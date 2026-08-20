#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

#include "game.h"

int main(int argc, char *argv[]){
    
    int width = 10;
    int height = 10;
    int seed = time(NULL);
    int timeout = 10;
    int delay = 200;
    char *view = NULL;

    char * players[9];
    int num_players = 0;

    for(int i = 1; i < argc; i++){
        if(strcmp(argv[i], "-p") == 0){
            while(i+1 < argc && argv[i+1][0] != '-' && num_players < 9){
                players[num_players] = argv[i+1];
                num_players++;
                i++;
            }
        }
        else if(strcmp(argv[i], "-w") == 0 && i+1 < argc){
            if (argv[i+1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -w\n");
                exit(1);
            }
            width = atoi(argv[++i]);
            if (width < 10) width = 10;
        }
        else if(strcmp(argv[i], "-h") == 0 && i+1 < argc){
            if (argv[i+1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -h\n");
                exit(1);
            }
            height = atoi(argv[++i]);
            if (height < 10) height = 10;
        }
        else if(strcmp(argv[i], "-t") == 0 && i+1 < argc){
            if (argv[i+1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -t\n");
                exit(1);
            }
            timeout = atoi(argv[++i]);
            if (timeout <= 0) timeout = 10;
        }
        else if(strcmp(argv[i], "-s") == 0 && i+1 < argc){
            if (argv[i+1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -s\n");
                exit(1);
            }
            seed = atoi(argv[++i]);
            if (seed <= 0) seed = time(NULL);
        }
        else if(strcmp(argv[i], "-d") == 0 && i+1 < argc){
            if (argv[i+1][0] == '-') {
                fprintf(stderr, "Error: Falta el valor para -d\n");
                exit(1);
            }
            delay = atoi(argv[++i]);
            if (delay <= 0) delay = 200;
        }
        else if (strcmp(argv[i], "-v") == 0 && i + 1 < argc) {
            if (argv[i+1][0] == '-') {
                fprintf(stderr, "Error: Falta la ruta para -v\n");
                exit(1);
            }
            view = argv[++i];
        }
    }

    if(num_players == 0){
        fprintf(stderr, "Error: Faltan jugadores\n");
        exit(1);
    }


    printf("Todos los argumentos recibidos correctamente\n");

    printf("Tablero: %dx%d | Delay: %dms | Timeout: %ds | Seed: %u\n", width, height, delay, timeout, seed);
    printf("Vista: %s\n", view ? view : "Sin vista");
    printf("Jugadores (%d): ", num_players);
    for (int j = 0; j < num_players; j++) {
        printf("%s ", players[j]);
    }
    printf("\n");


    
    return 0;
}