CC = gcc

CFLAGS = -Wall -Wextra -lrt -g -Iinclude

all: player view master

player: src/player.c src/shared_memory.c src/sync.c
	$(CC) $(CFLAGS) src/player.c src/shared_memory.c src/sync.c -o player -pthread

view: src/view.c src/shared_memory.c src/sync.c
	$(CC) $(CFLAGS) src/view.c src/shared_memory.c src/sync.c -o view -pthread -lncurses

master: src/master.c src/master_loop.c src/shared_memory.c src/sync.c src/process.c src/config.c src/game_logic.c src/signals.c src/scheduler.c
	$(CC) $(CFLAGS) src/master.c src/master_loop.c src/shared_memory.c src/sync.c src/process.c src/config.c src/game_logic.c src/signals.c src/scheduler.c -o master -pthread

clean:
	rm -f player view master

format:
	clang-format -style=file --sort-includes --Werror -i ./src/*.c ./include/*.h

.PHONY: all clean