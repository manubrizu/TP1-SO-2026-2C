// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#include "shared_memory.h"

void *create_shared_memory(const char *name, size_t size, int * error) {
    int fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0666);

    if (fd == -1) {
        perror("Error al ejecutar shm_open");
        *error = 1;
        return NULL;
    }

    if (ftruncate(fd, size) == -1) {
        perror("Error al ejecutar ftruncate");
        close(fd);
        shm_unlink(name);
        *error = 1;
        return NULL;
    }

    void *ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (ptr == MAP_FAILED) {
        perror("Error al ejecutar mmap");
        close(fd);
        shm_unlink(name);
        *error = 1;
        return NULL;
    }

    close(fd);

    return ptr;
}

int connect_game_memory(game_memory_t *memory, unsigned short width, unsigned short height) {

    memory->state_size = sizeof(game_state_t) + width * height * sizeof(signed char);

    int state_fd = shm_open(GAME_STATE_SHM, O_RDONLY, 0);

    if (state_fd == -1) {
        perror("Error al abrir /game_state");
        return -1;
    }

    memory->state = mmap(NULL, memory->state_size, PROT_READ, MAP_SHARED, state_fd, 0);
    close(state_fd);

    if (memory->state == MAP_FAILED) {
        perror("Error al mapear /game_state");
        return -1;
    }

    int sync_fd = shm_open(GAME_SYNC_SHM, O_RDWR, 0);

    if (sync_fd == -1) {
        perror("Error al abrir /game_sync");
        munmap(memory->state, memory->state_size);
        return -1;
    }

    memory->sync = mmap(NULL, sizeof(game_sync_t), PROT_READ | PROT_WRITE, MAP_SHARED, sync_fd, 0);
    close(sync_fd);

    if (memory->sync == MAP_FAILED) {
        perror("Error al mapear /game_sync");
        munmap(memory->state, memory->state_size);
        return -1;
    }

    return 0;
}

void disconnect_game_memory(game_memory_t *memory) {
    munmap(memory->state, memory->state_size);
    munmap(memory->sync, sizeof(game_sync_t));
}

void destroy_shared_memory(game_state_t * game_state, game_sync_t * game_sync, size_t game_state_size){
    munmap(game_state, game_state_size);
    munmap(game_sync, sizeof(game_sync_t));

    shm_unlink(GAME_STATE_SHM);
    shm_unlink(GAME_SYNC_SHM);
}