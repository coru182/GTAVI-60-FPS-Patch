/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "bundle_cfg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ helpers */
static int lower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static int same_key(const char *a, size_t an, const char *b, int nocase) {
    size_t bn = strlen(b);
    if (an != bn) return 0;
    for (size_t i = 0; i < an; ++i) {
        int x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (nocase) { x = lower(x); y = lower(y); }
        if (x != y) return 0;
    }
    return 1;
}

/* One line [p, e): key span and value span (both trimmed). 0 = not a key line. */
static int split_line(const char *p, const char *e, const char **k, size_t *kn, const char **v, size_t *vn) {
    while (p < e && (*p == ' ' || *p == '\t')) ++p;
    if (p == e || *p == '#' || *p == ';') return 0;
    const char *eq = memchr(p, '=', (size_t)(e - p));
    if (!eq) return 0;
    const char *ke = eq;
    while (ke > p && (ke[-1] == ' ' || ke[-1] == '\t')) --ke;
    if (ke == p) return 0;
    const char *vb = eq + 1, *ve = e;
    while (vb < ve && (*vb == ' ' || *vb == '\t')) ++vb;
    while (ve > vb && (ve[-1] == ' ' || ve[-1] == '\t' || ve[-1] == '\r')) --ve;
    *k = p; *kn = (size_t)(ke - p); *v = vb; *vn = (size_t)(ve - vb);
    return 1;
}

int kv_get(const char *text, const char *key, int nocase, char *out, size_t n) {
    int found = 0;
    if (!text) return 0;
    for (const char *p = text; *p;) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        const char *k, *v; size_t kn, vn;
        if (split_line(p, e, &k, &kn, &v, &vn) && same_key(k, kn, key, nocase)) {
            if (out && n) {
                size_t c = vn < n - 1 ? vn : n - 1;
                memcpy(out, v, c);
                out[c] = 0;
            }
            found = 1;          /* the last one wins, as in VI-Patch and the unlocker */
        }
        p = *e ? e + 1 : e;
    }
    return found;
}

int kv_get_int(const char *text, const char *key, int nocase, int def) {
    char v[32];
    if (!kv_get(text, key, nocase, v, sizeof(v)) || !v[0]) return def;
    return atoi(v);
}

int kv_set(char *text, size_t cap, const char *key, const char *value, int nocase) {
    size_t len = strlen(text), klen = strlen(key), vlen = strlen(value);
    int matches = 0, differ = 0;
    for (const char *p = text; *p;) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        const char *k, *v; size_t kn, vn;
        if (split_line(p, e, &k, &kn, &v, &vn) && same_key(k, kn, key, nocase)) {
            ++matches;
            /* the unlocker only reads keys at the start of a line, spelled as it expects */
            if (vn != vlen || memcmp(v, value, vlen) || k != p || memcmp(k, key, klen)) differ = 1;
        }
        p = *e ? e + 1 : e;
    }
    if (matches && !differ) return 0;

    size_t need = len + 2 + klen + 1 + vlen + 1;
    if (matches) need = len + (size_t)matches * (klen + 1 + vlen + 1) + 1;
    char *tmp = malloc(need + 1);
    if (!tmp) return -1;
    size_t o = 0;
    if (matches) {
        for (const char *p = text; *p;) {
            const char *e = strchr(p, '\n');
            const char *end = e ? e : p + strlen(p);
            const char *k, *v; size_t kn, vn;
            if (split_line(p, end, &k, &kn, &v, &vn) && same_key(k, kn, key, nocase)) {
                o += (size_t)sprintf(tmp + o, "%s=%s", key, value);
            } else {
                memcpy(tmp + o, p, (size_t)(end - p));
                o += (size_t)(end - p);
            }
            if (e) tmp[o++] = '\n';
            p = e ? e + 1 : end;
        }
    } else {
        memcpy(tmp, text, len);
        o = len;
        if (o && tmp[o - 1] != '\n') tmp[o++] = '\n';
        o += (size_t)sprintf(tmp + o, "%s=%s\n", key, value);
    }
    tmp[o] = 0;
    if (o + 1 > cap) { free(tmp); return -1; }
    memcpy(text, tmp, o + 1);
    free(tmp);
    return 1;
}

int kv_set_int(char *text, size_t cap, const char *key, int v, int nocase) {
    char b[16];
    snprintf(b, sizeof(b), "%d", v);
    return kv_set(text, cap, key, b, nocase);
}

/* ------------------------------------------------------------------ settings */
void bundle_settings_defaults(BundleSettings *s) {
    s->framegen = 1;
    s->layout = LAYOUT_MOVED;
    s->vipatch = 1;
    s->fp_down = 1;
    s->fov = 120;
}

static int onoff(const char *v) { return atoi(v) != 0 || !strcmp(v, "on") || !strcmp(v, "yes") || !strcmp(v, "true"); }

int bundle_settings_parse(const char *text, BundleSettings *s) {
    int n = 0;
    char v[32];
    if (kv_get(text, "framegen", 1, v, sizeof(v)) && v[0]) { s->framegen = onoff(v); ++n; }
    if (kv_get(text, "vipatch", 1, v, sizeof(v)) && v[0]) { s->vipatch = onoff(v); ++n; }
    if (kv_get(text, "layout", 1, v, sizeof(v))) {
        if (!strcmp(v, "moved")) { s->layout = LAYOUT_MOVED; ++n; }
        else if (!strcmp(v, "classic")) { s->layout = LAYOUT_CLASSIC; ++n; }
    }
    if (kv_get(text, "first_person_keys", 1, v, sizeof(v))) {
        if (!strcmp(v, "down")) { s->fp_down = 1; ++n; }
        else if (!strcmp(v, "right")) { s->fp_down = 0; ++n; }
    }
    if (kv_get(text, "fov", 1, v, sizeof(v)) && v[0]) {
        int f = atoi(v);
        s->fov = f < 30 ? 30 : f > 400 ? 400 : f;
        ++n;
    }
    return n;
}

int bundle_settings_is_v1(const char *text) {
    return strstr(text, "GTAVI 60 FPS Patch 1.") != NULL || kv_get(text, "fps_unlocker", 1, NULL, 0) ||
           kv_get(text, "leonida", 1, NULL, 0) || kv_get(text, "kbm_start", 1, NULL, 0);
}

const char *bundle_layout_name(int layout) { return layout == LAYOUT_CLASSIC ? "classic" : "moved"; }

const char *bundle_settings_template(void) {
    return
        "# " BUNDLE_NAME " " BUNDLE_VERSION " settings. 1 = on, 0 = off. Read every time the payload starts.\n"
        "# Delete this file to put the pack's tweak list back into /data/vi-patch/vipatch.txt.\n"
        "\n"
        "# Frame generation (gk-lzp-lsfg v0.9): 2x LSFG, 40 real FPS target, 4K at 120 Hz.\n"
        "# Needs your private /data/lpz/lossless.pack, 120 Hz + VRR, and a restart after each game session.\n"
        "framegen=1\n"
        "# Where frame generation lives in the game's memory:\n"
        "#   moved   = next to all the VI-Patch tweaks (not tested on a console)\n"
        "#   classic = gk-lzp-lsfg's tested addresses; VI-Patch's Gyro aim and Unlock hidden settings\n"
        "#             (and with it the VI-PATCH tab in the game's settings) stay off\n"
        "layout=moved\n"
        "# VI-Patch (ZiZc3): weather fix, uncensored, first person, skip intro logos, hidden settings,\n"
        "# third-person FOV, gyro aim, no vignette / dark edges / motion blur / DOF / lens flare /\n"
        "# camera shake. Switch them in the game: Settings > VI-PATCH.\n"
        "vipatch=1\n"
        "# First person: down = R3 + D-pad Down, right = R3 + D-pad Right (VI-Patch's own)\n"
        "first_person_keys=down\n"
        "# Third-person FOV for a new /data/vi-patch/fov.txt (100 = game, 120 = 90 degrees).\n"
        "# Used only when there is no fov.txt; change it while you play in fov.txt itself.\n"
        "fov=120\n";
}

/* ------------------------------------------------------------------ VI-Patch 1.9.1 names */
const char *const VIP_ON_FIRST[] = {
    "Weather fix", "Uncensored", "First person", "Skip intro logos", "Unlock hidden settings", "FOV",
    "Gyro aim", "No Vignette", "No Dark Edges", "No Motion Blur", "No depth of field", "No lens flare",
    "No Camera Shake",
};
const char *const VIP_OFF_FIRST[] = {
    "Weather fix Classic",                /* VI-Patch: use Weather fix or Weather fix Classic, not both */
    "Ultrawide 21:9", "Ultrawide 32:9",   /* VI-Patch turns FOV off while an ultrawide patch is on */
};
const char *const VIP_OFF_FRAMEGEN[] = {
    "60 FPS", "40 FPS",                   /* the same frame-time code and values frame generation sets */
    "120 Hz",                             /* the same sceVideoOutOpen slot as frame generation's 120 Hz wrapper */
    "1080p", "720p",                      /* the same render-scale function frame generation changes */
    "PS5 preset on PS5 Pro with PSSR", "PS5 preset on PS5 Pro with TAA",   /* PS5 Pro graphics tiers; the frame generation is for the base PS5 */
    "Close game fix",                     /* frame generation brings its own close fix: one owner */
};
const char *const VIP_OFF_MOVED[] = {     /* their code / data areas hold frame generation in the moved layout */
    "No clothing", "Mandy replaces Lucia", "Vicky replaces Lucia", "Freecam", "Custom radio",
};
const char *const VIP_OFF_CLASSIC[] = {   /* the same in the classic layout */
    "Gyro aim", "Unlock hidden settings", "No clothing", "Mandy replaces Lucia", "Vicky replaces Lucia",
    "Freecam", "Custom radio",
};
#define N(a) (sizeof(a) / sizeof((a)[0]))
const size_t VIP_ON_FIRST_N = N(VIP_ON_FIRST), VIP_OFF_FIRST_N = N(VIP_OFF_FIRST),
             VIP_OFF_FRAMEGEN_N = N(VIP_OFF_FRAMEGEN), VIP_OFF_MOVED_N = N(VIP_OFF_MOVED),
             VIP_OFF_CLASSIC_N = N(VIP_OFF_CLASSIC);

/* ------------------------------------------------------------------ plans */
static int setn(char *text, size_t cap, const char *key, int v, int *changed, bundle_log_fn log) {
    int r = kv_set_int(text, cap, key, v, 1);
    if (r < 0) { if (log) log("vipatch.txt: no room to set %s=%d", key, v); return -1; }
    if (r > 0) { ++*changed; if (log) log("vipatch.txt: %s=%d", key, v); }
    return 0;
}

static int setall(char *text, size_t cap, const char *const *keys, size_t n, int v, int *changed, bundle_log_fn log) {
    for (size_t i = 0; i < n; ++i) if (setn(text, cap, keys[i], v, changed, log)) return -1;
    return 0;
}

int bundle_plan_vipatch(char *text, size_t cap, int first_run, const BundleSettings *s, bundle_log_fn log) {
    int ch = 0;
    if (first_run) {
        if (setall(text, cap, VIP_ON_FIRST, VIP_ON_FIRST_N, 1, &ch, log)) return -1;
        if (setall(text, cap, VIP_OFF_FIRST, VIP_OFF_FIRST_N, 0, &ch, log)) return -1;
    }
    if (s->framegen) {
        if (setall(text, cap, VIP_OFF_FRAMEGEN, VIP_OFF_FRAMEGEN_N, 0, &ch, log)) return -1;
        if (s->layout == LAYOUT_CLASSIC) {
            if (setall(text, cap, VIP_OFF_CLASSIC, VIP_OFF_CLASSIC_N, 0, &ch, log)) return -1;
        } else if (setall(text, cap, VIP_OFF_MOVED, VIP_OFF_MOVED_N, 0, &ch, log)) return -1;
    }
    /* VI-Patch's No clothing is R3 + D-pad Down too */
    if (s->fp_down && kv_get_int(text, "First person", 1, 0) && setn(text, cap, "No clothing", 0, &ch, log)) return -1;
    if (kv_get_int(text, "Weather fix", 1, 1) && setn(text, cap, "Weather fix Classic", 0, &ch, log)) return -1;
    return ch;
}

int bundle_fov_text(char *out, size_t n, int fov) {
    return snprintf(out, n,
        "# VI-Patch third person FOV: percent of the normal view (100 = game), 30 to 400.\n"
        "# Save the file and the view changes within about a second while you play.\n"
        "# 100 = 80 deg wide, 120 = 90, 150 = 103, 200 = 118, 300 = 137, 400 = 147.\n"
        "# First person FOV: the game's own slider (Settings > Camera > First Person), and on top of it\n"
        "# Settings > VI-PATCH > Camera > First Person FOV (wider range).\n"
        "# (written by " BUNDLE_NAME " " BUNDLE_VERSION ")\n"
        "fov=%d\n", fov);
}
