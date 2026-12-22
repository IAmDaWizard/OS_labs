#include <zmq.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>
#include <poll.h>

extern char **environ;

enum { GET = 1, SET, STOP, HEART, BEAT, REPLY, READY };

enum { LIMIT = 512, KEY = 256 };

typedef struct {
    int type, seq, status;
    long long value;
    char key[KEY];
} Msg;

typedef struct Entry {
    char key[KEY];
    long long value;
    struct Entry *next;
} Entry;

typedef struct {
    int id, pid, warned;
    void *socket;
    long long last;
} Node;

typedef struct {
    int used, id, seq, type;
    long long deadline;
} Pending;

static Node nodes[LIMIT];
static Pending pending[1024];
static volatile sig_atomic_t stopping;
static void *ctx;
static const char *dir, *exe;
static int seq;

static long long ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long) t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void stop_signal(int sig) {
    (void) sig;
    stopping = 1;
}

static int number(const char *s, long long *v) {
    if (!s || !*s) return 0;
    char *end;
    errno = 0;
    *v = strtoll(s, &end, 10);
    return !errno && !*end;
}

static void *sock(int id, int bind_it) {
    char address[256];
    snprintf(address, sizeof address, "ipc://%s/n%d", dir, id);
    void *s = zmq_socket(ctx, ZMQ_PAIR);
    if (!s) return NULL;
    int linger = 0, timeout = 200;
    if (zmq_setsockopt(s,ZMQ_LINGER, &linger, sizeof linger) ||
        zmq_setsockopt(s,ZMQ_SNDTIMEO, &timeout, sizeof timeout) ||
        (bind_it ? zmq_bind(s, address) : zmq_connect(s, address))) {
        zmq_close(s);
        return NULL;
    }
    return s;
}

static int sendmsg1(void *s, Msg m) {
    return zmq_send(s, &m, sizeof m, 0) == (int) sizeof m;
}

static int recvmsg1(void *s, Msg *m) {
    return zmq_recv(s, m, sizeof *m,ZMQ_DONTWAIT) == (int) sizeof *m;
}

static int worker(int id) {
    void *s = sock(id, 1);
    if (!s) return 1;
    if (!sendmsg1(s, (Msg){.type = READY})) {
        zmq_close(s);
        return 1;
    }
    Entry *entries = NULL;
    long long period = 0, last = ms();
    while (!stopping) {
        long delay = 20;
        if (period && period < delay) delay = (long) period;
        zmq_pollitem_t item = {s, 0,ZMQ_POLLIN, 0};
        if (zmq_poll(&item, 1, delay) < 0 && errno != EINTR) break;
        Msg m;
        if ((item.revents & ZMQ_POLLIN) && recvmsg1(s, &m)) {
            if (m.type == STOP) break;
            if (m.type == HEART) {
                period = m.value;
                last = ms();
            } else {
                Entry *e = entries;
                while (e && strcmp(e->key, m.key)) e = e->next;
                m.status = 0;
                if (m.type == GET) {
                    if (e) m.value = e->value;
                    else m.status = 1;
                } else if (m.type == SET) {
                    if (!e) {
                        e = calloc(1, sizeof *e);
                        if (e) {
                            strcpy(e->key, m.key);
                            e->next = entries;
                            entries = e;
                        }
                    }
                    if (e) e->value = m.value;
                    else m.status = 2;
                } else continue;
                m.type = REPLY;
                if (!sendmsg1(s, m)) break;
            }
        }
        if (period && ms() - last >= period) {
            if (!sendmsg1(s, (Msg){.type = BEAT})) break;
            last = ms();
        }
    }
    while (entries) {
        Entry *e = entries;
        entries = e->next;
        free(e);
    }
    zmq_close(s);
    return 0;
}

static Node *find(int id) {
    for (int i = 0; i < LIMIT; i++) if (nodes[i].socket && nodes[i].id == id) return &nodes[i];
    return NULL;
}

static int running(Node *n) {
    if (n->pid <= 0) return 0;
    int status;
    pid_t result;
    do { result = waitpid(n->pid, &status, WNOHANG); } while (result < 0 && errno == EINTR);
    if (result == 0) return 1;
    n->pid = 0;
    return 0;
}

static void destroy(Node *n) {
    if (!n->socket) return;
    if (running(n)) {
        sendmsg1(n->socket, (Msg){.type = STOP});
        kill(n->pid,SIGTERM);
        while (waitpid(n->pid,NULL, 0) < 0 && errno == EINTR) {
        }
    }
    zmq_close(n->socket);
    char path[256];
    snprintf(path, sizeof path, "%s/n%d", dir, n->id);
    unlink(path);
    n->socket = NULL;
}

static int create(int id, long long period) {
    Node *n = NULL;
    for (int i = 0; i < LIMIT; i++) if (!nodes[i].socket) {
        n = &nodes[i];
        break;
    }
    if (!n) return 0;
    char idstr[32];
    snprintf(idstr, sizeof idstr, "%d", id);
    char *args[] = {(char *) exe, "--worker", (char *) dir, idstr,NULL};
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        execvp(exe, args);
        _exit(127);
    }
    void *s = sock(id, 0);
    if (!s) {
        kill(pid,SIGTERM);
        waitpid(pid,NULL, 0);
        return 0;
    }
    long long deadline = ms() + 5000;
    Msg m;
    int ready = 0;
    while (ms() < deadline && !stopping) {
        zmq_pollitem_t item = {s, 0,ZMQ_POLLIN, 0};
        if (zmq_poll(&item, 1, 20) > 0 && recvmsg1(s, &m) && m.type == READY) {
            ready = 1;
            break;
        }
        if (waitpid(pid,NULL,WNOHANG) == pid) {
            pid = 0;
            break;
        }
    }
    if (!ready) {
        zmq_close(s);
        if (pid) {
            kill(pid,SIGTERM);
            waitpid(pid,NULL, 0);
        }
        return 0;
    }
    *n = (Node){id, (int) pid, 0, s, ms()};
    if (period) sendmsg1(s, (Msg){.type = HEART, .value = period});
    printf("Ok: %d\n", (int) pid);
    return 1;
}

static long long period;

static void command(char *line) {
    char *save = NULL, *t[6];
    int count = 0;
    for (char *w = strtok_r(line, " \t\r\n", &save); w && count < 6; w = strtok_r(NULL, " \t\r\n", &save))
        t[count++] = w;
    if (!count) return;
    if (!strcmp(t[0], "quit") && count == 1) {
        stopping = 1;
        return;
    }
    long long id;
    if (!strcmp(t[0], "heartbit") && count == 2 && number(t[1], &id) && id > 0 && id <= INT_MAX) {
        period = id;
        for (int i = 0; i < LIMIT; i++)
            if (nodes[i].socket) {
                nodes[i].last = ms();
                nodes[i].warned = 0;
                if (!sendmsg1(nodes[i].socket, (Msg){.type = HEART, .value = id}))
                    fprintf(stderr, "Heartbeat configuration delivery failed\n");
            }
        puts("Ok");
        return;
    }
    if (count < 2 || !number(t[1], &id) || id < 0 || id > INT_MAX) {
        puts("Error: Invalid command or id");
        return;
    }
    Node *n = find((int) id);
    if (!strcmp(t[0], "create") && count == 3) {
        long long parent;
        if (!number(t[2], &parent) || parent != -1) {
            puts("Error: Parent not found");
            return;
        }
        if (n) {
            puts("Error: Already exists");
            return;
        }
        if (!create((int) id, period)) puts("Error: Cannot create node");
    } else if (!strcmp(t[0], "remove") && count == 2) {
        if (!n) puts("Error: Not found");
        else {
            int available = running(n);
            destroy(n);
            puts(available ? "Ok" : "Error: Node is unavailable");
        }
    } else if (!strcmp(t[0], "exec") && (count == 3 || count == 4)) {
        if (!n) {
            printf("Error:%lld: Not found\n", id);
            return;
        }
        if (!running(n)) {
            printf("Error:%lld: Node is unavailable\n", id);
            return;
        }
        size_t len = strlen(t[2]);
        int valid = len > 0 && len < KEY;
        for (size_t i = 0; i < len; i++) {
            char c = t[2][i];
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) valid = 0;
        }
        Msg m = {.type = count == 3 ? GET : SET, .seq = ++seq};
        if (!valid || (count == 4 && !number(t[3], &m.value))) {
            printf("Error:%lld: Invalid key or integer\n", id);
            return;
        }
        strcpy(m.key, t[2]);
        int slot = 0;
        while (slot < 1024 && pending[slot].used) slot++;
        if (slot == 1024 || !sendmsg1(n->socket, m)) {
            printf("Error:%lld: Node is unavailable\n", id);
            return;
        }
        pending[slot] = (Pending){1, (int) id, m.seq, m.type, ms() + 3000};
    } else puts("Error: Invalid command");
}

static int controller(void) {
    char line[4096];
    size_t len = 0;
    int eof = 0;
    while (!stopping) {
        zmq_pollitem_t items[LIMIT + 1];
        Node *map[LIMIT + 1];
        items[0] = (zmq_pollitem_t){NULL,STDIN_FILENO, eof ? 0 : ZMQ_POLLIN, 0};
        int count = 1;
        for (int i = 0; i < LIMIT; i++)
            if (nodes[i].socket) {
                items[count] = (zmq_pollitem_t){nodes[i].socket, 0,ZMQ_POLLIN, 0};
                map[count++] = &nodes[i];
            }
        if (zmq_poll(items + 1, count - 1, 0) < 0 && errno != EINTR) break;
        struct pollfd input = {STDIN_FILENO, eof ? 0 : POLLIN, 0};
        if (!eof && poll(&input, 1, 0) > 0 && (input.revents & (POLLIN | POLLHUP)))
            items[0].revents = ZMQ_POLLIN;
        for (int i = 1; i < count; i++)
            if (items[i].revents & ZMQ_POLLIN) {
                Msg m;
                if (!recvmsg1(items[i].socket, &m)) continue;
                Node *n = map[i];
                if (m.type == BEAT) {
                    n->last = ms();
                    n->warned = 0;
                } else if (m.type == REPLY)
                    for (int j = 0; j < 1024; j++)
                        if (pending[j].used && pending[j].seq == m.seq) {
                            Pending p = pending[j];
                            pending[j].used = 0;
                            if (m.status == 2) printf("Error:%d: System resource failure\n", p.id);
                            else if (p.type == SET) printf("Ok:%d\n", p.id);
                            else if (m.status == 1) printf("Ok:%d: '%s' not found\n", p.id, m.key);
                            else printf("Ok:%d: %lld\n", p.id, m.value);
                            break;
                        }
            }
        if (items[0].revents & ZMQ_POLLIN) {
            char buf[1024];
            ssize_t size = read(STDIN_FILENO, buf, sizeof buf);
            if (size <= 0) eof = 1;
            for (ssize_t i = 0; i < size; i++) {
                if (buf[i] == '\n') {
                    line[len] = 0;
                    command(line);
                    len = 0;
                } else if (len + 1 < sizeof line) line[len++] = buf[i];
            }
            if (eof && len) {
                line[len] = 0;
                command(line);
                len = 0;
            }
        }
        long long t = ms();
        for (int i = 0; i < LIMIT; i++)
            if (nodes[i].socket && period && !nodes[i].warned && t - nodes[i].last >= 4 * period) {
                printf("Heartbit: node %d is unavailable now\n", nodes[i].id);
                nodes[i].warned = 1;
            }
        int busy = 0;
        for (int i = 0; i < 1024; i++)
            if (pending[i].used) {
                if (t >= pending[i].deadline) {
                    printf("Error:%d: Node is unavailable\n", pending[i].id);
                    pending[i].used = 0;
                } else busy = 1;
            }
        if (eof && !busy) break;
        struct timespec pause = {0, 1000000};
        nanosleep(&pause, NULL);
    }
    for (int i = 0; i < LIMIT; i++) destroy(&nodes[i]);
    return 0;
}

int main(int argc, char **argv) {
    signal(SIGTERM, stop_signal);
    signal(SIGINT, stop_signal);
    setvbuf(stdout,NULL,_IONBF, 0);
    exe = argv[0];
    int child = argc == 4 && !strcmp(argv[1], "--worker");
    char temp[] = "/tmp/os-complex-XXXXXX";
    dir = child ? argv[2] : mkdtemp(temp);
    if (!dir) return 1;
    ctx = zmq_ctx_new();
    if (!ctx) return 1;
    int rc = child ? worker(atoi(argv[3])) : controller();
    zmq_ctx_term(ctx);
    if (!child) rmdir(dir);
    return rc;
}
