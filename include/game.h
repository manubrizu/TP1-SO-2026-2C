#ifndef GAME_H
#define GAME_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <semaphore.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

#define GAME_STATE_SHM "/game_state"
#define GAME_SYNC_SHM "/game_sync"

#define MAX_PLAYERS 9
#define PLAYER_NAME_LEN 16

typedef struct {
    char name[PLAYER_NAME_LEN];         // Nombre del jugador

    unsigned int score;                 // Puntaje
    unsigned int cont_inv_moves;       // Cantidad de solicitudes de movimientos inválidas realizadas
    unsigned int cont_valid_moves;     // Cantidad de solicitudes de movimientos válidos realizadas
    unsigned short x, y;                // Coordenadas x e y en el tablero

    pid_t pid;                          // Identificador de proceso

    bool is_blocked;                    // Indica si el jugador está bloqueado

} player_t;

typedef struct {
    unsigned short width;               // Ancho del tablero
    unsigned short height;              // Alto del tablero
    unsigned char num_players;          // Cantidad de jugadores
    player_t players[MAX_PLAYERS];      // Lista de jugadores

    bool is_finished;                   // Indica si el juego se ha terminado
    bool is_paused;                     // Indica si el juego está pausado

    signed char board[];                // Puntero al comienzo del tablero. fila-0, fila-1, ...
} game_state_t;

typedef struct {
    // VIEW
    sem_t view_changed;                 // El máster le indica a la vista que hay cambios por imprimir
    sem_t view_done;                    // La vista le indica al máster que terminó de imprimir 

    // MASTER
    sem_t writer_gate;                  // Mutex para evitar inanición del máster al acceder al estado
    sem_t state_mutex;                  // Mutex para el estado del juego
    sem_t readers_mutex;                // Mutex para proteger la siguiente variable

    unsigned int readers;               // Cantidad de jugadores leyendo el estado

    // PLAYER
    sem_t player_turn[MAX_PLAYERS];     // Le indican a cada jugador que puede enviar 1 movimiento
} game_sync_t;

static const int dx[8] = { 0,  1, 1, 1, 0, -1, -1, -1};
static const int dy[8] = {-1, -1, 0, 1, 1,  1,  0, -1};

#endif