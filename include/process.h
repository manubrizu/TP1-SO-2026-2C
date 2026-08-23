#ifndef PROCESS_H
#define PROCESS_H

void create_player(const char *path, int player_id, int width, int height, int *master_read_fd);
void create_view(const char *path, int width, int height);

#endif