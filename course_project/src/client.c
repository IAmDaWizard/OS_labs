#define _POSIX_C_SOURCE 200809L
#include "protocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/stat.h>

static Bus *bus;
static int fd = -1, slot = -1;
static pid_t server;
static int logged;
static int alive(void) { return kill(server, 0) == 0 || errno == EPERM; }
static int request(const char *line, char *reply) {
    if (bus_lock(fd)) return 0;
    Slot *s = &bus->slots[slot];
    if (bus->magic != BS_MAGIC || bus->server_pid != server || s->pid != getpid() ||
        s->state != SLOT_IDLE) { bus_unlock(fd); return 0; }
    snprintf(s->request, sizeof s->request, "%s", line);
    s->state = SLOT_REQUEST;
    bus_unlock(fd);
    for (int i = 0; i < 1000; i++) {
        if (bus_lock(fd)) return 0;
        if (bus->magic != BS_MAGIC || bus->server_pid != server || s->pid != getpid()) {
            bus_unlock(fd); return 0;
        }
        if (s->state == SLOT_RESPONSE) {
            snprintf(reply, BS_TEXT, "%s", s->response);
            s->state = SLOT_IDLE; bus_unlock(fd); return 1;
        }
        bus_unlock(fd);
        if (!alive()) return 0;
        pause_ms(10);
    }
    return 0;
}
static void release(void) {
    if (slot >= 0 && !bus_lock(fd)) {
        Slot *s = &bus->slots[slot];
        if (bus->server_pid == server && s->pid == getpid()) memset(s, 0, sizeof *s);
        bus_unlock(fd);
    }
}
static void help(void) {
    puts("Commands: invite LOGIN | invites | accept LOGIN | decline LOGIN | create NAME | join NAME");
    puts("          list | show | shot A1 | stats | leave | help | quit");
    puts("Boards: # ship, X hit, o miss, . unknown. Fleets are placed automatically.");
}
static int wait_for_input(void) {
    if (!isatty(STDIN_FILENO)) return 1;
    struct pollfd input = {STDIN_FILENO, POLLIN, 0};
    for (;;) {
        int rc = poll(&input, 1, 500);
        if (rc > 0) return 1;
        if (rc < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        char notice[BS_TEXT];
        if (!request("notifications", notice)) return 0;
        if (notice[0]) {
            printf("\r\n%s\n> ", notice);
            fflush(stdout);
        }
    }
}
int main(void) {
    char path[128], login[BS_NAME], line[BS_TEXT], reply[BS_TEXT];
    if (bus_path(path, sizeof path, ".map")) return 1;
    if (isatty(STDIN_FILENO)) setvbuf(stdin, NULL, _IONBF, 0);
    fd = open(path, O_RDWR | O_NOFOLLOW);
    if (fd < 0) { perror("Start server first"); return 1; }
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != getuid() ||
        (st.st_mode & 077) || st.st_size != sizeof(Bus)) {
        fprintf(stderr, "Invalid mapping file.\n"); close(fd); return 1;
    }
    bus = mmap(NULL, sizeof *bus, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (bus == MAP_FAILED) { perror("mmap"); close(fd); return 1; }
    printf("Login: "); fflush(stdout);
    if (!fgets(login, sizeof login, stdin)) goto fail;
    login[strcspn(login, "\r\n")] = 0;
    if (!strchr(login, '\n') && strlen(login) == BS_NAME - 1) {
        int c = getchar(); if (c != '\n' && c != EOF) { fprintf(stderr, "Login too long.\n"); goto fail; }
    }
    if (bus_lock(fd)) goto fail;
    server = bus->server_pid;
    if (bus->magic == BS_MAGIC && server > 0 && alive()) {
        for (int i = 0; i < BS_CLIENTS; i++) if (bus->slots[i].state == SLOT_FREE) {
            slot = i; bus->slots[i].pid = getpid(); bus->slots[i].state = SLOT_IDLE; break;
        }
    }
    bus_unlock(fd);
    if (slot < 0) { fprintf(stderr, "Server unavailable or full.\n"); goto fail; }
    snprintf(line, sizeof line, "login %s", login);
    if (!request(line, reply)) { logged = 1; fprintf(stderr, "Server unavailable.\n"); goto fail; }
    puts(reply);
    if (strncmp(reply, "Logged in as ", 13)) goto fail;
    logged = 1;
    help();
    while (1) {
        printf("> "); fflush(stdout);
        if (!wait_for_input()) break;
        if (!fgets(line, sizeof line, stdin)) break;
        if (!strchr(line, '\n') && !feof(stdin)) {
            int c; while ((c = getchar()) != '\n' && c != EOF) {}
            puts("Command too long."); continue;
        }
        line[strcspn(line, "\r\n")] = 0;
        if (!strcmp(line, "help")) { help(); continue; }
        if (!line[0]) continue;
        if (!request(line, reply)) { fprintf(stderr, "Server unavailable.\n"); goto fail; }
        puts(reply);
        if (!strcmp(line, "quit")) { logged = 0; break; }
    }
    if (logged && request("quit", reply)) logged = 0;
    if (!logged) release();
    munmap(bus, sizeof *bus); close(fd); return 0;
fail:
    if (!logged) release();
    munmap(bus, sizeof *bus); close(fd); return 1;
}
