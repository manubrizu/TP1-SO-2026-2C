CC = gcc

CFLAGS = -Wall -Wextra -std=c11 -Iinclude

all: player view

player: src/player.c
	$(CC) $(CFLAGS) src/player.c -o player -pthread

view: src/view.c
	$(CC) $(CFLAGS) src/view.c -o view -pthread

clean:
	rm -f player view

.PHONY: all clean