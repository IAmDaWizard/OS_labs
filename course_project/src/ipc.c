#define _POSIX_C_SOURCE 200809L
#include "protocol.h"
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>

int bus_path(char *out, unsigned long size, const char *suffix) {
    int n = snprintf(out, size, "/tmp/battleship-%lu%s", (unsigned long)getuid(), suffix);
    return n >= 0 && (unsigned long)n < size ? 0 : -1;
}
static int lock_op(int fd, short type) {
    struct flock lock = {0};
    lock.l_type = type;
    lock.l_whence = SEEK_SET;
    int rc;
    do { rc = fcntl(fd, F_SETLKW, &lock); } while (rc < 0 && errno == EINTR);
    return rc;
}
int bus_lock(int fd) { return lock_op(fd, F_WRLCK); }
int bus_unlock(int fd) { return lock_op(fd, F_UNLCK); }
void pause_ms(unsigned ms) {
    struct timespec t = {(time_t)(ms / 1000), (long)(ms % 1000) * 1000000L};
    while (nanosleep(&t, &t) < 0 && errno == EINTR) {}
}
