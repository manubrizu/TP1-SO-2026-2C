#include "game.h"

void print_game_state(game_state_t *state) {
    printf("\033[2J\033[H");
    const char *bg_colors[] = {
        "\033[44m",   // 0: Azul
        "\033[41m",   // 1: Rojo
        "\033[45m",   // 2: Magenta
        "\033[46m",   // 3: Cyan
        "\033[43m",   // 4: Amarillo
        "\033[101m",  // 5: Rojo Claro
        "\033[104m",  // 6: Azul Claro
        "\033[105m",  // 7: Magenta Claro
        "\033[106m"   // 8: Cyan Claro
    };
    const char *reset = "\033[0m"; 

    printf("\n=== CHOMP CHAMPS ===\n");
    printf("Tablero: %hu x %hu | Jugadores: %d\n", state->width, state->height, state->num_players);
    printf("Estado: %s\n\n", state->is_finished ? "[FINALIZADO]" : (state->is_paused ? "[PAUSADO]" : "[EN CURSO]"));

    for (unsigned short y = 0; y < state->height; y++) {
        for (unsigned short x = 0; x < state->width; x++) {
            int index = y * state->width + x;
            signed char cell = state->board[index];

            if (cell > 0) {
                printf("\033[92m %d \033[0m", cell);
            } else {
                int pid = -cell; 
                if (pid >= 0 && pid < MAX_PLAYERS) {
                    if (state->players[pid].x == x && state->players[pid].y == y) {
                        // cabeza de la serpiente
                        printf("%s ^-^ %s", bg_colors[pid], reset);
                    } else {
                        // cuerpo de la serpiente
                        printf("%s   %s", bg_colors[pid], reset);
                    }
                } else {
                    printf(" ? "); 
                }
            }
        }
        printf("\n");
    }
    printf("\n--- Estadisticas ---\n");
    
    int limit = state->num_players > MAX_PLAYERS ? MAX_PLAYERS : state->num_players;
    for (int i = 0; i < limit; i++) {
        player_t *p = &state->players[i];
        printf("%s Jugador %d %s [%.15s] -> Puntos: %u | Bloqueado: %s\n",
               bg_colors[i], i, reset, p->name, p->score, p->is_blocked ? "SI" : "NO");
    }
}

int main(int argc, char *argv[]) {

    if (argc != 3) {
        fprintf(stderr, "Uso: %s <width> <height>\n", argv[0]);
        return 1;
    }

    unsigned short width = (unsigned short) atoi(argv[1]);
    unsigned short height = (unsigned short) atoi(argv[2]);

    size_t state_size = sizeof(game_state_t) + (width * height * sizeof(signed char));

    // abrir memorias compartidas
    int fd_state = shm_open(GAME_STATE_SHM, O_RDONLY, 0666);
    if (fd_state == -1) {
        perror("Error al abrir SMH de game state");
        return 1;
    }
    int fd_sync = shm_open(GAME_SYNC_SHM, O_RDWR, 0666);
    if (fd_sync == -1) {
        perror("Error al abrir SMH de sincronizacion");
        return 1;
    }

    game_state_t *state = mmap(NULL, state_size, PROT_READ, MAP_SHARED, fd_state, 0);
    game_sync_t *sync = mmap(NULL, sizeof(game_sync_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd_sync, 0);

    printf("View iniciada\n");
    printf("Width: %hu\n", width);
    printf("Height: %hu\n", height);

    bool keep_running = true;
    while (keep_running) {
        sem_wait(&sync->view_changed);
        print_game_state(state);
        if (state->is_finished) {
            keep_running = false;
        }
        sem_post(&sync->view_done);
    }

    printf("Juego finalizado\n");
    munmap(state, sizeof(game_state_t) + (width * height));
    munmap(sync, sizeof(game_sync_t));
    return 0;
}