// Does all that a page's libraries do still work under our rules? Each thing in a process of its own. Goes away again.
#include <dispatch/dispatch.h>
#include <errno.h>
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_vm.h>
#include <os/os_sync_wait_on_address.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <malloc/malloc.h>
extern int sandbox_init(const char *, uint64_t, char **); extern int csops(pid_t, unsigned, void *, size_t);
static void *work(void *x) { char big[300000]; memset(big, 1, sizeof big); void *p = malloc(3 << 20); memset(p, 1, 3 << 20); free(p); return 0; }
static int deep(int n) { volatile char x[1000]; x[0] = n; return n == 0 ? 0 : deep(n - 1) + x[0]; }
static int test(int n) {
    struct timespec t = { 0, 2000000 }, a; void *p; pthread_t th; pthread_attr_t at; pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c = PTHREAD_COND_INITIALIZER; uint32_t word = 1;
    switch (n) {
        case 0: printf("usleep %d", usleep(2000)); break;
        case 1: printf("sleep %d", sleep(1)); break;
        case 2: printf("nanosleep %d", nanosleep(&t, &a)); break;
        case 3: pthread_mutex_lock(&m); printf("cond_timedwait_relative %d", pthread_cond_timedwait_relative_np(&c, &m, &t)); break;
        case 4: clock_gettime(CLOCK_REALTIME, &a); a.tv_nsec = 0; a.tv_sec++; pthread_mutex_lock(&m); printf("cond_timedwait %d", pthread_cond_timedwait(&c, &m, &a)); break;
        case 5: printf("thread %d", pthread_create(&th, 0, work, 0)); pthread_join(th, 0); break;
        case 6: pthread_attr_init(&at); pthread_attr_set_qos_class_np(&at, QOS_CLASS_UTILITY, 0); pthread_attr_setstacksize(&at, 8 << 20); pthread_attr_setguardsize(&at, 65536); printf("thread with a class %d", pthread_create(&th, &at, work, 0)); pthread_join(th, 0); break;
        case 7: p = malloc(100 << 20); memset(p, 1, 100 << 20); p = realloc(p, 300 << 20); memset(p, 1, 300 << 20); free(p); printf("large realloc %d", malloc_zone_pressure_relief(0, 0) >= 0); break;
        case 8: p = mmap(0, 1 << 20, 3, MAP_PRIVATE | MAP_ANON, -1, 0); memset(p, 1, 1 << 20); printf("madvise %d mprotect %d %d", madvise(p, 1 << 20, 7), mprotect(p, 1 << 20, 0), mprotect(p, 1 << 20, 3)); break;
        case 9: printf("processors %ld, page %d", sysconf(_SC_NPROCESSORS_ONLN), getpagesize()); break;
        case 10: printf("wait on address %d", os_sync_wait_on_address_with_timeout(&word, 1, 4, 0, OS_CLOCK_MACH_ABSOLUTE_TIME, 2000000)); break;
        case 11: { time_t x = time(0); struct tm *l = localtime(&x); printf("local time %d %s", l->tm_hour, l->tm_zone); break; }
        case 12: printf("sched_yield %d, raise 0 %d", sched_yield(), raise(0)); break;
        case 13: { struct rlimit l; getrlimit(6, &l); struct proc_taskinfo i; printf("own weight %d, %llu", proc_pidinfo(getpid(), PROC_PIDTASKINFO, 0, &i, sizeof i), i.pti_resident_size >> 20); break; }
        case 14: printf("30 MB deep %d", deep(30000)); break;
        case 15: { char b[32]; printf("getentropy %d, arc4random %d", getentropy(b, 32), arc4random() != 0); break; }
        case 16: { size_t n = 4; int v = 0; printf("sysctl hw.ncpu %d", sysctlbyname("hw.ncpu", &v, &n, 0, 0)); break; }
        case 17: { char *b = 0; for (int i = 0; i < 200000; i++) { b = malloc(100 + i % 5000); b[0] = 1; if (i % 3) free(b); } printf("many small pieces"); break; }
        case 18: { mach_vm_address_t to = 0; vm_prot_t x, y; p = mmap(0, 16384, 3, MAP_PRIVATE | MAP_ANON, -1, 0); printf("REFUSED? remap %d", mach_vm_remap(mach_task_self(), &to, 16384, 0, VM_FLAGS_ANYWHERE, mach_task_self(), (mach_vm_address_t)p, 0, &x, &y, VM_INHERIT_NONE)); break; }
        case 19: { mach_port_t h = mach_host_self(); vm_statistics64_data_t v; mach_msg_type_number_t k = HOST_VM_INFO64_COUNT; printf("REFUSED? host statistics %d", host_statistics64(h, HOST_VM_INFO64, (host_info64_t)&v, &k)); break; }
        case 20: { task_dyld_info_data_t i; mach_msg_type_number_t k = TASK_DYLD_INFO_COUNT; printf("REFUSED? task_info %d", task_info(mach_task_self(), TASK_DYLD_INFO, (task_info_t)&i, &k)); break; }
        case 21: abort(); break;
        default: return 0;
    }
    return 1;
}
int main(int argc, char **argv) {
    struct rlimit l; getrlimit(RLIMIT_STACK, &l); l.rlim_cur = l.rlim_max; setrlimit(RLIMIT_STACK, &l);
    if (argc == 2) { char *a[] = { argv[0], argv[1], "x", 0 }; execv(argv[0], a); }
    for (int n = 0; n < 22; n++) {
        printf("  "); fflush(stdout); pid_t p = fork();
        if (!p) { alarm(5); char *why = 0; uint32_t f = 0x1300; int c = csops(0, 9, &f, 4), r = sandbox_init(argv[1], 0, &why); if (c || r) { printf("NOT LOCKED %d %d %s\n", c, r, why ? why : ""); fflush(stdout); _exit(1); } test(n); fflush(stdout); _exit(0); }
        int st; waitpid(p, &st, 0); if (WIFSIGNALED(st)) printf(" ended test %d by signal %d", n, WTERMSIG(st)); printf("\n"); fflush(stdout);
    }
}
