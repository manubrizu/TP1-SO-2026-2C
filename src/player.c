#include <stdio.h>
#include <stdlib.h>

#include "game.h"

int main(int argc, char *argv[]) {

    if (argc != 4) {
        fprintf(stderr, "Uso: %s <width> <height> <player_id>\n", argv[0]);
        return 1;
    }

    unsigned short width = (unsigned short) atoi(argv[1]);
    unsigned short height = (unsigned short) atoi(argv[2]);
    unsigned char player_id = (unsigned char) atoi(argv[3]);

    if (player_id >= MAX_PLAYERS) {
        fprintf(stderr, "Player ID invalido\n");
        return 1;
    }

    fprintf(stderr, "Player iniciado\n");
    fprintf(stderr, "Width: %hu\n", width);
    fprintf(stderr, "Height: %hu\n", height);
    fprintf(stderr, "ID: %hhu\n", player_id);

    return 0;
}