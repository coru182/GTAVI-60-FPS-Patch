/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "fp_remap.h"

#include <string.h>

#include "sha256.h"

const char FP_HASH_VIPATCH_191[] = "2a2fe78c39ec2ee720b7b1e2b2ec31ce22d8683e1c8b3728454ca332c08fdffc";
/* and ecx,0x2400 / cmp ecx,0x2400 (held now), the same on the handled word, or [handled],0x2400 */
const uint8_t FP_MASK_OFS[5] = { 0x42, 0x48, 0x5a, 0x60, 0x70 };

void fp_jump(uint8_t out[FP_JMP_LEN]) {
    int32_t rel = (int32_t)((int64_t)FP_CAVE_RVA - ((int64_t)FP_JMP_RVA + 5));
    out[0] = 0xe9;
    memcpy(out + 1, &rel, 4);
    memset(out + 5, 0x90, FP_JMP_LEN - 5);
}

int fp_remap_try(const fp_mem *m, uint8_t want, const char *hash) {
    uint8_t jmp[FP_JMP_LEN], exp[FP_JMP_LEN], cave[FP_CAVE_LEN], norm[FP_CAVE_LEN], d[32];
    if (m->read(m->ctx, FP_JMP_RVA, jmp, sizeof(jmp))) return FPR_ERROR;
    fp_jump(exp);
    if (memcmp(jmp, exp, sizeof(jmp))) return FPR_WAIT;   /* VI-Patch writes its routine first, the jump last */
    if (m->read(m->ctx, FP_CAVE_RVA, cave, sizeof(cave))) return FPR_ERROR;
    memcpy(norm, cave, sizeof(cave));
    int todo = 0;
    for (int i = 0; i < 5; ++i) {
        uint8_t *p = norm + FP_MASK_OFS[i] - 1;   /* the imm32: 00 xx 00 00 */
        if (p[0] || p[2] || p[3] || (p[1] != FP_MASK_RIGHT && p[1] != FP_MASK_DOWN && p[1] != want)) return FPR_FOREIGN;
        if (p[1] != want) ++todo;
        p[1] = FP_MASK_RIGHT;
    }
    sha256(norm, sizeof(norm), d);
    if (!sha256_hex_eq(d, hash)) return FPR_FOREIGN;
    if (!todo) return FPR_ALREADY;
    /* one write from the first mask byte to the last: the routine never runs with half the masks changed for long */
    uint8_t span[FP_CAVE_LEN], chk[FP_CAVE_LEN];
    const size_t lo = FP_MASK_OFS[0], hi = FP_MASK_OFS[4] + 1;
    memcpy(span, cave, sizeof(cave));
    for (int i = 0; i < 5; ++i) span[FP_MASK_OFS[i]] = want;
    if (m->write(m->ctx, FP_CAVE_RVA + lo, span + lo, hi - lo)) return FPR_ERROR;
    if (m->read(m->ctx, FP_CAVE_RVA, chk, sizeof(chk)) || memcmp(chk, span, sizeof(chk))) return FPR_ERROR;
    return FPR_DONE;
}

const char *fp_result_name(int r) {
    switch (r) {
    case FPR_WAIT: return "waiting for VI-Patch's first person";
    case FPR_DONE: return "buttons changed";
    case FPR_ALREADY: return "already on the wanted buttons";
    case FPR_FOREIGN: return "not VI-Patch 1.9.1's first person: left alone";
    default: return "read/write error";
    }
}
