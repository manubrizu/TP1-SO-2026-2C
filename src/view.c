// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <ncurses.h>
#include <term.h>
#include "game.h"
#include "shared_memory.h"
#include "sync.h"

void setup_colors() {
    start_color();
    init_pair(1, COLOR_WHITE, 27);  // jugador 1 (azul)
    init_pair(2, COLOR_BLACK, 198); // jugador 2 (rosa)
    init_pair(3, COLOR_BLACK, 87);  // jugador 3 (celeste)
    init_pair(4, COLOR_BLACK, 226); // jugador 4 (amarillo)
    init_pair(5, COLOR_BLACK, 208); // jugador 5 (naranja)
    init_pair(6, COLOR_WHITE, 93);  // jugador 6 (violeta)
    init_pair(7, COLOR_BLACK, 118); // jugador 7 (verde)
    init_pair(8, COLOR_BLACK, 213); // jugador 8 (rosa pastel)
    init_pair(9, COLOR_WHITE, 196); // jugador 9 (rojo)
    
    init_pair(10, COLOR_YELLOW, COLOR_BLACK); // valores de las celdas
    init_pair(11, 87, COLOR_BLACK); // textos
    init_pair(12, 27, COLOR_BLACK); // títulos
    init_pair(13, COLOR_WHITE, COLOR_BLACK); // fondo 
}

void print_game_state(game_state_t *state) {
    bkgd(COLOR_PAIR(13));
    clear();

    int term_h, term_w;
    getmaxyx(stdscr, term_h, term_w);

    int board_w = state->width * 3; 
    int board_h = state->height;
    int start_x = (term_w - board_w) / 2;
    int start_y = (term_h - board_h) / 2;
    if (start_x < 0) start_x = 0;
    if (start_y < 0) start_y = 0;

    attron(COLOR_PAIR(12) | A_BOLD);
    mvprintw(start_y - 4, (term_w - 20) / 2, "=== CHOMP CHAMPS ===");
    attroff(COLOR_PAIR(12) | A_BOLD);
    
    attron(COLOR_PAIR(11));
    char info[100];
    const char *st = state->is_finished ? "[FINALIZADO]" : (state->is_paused ? "[PAUSADO]" : "[EN CURSO]");
    snprintf(info, sizeof(info), "Tablero: %hu x %hu | Jugadores: %d    Estado: %s", state->width, state->height, state->num_players, st);
    mvprintw(start_y - 2, (term_w - strlen(info)) / 2, "%s", info);
    attroff(COLOR_PAIR(11));

    WINDOW *board_win = newwin(board_h + 2, board_w + 2, start_y - 1, start_x - 1);

    if (board_win == NULL) {
        mvprintw(0, 0, "Terminal demasiado pequena para mostrar el tablero");
        refresh();
        return;
    }

    wbkgd(board_win, COLOR_PAIR(13)); 
    box(board_win, 0, 0);

    for (unsigned short y = 0; y < state->height; y++) {
        for (unsigned short x = 0; x < state->width; x++) {
            int index = y * state->width + x;
            signed char cell = state->board[index];
            
            int win_x = 1 + (x * 3);
            int win_y = 1 + y;

            if (cell > 0) {
                wattron(board_win, COLOR_PAIR(10));
                mvwprintw(board_win, win_y, win_x, " %d ", cell);
                wattroff(board_win, COLOR_PAIR(10));
            } else {
                int pid = -cell; 
                if (pid < MAX_PLAYERS) {
                    wattron(board_win, COLOR_PAIR(pid + 1));
                    if (state->players[pid].x == x && state->players[pid].y == y) {
                        mvwprintw(board_win, win_y, win_x, "0.0");
                    } else {
                        mvwprintw(board_win, win_y, win_x, "   ");
                    }
                    wattroff(board_win, COLOR_PAIR(pid + 1));
                } else {
                    mvwprintw(board_win, win_y, win_x, " ? ");
                }
            }
        }
    }
    
    int stats_y = start_y + board_h + 2;
    
    const char *title = "--- Estadisticas ---";
    attron(A_BOLD);
    mvprintw(stats_y++, (term_w - strlen(title)) / 2, "%s", title);
    attroff(A_BOLD);
    stats_y++;

    char header[100];
    snprintf(header, sizeof(header), "%-12s %-15s %6s   %-10s   %6s   %6s   %-10s", "Jugador", "Nombre", "Puntos", "Posicion", "Val.", "Inv.", "Estado");
    int table_start = (term_w - strlen(header)) / 2;

    if (table_start < 0) {
        table_start = 0;
    }

    attron(A_BOLD);
    mvprintw(stats_y++, table_start, "%s", header);
    attroff(A_BOLD);

    const char *separator = "-------------------------------------------------------------------------------";
    mvprintw(stats_y++, table_start, "%s", separator);
    
    int limit = state->num_players > MAX_PLAYERS ? MAX_PLAYERS : state->num_players;
    for (int i = 0; i < limit; i++) {
        player_t *p = &state->players[i];
        move(stats_y, table_start);

        attron(COLOR_PAIR(i + 1));
        printw("Jugador %-4d", i); 
        attroff(COLOR_PAIR(i + 1));

        char pos_str[16];
        snprintf(pos_str, sizeof(pos_str), "(%hu,%hu)", p->x, p->y);

        printw(" %-15.15s %6u   %-10s   %6u   %6u   %-10s", p->name, p->score, pos_str, p->cont_valid_moves, p->cont_inv_moves, p->is_blocked ? "BLOQUEADO" : "LIBRE");

        stats_y++;
    }
    
    refresh();           
    wrefresh(board_win); 
    delwin(board_win);
}

int main(int argc, char *argv[]) {

    if (argc != 3) {
        fprintf(stderr, "Uso: %s <width> <height>\n", argv[0]);
        return 1;
    }

    unsigned short width = (unsigned short) atoi(argv[1]);
    unsigned short height = (unsigned short) atoi(argv[2]);

    game_memory_t memory;

    if (connect_game_memory(&memory, width, height) == -1) {
        return EXIT_FAILURE;
    }

    game_state_t *state = memory.state;
    game_sync_t *sync = memory.sync;

    setenv("TERM", "xterm-256color", 1);

    SCREEN *screen = newterm(NULL, stdout, stdin);
    if (screen == NULL) {
        fprintf(stderr, "Error al inicializar ncurses (newterm)\n");
        disconnect_game_memory(&memory);
        return EXIT_FAILURE;
    }
    set_term(screen);

    cbreak();
    curs_set(0);
    setup_colors();

    bool keep_running = true;

    while (keep_running) {

        if (wait_view_change(sync) == -1) {
            break;
        }

        print_game_state(state);

        if (state->is_finished) {
            keep_running = false;
        }

        if (notify_view_done(sync) == -1) {
            break;
        }
    }

    endwin();

    if (screen != NULL) {
        delscreen(screen);
        screen = NULL;
    }

    if (cur_term != NULL) {
        del_curterm(cur_term);
    }

    printf("Juego finalizado\n");
    
    disconnect_game_memory(&memory);

    return 0;
}