// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "game.h"
#include "shared_memory.h"
#include "sync.h"


//DESPLAZAMIENTOS PARA LAS 8 DIRECCIONES
const int dx[8] = { 0,  1, 1, 1, 0, -1, -1, -1};
const int dy[8] = {-1, -1, 0, 1, 1,  1,  0, -1};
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

    game_memory_t memory;

    if (connect_game_memory(&memory, width, height) == -1) {
        return EXIT_FAILURE;
    }

    game_state_t *game_state = memory.state;
    game_sync_t *game_sync = memory.sync;

    //LOGICA PARA DECIDIR MEJOR DIRECCION
    while(1){

        // Esperar que el master haya procesado nuestro movimiento anterior
        if (wait_player_turn(game_sync, player_id) == -1) {
            perror("Error esperando turno del player");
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
    disconnect_game_memory(&memory);

    return 0;
}