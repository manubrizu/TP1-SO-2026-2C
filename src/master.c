#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

#include "game.h"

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
    for (int i = 0; i < 9; i++) {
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

    munmap(game_state, sizeof(game_state_t) + width * height);
    munmap(game_sync, sizeof(game_sync_t));

    return 0;
}