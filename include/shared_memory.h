#ifndef SHARED_MEMORY_H
#define SHARED_MEMORY_H

#include "game.h"

typedef struct {
    game_state_t *state;
    game_sync_t *sync;
    size_t state_size;
} game_memory_t;

int connect_game_memory(game_memory_t *memory, unsigned short width, unsigned short height);
void disconnect_game_memory(game_memory_t *memory);

#endif