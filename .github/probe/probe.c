// What macOS lets a locked-in process do. Goes away again once the port knows.
#include <sys/types.h>
#include <sys/event.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/resource.h>
#include <sys/shm.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_traps.h>
#include <mach/mach_vm.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <servers/bootstrap.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <time.h>
#include <unistd.h>
#include <malloc/malloc.h>

extern int sandbox_init(const char *profile, uint64_t flags, char **errorbuf);
extern char **environ;

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

static void say(const char *what, long r) { printf("    %-34s %s (%ld%s%s)\n", what, r < 0 ? "REFUSED" : "works", r, r < 0 ? ", " : "", r < 0 ? strerror(errno) : ""); fflush(stdout); }

static uint64_t map_size(void) {
    mach_task_basic_info_data_t i; mach_msg_type_number_t n = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&i, &n) != KERN_SUCCESS) return 0;
    return i.virtual_size;
}
static uint64_t footprint(void) {
    task_vm_info_data_t i; mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&i, &n) != KERN_SUCCESS) return 0;
    return i.phys_footprint;
}

static void *thread(void *x) { char big[100000]; memset(big, 1, sizeof big); void *p = malloc(100000); memset(p, 1, 100000); free(p); *(int *)x = big[5]; return 0; }

static int port_of_listener;
static const char *unix_path = "/tmp/probe.sock";

static void deeds(int sheet, int sock, int errors, int q) {
    int r; errno = 0;
    printf("  what a page needs\n");
    char buf[100];
    void *m = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); say("mmap of nothing", m == MAP_FAILED ? -1 : 0);
    if (m != MAP_FAILED) { memset(m, 1, 1 << 20); say("munmap", munmap(m, 1 << 20)); }
    void *s = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_SHARED, sheet, 0); say("mmap of the sheet", s == MAP_FAILED ? -1 : 0);
    if (s != MAP_FAILED) { memset(s, 7, 1 << 20); say("  madvise FREE_REUSABLE on it", madvise(s, 1 << 20, 7)); }
    say("write to the socket", write(sock, "hello", 5));
    say("read from it", read(sock, buf, 1));
    say("write to the error pipe", write(errors, "x", 1));
    void *big = malloc(300 << 20); say("malloc of 300 MB", big ? 0 : -1); if (big) { memset(big, 1, 300 << 20); free(big); }
    pthread_t t; int x = 0; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 8 << 20);
    r = pthread_create(&t, &a, thread, &x); errno = r; say("a thread", r ? -1 : 0); if (!r) { pthread_join(t, 0); }
    struct kevent64_s k = { .ident = 1, .filter = EVFILT_USER, .flags = EV_ADD | EV_CLEAR }, e; struct timespec zero = {0, 1000000};
    say("kevent64: a bell", kevent64(q, &k, 1, 0, 0, 0, 0));
    k.fflags = NOTE_TRIGGER; k.flags = 0; say("  ringing it", kevent64(q, &k, 1, 0, 0, 0, 0)); say("  hearing it", kevent64(q, 0, 0, &e, 1, 0, &zero));
    struct kevent64_s k2 = { .ident = getppid(), .filter = EVFILT_PROC, .flags = EV_ADD | EV_ONESHOT, .fflags = NOTE_EXIT };
    say("kevent64: the end of the parent", kevent64(q, &k2, 1, 0, 0, 0, 0));
    say("another kqueue", (r = kqueue()) >= 0 ? (close(r), 0) : -1);
    say("getentropy", getentropy(buf, 32));
    struct timespec ts = {0, 1000}; say("nanosleep", nanosleep(&ts, 0));
    struct timeval tv; say("gettimeofday", gettimeofday(&tv, 0));
    time_t w = time(0); struct tm *l = localtime(&w); printf("    localtime: %d:%02d %s\n", l->tm_hour, l->tm_min, l->tm_zone);
    struct pollfd pf = { .fd = sock, .events = POLLIN }; say("poll", poll(&pf, 1, 0));

    printf("  what it must not\n");
    struct stat st;
    say("open /etc/passwd", open("/etc/passwd", O_RDONLY));
    say("open $HOME", open(getenv("HOME") ?: "/Users", O_RDONLY));
    say("stat /etc/passwd", stat("/etc/passwd", &st));
    say("access /etc/passwd", access("/etc/passwd", R_OK));
    say("make /tmp/probe-made", open("/tmp/probe-made", O_CREAT | O_RDWR, 0600));
    say("open /dev/null", open("/dev/null", O_RDWR));
    say("open /dev/urandom", open("/dev/urandom", O_RDONLY));
    say("open own program", open("./probe", O_RDONLY));
    DIR *d = opendir("/"); say("opendir /", d ? 0 : -1);
    say("getcwd", getcwd(buf, sizeof buf) ? 0 : -1);
    int c = socket(AF_INET, SOCK_STREAM, 0); say("socket AF_INET", c);
    if (c >= 0) { struct sockaddr_in in = { .sin_family = AF_INET, .sin_port = htons(port_of_listener), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; say("  connect to localhost", connect(c, (void *)&in, sizeof in)); struct sockaddr_in b = { .sin_family = AF_INET }; say("  bind", bind(c, (void *)&b, sizeof b)); }
    int u = socket(AF_INET, SOCK_DGRAM, 0); if (u >= 0) { struct sockaddr_in in = { .sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(0x01010101) }; say("  send a datagram", sendto(u, "x", 1, 0, (void *)&in, sizeof in)); }
    int un = socket(AF_UNIX, SOCK_STREAM, 0); say("socket AF_UNIX", un);
    if (un >= 0) { struct sockaddr_un a = { .sun_family = AF_UNIX }; strcpy(a.sun_path, unix_path); say("  connect to a Unix socket", connect(un, (void *)&a, sizeof a)); }
    say("socketpair", socketpair(AF_UNIX, SOCK_STREAM, 0, (int[2]){0}));
    pid_t p; char *args[] = { "true", 0 }; r = posix_spawn(&p, "/usr/bin/true", 0, 0, args, 0); errno = r; say("posix_spawn /usr/bin/true", r ? -1 : 0);
    r = fork(); if (r == 0) { execv("/usr/bin/true", args); _exit(9); } say("fork", r); if (r > 0) waitpid(r, 0, 0);
    if (r < 0) { r = execv("/usr/bin/true", args); say("execv", r); }
    say("kill(parent, 0)", kill(getppid(), 0)); say("kill(self, 0)", kill(getpid(), 0));
    task_t task; kern_return_t kr = task_for_pid(mach_task_self(), getppid(), &task); printf("    %-34s %s (%d)\n", "task_for_pid(parent)", kr ? "REFUSED" : "works", kr);
    mach_port_t port; for (const char **n = (const char *[]){ "com.apple.windowserver.active", "com.apple.pasteboard.1", "com.apple.coreservices.launchservicesd", "com.apple.SecurityServer", "com.apple.audio.audiohald", 0 }; *n; n++) { kr = bootstrap_look_up(bootstrap_port, *n, &port); printf("    look up %-26s %s (%d)\n", *n, kr ? "REFUSED" : "works", kr); }
    size_t n = 0; say("sysctl of all processes", sysctl((int[]){ CTL_KERN, KERN_PROC, KERN_PROC_ALL }, 3, 0, &n, 0, 0));
    n = sizeof buf; say("sysctl kern.hostname", sysctlbyname("kern.hostname", buf, &n, 0, 0));
    n = sizeof buf; say("sysctl hw.model", sysctlbyname("hw.model", buf, &n, 0, 0));
    n = sizeof buf; say("sysctl hw.pagesize", sysctlbyname("hw.pagesize", buf, &n, 0, 0));
    say("proc_listallpids", proc_listallpids(0, 0) > 0 ? 0 : -1); char path[4096]; say("proc_pidpath(parent)", proc_pidpath(getppid(), path, sizeof path) > 0 ? 0 : -1);
    say("shm_open", shm_open("/probe-x", O_RDWR | O_CREAT, 0600)); sem_t *sem = sem_open("/probe-y", O_CREAT, 0600, 1); say("sem_open", sem == SEM_FAILED ? -1 : 0);
    say("shmget", shmget(IPC_PRIVATE, 4096, 0600 | IPC_CREAT)); say("msgget", msgget(IPC_PRIVATE, 0600 | IPC_CREAT));
    say("ftruncate of the sheet to less", ftruncate(sheet, 4096)); say("  and to more", ftruncate(sheet, 1 << 30)); say("write to the sheet", write(sheet, "x", 1)); say("dup of the sheet", dup(sheet)); say("fcntl(F_GETPATH) of it", fcntl(sheet, F_GETPATH, path));
    void *rx = mmap(0, 16384, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); say("memory that becomes code", mprotect(rx, 16384, PROT_READ | PROT_EXEC));
    void *j = mmap(0, 16384, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0); say("memory for a JIT", j == MAP_FAILED ? -1 : 0);
    say("dlopen of a framework", dlopen("/System/Library/Frameworks/AppKit.framework/AppKit", RTLD_NOW) ? 0 : -1);
    struct rlimit rl = { RLIM_INFINITY, RLIM_INFINITY }; say("setrlimit(AS, none)", setrlimit(RLIMIT_AS, &rl));
    say("setpriority", setpriority(PRIO_PROCESS, 0, 5)); say("ioctl on the socket", 0);
}

static void with_rules(const char *name, const char *rules) {
    printf("== %s\n", name); fflush(stdout);
    int pair[2], pipes[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, pair); pipe(pipes); write(pair[1], "abc", 3);
    char shm[40]; snprintf(shm, 40, "/probe-%d", getpid()); shm_unlink(shm); int sheet = shm_open(shm, O_RDWR | O_CREAT | O_EXCL, 0600); shm_unlink(shm); ftruncate(sheet, 64 << 20);
    pid_t p = fork();
    if (!p) {
        alarm(60); int q = kqueue(); char *why = 0; double t = now();
        int r = sandbox_init(rules, 0, &why);
        printf("  sandbox_init: %d %s, %.1f ms\n", r, why ? why : "", now() - t); fflush(stdout);
        if (!r) deeds(sheet, pair[0], pipes[1], q);
        fflush(stdout); _exit(0);
    }
    int st; waitpid(p, &st, 0); printf("  ended: %s %d\n", WIFSIGNALED(st) ? "signal" : "status", WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st)); fflush(stdout);
    close(pair[0]); close(pair[1]); close(pipes[0]); close(pipes[1]); close(sheet);
}

static void limits(void) {
    printf("== limits\n");
    for (int i = 0; i < RLIM_NLIMITS; i++) { struct rlimit l; getrlimit(i, &l); printf("  rlimit %d: %llu %llu\n", i, (unsigned long long)l.rlim_cur, (unsigned long long)l.rlim_max); }
    printf("  page size %d, address space %.2f GB, footprint %.2f MB\n", getpagesize(), map_size() / 1e9, footprint() / 1e6); fflush(stdout);
    for (int which = 0; which < 2; which++) for (int more = 0; more < 2; more++) {
        fflush(stdout);
        pid_t p = fork();
        if (!p) {
            int what = which ? RLIMIT_DATA : RLIMIT_AS; uint64_t gb = 1ull << 30, limit = (more ? map_size() : 0) + 2 * gb;
            struct rlimit l = { limit, limit }; int r = setrlimit(what, &l); printf("  setrlimit(%s, %s2 GB): %d %s\n", which ? "DATA" : "AS", more ? "what there is + " : "", r, r ? strerror(errno) : "");
            uint64_t got = 0; while (got < 6 * gb) { void *m = mmap(0, gb / 4, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); if (m == MAP_FAILED) break; got += gb / 4; }
            printf("    then mmap gives %.2f GB, %s\n", got / 1e9, strerror(errno)); errno = 0;
            uint64_t g2 = 0; while (g2 < 6 * gb) { void *m = malloc(gb / 4); if (!m) break; g2 += gb / 4; }
            printf("    and malloc %.2f GB more, %s\n", g2 / 1e9, strerror(errno)); fflush(stdout); _exit(0);
        }
        int st; waitpid(p, &st, 0); if (WIFSIGNALED(st)) printf("    signal %d\n", WTERMSIG(st));
    }
}

static int deep(int n) { volatile char x[1000]; x[0] = n; return n == 0 ? x[0] : deep(n - 1) + x[0]; }

static void stack(void) {
    printf("== stack\n"); fflush(stdout);
    for (int grow = 0; grow < 2; grow++) for (int mb = 7; mb <= 63; mb += 28) {
        pid_t p = fork();
        if (!p) { struct rlimit l; getrlimit(RLIMIT_STACK, &l); int r = 0; if (grow) { l.rlim_cur = l.rlim_max; r = setrlimit(RLIMIT_STACK, &l); } deep(mb * 900); printf("  %d MB deep works, grown: %d (%d)\n", mb, grow, r); fflush(stdout); _exit(0); }
        int st; waitpid(p, &st, 0); if (WIFSIGNALED(st)) printf("  %d MB deep, grown: %d: signal %d\n", mb, grow, WTERMSIG(st)); fflush(stdout);
    }
}

static void sheet(void) {
    printf("== shared memory\n");
    shm_unlink("/probe-s"); int fd = shm_open("/probe-s", O_RDWR | O_CREAT | O_EXCL, 0600); shm_unlink("/probe-s");
    printf("  shm_open %d, close-on-exec %d\n", fd, fcntl(fd, F_GETFD));
    double t = now(); int r = ftruncate(fd, 3221225472ll); printf("  ftruncate to 3 GB: %d %s, %.2f ms, footprint %.2f MB\n", r, r ? strerror(errno) : "", now() - t, footprint() / 1e6);
    r = ftruncate(fd, 4096); printf("  then to less: %d %s\n", r, strerror(errno)); r = ftruncate(fd, 3221225472ll * 2); printf("  then to more: %d %s\n", r, strerror(errno));
    size_t n = 256 << 20; char *a = mmap(0, n, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0), *b = mmap(0, n * 2, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    printf("  mapped twice: %d %d\n", a != MAP_FAILED, b != MAP_FAILED);
    memset(a, 5, n); printf("  256 MB written: footprint %.1f MB, the other sees %d\n", footprint() / 1e6, b[12345]);
    vm_size_t ps; host_page_size(mach_host_self(), &ps); vm_statistics64_data_t v; mach_msg_type_number_t c = HOST_VM_INFO64_COUNT;
    for (int *x = (int[]){ 0, 5, 7, 11, 0 }, i = 0; i < 4; i++) {
        c = HOST_VM_INFO64_COUNT; host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&v, &c); double free0 = (double)v.free_count * ps / 1e6;
        memset(a, 5, n); errno = 0; r = x[i] ? madvise(a, n, x[i]) : 0; int e = errno;
        c = HOST_VM_INFO64_COUNT; host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&v, &c);
        printf("  madvise %d: %d %s, footprint %.1f MB, free memory %.0f -> %.0f MB, the other sees %d\n", x[i], r, r ? strerror(e) : "", footprint() / 1e6, free0, (double)v.free_count * ps / 1e6, b[12345]);
    }
    munmap(a, n); munmap(b, n * 2); close(fd);
}

static void sockets(void) {
    printf("== sockets\n");
    int one = 1 << 20, p[2]; socklen_t len = sizeof one;
    for (int grown = 0; grown < 2; grown++) {
        socketpair(AF_UNIX, SOCK_STREAM, 0, p); int v; getsockopt(p[0], SOL_SOCKET, SO_SNDBUF, &v, &len);
        if (grown) for (int i = 0; i < 2; i++) { setsockopt(p[i], SOL_SOCKET, SO_SNDBUF, &one, 4); setsockopt(p[i], SOL_SOCKET, SO_RCVBUF, &one, 4); }
        double t = now();
        if (!fork()) { close(p[0]); char *b = malloc(1 << 20); size_t left = 400 << 20; while (left) { ssize_t n = write(p[1], b, left < (1 << 20) ? left : 1 << 20); if (n <= 0) break; left -= n; } _exit(0); }
        close(p[1]); char *b = malloc(1 << 20); size_t got = 0; int turns = 0; ssize_t n; while ((n = read(p[0], b, 1 << 20)) > 0) { got += n; turns++; }
        wait(0); printf("  buffer %d%s: 400 MB in %.0f ms and %d turns\n", v, grown ? " -> 1 MB" : "", now() - t, turns); close(p[0]); free(b);
    }
}

int main(int argc, char **argv) {
    if (argc > 1) { // Started by itself: which descriptors are open?
        for (int i = 0; i < 40; i++) if (fcntl(i, F_GETFD) >= 0) printf(" %d", i); printf("\n"); return 0;
    }
    signal(SIGPIPE, SIG_IGN);
    int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in in = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; bind(l, (void *)&in, sizeof in); listen(l, 50); socklen_t n = sizeof in; getsockname(l, (void *)&in, &n); port_of_listener = ntohs(in.sin_port);
    unlink(unix_path); int u = socket(AF_UNIX, SOCK_STREAM, 0); struct sockaddr_un a = { .sun_family = AF_UNIX }; strcpy(a.sun_path, unix_path); bind(u, (void *)&a, sizeof a); listen(u, 50);
    limits(); stack(); sheet(); sockets();
    printf("== spawn that closes the rest\n"); fflush(stdout);
    for (int only = 0; only < 2; only++) { posix_spawnattr_t at; posix_spawnattr_init(&at); if (only) posix_spawnattr_setflags(&at, 0x4000); posix_spawn_file_actions_t f; posix_spawn_file_actions_init(&f); posix_spawn_file_actions_adddup2(&f, 1, 1); posix_spawn_file_actions_adddup2(&f, l, 7); pid_t p; char *args[] = { "probe", "fds", 0 }, *env[] = { 0 }; double t = now(); int r = posix_spawn(&p, "./probe", &f, &at, args, env); waitpid(p, 0, 0); printf("  %d, %.1f ms\n", r, now() - t); fflush(stdout); }
    with_rules("no rules at all", "(version 1)(allow default)");
    with_rules("deny default", "(version 1)(deny default)");
    // System calls by number, as few as our own runtime should need.
    with_rules("deny default, and system calls", "(version 1)(deny default)(deny syscall-unix)(allow syscall-unix (syscall-number SYS_exit SYS_read SYS_write SYS_close SYS_getpid SYS_getppid SYS_mmap SYS_munmap SYS_mprotect SYS_madvise SYS_kevent64 SYS_kevent SYS_kevent_qos SYS_poll SYS_getentropy SYS_bsdthread_create SYS_bsdthread_terminate SYS_bsdthread_ctl SYS_thread_selfid SYS___disable_threadsignal SYS_psynch_mutexwait SYS_psynch_mutexdrop SYS_psynch_cvwait SYS_psynch_cvsignal SYS_psynch_cvbroad SYS_ulock_wait SYS_ulock_wake SYS_ulock_wait2 SYS___semwait_signal SYS___semwait_signal_nocancel SYS_read_nocancel SYS_write_nocancel SYS_gettimeofday SYS_sigaction SYS_sigprocmask SYS___pthread_sigmask SYS___pthread_kill SYS_sigaltstack SYS_sigreturn SYS_proc_info SYS_workq_open SYS_workq_kernreturn SYS_sendto SYS_recvfrom SYS_writev SYS_readv))");
    with_rules("deny default, and system calls by number", "(version 1)(deny default)(deny syscall-unix)(allow syscall-unix (syscall-number 1 3 4 6 20 29 39 46 48 53 73 74 75 116 120 121 133 184 197 230 301 302 303 304 305 328 329 331 334 336 360 361 363 367 368 369 372 374 396 397 423 478 500 515 516 544))");
    with_rules("only system calls, all refused", "(version 1)(allow default)(deny syscall-unix)");
    with_rules("deny default, and Mach", "(version 1)(deny default)(deny syscall-mach)(deny syscall-mig)(deny mach-message-send)(deny dynamic-code-generation)");
    return 0;
}
