#include <stdio.h>
#include <stdlib.h>

#include "game.h"

int main(int argc, char *argv[]) {

    if (argc != 3) {
        fprintf(stderr, "Uso: %s <width> <height>\n", argv[0]);
        return 1;
    }

    unsigned short width = (unsigned short) atoi(argv[1]);
    unsigned short height = (unsigned short) atoi(argv[2]);

    printf("View iniciada\n");
    printf("Width: %hu\n", width);
    printf("Height: %hu\n", height);

    return 0;
}