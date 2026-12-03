/* The console side of tests/test_launcher.py, on a PC:
 *   $HOST_ROOT/data/...      the PS5's /data
 *   $HOST_ROOT/procs         running processes, one "pid comm title-id" per line (the harness edits it)
 *   $HOST_ROOT/game.mem      GTA VI's memory from 0x400000 (sparse file, shared with the harness)
 *   $HOST_ROOT/notify.log    notifications
 *   ELFLDR_PORT / VIP_LOCK_PORT   stand-ins for 9021 and VI-Patch's 47991 */
/* this file is the real implementation: undo the redirections of shim.h (force-included in every file) */
#undef fopen
#undef mkdir
#undef stat
#undef rename
#undef unlink
#undef kill
#undef sleep
#undef connect
#undef bind
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "include/sys/sysctl.h"
#include "include/sys/user.h"
#include "../../source/shared/app_info.h"

const off_t KERNEL_OFFSET_PROC_P_VMSPACE = 0, KERNEL_OFFSET_VMSPACE_VM_PMAP = 0;   /* no page-table path on a PC */
static const char *root(void) { const char *r = getenv("HOST_ROOT"); return r ? r : "."; }
static const char *map(const char *p, char *buf, size_t n) {
    if (!strncmp(p, "/data", 5)) { snprintf(buf, n, "%s%s", root(), p); return buf; }
    return p;
}
FILE *host_fopen(const char *path, const char *mode) { char b[512]; return fopen(map(path, b, sizeof b), mode); }
int host_mkdir(const char *path, mode_t mode) { char b[512]; return mkdir(map(path, b, sizeof b), mode); }
int host_stat(const char *path, struct stat *st) { char b[512]; return stat(map(path, b, sizeof b), st); }
int host_rename(const char *a, const char *b) { char x[512], y[512]; return rename(map(a, x, sizeof x), map(b, y, sizeof y)); }
int host_unlink(const char *path) { char b[512]; return unlink(map(path, b, sizeof b)); }
unsigned host_sleep(unsigned s) { usleep(s * 100000); return 0; }   /* 10x faster */

static int port_env(int port) {
    const char *e = port == 9021 ? getenv("ELFLDR_PORT") : port == 47991 ? getenv("VIP_LOCK_PORT") : NULL;
    return e ? atoi(e) : port;
}
static const struct sockaddr *fix(const struct sockaddr *a, struct sockaddr_in *tmp) {
    if (a->sa_family != AF_INET) return a;
    memcpy(tmp, a, sizeof *tmp);
    tmp->sin_port = htons(port_env(ntohs(tmp->sin_port)));
    return (struct sockaddr *)tmp;
}
int host_connect(int s, const struct sockaddr *a, socklen_t n) { struct sockaddr_in t; return connect(s, fix(a, &t), n); }
int host_bind(int s, const struct sockaddr *a, socklen_t n) { struct sockaddr_in t; return bind(s, fix(a, &t), n); }

/* processes */
struct fproc { pid_t pid; char comm[20], tid[16]; };
static int procs(struct fproc *out, int max) {
    char p[512]; snprintf(p, sizeof p, "%s/procs", root());
    FILE *f = fopen(p, "r"); int n = 0;
    if (!f) return 0;
    while (n < max && fscanf(f, "%d %19s %15s", &out[n].pid, out[n].comm, out[n].tid) == 3) ++n;
    fclose(f); return n;
}
static int alive(pid_t pid) { struct fproc p[16]; int n = procs(p, 16); for (int i = 0; i < n; ++i) if (p[i].pid == pid) return 1; return 0; }
int host_kill(pid_t pid, int sig) { (void)sig; if (alive(pid)) return 0; errno = ESRCH; return -1; }
int host_sysctl(const int *name, unsigned namelen, void *old, size_t *oldlen, const void *newp, size_t newlen) {
    (void)newp; (void)newlen;
    if (namelen == 2 && name[1] == KERN_BOOTTIME) {
        struct { long sec, usec; } tv = { 1000, 0 };
        if (old) memcpy(old, &tv, *oldlen < sizeof tv ? *oldlen : sizeof tv);
        *oldlen = sizeof tv; return 0;
    }
    struct fproc p[16]; int n = procs(p, 16), k = 0;
    struct kinfo_proc ki[16];
    for (int i = 0; i < n; ++i) {
        if (namelen == 4 && name[2] == KERN_PROC_PID && p[i].pid != name[3]) continue;
        memset(&ki[k], 0, sizeof ki[k]);
        ki[k].ki_structsize = sizeof ki[k]; ki[k].ki_pid = p[i].pid;
        snprintf(ki[k].ki_comm, sizeof ki[k].ki_comm, "%s", p[i].comm); ++k;
    }
    if (namelen == 4 && name[2] == KERN_PROC_PID && !k) { errno = ESRCH; return -1; }
    size_t need = k * sizeof ki[0];
    if (old) { if (*oldlen < need) { errno = ENOMEM; return -1; } memcpy(old, ki, need); }
    *oldlen = need; return 0;
}
int sceKernelGetAppInfo(pid_t pid, app_info_t *info) {
    struct fproc p[16]; int n = procs(p, 16);
    for (int i = 0; i < n; ++i) if (p[i].pid == pid) { snprintf(info->title_id, sizeof info->title_id, "%s", p[i].tid); return 0; }
    return -1;
}
typedef struct { char unused[45]; char message[3075]; } req_t;
int sceKernelSendNotificationRequest(int device, req_t *req, size_t size, int blocking) {
    (void)device; (void)blocking;
    if (size != sizeof *req) return -1;
    char p[512]; snprintf(p, sizeof p, "%s/notify.log", root());
    FILE *f = fopen(p, "a"); if (!f) return -1;
    fprintf(f, "%s\n", req->message);
    fclose(f); return 0;
}
/* GTA VI's memory: the game pid in procs owns game.mem (0x400000 .. 0x400000 + 0xE800000) */
#define GBASE 0x400000ull
#define GSIZE 0xE800000ull
static uint8_t *mem(pid_t pid, intptr_t a, size_t n) {
    static uint8_t *m;
    if (!alive(pid) || (uint64_t)a < GBASE || (uint64_t)a + n > GBASE + GSIZE) return NULL;
    if (!m) {
        char p[512]; snprintf(p, sizeof p, "%s/game.mem", root());
        int fd = open(p, O_RDWR); if (fd < 0) return NULL;
        m = mmap(NULL, GSIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); close(fd);
        if (m == MAP_FAILED) { m = NULL; return NULL; }
    }
    return m + ((uint64_t)a - GBASE);
}
/* the SDK's copies go wrong across a 4 KB page boundary (tests/test_proc_mem.c): every caller must split at pages */
static void one_page(intptr_t a, size_t n) {
    if ((a & 0xfff) + n > 0x1000) { fprintf(stderr, "kernel_proc_copy* across a page: %#lx + %zu\n", (long)a, n); abort(); }
}
int kernel_proc_copyout(pid_t pid, intptr_t a, void *buf, size_t n) { one_page(a, n); uint8_t *p = mem(pid, a, n); if (!p) return -1; memcpy(buf, p, n); return 0; }
int kernel_proc_copyin(pid_t pid, const void *buf, intptr_t a, size_t n) { one_page(a, n); uint8_t *p = mem(pid, a, n); if (!p) return -1; memcpy(p, buf, n); return 0; }
int32_t kernel_copyin(const void *u, intptr_t k, size_t n) { (void)u; (void)k; (void)n; return -1; }
int32_t kernel_copyout(intptr_t k, void *u, size_t n) { (void)u; (void)k; (void)n; return -1; }
uint64_t kernel_getlong(intptr_t a) { (void)a; return 0; }
intptr_t kernel_get_proc(pid_t pid) { (void)pid; return 0; }
int kernel_get_vmem_protection(pid_t pid, intptr_t a, size_t n) { (void)pid; (void)a; (void)n; return 5; }
int kernel_mprotect(pid_t pid, intptr_t a, size_t n, int prot) { (void)pid; (void)a; (void)n; (void)prot; return 0; }
