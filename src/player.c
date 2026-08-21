#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#include "game.h"


//DESPLAZAMIENTOS PARA LAS 8 DIRECCIONES
const int dx[8] = { 0,  1, 1, 1, 0, -1, -1, -1};
const int dy[8] = {-1, -1, 0, 1, 1,  1,  0, -1};

int main(int argc, char *argv[]) {

    if (argc != 4) {
        fprintf(stderr, "Uso: %s <width> <height> <player_id>\n", argv[0]);
        return 1;
    }

    unsigned short width = (unsigned short) atoi(argv[1]);
    unsigned short height = (unsigned short) atoi(argv[2]);
    unsigned char player_id = (unsigned char) atoi(argv[3]);

    if (player_id >= MAX_PLAYERS) {
        fprintf(stderr, "Player ID invalido\n");
        return 1;
    }

    fprintf(stderr, "Player iniciado\n");
    fprintf(stderr, "Width: %hu\n", width);
    fprintf(stderr, "Height: %hu\n", height);
    fprintf(stderr, "ID: %hhu\n", player_id);

    //ABRIR Y MAPEAR LA MEMORIA COMPARTIDA /game_state
    int fd_game_state = shm_open("/game_state", O_RDONLY, 0666);

    if(fd_game_state == -1){
        perror("Error al abrir /game_state");
        exit(EXIT_FAILURE);
    }

    game_state_t *game_state = mmap(NULL, sizeof(game_state_t) + width * height, PROT_READ, MAP_SHARED, fd_game_state, 0);

    if(game_state == MAP_FAILED){
        perror("Error al mapear /game_state");
        exit(EXIT_FAILURE);
    }

    close(fd_game_state);

    // ABRE Y MAPEAR LA MEMORIA COMPARTIDA /game_sync
    
    int fd_game_sync = shm_open(GAME_SYNC_SHM, O_RDWR, 0);

    if(fd_game_sync == -1){
        perror("Error al abrir /game_sync");
        munmap(game_state, sizeof(game_state_t) + width * height);
        exit(EXIT_FAILURE);
    }

    game_sync_t *game_sync = mmap(NULL, sizeof(game_sync_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd_game_sync, 0);

    if(game_sync == MAP_FAILED){
        perror("Error al mapear /game_sync");

        close(fd_game_sync);

        munmap(
            game_state,
            sizeof(game_state_t) + width * height
        );

        exit(EXIT_FAILURE);
    }

    close(fd_game_sync);


    //LOGICA PARA DECIDIR MEJOR DIRECCION
    while(!game_state->is_finished){

        // Esperar al master para enviar un movimiento

        if(sem_wait(&game_sync->player_turn[player_id]) == -1){
            perror("Error en sem_wait player_turn");
            break;
        }


        unsigned short x = game_state->players[player_id].x;
        unsigned short y = game_state->players[player_id].y;

        unsigned char best_direction = 0;
        int max_reward = -1;

        for(int dir = 0; dir < 8; dir++){
            int new_x = x + dx[dir];
            int new_y = y + dy[dir];

            //Chequeo de validez de movimientos dentro del tablero
            if(new_x >= 0 && new_x < game_state->width && new_y >= 0 && new_y < game_state->height){

                int board_position = new_y * game_state->width + new_x;

                signed char value_cell = game_state->board[board_position];

                if(value_cell > 0 && value_cell > max_reward){
                    max_reward = value_cell;
                    best_direction = dir;
                }
            }
        }

        if(max_reward > 0){
            write(STDOUT_FILENO, &best_direction, sizeof(unsigned char));
        }
    }
    

    //LIBERAR MEMORIA COMPARTIDA
    munmap(game_state, sizeof(game_state_t) + (width * height));


    return 0;
}