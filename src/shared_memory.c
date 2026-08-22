#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#include "shared_memory.h"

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