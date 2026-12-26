#include "game.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

int board_place(Board *b, int row, int col, int length, int vertical) {
    if (length < 1 || length > 4 || row < 0 || col < 0) return 0;
    int er = row + (vertical ? length - 1 : 0);
    int ec = col + (vertical ? 0 : length - 1);
    if (er >= SIDE || ec >= SIDE) return 0;
    for (int r = row; r <= er; r++)
        for (int c = col; c <= ec; c++)
            for (int dr = -1; dr <= 1; dr++)
                for (int dc = -1; dc <= 1; dc++) {
                    int y = r + dr, x = c + dc;
                    if (y >= 0 && y < SIDE && x >= 0 && x < SIDE && b->ship[y][x]) return 0;
                }
    for (int r = row; r <= er; r++)
        for (int c = col; c <= ec; c++) b->ship[r][c] = 1;
    b->remaining += length;
    return 1;
}
int board_auto(Board *b) {
    const int fleet[] = {4,3,3,2,2,2,1,1,1,1};
    memset(b, 0, sizeof(*b));
    for (int attempt = 0; attempt < 100; attempt++) {
        memset(b, 0, sizeof(*b));
        int placed = 0;
        for (size_t i = 0; i < sizeof(fleet)/sizeof(fleet[0]); i++) {
            int ok = 0;
            for (int k = 0; k < 200; k++) {
                int r = rand() % SIDE, c = rand() % SIDE, v = rand() % 2;
                if (board_place(b, r, c, fleet[i], v)) { ok = 1; break; }
            }
            if (!ok) break;
            placed++;
        }
        if (placed == 10) return 1;
    }
    memset(b, 0, sizeof(*b));
    return 0;
}
int board_shoot(Board *b, int row, int col) {
    if (row < 0 || row >= SIDE || col < 0 || col >= SIDE || b->shot[row][col]) return -1;
    b->shot[row][col] = 1;
    if (b->ship[row][col]) { b->remaining--; return b->remaining == 0 ? 2 : 1; }
    return 0;
}
int parse_cell(const char *s, int *row, int *col) {
    if (!s || strlen(s) < 2 || strlen(s) > 3) return 0;
    int r = toupper((unsigned char)s[0]) - 'A';
    if (r < 0 || r >= SIDE || s[1] < '1' || s[1] > '9') return 0;
    int n = s[1] - '0';
    if (s[2]) { if (s[1] != '1' || s[2] != '0') return 0; n = 10; }
    *row = r; *col = n - 1;
    return 1;
}
void board_view(const Board *b, int reveal, char *out, size_t size) {
    if (!size) return;
    size_t pos = 0;
    int n = snprintf(out, size, "   1 2 3 4 5 6 7 8 9 10\n");
    if (n < 0 || (size_t)n >= size) return;
    pos = (size_t)n;
    for (int r = 0; r < SIDE; r++) {
        n = snprintf(out + pos, size - pos, "%c  ", 'A' + r);
        if (n < 0 || (size_t)n >= size - pos) return;
        pos += (size_t)n;
        for (int c = 0; c < SIDE; c++) {
            char ch = b->shot[r][c] ? (b->ship[r][c] ? 'X' : 'o') :
                      (reveal && b->ship[r][c] ? '#' : '.');
            n = snprintf(out + pos, size - pos, "%c%s", ch, c == SIDE - 1 ? "\n" : " ");
            if (n < 0 || (size_t)n >= size - pos) return;
            pos += (size_t)n;
        }
    }
}
