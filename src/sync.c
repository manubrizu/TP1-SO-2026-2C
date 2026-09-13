// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include <errno.h>

#include "sync.h"

static void init_sem_array(sem_t * sems[], unsigned int * values, game_sync_t * sync){
    sems[0] = &sync->view_changed;
    sems[1] = &sync->view_done;
    sems[2] = &sync->writer_gate;
    sems[3] = &sync->state_mutex;
    sems[4] = &sync->readers_mutex;

    values[0] = 0;
    values[1] = 0;
    values[2] = 1;
    values[3] = 1;
    values[4] = 1;

    for(int i = 0; i < MAX_PLAYERS; i++){
        sems[i+5] = &sync->player_turn[i];
        values[i+5] = 1;
    }

    sync->readers = 0;
}

int init_sync_memory(game_sync_t *sync) {

    const int TOTAL_SEMS = 5 + MAX_PLAYERS;
    sem_t * sems[TOTAL_SEMS];
    unsigned int values[TOTAL_SEMS];

    init_sem_array(sems, values, sync);

    for(int i = 0; i < TOTAL_SEMS; i++){
        if(sem_init(sems[i], 1, values[i]) == -1){
            perror("Error en sem_init");

            for(int j = 0; j < i; j++){
                sem_destroy(sems[i]);
            }

            return -1;
        }
    }

    return 0;
}

void sync_sems_destroy(game_sync_t * sync){
    sem_destroy(&sync->view_changed);
    sem_destroy(&sync->view_done);
    sem_destroy(&sync->writer_gate);
    sem_destroy(&sync->state_mutex);
    sem_destroy(&sync->readers_mutex);
    for(int i = 0; i < MAX_PLAYERS; i++){
        sem_destroy(&sync->player_turn[i]);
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

void master_wait_sems(game_sync_t *sync){
    safe_sem_wait(&sync->writer_gate);
    safe_sem_wait(&sync->state_mutex);
}

int master_post_sems(game_sync_t *sync){
    if(sem_post(&sync->state_mutex) == -1){
        perror("Error en sem_post");
        return -1;
    };
    if(sem_post(&sync->writer_gate) == -1){
        perror("Error en sem_post");
        return -1;
    }
    return 0;
}