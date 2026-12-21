#include <stdio.h>
#include "../include/parent.h"
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>

static int checked_close(int fd) {
    if (close(fd) == -1) {
        perror("close");
        return -1;
    }
    return 0;
}

int parent(void) {
    char *string = NULL;
    size_t len = 0;
    const ssize_t count = getline(&string, &len, stdin);

    if (count == -1) {
        if (ferror(stdin)) perror("getline");
        free(string);
        return -1;
    }

    if (string[count - 1] == '\n') string[count - 1] = '\0';

    int desc = open(string, O_RDONLY);
    free(string);

    if (desc == -1) {
        perror("open");
        return -1;
    }

    int arr[2];

    if (pipe(arr) == -1) {
        perror("pipe");
        checked_close(desc);
        return -1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        checked_close(arr[0]);
        checked_close(arr[1]);
        checked_close(desc);
        return -1;
    }

    if (pid == 0) {
        if (checked_close(arr[0]) == -1) _exit(EXIT_FAILURE);

        if (dup2(desc, STDIN_FILENO) == -1) {
            perror("dup2 stdin");
            checked_close(arr[1]);
            checked_close(desc);
            _exit(EXIT_FAILURE);
        }

        if (desc != STDIN_FILENO &&
            checked_close(desc) == -1) _exit(EXIT_FAILURE);

        if (dup2(arr[1], STDOUT_FILENO) == -1) {
            perror("dup2 stdout");
            checked_close(arr[1]);
            _exit(EXIT_FAILURE);
        }

        if (arr[1] != STDOUT_FILENO &&
            checked_close(arr[1]) == -1) _exit(EXIT_FAILURE);

        execl("./child", "child", (char *)NULL);
        perror("execl");
        _exit(EXIT_FAILURE);
    }

    int result = 0;

    if (checked_close(arr[1]) == -1) result = -1;
    if (checked_close(desc) == -1) result = -1;

    char buffer[256];
    ssize_t bytes;

    while (result == 0) {
        bytes = read(arr[0], buffer, sizeof(buffer));

        if (bytes == 0) break;

        if (bytes == -1) {
            if (errno == EINTR) continue;
            perror("read");
            result = -1;
            break;
        }

        ssize_t written = 0;

        while (written < bytes) {
            ssize_t n = write(STDOUT_FILENO,
                              buffer + written,
                              bytes - written);

            if (n == -1) {
                if (errno == EINTR) continue;
                perror("write");
                result = -1;
                break;
            }

            if (n == 0) {
                fprintf(stderr, "write returned zero\n");
                result = -1;
                break;
            }

            written += n;
        }
    }

    if (checked_close(arr[0]) == -1) result = -1;

    int status;
    pid_t waited;

    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1) {
        perror("waitpid");
        return -1;
    }

    if (!WIFEXITED(status)) {
        fprintf(stderr, "Child terminated abnormally\n");
        return -1;
    }

    if (WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Child exited with code %d\n",
                WEXITSTATUS(status));
        return -1;
    }

    return result;
}

int main(void) {
    return parent() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}