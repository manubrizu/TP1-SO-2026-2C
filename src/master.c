// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
#include "master_loop.h"

void close_player_read_fds(int * player_read_fds, int num_players){
    for(int i = 0; i < num_players; i++){
        close(player_read_fds[i]);
    }
}

int main(int argc, char *argv[]) {
    master_config_t config;

    init_master_config(&config);
    parse_master_args(argc, argv, &config);
    print_master_config(&config);

    size_t game_state_size = sizeof(game_state_t) + (config.width * config.height);

    int error = 0;
    game_state_t *game_state = create_shared_memory(GAME_STATE_SHM, game_state_size, &error);
    if(error){
        exit(EXIT_FAILURE);
    }
    error = 0;
    game_sync_t *game_sync = create_shared_memory(GAME_SYNC_SHM, sizeof(game_sync_t), &error);
    if(error){
        munmap(game_state, game_state_size);
        shm_unlink(GAME_STATE_SHM);
        exit(EXIT_FAILURE);
    }

    if(init_sync_memory(game_sync) == -1){
        destroy_shared_memory(game_state, game_sync, game_state_size);
        exit(EXIT_FAILURE);
    }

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
        if(create_view(config.view, config.width, config.height) == -1){
            sync_sems_destroy(game_sync);
            destroy_shared_memory(game_state, game_sync, game_state_size);
            exit(EXIT_FAILURE);
        }
    }

    int player_read_fds[MAX_PLAYERS];

    for (int i = 0; i < config.num_players; i++) {
        if(create_player(config.players[i], i, config.width, config.height, player_read_fds, game_state) == -1){
            handle_shutdown(game_state, game_sync, i+1);
            for(int j = 0; j < i; j++){
                close(player_read_fds[j]);
            }
            sync_sems_destroy(game_sync);
            destroy_shared_memory(game_state, game_sync, game_state_size);
            exit(EXIT_FAILURE); //No se si hacer exit o return
        }
    }

    master_loop_state_t loop_state;
    master_loop_state_init(&loop_state, config.num_players, player_read_fds,
                            config.timeout, config.delay, config.view != NULL);
 
    int ret_value = run_master_loop(&loop_state, game_sync, game_state);

    handle_shutdown(game_state, game_sync, config.num_players);
    close_player_read_fds(player_read_fds, config.num_players);
    sync_sems_destroy(game_sync);
    destroy_shared_memory(game_state, game_sync, game_state_size);

    return (ret_value == -1) ? EXIT_FAILURE : 0;
}