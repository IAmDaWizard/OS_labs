#include "contracts.h"
#include <stdio.h>

int main(void) {
    int command;
    float A, B, e;
    while (scanf("%d", &command) == 1) {
        if (command == 1) {
            if (scanf("%f %f %f", &A, &B, &e) != 3) return 1;
            printf("%f\n", SinIntegral(A, B, e));
        } else if (command == 2) {
            if (scanf("%f %f", &A, &B) != 2) return 1;
            printf("%f\n", Square(A, B));
        } else {
            printf("Invalid command!\n");
        }
    }
    return 0;
}
