/* Host test of source/bundle/fp_remap.c against a simulated GTA VI.
 *   test_fp_remap [cave.bin]
 * cave.bin: VI-Patch 1.9.1's first-person routine, taken out of the downloaded vi-patch.elf by tests/run.sh (it is
 * never stored in this repository); then the real fingerprint FP_HASH_VIPATCH_191 is checked too. Without it a
 * made-up routine with the same five masks is used, with its own fingerprint. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../source/bundle/fp_remap.h"
#include "../source/bundle/sha256.h"

static uint8_t cave[FP_CAVE_LEN], jmp[FP_JMP_LEN];
static int writes, fail_writes, closed;

static uint8_t *at(uint64_t rva, size_t n) {
    if (rva >= FP_CAVE_RVA && rva + n <= FP_CAVE_RVA + FP_CAVE_LEN) return cave + (rva - FP_CAVE_RVA);
    if (rva >= FP_JMP_RVA && rva + n <= FP_JMP_RVA + FP_JMP_LEN) return jmp + (rva - FP_JMP_RVA);
    return NULL;
}
static int rd(void *ctx, uint64_t rva, void *buf, size_t n) {
    (void)ctx; uint8_t *p = at(rva, n);
    if (!p || closed) return -1;
    memcpy(buf, p, n); return 0;
}
static int wr(void *ctx, uint64_t rva, const void *buf, size_t n) {
    (void)ctx; uint8_t *p = at(rva, n);
    if (!p || closed || fail_writes) return -1;
    assert(rva != FP_JMP_RVA);          /* the jump is VI-Patch's: never written */
    ++writes; memcpy(p, buf, n); return 0;
}
static void hex(const uint8_t d[32], char out[65]) { for (int i = 0; i < 32; ++i) sprintf(out + 2 * i, "%02x", d[i]); }

int main(int argc, char **argv) {
    uint8_t vip[FP_CAVE_LEN];
    char h[65];
    const char *hash;
    if (argc > 1) {
        FILE *f = fopen(argv[1], "rb");
        assert(f && fread(vip, 1, sizeof vip, f) == sizeof vip);
        fclose(f);
        uint8_t d[32]; sha256(vip, sizeof vip, d);
        assert(sha256_hex_eq(d, FP_HASH_VIPATCH_191));   /* the constant is VI-Patch 1.9.1's routine */
        hash = FP_HASH_VIPATCH_191;
        puts("test_fp_remap: VI-Patch 1.9.1's own routine");
    } else {
        for (size_t i = 0; i < sizeof vip; ++i) vip[i] = (uint8_t)(0x90 + i * 7);
        for (int i = 0; i < 5; ++i) { uint8_t *p = vip + FP_MASK_OFS[i] - 1; p[0] = 0; p[1] = FP_MASK_RIGHT; p[2] = p[3] = 0; }
        uint8_t d[32]; sha256(vip, sizeof vip, d); hex(d, h); hash = h;
        puts("test_fp_remap: made-up routine (pass VI-Patch's to check the real fingerprint)");
    }
    for (int i = 0; i < 5; ++i) assert(vip[FP_MASK_OFS[i]] == FP_MASK_RIGHT && !vip[FP_MASK_OFS[i] - 1]);
    fp_mem m = { rd, wr, NULL };

    /* game started, VI-Patch not there yet: zeros */
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_WAIT && !writes);
    /* routine written, jump not yet: still waiting (VI-Patch writes the jump last) */
    memcpy(cave, vip, sizeof cave);
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_WAIT && !writes);
    /* jump in: the five masks become 0x44, nothing else changes, one write */
    fp_jump(jmp);
    assert(jmp[0] == 0xe9 && (int32_t)(jmp[1] | jmp[2] << 8 | jmp[3] << 16 | (uint32_t)jmp[4] << 24) == (int32_t)(FP_CAVE_RVA - FP_JMP_RVA - 5));
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_DONE && writes == 1);
    for (size_t i = 0; i < sizeof cave; ++i) {
        int mask = 0;
        for (int k = 0; k < 5; ++k) mask |= i == FP_MASK_OFS[k];
        assert(cave[i] == (mask ? FP_MASK_DOWN : vip[i]));
    }
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_ALREADY && writes == 1);
    /* a try cut short (two masks changed) is finished */
    memcpy(cave, vip, sizeof cave); cave[FP_MASK_OFS[0]] = cave[FP_MASK_OFS[3]] = FP_MASK_DOWN;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_DONE);
    for (int k = 0; k < 5; ++k) assert(cave[FP_MASK_OFS[k]] == FP_MASK_DOWN);
    /* back to VI-Patch's R3 + D-pad Right */
    assert(fp_remap_try(&m, FP_MASK_RIGHT, hash) == FPR_DONE && !memcmp(cave, vip, sizeof cave));
    /* not VI-Patch 1.9.1's routine: one other byte, another mask (an old R3 + D-pad Up remap), a mask in a wider word */
    int w = writes;
    memcpy(cave, vip, sizeof cave); cave[3] ^= 1;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_FOREIGN);
    memcpy(cave, vip, sizeof cave); cave[FP_MASK_OFS[2]] = 0x14;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_FOREIGN);
    memcpy(cave, vip, sizeof cave); cave[FP_MASK_OFS[4] + 1] = 0x01;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_FOREIGN);
    assert(writes == w);
    /* another jump there: waiting, nothing written */
    memcpy(cave, vip, sizeof cave); jmp[5] = 0xcc;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_WAIT && writes == w);
    fp_jump(jmp);
    /* write refused / game closed */
    fail_writes = 1;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_ERROR && !memcmp(cave, vip, sizeof cave));
    fail_writes = 0; closed = 1;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_ERROR);
    closed = 0;
    assert(fp_remap_try(&m, FP_MASK_DOWN, hash) == FPR_DONE);
    puts("test_fp_remap: ok");
    return 0;
}
