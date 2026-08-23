#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/select.h>

#include "game.h"
#include "shared_memory.h"
#include "sync.h"
#include "process.h"
#include "game_logic.h"
#include "signals.h"
#include "config.h"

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

void run_master_loop(int num_players, int* player_read_fds, game_sync_t * game_sync, game_state_t* game_state, int timeout, int delay, bool has_view){
    sigset_t block_mask, empty_mask;
    build_signal_masks(&block_mask, &empty_mask);

    /*
    if (sigprocmask(SIG_BLOCK, &block_mask, NULL) == -1) {
        perror("Error en sigprocmask");
        exit(EXIT_FAILURE);
    }*/

    if (setup_game_signals() == -1) {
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
        if (take_sigterm()) {
            printf("\n[Master] SIGTERM recibido. Terminando de forma limpia...\n");
            handle_shutdown(game_state, game_sync, num_players);
            break;
        }

        if (take_sigusr1()) {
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

int main(int argc, char *argv[]) {
    master_config_t config;

    init_master_config(&config);
    parse_master_args(argc, argv, &config);
    print_master_config(&config);

    size_t game_state_size = sizeof(game_state_t) + (config.width * config.height);

    game_state_t *game_state = create_shared_memory(GAME_STATE_SHM, game_state_size);
    printf("Memoria /game_state creada correctamente\n");

    game_sync_t *game_sync = create_shared_memory(GAME_SYNC_SHM, sizeof(game_sync_t));
    printf("Memoria /game_sync creada correctamente\n");

    init_sync_memory(game_sync);

    game_state->width = config.width;
    game_state->height = config.height;
    game_state->is_finished = false;
    game_state->is_paused = false;
    game_state->num_players = config.num_players;

    generate_board(game_state, config.seed, config.num_players);

    if (config.view == NULL) {
        printf("Ejecutando sin vista.\n");
    } 
    else {
        printf("Creando proceso vista.\n");
        create_view(config.view, config.width, config.height);
    }

    int player_read_fds[MAX_PLAYERS];

    for (int i = 0; i < config.num_players; i++) {
        printf("Posiciones iniciales: %d %d\n", game_state->players[i].x, game_state->players[i].y);

        create_player(config.players[i], i, config.width, config.height, &player_read_fds[i], game_state);

        printf("Jugador ID %d creado, FD de lectura de master: %d\n", i, player_read_fds[i]);
    }

    run_master_loop(config.num_players, player_read_fds, game_sync, game_state, config.timeout, config.delay, config.view != NULL);

    munmap(game_state, game_state_size);
    munmap(game_sync, sizeof(game_sync_t));

    shm_unlink(GAME_STATE_SHM);
    shm_unlink(GAME_SYNC_SHM);

    return 0;
}