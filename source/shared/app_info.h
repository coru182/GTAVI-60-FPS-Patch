#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Measured on the owner's FW 13.60 console. The title begins at byte 16 of
 * sceKernelGetAppInfo's output; the older LPZ struct mislabeled its first four
 * bytes as app_type and exposed only "38500" through title_id.
 * GTAVI-60-FPS-Patch: the buffer is 256 bytes and the title is looked for anywhere in it, as VI-Patch and PS5 KBM
 * Bridge do, so another firmware's layout neither overruns the buffer nor hides the game (only 13.60 was measured). */
typedef struct {
  uint32_t app_id;
  uint64_t u1;
  char title_id[10];
  char u2[0x40];
  char u3[0xA0];
} app_info_t;

_Static_assert(offsetof(app_info_t, title_id) == 16, "AppInfo title offset");
_Static_assert(sizeof(app_info_t) == 256, "AppInfo buffer size");
static inline int app_info_has_title(const app_info_t *ai, const char *tid) {
  const char *p = (const char *)ai; size_t n = strlen(tid);
  for (size_t i = 0; i + n <= sizeof *ai; i++) if (!memcmp(p + i, tid, n)) return 1;
  return 0;
}

#define GTA6_TITLE_ID "PPSA38500"
