// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <fcntl.h>

#include "process.h"
#include "game.h"

static void exec_child(const char *path, char *args[], const char *error_msg) {
    execv(path, args);
    perror(error_msg);
    exit(EXIT_FAILURE);
}

int create_player(const char *path, int player_id, int width, int height, int *master_read_fd,  game_state_t* game_state) {
    int pfd[2];

    if (pipe(pfd) == -1) {
        perror("Error al crear el pipe");
        return -1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("Error en fork");
        close(pfd[0]);
        close(pfd[1]);
        return -1;
    }

    if (pid == 0) {
        close(pfd[0]);

        for(int j = 0; j < player_id; j++){
            close(master_read_fd[j]);
        }

        if (dup2(pfd[1], STDOUT_FILENO) == -1) {
            perror("Error en dup2");
            exit(EXIT_FAILURE);
        }

        close(pfd[1]);

        char w_str[12], h_str[12], id_str[12];

        sprintf(w_str, "%d", width);
        sprintf(h_str, "%d", height);
        sprintf(id_str, "%d", player_id);

        char *args[] = {(char *) path, w_str, h_str, id_str, NULL};

        exec_child(path, args, "Error al ejecutar execv");
    }

    strncpy(game_state->players[player_id].name, path, PLAYER_NAME_LEN-1);
    game_state->players[player_id].name[PLAYER_NAME_LEN - 1] = '\0';
    
    game_state->players[player_id].is_blocked = false;
    game_state->players[player_id].pid = pid;
    game_state->players[player_id].score = 0;
    game_state->players[player_id].cont_valid_moves = 0;
    game_state->players[player_id].cont_inv_moves = 0;

    close(pfd[1]);
    master_read_fd[player_id] = pfd[0];

    return 0;
}

int create_view(const char *path, int width, int height) {
    pid_t pid = fork();

    if (pid == -1) {
        perror("Error en fork para la vista");
        return -1;
    }

    if (pid == 0) {
        char w_str[12], h_str[12];

        sprintf(w_str, "%d", width);
        sprintf(h_str, "%d", height);

        char *args[] = {(char *) path, w_str, h_str, NULL};

        exec_child(path, args, "Error al ejecutar execv de la vista");
    }
    return 0;
}