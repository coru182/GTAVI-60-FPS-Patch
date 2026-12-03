/* SPDX-License-Identifier: GPL-3.0-or-later
 * GTAVI-60-FPS-Patch 2.0: the pack's own settings and the edits it makes to VI-Patch's text configs
 * (/data/vi-patch/vipatch.txt, fov.txt). Pure C, no PS5 calls: tested on a PC (tests/test_cfg.c).
 */
#pragma once
#include <stddef.h>

#define BUNDLE_NAME     "GTAVI-60-FPS-Patch"
#define BUNDLE_VERSION  "2.0.1"
#define BUNDLE_DIR      "/data/gtavi-60fps"
#define BUNDLE_SETTINGS BUNDLE_DIR "/settings.txt"
#define VIP_DIR         "/data/vi-patch"
#define VIP_CFG         VIP_DIR "/vipatch.txt"
#define VIP_FOV         VIP_DIR "/fov.txt"

enum { LAYOUT_MOVED = 0, LAYOUT_CLASSIC = 1 };

typedef struct {
    int framegen;   /* 1: gk-lzp-lsfg frame generation (needs /data/lpz/lossless.pack) */
    int layout;     /* LAYOUT_*: where frame generation lives in the game's memory */
    int vipatch;    /* 1: start VI-Patch with the pack's tweak list */
    int fp_down;    /* 1: VI-Patch first person on R3 + D-pad Down; 0: VI-Patch's own R3 + D-pad Right */
    int fov;        /* third-person FOV for a new fov.txt (percent, VI-Patch: 100 = game) */
} BundleSettings;

void bundle_settings_defaults(BundleSettings *s);
/* Unknown keys / bad values are ignored. Returns how many keys it understood. */
int  bundle_settings_parse(const char *text, BundleSettings *s);
/* settings.txt as written on the first run. */
const char *bundle_settings_template(void);
/* 1 when the text is the settings.txt of this repository's 1.x bundle (same path, other keys): replaced. */
int bundle_settings_is_v1(const char *text);
const char *bundle_layout_name(int layout);

/* ---- key=value files ---------------------------------------------------------
 * A line "key = value" ('#' starts a comment line). nocase: VI-Patch matches names
 * without case. kv_get returns 1 and the trimmed value when the key is there (the last line wins). */
int kv_get(const char *text, const char *key, int nocase, char *out, size_t n);
int kv_get_int(const char *text, const char *key, int nocase, int def);
/* Set every "key=" line to "key=value" (written with this spelling of the key), or add
 * one at the end. Returns 1 changed, 0 already so, -1 no room (text unchanged). */
int kv_set(char *text, size_t cap, const char *key, const char *value, int nocase);
int kv_set_int(char *text, size_t cap, const char *key, int v, int nocase);

/* ---- what the pack writes ---------------------------------------------------- */
typedef void (*bundle_log_fn)(const char *fmt, ...);

/* The VI-Patch 1.9.1 tweak names the pack switches (also read by tests/check_layout.py). */
extern const char *const VIP_ON_FIRST[];      /* the 13 tweaks: on the first time */
extern const char *const VIP_OFF_FIRST[];     /* off the first time */
extern const char *const VIP_OFF_FRAMEGEN[];  /* off every start while frame generation is on */
extern const char *const VIP_OFF_MOVED[];     /* ...and with the moved layout */
extern const char *const VIP_OFF_CLASSIC[];   /* ...and with the classic layout */
extern const size_t VIP_ON_FIRST_N, VIP_OFF_FIRST_N, VIP_OFF_FRAMEGEN_N, VIP_OFF_MOVED_N, VIP_OFF_CLASSIC_N;

/* vipatch.txt. first_run: the 13 tweaks on (later starts keep what you change in the game's VI-PATCH tab).
 * Every start: what frame generation needs off, No clothing off while first person uses R3 + D-pad Down,
 * Weather fix Classic off while Weather fix is on. Returns the number of keys changed, -1 = no room. */
int bundle_plan_vipatch(char *text, size_t cap, int first_run, const BundleSettings *s, bundle_log_fn log);
/* A new fov.txt (comments + fov=). */
int bundle_fov_text(char *out, size_t n, int fov);
