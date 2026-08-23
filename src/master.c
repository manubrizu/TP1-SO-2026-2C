#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
#include "game.h"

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

//PERMITE CREAR MEMORIA COMPARTIDA
void * create_shared_memory(const char * name, size_t size){

    int fd = shm_open(name, O_CREAT | O_RDWR, 0666); //Permisos de lectura y escritura
    if (fd == -1) {
        perror("Error al ejecutar shm_open");
        exit(EXIT_FAILURE);
    }

    if (ftruncate(fd, size) == -1) {  //crear la memoria con el tamaño correspondiente
        perror("Error al ejecutar ftruncate");
        exit(EXIT_FAILURE);
    }

    void* ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);  //mapeo de memoria
    if (ptr == MAP_FAILED) {
        perror("Error al ejecutar mmap");
        exit(EXIT_FAILURE);
    }

    close(fd);

    return ptr;

}

//INICIA LOS SEMAFOROS
void init_sync_memory(game_sync_t *sync){

    //Semaforos vista
    sem_init(&sync->view_changed, 1, 0);
    sem_init(&sync->view_done, 1, 0);

    //Semaforos escritura/lectura
    sem_init(&sync->writer_gate, 1, 1);
    sem_init(&sync->state_mutex, 1, 1);
    sem_init(&sync->readers_mutex, 1, 1);
    sync->readers = 0;

    //Semaforos players
    for (int i = 0; i < MAX_PLAYERS; i++) {
        sem_init(&sync->player_turn[i], 1, 1);
    }

    printf("Semaforos inicializados\n");
}

void create_player(const char * path, int player_id, int width, int height, int* master_read_fd){
    int pfd[2]; 

    if(pipe(pfd) == -1){
        perror("Error al crear el pipe");
        exit(EXIT_FAILURE);
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("Error en fork");
        exit(EXIT_FAILURE);
    }

    if(pid == 0){
        close(pfd[0]); //Cierra extremo de lectura del player

        if (dup2(pfd[1], STDOUT_FILENO) == -1) { //Redirigir el extremo de escritura de player a fd 1
            perror("Error en dup2");
            exit(EXIT_FAILURE);
        }
        close(pfd[1]);  //Una vez duplicado, cerramos el extremo de escritura original


        //Argumentos para el exec
        char w_str[12], h_str[12], id_str[12];
        sprintf(w_str, "%d", width);
        sprintf(h_str, "%d", height);
        sprintf(id_str, "%d", player_id);

        char *args[] = {(char*)path, w_str, h_str, id_str, NULL};

        execv(path, args);

        perror("Error al ejecutar execv"); //error si el exec retorna
        exit(EXIT_FAILURE);
    }
    else{
        close(pfd[1]);  //cerramos extremo de escritura del padre (master)
        *master_read_fd = pfd[0];  //guardamos fd de lectura para el master
    }


}

void create_view(const char * path, int width, int height){
    pid_t pid = fork();

    if (pid == -1) {
        perror("Error en fork para la vista");
        exit(EXIT_FAILURE);
    }

    if(pid == 0){
        //Argumentos vista
        char w_str[12], h_str[12];
        sprintf(w_str, "%d", width);
        sprintf(h_str, "%d", height);

        char *args[] = {(char*)path, w_str, h_str, NULL};

        execv(path, args);

        perror("Error al ejecutar execv de la vista");
        exit(EXIT_FAILURE);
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

    printf("\n[Master] Juego %s\n", gs->is_paused ? "PAUSADO" : "EN CURSO");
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

    if(view == NULL){
        printf("Ejecutando sin vista.\n");
    }
    else{
        printf("Creando proceso vista.\n");
        create_view(view, width, height);
    }

    int player_read_fds[9];

    for(int i = 0; i < num_players; i++){
        create_player(players[i], i, width, height, &player_read_fds[i]);

        printf("Jugador ID %d creado, FD de lectura de master: %d\n", i, player_read_fds[i]);
    }

    sigset_t block_mask, empty_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGTERM);
    sigaddset(&block_mask, SIGUSR1);
    sigemptyset(&empty_mask);

    if (sigprocmask(SIG_BLOCK, &block_mask, NULL) == -1) {
        perror("Error en sigprocmask");
        exit(EXIT_FAILURE);
    }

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

    while (1) {
        if (flag_sigterm) {
            flag_sigterm = 0;
            printf("\n[Master] SIGTERM recibido. Terminando de forma limpia...\n");
            handle_shutdown(game_state, game_sync, num_players);
            break;
        }

        if (flag_sigusr1) {
            flag_sigusr1 = 0;
            handle_pause(game_state, game_sync, &last_valid_move_time);
        }

        if (game_state->is_finished) break;

        struct timespec ts;
        ts.tv_sec = 0;
        ts.tv_nsec = 100 * 1000000; // 100ms (hay hacer trade-off entre baja latencia y chequear con frecuencia)

        int ready = pselect(0, NULL, NULL, NULL, &ts, &empty_mask);

        if (ready == -1 && errno != EINTR) {
            perror("pselect");
            break;
        }

        if (game_state->is_paused) continue;

        if (!game_state->is_paused &&
            time(NULL) - last_valid_move_time >= timeout) {
            printf("\n[Master] Timeout sin movimientos válidos. Terminando...\n");
            handle_shutdown(game_state, game_sync, num_players);
            break;
        }
    }

    munmap(game_state, game_state_size);
    munmap(game_sync, sizeof(game_sync_t));

    shm_unlink(GAME_STATE_SHM); //por si quedo de una corrida anterior que crasheo
    shm_unlink(GAME_SYNC_SHM);

    return 0;
}