#include <errno.h>

#include "sync.h"

void init_sync_memory(game_sync_t *sync) {
    sem_init(&sync->view_changed, 1, 0);
    sem_init(&sync->view_done, 1, 0);

    sem_init(&sync->writer_gate, 1, 1);
    sem_init(&sync->state_mutex, 1, 1);
    sem_init(&sync->readers_mutex, 1, 1);

    sync->readers = 0;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        sem_init(&sync->player_turn[i], 1, 1);
    }
}

static int safe_sem_wait(sem_t *sem) {
    int result;

    do {
        result = sem_wait(sem);
    } while (result == -1 && errno == EINTR);

    return result;
}

void start_read(game_sync_t *sync) {
    safe_sem_wait(&sync->writer_gate);
    safe_sem_wait(&sync->readers_mutex);

    sync->readers++;

    if (sync->readers == 1) {
        safe_sem_wait(&sync->state_mutex);
    }

    sem_post(&sync->readers_mutex);
    sem_post(&sync->writer_gate);
}

void end_read(game_sync_t *sync) {
    safe_sem_wait(&sync->readers_mutex);

    sync->readers--;

    if (sync->readers == 0) {
        sem_post(&sync->state_mutex);
    }

    sem_post(&sync->readers_mutex);
}

int wait_player_turn(game_sync_t *sync, unsigned char player_id) {
    return safe_sem_wait(&sync->player_turn[player_id]);
}

int wait_view_change(game_sync_t *sync) {
    return safe_sem_wait(&sync->view_changed);
}

int wait_view_done(game_sync_t *sync) {
    return safe_sem_wait(&sync->view_done);
}

int notify_view_done(game_sync_t *sync) {
    return sem_post(&sync->view_done);
}