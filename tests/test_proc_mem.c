/* Game-memory copies on a PC, against a stand-in for the PS5 SDK's kernel_proc_copyin / kernel_proc_copyout as they
 * behave when the debugger copy is refused (firmware 11.60, GTA VI's code pages): page-table copy, each piece limited
 * by the whole length instead of what is left (sdk/crt/kernel_procio.c: "if(plen > len) plen = len;").
 * 1. The raw SDK copy of 2.0's routine part 1 (2884 bytes at 0x936ab60) runs past 0x936b000 onto 0x936b880, where
 *    VI-Patch's code is: the crash seen on the console (RIP 0x936b8bd).
 * 2. shared/game_exit_guard.h's page-by-page copies are exact, both ways, for every offset and length tried. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "host/include/sys/sysctl.h"
#include "host/include/sys/user.h"

#define PAGE 0x1000u
#define NPAGES 64
#define VBASE 0x9340000ull                 /* the game's last code pages, 0x9340000..0x9380000 */
static uint8_t phys[(NPAGES + 8) * PAGE];  /* "physical" memory: page i of VBASE is frame perm[i] (scattered) */
static unsigned perm[NPAGES];
static int calls, max_piece;

static uint8_t *frame(uint64_t va, size_t *left) {    /* like kernel_proc_getpaddr: address in its frame, bytes to frame end */
    if (va < VBASE || va >= VBASE + NPAGES * PAGE) return NULL;
    uint64_t i = (va - VBASE) / PAGE, off = va % PAGE;
    *left = PAGE - off;
    return phys + (size_t)perm[i] * PAGE + off;
}
/* the SDK's fallback, bug included */
int kernel_proc_copyin(pid_t pid, const void *buf, intptr_t addr, size_t len) {
    (void)pid; ++calls; if ((int)len > max_piece) max_piece = (int)len;
    for (size_t i = 0, plen; i < len; i += plen) {
        uint8_t *p = frame(addr + i, &plen);
        if (!p) return -1;
        if (plen > len) plen = len;
        memcpy(p, (const uint8_t *)buf + i, plen);
    }
    return 0;
}
int kernel_proc_copyout(pid_t pid, intptr_t addr, void *buf, size_t len) {
    (void)pid; ++calls; if ((int)len > max_piece) max_piece = (int)len;
    for (size_t i = 0, plen; i < len; i += plen) {
        uint8_t *p = frame(addr + i, &plen);
        if (!p) return -1;
        if (plen > len) plen = len;
        memcpy((uint8_t *)buf + i, p, plen);
    }
    return 0;
}
int host_sysctl(const int *name, unsigned namelen, void *old, size_t *oldlen, const void *newp, size_t newlen) {
    (void)newp; (void)newlen;
    if (namelen != 4 || name[3] != 42) return -1;
    struct kinfo_proc ki; memset(&ki, 0, sizeof ki);
    ki.ki_structsize = sizeof ki; ki.ki_pid = 42; ki.ki_stat = 2;
    if (old) memcpy(old, &ki, sizeof ki);
    *oldlen = sizeof ki;
    return 0;
}
#define GK_EXIT_GUARD
#include "../source/shared/game_exit_guard.h"

static uint8_t at(uint64_t va) { size_t l; return *frame(va, &l); }

int main(void) {
    for (unsigned i = 0; i < NPAGES; ++i) perm[i] = (i * 37 + 11) % (NPAGES + 8);   /* distinct, not in order */
    for (unsigned i = 0; i < NPAGES; ++i) for (unsigned j = 0; j < i; ++j) assert(perm[i] != perm[j]);
    static uint8_t blob[4 * PAGE + 4096], back[4 * PAGE + 64];
    for (size_t i = 0; i < sizeof blob; ++i) blob[i] = (uint8_t)(0x40 + i * 13);

    /* 1. the SDK copy itself: 2884 bytes at 0x936ab60 reach 0x936b880 (VI-Patch's hook) and beyond */
    memset(phys, 0xcc, sizeof phys);
    assert(!kernel_proc_copyin(42, blob, 0x936ab60, 2884));
    assert(at(0x936b6a4) != 0xcc && at(0x936b880) != 0xcc && at(0x936b8bd) != 0xcc && at(0x936bb43) != 0xcc);
    assert(at(0x936bb44) == 0xcc);
    puts("SDK fallback copy: 2884 bytes from 0x936ab60 also overwrite 0x936b6a4..0x936bb44 (VI-Patch 0x936b880, routine 0x936b9a0)");

    /* 2. page by page: exact, every start offset in a page and lengths up to 3 pages */
    for (uint64_t start = 0x936a000 - 64; start < 0x936a000 + 64; start += 7)
        for (size_t len = 1; len <= 3 * PAGE + 5; len += 397) {
            memset(phys, 0xcc, sizeof phys);
            calls = 0; max_piece = 0;
            assert(!game_exit_guard_copyin(42, blob, start, len));
            for (uint64_t va = start - 300; va < start + len + 300; ++va) {
                uint8_t want = (va >= start && va < start + len) ? blob[va - start] : 0xcc;
                assert(at(va) == want);
            }
            assert(max_piece <= (int)PAGE);
            memset(back, 0x5a, sizeof back);
            assert(!game_exit_guard_copyout(42, start, back, len));
            assert(!memcmp(back, blob, len));
            for (size_t k = len; k < len + 64 && k < sizeof back; ++k) assert(back[k] == 0x5a);   /* nothing past the end */
        }
    /* 2.0's routine, the two parts and the state as the moved layout writes them */
    memset(phys, 0xcc, sizeof phys);
    assert(!game_exit_guard_copyin(42, blob, 0x936ab60, 2884));
    assert(at(0x936b6a4) == 0xcc && at(0x936b880) == 0xcc && at(0x936b8bd) == 0xcc);
    assert(at(0x936ab60) == blob[0] && at(0x936b6a3) == blob[2883]);
    /* a dead game is not touched */
    assert(game_exit_guard_copyin(43, blob, 0x936ab60, 16) == -1);
    puts("test_proc_mem: ok");
    return 0;
}
