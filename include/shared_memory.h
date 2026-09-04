#ifndef SHARED_MEMORY_H
#define SHARED_MEMORY_H

#include <stddef.h>

#include "game.h"

typedef struct {
    game_state_t *state;
    game_sync_t *sync;
    size_t state_size;
} game_memory_t;

void *create_shared_memory(const char *name, size_t size, int * error);
int connect_game_memory(game_memory_t *memory, unsigned short width, unsigned short height);
void disconnect_game_memory(game_memory_t *memory);
void destroy_shared_memory(game_state_t * game_state, game_sync_t * game_sync, size_t game_state_size);

#endif