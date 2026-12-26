// The second round: how to keep a locked-in process from more memory, from making code, and from listing others.
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libproc.h>
#include <libkern/OSCacheControl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/mach_traps.h>
#include <mach-o/dyld.h>
#include <mach-o/getsect.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <time.h>
#include <unistd.h>

extern int sandbox_init(const char *profile, uint64_t flags, char **errorbuf);
extern int sandbox_check(pid_t pid, const char *operation, int type, ...);
extern int csops(pid_t pid, unsigned ops, void *data, size_t size);

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static uint64_t map_size(void) { mach_task_basic_info_data_t i; mach_msg_type_number_t n = MACH_TASK_BASIC_INFO_COUNT; return task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&i, &n) ? 0 : i.virtual_size; }
static uint64_t footprint(void) { struct rusage_info_v4 r; return proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&r) ? 0 : r.ri_phys_footprint; }

static void end(pid_t p) { int st, k = 0; while (waitpid(p, &st, WNOHANG) == 0) { usleep(50000); if (++k == 700) { printf("    HANGS\n"); fflush(stdout); kill(p, SIGKILL); } if (k > 740) { printf("    and can't be killed\n"); fflush(stdout); return; } } if (WIFSIGNALED(st)) printf("    ended by signal %d\n", WTERMSIG(st)); else if (WEXITSTATUS(st)) printf("    ended with %d\n", WEXITSTATUS(st)); fflush(stdout); }

// Who gives memory once the address space has an end?
static void memory(void) {
    const char *ways[] = { "mmap", "mach_vm_allocate", "malloc 256 MB", "malloc 1 MB", "malloc 1 KB", "posix_memalign 64 MB", "realloc" };
    for (int limit = 0; limit < 3; limit++) for (int w = 0; w < 7; w++) {
        fflush(stdout); pid_t p = fork(); if (p) { end(p); continue; }
        alarm(100);
        uint64_t mb = 1 << 20, there = map_size(); struct rlimit l = { there + 1024 * mb, there + 1024 * mb };
        int r = limit == 0 ? 0 : setrlimit(limit == 1 ? RLIMIT_AS : RLIMIT_DATA, &l);
        uint64_t step = w == 3 ? mb : w == 4 ? 1024 : w == 5 ? 64 * mb : 256 * mb, got = 0; void *big = 0;
        while (got < 2300 * mb) {
            void *m = 0; mach_vm_address_t a = 0;
            if (w == 0) { m = mmap(0, step, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); if (m == MAP_FAILED) m = 0; }
            else if (w == 1) { if (!mach_vm_allocate(mach_task_self(), &a, step, VM_FLAGS_ANYWHERE)) m = (void *)a; }
            else if (w == 5) { if (posix_memalign(&m, 16384, step)) m = 0; }
            else if (w == 6) { m = realloc(big, got + step); if (m) big = m; }
            else m = malloc(step);
            if (!m) break;
            got += step;
        }
        printf("  limit %s (%d), %-22s gives %5llu MB, size %+lld MB\n", limit == 0 ? "none" : limit == 1 ? "AS" : "DATA", r, ways[w], got / mb, (long long)(map_size() - there) / (long long)mb); fflush(stdout); _exit(0);
    }
}

static volatile sig_atomic_t rings;
static void on_ring(int s) { rings++; }

static void timers(void) {
    fflush(stdout); pid_t p = fork(); if (p) { end(p); return; }
    struct sigaction a = { .sa_handler = on_ring, .sa_flags = SA_RESTART }; sigaction(SIGPROF, &a, 0);
    struct itimerval t = { { 0, 50000 }, { 0, 50000 } }; int r = setitimer(ITIMER_PROF, &t, 0);
    usleep(500000); printf("  a timer of processor time (%d): %d rings asleep for 500 ms\n", r, (int)rings);
    double t0 = now(); volatile double x = 0; while (now() - t0 < 500) x += 1; printf("    and %d busy for 500 ms\n", (int)rings);
    t0 = now(); for (int i = 0; i < 1000; i++) footprint(); printf("    asking for the footprint takes %.4f ms: %.1f MB\n", (now() - t0) / 1000, footprint() / 1e6); fflush(stdout); _exit(0);
}

typedef int (*made)(void);
static const uint32_t CODE[] = { 0x52800540, 0xd65f03c0 }; // mov w0, #42; ret

static void code(const char *what, const char *rules, uint32_t flags) {
    printf("  %s\n", what);
    for (int way = 0; way < 4; way++) {
        fflush(stdout); pid_t p = fork(); if (p) { end(p); continue; }
        alarm(20);
        const char *names[] = { "write, then mprotect", "MAP_JIT", "mach_vm_protect", "mmap write and execute" };
        if (flags) { uint32_t f = flags; int r = csops(0, 9, &f, 4); uint32_t now_ = 0; csops(0, 0, &now_, 4); if (!way) printf("    csops: %d %s, now %x\n", r, r ? strerror(errno) : "", now_); }
        char *why = 0; if (rules && sandbox_init(rules, 0, &why)) { if (!way) printf("    no such rules: %.120s\n", why); _exit(0); }
        void *m = mmap(0, 16384, way == 1 || way == 3 ? PROT_READ | PROT_WRITE | PROT_EXEC : PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | (way == 1 ? MAP_JIT : 0), -1, 0);
        if (m == MAP_FAILED) { printf("    %-24s REFUSED: %s\n", names[way], strerror(errno)); fflush(stdout); _exit(0); }
        if (way == 1) pthread_jit_write_protect_np(0);
        memcpy(m, CODE, sizeof CODE);
        if (way == 1) pthread_jit_write_protect_np(1);
        int r = 0; errno = 0;
        if (way == 0) r = mprotect(m, 16384, PROT_READ | PROT_EXEC);
        if (way == 2) r = mach_vm_protect(mach_task_self(), (mach_vm_address_t)m, 16384, 0, VM_PROT_READ | VM_PROT_EXECUTE);
        if (r) { printf("    %-24s REFUSED: %d %s\n", names[way], r, strerror(errno)); fflush(stdout); _exit(0); }
        printf("    %-24s allowed, and ", names[way]); fflush(stdout);
        sys_icache_invalidate(m, 16384); printf("it runs: %d\n", ((made)m)()); fflush(stdout); _exit(0);
    }
}

// All that the rules have names for, as the system's library knows them.
static char *ops[2000]; static int count;
static void find_ops(void) {
    dlopen("/usr/lib/libsandbox.1.dylib", RTLD_NOW);
    for (uint32_t i = 0; i < _dyld_image_count(); i++) {
        if (!strstr(_dyld_get_image_name(i), "libsandbox.1")) continue;
        for (int k = 0; k < 2; k++) {
            unsigned long n = 0; char *s = (char *)getsectiondata((const struct mach_header_64 *)_dyld_get_image_header(i), "__TEXT", k ? "__const" : "__cstring", &n), *e = s + n;
            for (; s && s < e; s += strlen(s) + 1) {
                size_t l = strlen(s); if (l < 5 || l > 60 || count >= 2000) continue;
                int ok = 1, dash = 0; for (char *c = s; *c; c++) { if (*c == '-') dash = 1; if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '-' || *c == '*')) ok = 0; }
                if (ok && (dash || !strcmp(s, "signal"))) ops[count++] = s;
            }
        }
    }
    printf("  %d names\n", count);
}

static void open_ops(const char *what, const char *rules) {
    fflush(stdout); pid_t p = fork(); if (p) { end(p); return; }
    alarm(10); char *why = 0; double t = now(); int r = sandbox_init(rules, 0, &why);
    printf("  %s: %d %.200s, %.1f ms. Still allowed:", what, r, why ? why : "", now() - t); if (r) { printf("\n"); fflush(stdout); _exit(0); }
    for (int i = 0; i < count; i++) if (sandbox_check(getpid(), ops[i], 0) == 0) printf(" %s", ops[i]);
    printf("\n"); fflush(stdout); _exit(0);
}

static void *work(void *q) { void *p = malloc(5 << 20); memset(p, 1, 5 << 20); free(p); struct kevent64_s e; struct timespec t = { 0, 2000000 }; kevent64(*(int *)q, 0, 0, &e, 1, 0, &t); return 0; }

// Whether what our own program does goes on: threads, locks, memory, sleep, a bell, the socket.
static void alive(const char *what, const char *rules) {
    int pair[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
    fflush(stdout); pid_t p = fork(); if (p) { close(pair[1]); end(p); close(pair[0]); return; }
    alarm(5); int q = kqueue(); struct kevent64_s k = { .ident = 1, .filter = EVFILT_USER, .flags = EV_ADD | EV_CLEAR }; kevent64(q, &k, 1, 0, 0, 0, 0);
    char *why = 0; double t0 = now(); int r = sandbox_init(rules, 0, &why); printf("  %s: %d %.200s, %.1f ms", what, r, why ? why : "", now() - t0); fflush(stdout); if (r) { printf("\n"); fflush(stdout); _exit(0); }
    pthread_t t[8]; int bad = 0; for (int i = 0; i < 8; i++) bad += pthread_create(&t[i], 0, work, &q) != 0;
    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c = PTHREAD_COND_INITIALIZER; struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_nsec += 1000000; if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
    pthread_mutex_lock(&m); int waited = pthread_cond_timedwait(&c, &m, &ts); pthread_mutex_unlock(&m);
    if (!bad) for (int i = 0; i < 8; i++) pthread_join(t[i], 0);
    struct timespec nap = { 0, 1000000 }; int slept = nanosleep(&nap, 0);
    char b[4]; int sent = write(pair[1], "abc", 3); void *big = malloc(200 << 20); memset(big, 1, 200 << 20); free(big);
    int pids = proc_listallpids(0, 0); char path[4096]; int parent = proc_pidpath(getppid(), path, sizeof path);
    printf(" | threads %s, wait %d, sleep %d, write %d, footprint %.0f MB, lists processes %d, parent's path %d, socket %d, shmget %d, mprotect to code %d\n", bad ? "FAIL" : "ok", waited, slept, sent, footprint() / 1e6, pids, parent, socket(AF_INET, SOCK_STREAM, 0), (int)syscall(265, 0, 4096, 01600), mprotect(mmap(0, 16384, 3, MAP_PRIVATE | MAP_ANON, -1, 0), 16384, 5));
    fflush(stdout); _exit(0);
}

static char *but(const char *start, const int *keep, int to) { char *s = malloc(20000); strcpy(s, start); strcat(s, "(deny syscall-unix (syscall-number"); for (int n = 1; n <= to; n++) { int k = 0; for (const int *x = keep; *x; x++) k |= *x == n; if (!k) sprintf(s + strlen(s), " %d", n); } strcat(s, "))"); return s; }


static struct rusage_info_v0 held;
static void on_prof(int s) { if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V0, (rusage_info_t *)&held) && held.ri_phys_footprint > 600000000ull) { write(1, "    too much memory\n", 20); _exit(7); } }

// Does the guard catch small pieces of memory, locked in as a page is?
static void guard(const char *rules) {
    fflush(stdout); pid_t p = fork(); if (p) { end(p); return; }
    alarm(30); struct sigaction a = { .sa_handler = on_prof, .sa_flags = SA_RESTART }; sigaction(SIGPROF, &a, 0); struct itimerval t = { { 0, 100000 }, { 0, 100000 } }; setitimer(ITIMER_PROF, &t, 0);
    char *why = 0; int r = sandbox_init(rules, 0, &why); double t0 = now(); size_t n = 0; while (n < 6000000) { char *m = malloc(1000); memset(m, 1, 1000); n++; if (now() - t0 > 15000) break; }
    printf("  nobody stopped it at %zu pieces, %.0f MB, rules %d %s\n", n, footprint() / 1e6, r, why ? why : ""); fflush(stdout); _exit(0);
}

int main(void) {
    find_ops();
    const char *traps = " 11 13 16 17 18 19 20 21 22 23 24 25 40 41 42 44 45 46 48 49 50 51 52 53 70 71 72 73 74 75 76 77 78 91 92 93 94 95 100";
    char ours[6000] = "1 3 4 6 20 29 39 46 48 53 73 75 116 120 121 133 184 197 230 301 302 303 304 305 306 307 308 309 327 328 329 331 334 336 360 361 363 366 367 368 369 372 373 374 396 397 417 423 448 478 500 515 516 520 521 544";
    for (int v = 1; v <= 4; v++) { char r[200]; sprintf(r, "(version %d)(deny default)", v); printf("== version %d\n", v); open_ops(r, r); alive(r, r); }
    printf("== calls\n");
    char more[8000]; strcpy(more, ours); for (int n = 558; n < 700; n++) sprintf(more + strlen(more), " %d", n);
    char r[9000];
    sprintf(r, "(version 1)(deny default)(deny syscall-unix)(allow syscall-unix (syscall-number %s))", ours); alive("ours", r);
    sprintf(r, "(version 1)(deny default)(deny syscall-unix)(allow syscall-unix (syscall-number %s))", more); alive("ours, and those to come", r); alive("ours, and those to come (again)", r);
    sprintf(r, "(version 1)(deny default)(deny syscall-unix)(allow syscall-unix (syscall-number %s))(allow syscall-unix (syscall-number (>= 558)))", ours); alive("a range", r);
    sprintf(r, "(version 1)(deny default)(deny syscall-mig)(deny syscall-mach (machtrap-number%s))", traps); alive("no MIG, few Mach traps", r);
    sprintf(r, "(version 1)(deny default)(deny process-info* mach-task* mach-bootstrap iokit* nvram* necp* system* socket-ioctl darwin-notification-post file-map-executable dynamic-code-generation fs-quota* file-clone file-link file-lock)(allow process-info* (target self))"); alive("names with stars", r); open_ops("names with stars", r);
    sprintf(r, "(version 1)(deny default)(deny process-info* dynamic-code-generation syscall-mig syscall-unix)(allow process-info-rusage (target self))(allow syscall-unix (syscall-number %s))(deny syscall-mach (machtrap-number%s))", more, traps); alive("all together", r); open_ops("all together", r); guard(r);
    return 0;
}
