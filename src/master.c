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

int main(int argc, char *argv[]) {
    master_config_t config;

    init_master_config(&config);
    parse_master_args(argc, argv, &config);
    print_master_config(&config);

    size_t game_state_size = sizeof(game_state_t) + (config.width * config.height);

    game_state_t *game_state = create_shared_memory(GAME_STATE_SHM, game_state_size);

    game_sync_t *game_sync = create_shared_memory(GAME_SYNC_SHM, sizeof(game_sync_t));

    init_sync_memory(game_sync);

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
        create_view(config.view, config.width, config.height);
    }

    int player_read_fds[MAX_PLAYERS];

    for (int i = 0; i < config.num_players; i++) {
        create_player(config.players[i], i, config.width, config.height, &player_read_fds[i], game_state);
    }

    master_loop_state_t loop_state;
    master_loop_state_init(&loop_state, config.num_players, player_read_fds,
                            config.timeout, config.delay, config.view != NULL);
 
    run_master_loop(&loop_state, game_sync, game_state);

    munmap(game_state, game_state_size);
    munmap(game_sync, sizeof(game_sync_t));

    shm_unlink(GAME_STATE_SHM);
    shm_unlink(GAME_SYNC_SHM);

    return 0;
}