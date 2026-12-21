#include "../include/child.h"
#include <stdio.h>
#include <stdlib.h>

int child(void) {
    char *string = NULL;
    size_t size = 0;
    while (getline(&string, &size, stdin) != -1) {
        const char *ptr = string;
        char *end;
        long sum = 0;
        while (1) {
            const long number = strtol(ptr, &end, 10);
            if (ptr == end) break;
            sum += number;
            ptr = end;
        }
        if (fprintf(stdout, "%ld\n", sum) < 0) {
            perror("fprintf");
            free(string);
            return -1;
        }
    }
    free(string);
    if (ferror(stdin)) {
        perror("getline");
        return -1;
    }
    if (fflush(stdout) == EOF) {
        perror("fflush");
        return -1;
    }
    return 0;
}

int main(void) {
    return child() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
