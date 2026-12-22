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
enum { GET=1, SET, STOP, HEART, BEAT, REPLY, READY, REWIRE };
enum { LIMIT=128, KEY=256, SLOTS=1024, TIMEOUT=5000 };
typedef struct {
    int type, seq, status, id, parent, depth, pos;
    int path[LIMIT];
    long long value;
    char key[KEY];
} Msg;
typedef struct Entry { char key[KEY]; long long value; struct Entry *next; } Entry;
typedef struct { int used, id, seq, type; long long deadline; } Pending;
typedef struct { int used, id, pid, parent, warned; long long last; } Node;
typedef struct { int id; void *socket; } Link;
static Node nodes[LIMIT];
static Pending pending[SLOTS];
static Link links[LIMIT+1];
static int link_count, sequence;
static volatile sig_atomic_t stopping;
static void *ctx, *inbox;
static const char *dir, *exe;
static long long period;

static long long ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) return 0;
    return (long long)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void on_signal(int s) { (void)s; stopping=1; }
static int number(const char *s,long long *v) {
    if (!s || !*s) return 0;
    char *end; errno=0; *v=strtoll(s,&end,10);
    return !errno && !*end;
}
static void address(char *buf,size_t size,int id) {
    snprintf(buf,size,"ipc://%s/n%d",dir,id);
}
static void *open_socket(int type,int id,int bind_it) {
    char addr[256]; address(addr,sizeof addr,id);
    void *s=zmq_socket(ctx,type);
    if (!s) return NULL;
    int linger=0, timeout=100;
    if (zmq_setsockopt(s,ZMQ_LINGER,&linger,sizeof linger) ||
        zmq_setsockopt(s,ZMQ_SNDTIMEO,&timeout,sizeof timeout) ||
        (bind_it?zmq_bind(s,addr):zmq_connect(s,addr))) {
        zmq_close(s); return NULL;
    }
    return s;
}
static void *out(int id) {
    for (int i=0;i<link_count;i++) if (links[i].id==id) return links[i].socket;
    if (link_count==LIMIT+1) return NULL;
    void *s=open_socket(ZMQ_PUSH,id,0);
    if (s) links[link_count++]=(Link){id,s};
    return s;
}
static void close_links(void) {
    for (int i=0;i<link_count;i++) zmq_close(links[i].socket);
}
static int send_to(int id,const Msg *m) {
    void *s=out(id);
    return s && zmq_send(s,m,sizeof *m,0)==(int)sizeof *m;
}
static int receive(void *s,Msg *m) {
    return zmq_recv(s,m,sizeof *m,ZMQ_DONTWAIT)==(int)sizeof *m;
}
static Node *find(int id) {
    for (int i=0;i<LIMIT;i++) if (nodes[i].used && nodes[i].id==id) return &nodes[i];
    return NULL;
}
static int running(Node *n) {
    if (n->pid<=0) return 0;
    int status; pid_t p;
    do { p=waitpid(n->pid,&status,WNOHANG); } while (p<0 && errno==EINTR);
    if (!p) return 1;
    n->pid=0; return 0;
}
static void terminate(Node *n) {
    if (!running(n)) return;
    if (kill(n->pid,SIGTERM) && errno!=ESRCH) perror("kill SIGTERM");
    long long deadline=ms()+1000;
    while (running(n) && ms()<deadline) {
        struct timespec t={0,10000000}; nanosleep(&t,NULL);
    }
    if (running(n)) {
        if (kill(n->pid,SIGKILL) && errno!=ESRCH) perror("kill SIGKILL");
        deadline=ms()+1000;
        while (running(n) && ms()<deadline) {
            struct timespec t={0,10000000}; nanosleep(&t,NULL);
        }
        if (n->pid>0) fprintf(stderr,"Process %d did not exit\n",n->pid);
    }
}
static int route(Msg *m,int target) {
    int reverse[LIMIT], count=0;
    while (target!=-1 && count<LIMIT) {
        Node *n=find(target);
        if (!n) return 0;
        reverse[count++]=target; target=n->parent;
    }
    if (target!=-1 || !count) return 0;
    m->depth=count; m->pos=0;
    for (int i=0;i<count;i++) m->path[i]=reverse[count-1-i];
    return send_to(m->path[0],m);
}
static int worker(int id,int parent) {
    void *s=open_socket(ZMQ_PULL,id,1);
    if (!s || !out(parent)) { if (s) zmq_close(s); return 1; }
    Msg ready={.type=READY,.id=id};
    if (!send_to(parent,&ready)) { zmq_close(s); close_links(); return 1; }
    Entry *entries=NULL;
    long long interval=0,last=ms();
    while (!stopping) {
        zmq_pollitem_t item={s,0,ZMQ_POLLIN,0};
        long delay=interval && interval<20?(long)interval:20;
        if (zmq_poll(&item,1,delay)<0 && errno!=EINTR) break;
        Msg m;
        if ((item.revents & ZMQ_POLLIN) && receive(s,&m)) {
            if (m.type==READY || m.type==REPLY || m.type==BEAT) {
                if (!send_to(parent,&m)) fprintf(stderr,"Upstream delivery failed\n");
                continue;
            }
            if (m.pos<0 || m.pos>=m.depth || m.depth>LIMIT || m.path[m.pos]!=id) continue;
            if (m.pos+1<m.depth) {
                m.pos++;
                if (!send_to(m.path[m.pos],&m)) {
                    m.type=REPLY; m.status=3; send_to(parent,&m);
                }
                continue;
            }
            if (m.type==STOP) break;
            if (m.type==HEART) { interval=m.value; last=ms(); }
            else if (m.type==REWIRE) {
                int new_parent=m.parent;
                if (out(new_parent)) parent=new_parent; else m.status=2;
                m.type=REPLY; send_to(parent,&m);
            } else if (m.type==GET || m.type==SET) {
                Entry *e=entries;
                while (e && strcmp(e->key,m.key)) e=e->next;
                m.status=0;
                if (m.type==GET) { if (e) m.value=e->value; else m.status=1; }
                else {
                    if (!e) {
                        e=calloc(1,sizeof *e);
                        if (e) { strcpy(e->key,m.key); e->next=entries; entries=e; }
                    }
                    if (e) e->value=m.value; else m.status=2;
                }
                m.type=REPLY;
                if (!send_to(parent,&m)) fprintf(stderr,"Reply delivery failed\n");
            }
        }
        if (interval && ms()-last>=interval) {
            Msg beat={.type=BEAT,.id=id};
            if (!send_to(parent,&beat)) fprintf(stderr,"Heartbeat delivery failed\n");
            last=ms();
        }
    }
    while (entries) { Entry *e=entries; entries=e->next; free(e); }
    zmq_close(s); close_links(); return 0;
}
static void dispatch(Msg *m) {
    if (m->type==BEAT) {
        Node *n=find(m->id);
        if (n) { n->last=ms(); n->warned=0; }
    } else if (m->type==REPLY) {
        for (int i=0;i<SLOTS;i++) if (pending[i].used && pending[i].seq==m->seq) {
            Pending p=pending[i]; pending[i].used=0;
            if (m->status>=2) printf("Error:%d: Node is unavailable\n",p.id);
            else if (p.type==SET) printf("Ok:%d\n",p.id);
            else if (m->status==1) printf("Ok:%d: '%s' not found\n",p.id,m->key);
            else printf("Ok:%d: %lld\n",p.id,m->value);
            break;
        }
    }
}
static void drain(void) {
    Msg m; while (receive(inbox,&m)) dispatch(&m);
}
static int control(int id,Msg m) {
    m.seq=++sequence;
    if (!route(&m,id)) return 0;
    long long end=ms()+TIMEOUT;
    while (!stopping && ms()<end) {
        zmq_pollitem_t item={inbox,0,ZMQ_POLLIN,0};
        if (zmq_poll(&item,1,10)<0 && errno!=EINTR) return 0;
        Msg reply;
        while (receive(inbox,&reply)) {
            if (reply.type==REPLY && reply.seq==m.seq) return reply.status==0;
            dispatch(&reply);
        }
    }
    return 0;
}
static int create_node(int id,int parent) {
    Node *slot=NULL, *child=NULL;
    for (int i=0;i<LIMIT;i++) {
        if (!nodes[i].used && !slot) slot=&nodes[i];
        if (nodes[i].used && nodes[i].parent==parent) child=&nodes[i];
    }
    if (!slot) return 0;
    char a[32],b[32]; snprintf(a,sizeof a,"%d",id); snprintf(b,sizeof b,"%d",parent);
    char *args[]={(char *)exe,"--worker",(char *)dir,a,b,NULL};
    pid_t pid;
    if (posix_spawnp(&pid,exe,NULL,NULL,args,environ)) return 0;
    long long end=ms()+TIMEOUT;
    int ready=0, reaped=0;
    while (!stopping && ms()<end) {
        zmq_pollitem_t item={inbox,0,ZMQ_POLLIN,0};
        if (zmq_poll(&item,1,10)<0 && errno!=EINTR) break;
        Msg m;
        while (receive(inbox,&m)) {
            if (m.type==READY && m.id==id) ready=1; else dispatch(&m);
        }
        if (ready) break;
        if (waitpid(pid,NULL,WNOHANG)==pid) { reaped=1; break; }
    }
    if (!ready) {
        if (!reaped) { Node temp={.pid=(int)pid}; terminate(&temp); }
        return 0;
    }
    *slot=(Node){.used=1,.id=id,.pid=(int)pid,.parent=parent,.last=ms()};
    if (child) {
        if (!control(child->id,(Msg){.type=REWIRE,.parent=id})) {
            terminate(slot); slot->used=0; return 0;
        }
        child->parent=id;
    }
    if (period) {
        Msg m={.type=HEART,.value=period};
        if (!route(&m,id)) fprintf(stderr,"Heartbeat configuration failed\n");
    }
    printf("Ok: %d\n",(int)pid); return 1;
}
static void command(char *line) {
    char *t[6],*save=NULL; int count=0;
    for (char *w=strtok_r(line," \t\r\n",&save);w && count<6;w=strtok_r(NULL," \t\r\n",&save)) t[count++]=w;
    if (!count) return;
    if (!strcmp(t[0],"quit") && count==1) { stopping=1; return; }
    long long id;
    if (!strcmp(t[0],"heartbit") && count==2 && number(t[1],&id) && id>0 && id<=INT_MAX) {
        period=id;
        for (int i=0;i<LIMIT;i++) if (nodes[i].used) {
            nodes[i].last=ms(); nodes[i].warned=0;
            Msg m={.type=HEART,.value=id};
            if (!route(&m,nodes[i].id)) fprintf(stderr,"Heartbeat configuration failed\n");
        }
        puts("Ok"); return;
    }
    if (count<2 || !number(t[1],&id) || id<0 || id>INT_MAX) { puts("Error: Invalid command"); return; }
    Node *n=find((int)id);
    if (!strcmp(t[0],"create") && (count==2 || count==3)) {
        long long ignored;
        if (count==3 && !number(t[2],&ignored)) { puts("Error: Invalid parent"); return; }
        if (n) { puts("Error: Already exists"); return; }
        if (!create_node((int)id,-1)) puts("Error: Cannot create node");
    } else if (!strcmp(t[0],"remove") && count==2) {
        if (!n) { puts("Error: Not found"); return; }
        if (!running(n)) { puts("Error: Node is unavailable"); return; }
        Node *child=NULL;
        for (int i=0;i<LIMIT;i++) if (nodes[i].used && nodes[i].parent==id) child=&nodes[i];
        if (child && !control(child->id,(Msg){.type=REWIRE,.parent=n->parent})) {
            puts("Error: Node is unavailable"); return;
        }
        if (child) child->parent=n->parent;
        terminate(n); n->used=0; puts("Ok");
    } else if (!strcmp(t[0],"exec") && (count==3 || count==4)) {
        if (!n) { printf("Error:%lld: Not found\n",id); return; }
        if (!running(n)) { printf("Error:%lld: Node is unavailable\n",id); return; }
        size_t len=strlen(t[2]); int valid=len>0 && len<KEY;
        for (size_t i=0;i<len;i++) {
            char c=t[2][i];
            if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9'))) valid=0;
        }
        Msg m={.type=count==3?GET:SET,.seq=++sequence};
        if (!valid || (count==4 && !number(t[3],&m.value))) { printf("Error:%lld: Invalid key or integer\n",id); return; }
        strcpy(m.key,t[2]);
        int i=0; while (i<SLOTS && pending[i].used) i++;
        if (i==SLOTS || !route(&m,(int)id)) { printf("Error:%lld: Node is unavailable\n",id); return; }
        pending[i]=(Pending){1,(int)id,m.seq,m.type,ms()+TIMEOUT};
    } else puts("Error: Invalid command");
}
static int controller(void) {
    inbox=open_socket(ZMQ_PULL,-1,1);
    if (!inbox) return 1;
    char line[4096]; size_t len=0; int eof=0,overflow=0;
    while (!stopping) {
        drain();
        struct pollfd fd={STDIN_FILENO,POLLIN,0};
        if (!eof && poll(&fd,1,5)>0 && (fd.revents & (POLLIN|POLLHUP))) {
            char buf[1024]; ssize_t n=read(STDIN_FILENO,buf,sizeof buf);
            if (n==0) eof=1;
            else if (n<0 && errno!=EINTR) eof=1;
            for (ssize_t i=0;i<n;i++) {
                if (buf[i]=='\n') {
                    line[len]=0;
                    if (overflow) puts("Error: Command too long"); else command(line);
                    len=0; overflow=0;
                } else if (len+1<sizeof line) line[len++]=buf[i]; else overflow=1;
            }
        }
        if (eof && len) { line[len]=0; if (!overflow) command(line); len=0; }
        long long t=ms(); int busy=0;
        for (int i=0;i<LIMIT;i++) if (nodes[i].used && period && !nodes[i].warned && t-nodes[i].last>=4*period) {
            printf("Heartbit: node %d is unavailable now\n",nodes[i].id); nodes[i].warned=1;
        }
        for (int i=0;i<SLOTS;i++) if (pending[i].used) {
            if (t>=pending[i].deadline) {
                printf("Error:%d: Node is unavailable\n",pending[i].id); pending[i].used=0;
            } else busy=1;
        }
        if (eof && !busy) break;
    }
    for (int i=0;i<LIMIT;i++) if (nodes[i].used) terminate(&nodes[i]);
    zmq_close(inbox); close_links(); return 0;
}
int main(int argc,char **argv) {
    signal(SIGTERM,on_signal); signal(SIGINT,on_signal);
    setvbuf(stdout,NULL,_IONBF,0);
    exe=argv[0]; int child=argc==5 && !strcmp(argv[1],"--worker");
    char temp[]="/tmp/os-complex-XXXXXX";
    dir=child?argv[2]:mkdtemp(temp);
    if (!dir) return 1;
    ctx=zmq_ctx_new(); if (!ctx) return 1;
    int rc=child?worker(atoi(argv[3]),atoi(argv[4])):controller();
    if (zmq_ctx_term(ctx)) rc=1;
    if (!child) {
        for (int i=0;i<LIMIT;i++) if (nodes[i].used) {
            char path[256]; snprintf(path,sizeof path,"%s/n%d",dir,nodes[i].id); unlink(path);
        }
        char path[256]; snprintf(path,sizeof path,"%s/n-1",dir); unlink(path);
        rmdir(dir);
    }
    return rc;
}
