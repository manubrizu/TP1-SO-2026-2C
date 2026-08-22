CC = gcc

CFLAGS = -Wall -Wextra -g -Iinclude

all: player view master

player: src/player.c
	$(CC) $(CFLAGS) src/player.c -o player -pthread

view: src/view.c
	$(CC) $(CFLAGS) src/view.c -o view -pthread -lncurses

master: src/master.c
	$(CC) $(CFLAGS) src/master.c -o master -pthread

clean:
	rm -f player view

.PHONY: all clean