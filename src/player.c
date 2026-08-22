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

void start_read(game_sync_t *sync) {
    sem_wait(&sync->writer_gate);

    // Evitar que otros procesos modifiquen el contador readers
    sem_wait(&sync->readers_mutex);

    sync->readers++;

    // El primer lector bloquea al escritor
    if (sync->readers == 1) {
        sem_wait(&sync->state_mutex);
    }

    sem_post(&sync->readers_mutex);

    // Libero la puerta para otros procesos
    sem_post(&sync->writer_gate);
}

void end_read(game_sync_t *sync) {

    sem_wait(&sync->readers_mutex);

    sync->readers--;

    // El último lector permite escribir al master
    if (sync->readers == 0) {
        sem_post(&sync->state_mutex);
    }

    sem_post(&sync->readers_mutex);
}
typedef struct {
    int x;
    int y;
} position_t;

int is_valid_cell(const game_state_t *state, int x, int y) {
    if (x < 0 || x >= state->width || y < 0 || y >= state->height) {
        return 0;
    }

    int index = y * state->width + x;

    return state->board[index] > 0;
}

int bfs_reachable_cells(const game_state_t *state, int start_x, int start_y) {

    int total_cells = state->width * state->height;
    bool *visited =  calloc(total_cells, sizeof(bool));
    position_t *queue = malloc(total_cells * sizeof(position_t));

    if (visited == NULL || queue == NULL) {
        free(visited);
        free(queue);

        return -1;
    }

    int head = 0;
    int tail = 0;

    int reachable = 0;


    /*
     * Agregamos la posición candidata como inicio.
     */
    queue[tail++] = (position_t){
        .x = start_x,
        .y = start_y
    };

    visited[start_y * state->width + start_x] = true;

    while (head < tail) {
        position_t current = queue[head++];

        reachable++;

        for (int dir = 0; dir < 8; dir++) {
            int new_x = current.x + dx[dir];

            int new_y = current.y + dy[dir];


            if (!is_valid_cell(state, new_x, new_y)) {
                continue;
            }

            int index = new_y * state->width + new_x;

            if (visited[index]) {
                continue;
            }

            visited[index] = true;

            queue[tail++] = (position_t){
                .x = new_x,
                .y = new_y
            };
        }
    }

    free(visited);
    free(queue);

    return reachable;
}

int choose_best_move(const game_state_t *state, unsigned short x, unsigned short y, unsigned char *best_direction) {
    int found_move = 0;

    int best_region = 0;
    int best_reward = 0;


    for (int dir = 0; dir < 8; dir++) {
        int new_x = x + dx[dir];
        int new_y = y + dy[dir];

        if (!is_valid_cell(state, new_x, new_y)) {
            continue;
        }

        int index = new_y * state->width + new_x;

        int reward = state->board[index];

        int region = bfs_reachable_cells(state, new_x, new_y);

        if (region == -1) {
            continue;
        }

        /*
         * Prioridad:
         *
         * 1. Mayor región accesible
         * 2. En empate, mayor recompensa
         */
        if (!found_move || region > best_region || (region == best_region && reward > best_reward)) {
            found_move = 1;

            best_region = region;
            best_reward = reward;

            *best_direction = (unsigned char) dir;
        }
    }

    return found_move;
}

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
    while(1){

        // Esperar que el master haya procesado nuestro movimiento anterior
        if(sem_wait(&game_sync->player_turn[player_id]) == -1){
            perror("Error en sem_wait player_turn");
            break;
        }


        // ENTRAR COMO LECTOR
        start_read(game_sync);


        // Ahora sí podemos leer game_state
        if(game_state->is_finished){
            end_read(game_sync);
            break;
        }


        unsigned short x = game_state->players[player_id].x;
        unsigned short y = game_state->players[player_id].y;

        unsigned char best_direction = 0;

        /*  ESTA MIERDA SIGUE SIENDO MEJOR QUE UN BFS 
        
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
        
        */
        
        int found_move = choose_best_move(game_state, x, y, &best_direction);

        // YA TERMINAMOS DE LEER
        end_read(game_sync);
        
        if (!found_move) {
            break;
        }

        if (write(STDOUT_FILENO, &best_direction, sizeof(best_direction)) == -1) {
            perror("Error al enviar movimiento");
            break;
        }
    }

    //LIBERAR MEMORIA COMPARTIDA
    munmap(game_state, sizeof(game_state_t) + (width * height));
    munmap(game_sync, sizeof(game_sync_t));

    return 0;
}