/* Where frame generation keeps its code and data inside GTA VI PPSA38500 01.002.001.
 * Addresses are RVAs (game address - 0x400000; the eboot is mapped at 0x400000).
 *
 * GK_LAYOUT_CLASSIC: gk-lzp-lsfg v0.9's own, console-tested addresses. They share memory with
 *   VI-Patch's "Gyro aim" (code at 0x8f6a600 and 0x8f6bc00) and "Unlock hidden settings"
 *   (code at 0x8f69400, rows and switch values at 0xe7c7020..0xe7c7d48), so those two stay off.
 * default ("moved"): code and data moved next to the VI-Patch tweaks this pack turns on, so all of
 *   them can run together. NOT tested on a console. Every spot is checked before it is used
 *   (zero = free); if one is taken, frame generation does not start and the game is left alone.
 *
 * Moved layout, code (free .text tail after the game's last import stub at 0x8f69210):
 *   0x8f69380..0x8f69400  120 Hz wrapper (111 bytes). No VI-Patch 1.9.1 patch uses these bytes.
 *   0x8f6ab60..0x8f6b880  in-game routine, part 1 (entry first). VI-Patch keeps code for
 *                         No clothing, Mandy/Vicky, Freecam and Custom radio here: forced off.
 *   0x8f69580..0x8f6a000  in-game routine, part 2. VI-Patch: No clothing, Mandy/Vicky (forced off).
 *                         PS5 KBM Bridge's 1:1 aim code starts right after, at 0x8f6a000.
 *   0x8f6b9a0..0x8f6bc00  third display buffer routine (460 bytes). VI-Patch: Custom radio's
 *                         radio-inject code (forced off).
 * Moved layout, data (end of the game's last segment, past the game's own .bss, which ends at
 * 0xe7c54e8):
 *   0xe7c5500..0xe7c6210  in-game routine state (struct mh_state, 0xd08 bytes). VI-Patch: Custom
 *                         radio's station copy starts at 0xe7c6000 (forced off).
 *   0xe7c6f80..0xe7c7000  third display buffer record: the classic address (tested), which no
 *                         VI-Patch tweak uses; +0x40 holds the dynamic render scale (the game
 *                         reads it every frame). Classic keeps the scale in the routine state.
 */
#pragma once

#define GKL_BASE 0x400000ULL

#ifdef GK_LAYOUT_CLASSIC
#define GKL_NAME            "classic"
#define GKL_BLOB1_RVA       0x8f6a600ULL   /* entry */
#define GKL_BLOB1_MAX       0x1600ULL      /* up to the third-buffer routine */
#define GKL_BLOB2_RVA       0ULL           /* one part only */
#define GKL_BLOB2_MAX       0ULL
#define GKL_CAVE3_RVA       0x8f6bc00ULL
#define GKL_CAVE3_MAX       0x400ULL
#define GKL_FORCE120_RVA    0x8f69500u
#define GKL_FORCE120_MAX    0x80u
#define GKL_CAVE_STATE_RVA  0xE7C6F80ULL
#define GKL_STATE_RVA       0xE7C7000ULL
#define GKL_STATE_SPAN      0xF00ULL
#else
#define GKL_NAME            "moved"
#define GKL_BLOB1_RVA       0x8f6ab60ULL
#define GKL_BLOB1_MAX       0xD20ULL       /* to 0x8f6b880 (VI-Patch Unlock hidden settings) */
#define GKL_BLOB2_RVA       0x8f69580ULL
#define GKL_BLOB2_MAX       0xA80ULL       /* to 0x8f6a000 (PS5 KBM Bridge 1:1 aim) */
#define GKL_CAVE3_RVA       0x8f6b9a0ULL
#define GKL_CAVE3_MAX       0x260ULL       /* to 0x8f6bc00 (VI-Patch Gyro aim, part 2) */
#define GKL_FORCE120_RVA    0x8f69380u
#define GKL_FORCE120_MAX    0x80u          /* to 0x8f69400 (VI-Patch Unlock hidden settings) */
#define GKL_CAVE_STATE_RVA  0xE7C6F80ULL
#define GKL_STATE_RVA       0xE7C5500ULL
#define GKL_STATE_SPAN      0xD10ULL       /* sizeof(struct mh_state) is 0xd08 in the release build */
#define GKL_DRS_IN_CAVE_STATE 1
#define GKL_DRS_RVA         (GKL_CAVE_STATE_RVA + 0x40ULL)
#endif
