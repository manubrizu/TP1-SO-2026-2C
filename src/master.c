#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/select.h>

#include "game.h"
#include "shared_memory.h"
#include "sync.h"
#include "process.h"

volatile sig_atomic_t flag_sigterm = 0;
volatile sig_atomic_t flag_sigusr1 = 0;
time_t pause_started_at = 0;

void signal_handler(int signum) {
    if (signum == SIGTERM) {
        flag_sigterm = 1;
    } else if (signum == SIGUSR1) {
        flag_sigusr1 = 1;
    }
}

void handle_pause(game_state_t *gs, game_sync_t *sync, time_t *last_valid_move_time) {
    sem_wait(&sync->writer_gate);
    sem_wait(&sync->state_mutex);

    gs->is_paused = !gs->is_paused;

    if (gs->is_paused) {
        pause_started_at = time(NULL);
    } else {
        time_t paused_duration = time(NULL) - pause_started_at;
        *last_valid_move_time += paused_duration;
    }

    sem_post(&sync->state_mutex);
    sem_post(&sync->writer_gate);
}

void handle_shutdown(game_state_t *gs, game_sync_t *sync, int num_players) {
    sem_wait(&sync->writer_gate);
    sem_wait(&sync->state_mutex);
    gs->is_finished = true;
    sem_post(&sync->state_mutex);
    sem_post(&sync->writer_gate);

    // liberar a jugadores y vista si estan esperando en semaforos
    // para que puedan chequear is_finished y salir solos
    for (int i = 0; i < num_players; i++) {
        sem_post(&sync->player_turn[i]);
    }
    sem_post(&sync->view_changed);

    int status;
    pid_t pid;
    while ((pid = wait(&status)) > 0) {
        if (WIFEXITED(status)) {
            printf("Proceso %d finalizó con código %d\n", pid, WEXITSTATUS(status));
        } else if (WIFSIGNALED(status)) {
            printf("Proceso %d terminado por señal %d\n", pid, WTERMSIG(status));
        }
    }
}

bool validate_movement(game_state_t * game_state, int player_id, unsigned char movement){

    if(movement > 7){
        game_state->players[player_id].cont_inv_moves++;
        return false;
    }

    int dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    int dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

    int curr_x = game_state->players[player_id].x;
    int curr_y = game_state->players[player_id].y;

    int new_x = curr_x + dx[movement];
    int new_y = curr_y + dy[movement];

    if(new_x < 0 || new_x >= game_state->width || new_y < 0 || new_y >= game_state->height){
        game_state->players[player_id].cont_inv_moves++;
        return false;
    }

    int idx = new_y * game_state->width + new_x;
    int cell_value = game_state->board[idx];

    if(cell_value >= 1 && cell_value <= 9){
        game_state->players[player_id].score += cell_value;
        game_state->board[idx] = -player_id;
        game_state->players[player_id].x = new_x;
        game_state->players[player_id].y = new_y;
        game_state->players[player_id].cont_valid_moves++;
        return true;
    }
    else{
        game_state->players[player_id].cont_inv_moves++;
        return false;
    }
}

void run_master_loop(int num_players, int* player_read_fds, game_sync_t * game_sync, game_state_t* game_state, int timeout, int delay, bool has_view){
    sigset_t block_mask, empty_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGTERM);
    sigaddset(&block_mask, SIGUSR1);
    sigemptyset(&empty_mask);

    /*
    if (sigprocmask(SIG_BLOCK, &block_mask, NULL) == -1) {
        perror("Error en sigprocmask");
        exit(EXIT_FAILURE);
    }*/

    struct sigaction sa;
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask); // no bloquear otras señales
    sa.sa_flags = 0;          // sin flags especiales

    if (sigaction(SIGTERM, &sa, NULL) == -1) {
        perror("Error configurando SIGTERM");
        exit(EXIT_FAILURE);
    }
    if (sigaction(SIGUSR1, &sa, NULL) == -1) {
        perror("Error configurando SIGUSR1");
        exit(EXIT_FAILURE);
    }
    game_state->is_finished = false;
    game_state->is_paused = false;

    time_t last_valid_move_time = time(NULL);

    printf("\nMaster vivo y esperando señales... (Mi PID es %d)\n", getpid());

    int last_served_player = -1;
    int players_blocked[9] = {0};

    while(1){

        sigprocmask(SIG_BLOCK, &block_mask, NULL);
        if (flag_sigterm) {
            flag_sigterm = 0;
            printf("\n[Master] SIGTERM recibido. Terminando de forma limpia...\n");
            handle_shutdown(game_state, game_sync, num_players);
            break;
        }

        if (flag_sigusr1) {
            flag_sigusr1 = 0;
            handle_pause(game_state, game_sync, &last_valid_move_time);

            if (has_view) {
                sem_post(&game_sync->view_changed);

                if (wait_view_done(game_sync) == -1) {
                    perror("Error esperando a la vista");
                    break;
                }
            } else {
                printf("[Master] Juego %s\n", game_state->is_paused ? "PAUSADO" : "EN CURSO");
            }
        }

        if (game_state->is_finished) break;
        
        //FDs para pselect
        fd_set read_fds;
        FD_ZERO(&read_fds);
        int max_fd = -1;
        int active_players = 0;

        if (!game_state->is_paused) {
            for (int i = 0; i < num_players; i++) {
                if (!players_blocked[i]) {
                    FD_SET(player_read_fds[i], &read_fds);
                    if (player_read_fds[i] > max_fd) {
                        max_fd = player_read_fds[i];
                    }
                    active_players++;
                }
            }
        } else {
            for (int i = 0; i < num_players; i++) {
                if (!players_blocked[i]) {
                    active_players++;
                }
            }
        }

        if(active_players == 0) {
            printf("Todos los jugadores están bloqueados\n");
            handle_shutdown(game_state, game_sync, num_players);
            break;
        }

        struct timespec ts;
        ts.tv_sec = 0;
        ts.tv_nsec = 100 * 1000000; // 100ms (hay hacer trade-off entre baja latencia y chequear con frecuencia)

        int ready = pselect(max_fd + 1, &read_fds, NULL, NULL, &ts, &empty_mask);

        sigprocmask(SIG_UNBLOCK, &block_mask, NULL);

        if(ready == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("pselect");
            break;
        }

        if(game_state->is_paused) {
            continue;
        }

        if (!game_state->is_paused &&
            time(NULL) - last_valid_move_time >= timeout) {
            printf("\n[Master] Timeout sin movimientos válidos. Terminando...\n");
            handle_shutdown(game_state, game_sync, num_players);
            break;
        }
        
        //Lectura de players con politica round robin
        if(ready > 0){
            int start_idx = (last_served_player + 1) % num_players; //para evitar el sesgo

            for(int step = 0; step < num_players; step++){
                int i = (start_idx + step) % num_players;

                if(!players_blocked[i] && FD_ISSET(player_read_fds[i], &read_fds)){
                    unsigned char movement;

                    ssize_t bytes_read = read(player_read_fds[i], &movement, sizeof(unsigned char)); //lee movimiento enviado por el jugador i


                    if(bytes_read > 0){
                        printf("Movimiento %d recibido del jugador ID %d\n", movement, i);

                        //Logica de validaciones y semaforos
                        sem_wait(&game_sync->writer_gate); //frena nuevos lectores
                        sem_wait(&game_sync->state_mutex); //espera exclusividad 

                        bool was_valid = validate_movement(game_state, i, movement);


                        //Libera protocolo de escritor
                        sem_post(&game_sync->state_mutex);
                        sem_post(&game_sync->writer_gate);

                        //sigprocmask(SIG_UNBLOCK, &block_mask, NULL);

                        //Semaforos para indicar a la vista que hay cambios
                        if (has_view && was_valid) {
                            sem_post(&game_sync->view_changed);
                            
                            if (wait_view_done(game_sync) == -1) {
                                perror("Error esperando a la vista");
                                break;
                            }
                        }

                        usleep(delay * 1000);

                        //sigprocmask(SIG_BLOCK, &block_mask, NULL);

                        if(was_valid){
                            last_valid_move_time = time(NULL);
                        }

                        //Destraba al player
                        sem_post(&game_sync->player_turn[i]);

                        last_served_player = i; //round robin
                        break;
                    }
                    else if(bytes_read == 0){

                        sem_wait(&game_sync->writer_gate);
                        sem_wait(&game_sync->state_mutex);
                        
                        game_state->players[i].is_blocked = true;
                        
                        sem_post(&game_sync->state_mutex);
                        sem_post(&game_sync->writer_gate);

                        printf("Jugador ID %d cerro el pipe, registrado como bloqueado\n", i);

                        players_blocked[i] = 1;

                    }
                }
            }
        }
    }
}

void generate_board(game_state_t * game_state, int seed, int num_players){
    srand(seed);

    int total_cells = game_state->width * game_state->height;

    for(int i = 0; i < total_cells; i++){
        game_state->board[i] = (rand() % 9) + 1;
    }

    for(int id = 0; id < num_players; id++){
        int init_x = (game_state->width / (num_players+1)) * (id+1);
        int init_y = (game_state->height / (num_players+1)) * (id+1);

        int idx = init_y * game_state->width + init_x;

        game_state->board[idx] = -id;
        game_state->players[id].x = init_x;
        game_state->players[id].y = init_y;
    }
}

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

    size_t game_state_size = sizeof(game_state_t) + (width * height);

    game_state_t *game_state = create_shared_memory(GAME_STATE_SHM, game_state_size);
    printf("Memoria /game_state creada correctamente\n");

    game_sync_t *game_sync = create_shared_memory(GAME_SYNC_SHM, sizeof(game_sync_t));
    printf("Memoria /game_sync creada correctamente\n");

    init_sync_memory(game_sync);

    game_state->width = width;
    game_state->height = height;
    game_state->is_finished = false;
    game_state->is_paused = false;
    game_state->num_players = num_players;

    generate_board(game_state, seed, num_players);

    if(view == NULL){
        printf("Ejecutando sin vista.\n");
    }
    else{
        printf("Creando proceso vista.\n");
        create_view(view, width, height);
    }

    int player_read_fds[9];

    for(int i = 0; i < num_players; i++){
        printf("Posiciones iniciales: %d %d", game_state->players[i].x, game_state->players[i].x);

        create_player(players[i], i, width, height, &player_read_fds[i], game_state);

        printf("Jugador ID %d creado, FD de lectura de master: %d\n", i, player_read_fds[i]);
    }


    run_master_loop(num_players, player_read_fds, game_sync, game_state, timeout, delay, view != NULL);

    munmap(game_state, game_state_size);
    munmap(game_sync, sizeof(game_sync_t));

    shm_unlink(GAME_STATE_SHM); //por si quedo de una corrida anterior que crasheo
    shm_unlink(GAME_SYNC_SHM);

    return 0;
}