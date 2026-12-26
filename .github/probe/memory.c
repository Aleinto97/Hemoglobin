// What gives memory back on each macOS after large pieces of it were used. Goes away again.
#include <libproc.h>
#include <malloc/malloc.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
static double mb(void) { struct rusage_info_v4 r; proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&r); return r.ri_phys_footprint / 1e6; }
static void *work(void *x) { for (int i = 0; i < 6; i++) { char *p = malloc(40 << 20); memset(p, 1, 40 << 20); p = realloc(p, 90 << 20); memset(p, 1, 90 << 20); free(p); } return 0; }
int main(int argc, char **argv) {
    double a = mb(); work(0); double b = mb(); pthread_t t[3]; for (int i = 0; i < 3; i++) pthread_create(&t[i], 0, work, 0); for (int i = 0; i < 3; i++) pthread_join(t[i], 0);
    double c = mb(); size_t r = malloc_zone_pressure_relief(0, 0); double d = mb(); r += malloc_zone_pressure_relief(malloc_default_zone(), 0); double e = mb(); sleep(3);
    printf("  %-60s start %.0f, after large pieces %.0f, in threads too %.0f, relief gave %zu MB: %.0f, %.0f, 3 s later %.0f MB\n", argc > 1 ? argv[1] : "", a, b, c, r >> 20, d, e, mb());
    char *p = malloc(100 << 20); memset(p, 1, 100 << 20); double f = mb(); madvise((void *)(((uintptr_t)p + 16383) & ~16383ul), (100 << 20) - 16384, 7); double g = mb(); free(p); printf("    100 MB more %.0f, advised as free %.0f, freed %.0f\n", f, g, mb());
}
