#ifndef GAME_H
#define GAME_H
#include <stddef.h>
#define SIDE 10
typedef struct {
    unsigned char ship[SIDE][SIDE];
    unsigned char shot[SIDE][SIDE];
    int remaining;
} Board;
int board_place(Board *b, int row, int col, int length, int vertical);
int board_auto(Board *b);
int board_shoot(Board *b, int row, int col);
int parse_cell(const char *s, int *row, int *col);
void board_view(const Board *b, int reveal, char *out, size_t size);
#endif
