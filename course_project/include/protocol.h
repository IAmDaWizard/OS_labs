#ifndef PROTOCOL_H
#define PROTOCOL_H
#include <stdint.h>
#include <sys/types.h>
#define BS_CLIENTS 32
#define BS_NAME 32
#define BS_TEXT 2048
#define BS_MAGIC 0x42533136u
enum { SLOT_FREE, SLOT_REQUEST, SLOT_RESPONSE, SLOT_IDLE };
typedef struct {
    int state;
    pid_t pid;
    char request[BS_TEXT];
    char response[BS_TEXT];
} Slot;
typedef struct {
    uint32_t magic;
    pid_t server_pid;
    Slot slots[BS_CLIENTS];
} Bus;
int bus_path(char *out, unsigned long size, const char *suffix);
int bus_lock(int fd);
int bus_unlock(int fd);
void pause_ms(unsigned ms);
#endif
