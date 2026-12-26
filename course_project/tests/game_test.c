#include "game.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void) {
    Board b = {0};
    int r, c;
    assert(parse_cell("A1", &r, &c) && r == 0 && c == 0);
    assert(parse_cell("j10", &r, &c) && r == 9 && c == 9);
    assert(!parse_cell("A11", &r, &c));
    assert(!parse_cell("K1", &r, &c));
    assert(board_place(&b, 0, 0, 4, 0));
    assert(!board_place(&b, 1, 1, 1, 0));
    assert(!board_place(&b, 9, 9, 2, 1));
    assert(board_shoot(&b, 0, 0) == 1);
    assert(board_shoot(&b, 0, 0) == -1);
    assert(board_shoot(&b, 3, 3) == 0);
    assert(board_shoot(&b, 0, 1) == 1);
    assert(board_shoot(&b, 0, 2) == 1);
    assert(board_shoot(&b, 0, 3) == 2);
    for (int k = 0; k < 100; k++) {
        assert(board_auto(&b));
        assert(b.remaining == 20);
        int cells = 0;
        for (int y = 0; y < SIDE; y++)
            for (int x = 0; x < SIDE; x++) cells += b.ship[y][x] != 0;
        assert(cells == 20);
    }
    puts("Game tests passed.");
    return 0;
}
