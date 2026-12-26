#define _POSIX_C_SOURCE 200809L
#include "protocol.h"
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>

#define GAMES 32
#define RECORDS 1024
typedef struct { char name[BS_NAME]; int wins, losses; } Record;
typedef struct { int record, game; } Player;
typedef struct {
    char name[BS_NAME];
    int used, p[2], turn;
    Board boards[2];
} Game;
static Record records[RECORDS];
static Player players[BS_CLIENTS];
static Game games[GAMES];
/* 0: absent, 1: unread, 2: read. Indexed by sender and recipient. */
static unsigned char invites[BS_CLIENTS][BS_CLIENTS];
static unsigned long invite_game_id;
static int nr;
static volatile sig_atomic_t running = 1;
static const char *stats_path;
static int locate(const char *name);
static void stop(int sig) { (void)sig; running = 0; }
static int valid_name(const char *s) {
    size_t n = strlen(s);
    if (!n || n >= BS_NAME) return 0;
    for (size_t i = 0; i < n; i++)
        if (!isalnum((unsigned char)s[i]) && s[i] != '_' && s[i] != '-') return 0;
    return 1;
}
static int record_for(const char *name) {
    for (int i = 0; i < nr; i++) if (!strcmp(records[i].name, name)) return i;
    if (nr == RECORDS) return -1;
    snprintf(records[nr].name, BS_NAME, "%s", name);
    return nr++;
}
static void load_stats(void) {
    FILE *f = fopen(stats_path, "r");
    if (!f) return;
    char name[BS_NAME], line[128];
    int w, l;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%31s %d %d", name, &w, &l) == 3 &&
            valid_name(name) && w >= 0 && l >= 0 && nr < RECORDS) {
            int i = record_for(name);
            if (i >= 0) { records[i].wins = w; records[i].losses = l; }
        }
    fclose(f);
}
static void save_stats(void) {
    size_t n = strlen(stats_path) + 16;
    char *tmp = malloc(n);
    if (!tmp) return;
    snprintf(tmp, n, "%s.XXXXXX", stats_path);
    int fd = mkstemp(tmp);
    if (fd < 0) { perror("statistics temporary file"); free(tmp); return; }
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(tmp); free(tmp); return; }
    int ok = 1;
    for (int i = 0; i < nr; i++)
        if (fprintf(f, "%s %d %d\n", records[i].name, records[i].wins, records[i].losses) < 0) ok = 0;
    if (fflush(f) || fsync(fd)) ok = 0;
    if (fclose(f)) ok = 0;
    if (!ok || rename(tmp, stats_path)) { perror("save statistics"); unlink(tmp); }
    free(tmp);
}
static void finish(int g, int winner) {
    Game *a = &games[g];
    int loser = 1 - winner;
    int w = players[a->p[winner]].record, l = players[a->p[loser]].record;
    if (w >= 0 && l >= 0) {
        if (records[w].wins < 2147483647) records[w].wins++;
        if (records[l].losses < 2147483647) records[l].losses++;
        save_stats();
    }
    players[a->p[0]].game = -1;
    players[a->p[1]].game = -1;
    memset(a, 0, sizeof *a);
}
static void leave_game(int p) {
    int g = players[p].game;
    if (g < 0) return;
    Game *a = &games[g];
    if (a->p[1] >= 0) finish(g, a->p[0] == p ? 1 : 0);
    else { memset(a, 0, sizeof *a); players[p].game = -1; }
}
static void reset_player(int p) {
    if (players[p].record >= 0) leave_game(p);
    for (int i = 0; i < BS_CLIENTS; i++) {
        invites[p][i] = 0;
        invites[i][p] = 0;
    }
    players[p].record = -1;
    players[p].game = -1;
}
static void clear_invites(int p) {
    for (int i = 0; i < BS_CLIENTS; i++) {
        invites[p][i] = 0;
        invites[i][p] = 0;
    }
}
static int player_by_name(const char *name) {
    for (int i = 0; i < BS_CLIENTS; i++)
        if (players[i].record >= 0 && !strcmp(records[players[i].record].name, name))
            return i;
    return -1;
}
static int start_invited_game(int sender, int recipient) {
    int i;
    for (i = 0; i < GAMES && games[i].used; i++) {}
    if (i == GAMES) return 0;
    Game *a = &games[i];
    memset(a, 0, sizeof *a);
    if (!board_auto(&a->boards[0]) || !board_auto(&a->boards[1])) return 0;
    do {
        snprintf(a->name, sizeof a->name, "invite_%lu", ++invite_game_id);
    } while (locate(a->name) >= 0);
    a->used = 1; a->p[0] = sender; a->p[1] = recipient; a->turn = 0;
    players[sender].game = players[recipient].game = i;
    clear_invites(sender); clear_invites(recipient);
    return 1;
}
static int locate(const char *name) {
    for (int i = 0; i < GAMES; i++)
        if (games[i].used && !strcmp(games[i].name, name)) return i;
    return -1;
}
static void dispatch(int p, const char *request, char *out) {
    char cmd[32] = "", arg[BS_NAME] = "", extra[2] = "";
    int fields = sscanf(request, "%31s %31s %1s", cmd, arg, extra);
    out[0] = 0;
    if (fields < 1 || fields > 2) { snprintf(out, BS_TEXT, "Invalid command."); return; }
    if (players[p].record < 0) {
        if (strcmp(cmd, "login") || fields != 2 || !valid_name(arg)) {
            snprintf(out, BS_TEXT, "Invalid login (1-31 letters, digits, _ or -)."); return;
        }
        for (int i = 0; i < BS_CLIENTS; i++)
            if (players[i].record >= 0 && !strcmp(records[players[i].record].name, arg)) {
                snprintf(out, BS_TEXT, "Login already connected."); return;
            }
        int r = record_for(arg);
        if (r < 0) { snprintf(out, BS_TEXT, "Statistics storage full."); return; }
        players[p].record = r; players[p].game = -1;
        snprintf(out, BS_TEXT, "Logged in as %s.", arg); return;
    }
    int g = players[p].game;
    if (!strcmp(cmd, "stats") && fields == 1) {
        Record *r = &records[players[p].record];
        snprintf(out, BS_TEXT, "%s: wins=%d losses=%d", r->name, r->wins, r->losses);
    } else if (!strcmp(cmd, "invite") && fields == 2) {
        int q = player_by_name(arg);
        if (g >= 0) snprintf(out, BS_TEXT, "Leave your current game first.");
        else if (q < 0 || q == p) snprintf(out, BS_TEXT, "Player unavailable.");
        else if (players[q].game >= 0) snprintf(out, BS_TEXT, "Player is in a game.");
        else if (invites[p][q]) snprintf(out, BS_TEXT, "Invitation already pending.");
        else {
            invites[p][q] = 1;
            snprintf(out, BS_TEXT, "Invitation sent to %s.", arg);
        }
    } else if ((!strcmp(cmd, "invites") || !strcmp(cmd, "notifications")) && fields == 1) {
        int unread = !strcmp(cmd, "notifications");
        size_t pos = 0;
        for (int i = 0; i < BS_CLIENTS; i++) {
            if (!invites[i][p] || (unread && invites[i][p] != 1)) continue;
            int n = unread
                ? snprintf(out, BS_TEXT, "Invitation from %s. Use accept %s or decline %s.",
                           records[players[i].record].name, records[players[i].record].name,
                           records[players[i].record].name)
                : snprintf(out + pos, BS_TEXT - pos, "%s%s", pos ? " " : "Invitations from: ",
                           records[players[i].record].name);
            if (n < 0 || (size_t)n >= BS_TEXT - pos) break;
            pos += (size_t)n;
            if (unread) { invites[i][p] = 2; break; }
        }
        if (!pos && !unread) snprintf(out, BS_TEXT, "No pending invitations.");
    } else if ((!strcmp(cmd, "accept") || !strcmp(cmd, "decline")) && fields == 2) {
        int q = player_by_name(arg);
        if (q < 0 || !invites[q][p]) snprintf(out, BS_TEXT, "Invitation not found.");
        else if (!strcmp(cmd, "decline")) {
            invites[q][p] = 0;
            snprintf(out, BS_TEXT, "Invitation declined.");
        } else if (g >= 0 || players[q].game >= 0) {
            snprintf(out, BS_TEXT, "Player is in a game.");
        } else if (!start_invited_game(q, p)) {
            snprintf(out, BS_TEXT, "Could not start game.");
        } else snprintf(out, BS_TEXT, "Game started. Creator fires first.");
    } else if (!strcmp(cmd, "create") && fields == 2) {
        if (g >= 0) snprintf(out, BS_TEXT, "Leave your current game first.");
        else if (!valid_name(arg) || locate(arg) >= 0) snprintf(out, BS_TEXT, "Invalid or duplicate game name.");
        else {
            int i;
            for (i = 0; i < GAMES && games[i].used; i++) {}
            if (i == GAMES) { snprintf(out, BS_TEXT, "Game limit reached."); return; }
            Game *a = &games[i];
            memset(a, 0, sizeof *a);
            if (!board_auto(&a->boards[0])) { snprintf(out, BS_TEXT, "Fleet placement failed."); return; }
            a->used = 1; a->p[0] = p; a->p[1] = -1;
            snprintf(a->name, BS_NAME, "%s", arg);
            players[p].game = i;
            clear_invites(p);
            snprintf(out, BS_TEXT, "Game %s created. Waiting for opponent.", arg);
        }
    } else if (!strcmp(cmd, "join") && fields == 2) {
        int i = locate(arg);
        if (g >= 0) snprintf(out, BS_TEXT, "Leave your current game first.");
        else if (i < 0 || games[i].p[1] >= 0) snprintf(out, BS_TEXT, "Game unavailable.");
        else {
            Game *a = &games[i];
            if (!board_auto(&a->boards[1])) { snprintf(out, BS_TEXT, "Fleet placement failed."); return; }
            a->p[1] = p; a->turn = 0; players[p].game = i;
            clear_invites(p);
            snprintf(out, BS_TEXT, "Game started. Creator fires first.");
        }
    } else if (!strcmp(cmd, "list") && fields == 1) {
        size_t pos = 0;
        for (int i = 0; i < GAMES; i++) if (games[i].used && games[i].p[1] < 0) {
            int n = snprintf(out + pos, BS_TEXT - pos, "%s\n", games[i].name);
            if (n < 0 || (size_t)n >= BS_TEXT - pos) break;
            pos += (size_t)n;
        }
        if (!pos) snprintf(out, BS_TEXT, "No waiting games.");
    } else if (!strcmp(cmd, "show") && fields == 1) {
        if (g < 0) { snprintf(out, BS_TEXT, "No current game."); return; }
        Game *a = &games[g]; int side = a->p[0] == p ? 0 : 1;
        char own[512], enemy[512];
        board_view(&a->boards[side], 1, own, sizeof own);
        if (a->p[1] < 0) { snprintf(out, BS_TEXT, "Waiting for opponent.\nOwn board:\n%s", own); return; }
        board_view(&a->boards[1-side], 0, enemy, sizeof enemy);
        snprintf(out, BS_TEXT, "%s\nOwn board:\n%sEnemy board:\n%s",
                 a->turn == side ? "Your turn." : "Opponent's turn.", own, enemy);
    } else if (!strcmp(cmd, "shot") && fields == 2) {
        int r, c;
        if (g < 0 || games[g].p[1] < 0) { snprintf(out, BS_TEXT, "No active game."); return; }
        Game *a = &games[g]; int side = a->p[0] == p ? 0 : 1;
        if (a->turn != side) { snprintf(out, BS_TEXT, "Wait for your turn."); return; }
        if (!parse_cell(arg, &r, &c)) { snprintf(out, BS_TEXT, "Invalid cell. Use A1..J10."); return; }
        int result = board_shoot(&a->boards[1-side], r, c);
        if (result < 0) snprintf(out, BS_TEXT, "Cell already targeted.");
        else if (result == 2) { finish(g, side); snprintf(out, BS_TEXT, "Victory! Game finished."); }
        else { if (!result) a->turn = 1-side; snprintf(out, BS_TEXT, "%s", result ? "Hit. Shoot again." : "Miss."); }
    } else if (!strcmp(cmd, "leave") && fields == 1) {
        if (g < 0) snprintf(out, BS_TEXT, "No current game.");
        else { leave_game(p); snprintf(out, BS_TEXT, "Left game."); }
    } else if (!strcmp(cmd, "quit") && fields == 1) {
        reset_player(p); snprintf(out, BS_TEXT, "Bye.");
    } else snprintf(out, BS_TEXT, "Unknown command. Type help.");
}
static int safe_open(const char *path, int flags) {
    int fd = open(path, flags | O_NOFOLLOW, 0600);
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077)) {
        close(fd); errno = EPERM; return -1;
    }
    return fd;
}
int main(int argc, char **argv) {
    stats_path = argc > 1 ? argv[1] : "battleship.stats";
    char path[128], lockpath[128];
    if (bus_path(path, sizeof path, ".map") || bus_path(lockpath, sizeof lockpath, ".lock")) return 1;
    int lockfd = safe_open(lockpath, O_RDWR | O_CREAT);
    if (lockfd < 0) { perror("server lock"); return 1; }
    struct flock lk = {0}; lk.l_type = F_WRLCK; lk.l_whence = SEEK_SET;
    if (fcntl(lockfd, F_SETLK, &lk) < 0) { fprintf(stderr, "Server already running or lock unavailable.\n"); close(lockfd); return 1; }
    int fd = safe_open(path, O_RDWR | O_CREAT);
    if (fd < 0 || ftruncate(fd, sizeof(Bus))) { perror("mapping file"); if (fd >= 0) close(fd); close(lockfd); return 1; }
    Bus *bus = mmap(NULL, sizeof(Bus), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (bus == MAP_FAILED) { perror("mmap"); close(fd); close(lockfd); return 1; }
    if (bus_lock(fd)) { perror("lock"); munmap(bus, sizeof *bus); close(fd); close(lockfd); return 1; }
    memset(bus, 0, sizeof *bus);
    bus->server_pid = getpid(); bus->magic = BS_MAGIC;
    bus_unlock(fd);
    for (int i = 0; i < BS_CLIENTS; i++) players[i].record = players[i].game = -1;
    load_stats(); srand((unsigned)getpid());
    struct sigaction sa = {0}; sa.sa_handler = stop; sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL); sigaction(SIGTERM, &sa, NULL);
    printf("Battleship server ready. Statistics: %s\n", stats_path); fflush(stdout);
    while (running) {
        if (bus_lock(fd)) { perror("lock"); break; }
        for (int i = 0; i < BS_CLIENTS; i++) {
            Slot *s = &bus->slots[i];
            if (s->state == SLOT_FREE) continue;
            if (kill(s->pid, 0) < 0 && errno == ESRCH) {
                reset_player(i); memset(s, 0, sizeof *s); continue;
            }
            if (s->state == SLOT_REQUEST) {
                dispatch(i, s->request, s->response);
                s->state = SLOT_RESPONSE;
            }
        }
        bus_unlock(fd); pause_ms(10);
    }
    if (!bus_lock(fd)) { bus->magic = 0; bus_unlock(fd); }
    munmap(bus, sizeof *bus); close(fd); unlink(path);
    close(lockfd);
    return 0;
}
