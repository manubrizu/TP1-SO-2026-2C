#include "game.h"
#include <ncurses.h>

void setup_colors() {
    start_color();
    use_default_colors();
    init_pair(1, COLOR_WHITE, COLOR_BLUE); //(ID, color texto, color fondo)
    init_pair(2, COLOR_WHITE, COLOR_RED);
    init_pair(3, COLOR_WHITE, COLOR_MAGENTA);
    init_pair(4, COLOR_WHITE, COLOR_CYAN);
    init_pair(5, COLOR_BLACK, COLOR_YELLOW);
    init_pair(6, COLOR_WHITE, COLOR_GREEN);
    init_pair(7, COLOR_BLACK, COLOR_WHITE);
    init_pair(8, COLOR_WHITE, COLOR_BLACK);
    init_pair(9, COLOR_RED, COLOR_YELLOW);
    
    init_pair(10, COLOR_GREEN, -1); // valores celdas
}

void print_game_state(game_state_t *state) {
    clear();
    int row = 0; // variable para saber en que fila imprimir
    mvprintw(row++, 0, "=== CHOMP CHAMPS ===");
    mvprintw(row++, 0, "Tablero: %hu x %hu | Jugadores: %d", state->width, state->height, state->num_players);
    mvprintw(row++, 0, "Estado: %s", state->is_finished ? "[FINALIZADO]" : (state->is_paused ? "[PAUSADO]" : "[EN CURSO]"));
    row++;
    
    // tablero
    for (unsigned short y = 0; y < state->height; y++) {
        for (unsigned short x = 0; x < state->width; x++) {
            int index = y * state->width + x;
            signed char cell = state->board[index];
            
            int screen_x = x * 3; // tamaño celda
            int screen_y = row + y;

            if (cell > 0) {
                attron(COLOR_PAIR(10));
                mvprintw(screen_y, screen_x, " %d ", cell);
                attroff(COLOR_PAIR(10));
            } else {
                int pid = -cell; 
                if (pid >= 0 && pid < MAX_PLAYERS) {
                    attron(COLOR_PAIR(pid + 1));
                    
                    if (state->players[pid].x == x && state->players[pid].y == y) {
                        mvprintw(screen_y, screen_x, "^-^"); // cabeza
                    } else {
                        mvprintw(screen_y, screen_x, "   "); // cuerpo
                    }
                    
                    attroff(COLOR_PAIR(pid + 1));
                } else {
                    mvprintw(screen_y, screen_x, " ? "); 
                }
            }
        }
    }
    
    row += state->height + 1; // bajo el cursor debajo de la tabla
    
    mvprintw(row++, 0, "--- Estadisticas ---");
    int limit = state->num_players > MAX_PLAYERS ? MAX_PLAYERS : state->num_players;
    
    for (int i = 0; i < limit; i++) {
        player_t *p = &state->players[i];
        
        attron(COLOR_PAIR(i + 1));
        mvprintw(row, 0, " Jugador %d ", i);
        attroff(COLOR_PAIR(i + 1));
       
        mvprintw(row++, 12, " [%.15s] -> Puntos: %u | Bloqueado: %s", 
                 p->name, p->score, p->is_blocked ? "SI" : "NO");
    }
    
    refresh(); 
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

    setenv("TERM", "xterm-256color", 1); // para que funcione el ncurses
    initscr();
    cbreak();              // Deshabilita el buffer de líneas (reacción inmediata)
    // noecho();              // No imprime las teclas que tocamos
    curs_set(0);           // Oculta el cursor parpadeante
    setup_colors();

    bool keep_running = true;
    while (keep_running) {
        sem_wait(&sync->view_changed);
        print_game_state(state);
        if (state->is_finished) {
            keep_running = false;
        }
        sem_post(&sync->view_done);
    }

    endwin();

    printf("Juego finalizado\n");
    munmap(state, sizeof(game_state_t) + (width * height));
    munmap(sync, sizeof(game_sync_t));
    close(fd_state);
    close(fd_sync);

    return 0;
}