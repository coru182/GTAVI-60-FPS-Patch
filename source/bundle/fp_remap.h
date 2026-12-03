/* SPDX-License-Identifier: GPL-3.0-or-later
 * GTAVI-60-FPS-Patch: VI-Patch's "First person" on R3 + D-pad Down instead of R3 + D-pad Right.
 *
 * VI-Patch 1.9.1 writes a 156-byte routine at RVA 0x8f692e0 and a jump to it at 0x4bbe045 (e9 rel32 + 14 NOPs).
 * The routine tests the game's button word against 0x2400 (R3 0x0400 + Right 0x2000) in five places: and + cmp on
 * the buttons held now, and + cmp on the buttons already handled, and an or that marks them handled. Once the jump
 * is in place and the routine is byte for byte VI-Patch 1.9.1's (SHA-256 with the five mask bytes put back to
 * 0x24, so none of VI-Patch's code has to be in this repository), each 0x24 becomes the wanted mask: 0x44 = R3
 * 0x0400 + Down 0x4000 (the mask VI-Patch's own "No clothing" uses; this pack keeps No clothing off). Anything
 * else in those bytes: nothing is written. A try cut short is finished on the next one.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define FP_CAVE_RVA   0x08f692e0ull
#define FP_CAVE_LEN   156
#define FP_JMP_RVA    0x04bbe045ull
#define FP_JMP_LEN    19
#define FP_MASK_RIGHT 0x24   /* VI-Patch's: (R3 0x0400 | Right 0x2000) >> 8 */
#define FP_MASK_DOWN  0x44   /* (R3 0x0400 | Down 0x4000) >> 8 */

enum {
    FPR_WAIT = 0,      /* VI-Patch's jump is not there (yet): its first person is off or not in */
    FPR_DONE,          /* moved now */
    FPR_ALREADY,       /* already on the wanted buttons */
    FPR_FOREIGN,       /* not VI-Patch 1.9.1's routine: nothing written */
    FPR_ERROR,         /* read / write failed (game closed?) */
};

/* Game memory, by RVA. write must refuse a game that closed. */
typedef struct {
    int (*read)(void *ctx, uint64_t rva, void *buf, size_t n);          /* 0 = ok */
    int (*write)(void *ctx, uint64_t rva, const void *buf, size_t n);   /* 0 = ok */
    void *ctx;
} fp_mem;

/* SHA-256 of VI-Patch 1.9.1's routine as VI-Patch writes it (masks 0x24). */
extern const char FP_HASH_VIPATCH_191[];
/* Offset of the 0x24 byte of each "00 24 00 00" immediate in the routine. */
extern const uint8_t FP_MASK_OFS[5];

/* VI-Patch's jump: e9 <rel32 to the routine> + 14 NOPs (computed, not copied). */
void fp_jump(uint8_t out[FP_JMP_LEN]);
/* One try: want = FP_MASK_DOWN (or FP_MASK_RIGHT to give VI-Patch its buttons back); hash = the fingerprint above. */
int fp_remap_try(const fp_mem *m, uint8_t want, const char *hash);
const char *fp_result_name(int r);
