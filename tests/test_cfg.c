/* Host test of source/bundle/bundle_cfg.c: settings, and the edits to VI-Patch's vipatch.txt. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../source/bundle/bundle_cfg.h"

static int logs;
static void logf_(const char *fmt, ...) { va_list ap; va_start(ap, fmt); va_end(ap); ++logs; }
static int get(const char *t, const char *k) { return kv_get_int(t, k, 1, -1); }

/* vipatch.txt as VI-Patch 1.9.1 writes it the first time (names and defaults only) */
static const char VIP_DEFAULT[] =
    "# VI-Patch Payload 1.9.1: 1 = on, 0 = off.\n\n"
    "60 FPS=1\n40 FPS=0\n1080p=0\n720p=0\nFirst person=0\nNo Vignette=0\nNo depth of field=0\nNo lens flare=0\n"
    "No Motion Blur=0\nNo Bloom=0\nNo Camera Shake=0\nFreecam=0\nGyro aim=0\n120 Hz=1\nCustom radio=0\n"
    "Skip intro logos=0\nWeather fix=1\nWeather fix Classic=0\nNo clothing=0\nMandy replaces Lucia=0\n"
    "Vicky replaces Lucia=0\nClose game fix=0\nUncensored=0\nPS5 preset on PS5 Pro with PSSR=0\n"
    "PS5 preset on PS5 Pro with TAA=0\nNo Dark Edges=0\nUnlock hidden settings=1\nUltrawide 21:9=0\n"
    "Ultrawide 32:9=0\nFOV=1\n";

int main(void) {
    BundleSettings s;
    char t[8192];

    /* settings: defaults, template round trip, values */
    bundle_settings_defaults(&s);
    assert(s.framegen == 1 && s.layout == LAYOUT_MOVED && s.vipatch == 1 && s.fp_down == 1 && s.fov == 120);
    BundleSettings r; memset(&r, 0x55, sizeof r); bundle_settings_defaults(&r);
    assert(bundle_settings_parse(bundle_settings_template(), &r) == 5);
    assert(!memcmp(&r, &s, sizeof r));
    assert(bundle_settings_parse("framegen=0\nlayout = classic\nvipatch=no\nfirst_person_keys=right\nfov=999\n", &r) == 5);
    assert(r.framegen == 0 && r.layout == LAYOUT_CLASSIC && r.vipatch == 0 && r.fp_down == 0 && r.fov == 400);
    assert(bundle_settings_parse("layout=sideways\nfirst_person_keys=up\nfov=\n# framegen=0\n", &r) == 0);
    assert(r.layout == LAYOUT_CLASSIC && r.fp_down == 0 && r.framegen == 0);
    assert(!strcmp(bundle_layout_name(LAYOUT_CLASSIC), "classic") && !strcmp(bundle_layout_name(LAYOUT_MOVED), "moved"));
    /* this repository's 1.x bundle used the same path */
    assert(bundle_settings_is_v1("# GTAVI 60 FPS Patch 1.0: bundle settings. 1 = on, 0 = off.\nvipatch=1\n"));
    assert(bundle_settings_is_v1("vipatch=1\nfps_unlocker=1\n") && bundle_settings_is_v1("kbm_start=standby\n"));
    assert(!bundle_settings_is_v1(bundle_settings_template()) && !bundle_settings_is_v1("framegen=0\n"));

    /* first run, moved layout, from VI-Patch's own defaults */
    bundle_settings_defaults(&s);
    strcpy(t, VIP_DEFAULT);
    int n = bundle_plan_vipatch(t, sizeof t, 1, &s, logf_);
    assert(n > 0 && logs == n);
    for (size_t i = 0; i < VIP_ON_FIRST_N; ++i) assert(get(t, VIP_ON_FIRST[i]) == 1);
    for (size_t i = 0; i < VIP_OFF_FRAMEGEN_N; ++i) assert(get(t, VIP_OFF_FRAMEGEN[i]) == 0);
    for (size_t i = 0; i < VIP_OFF_MOVED_N; ++i) assert(get(t, VIP_OFF_MOVED[i]) == 0);
    assert(get(t, "60 FPS") == 0 && get(t, "120 Hz") == 0 && get(t, "Weather fix Classic") == 0 && get(t, "No Bloom") == 0);
    assert(get(t, "Unlock hidden settings") == 1 && get(t, "Gyro aim") == 1);
    assert(bundle_plan_vipatch(t, sizeof t, 1, &s, NULL) == 0);      /* nothing left to change */
    assert(strstr(t, "# VI-Patch Payload 1.9.1") == t);              /* comments kept */

    /* later start: the player's own choices stay, what frame generation needs is enforced again */
    kv_set_int(t, sizeof t, "No Vignette", 0, 1);
    kv_set_int(t, sizeof t, "No Bloom", 1, 1);
    kv_set_int(t, sizeof t, "120 Hz", 1, 1);
    kv_set_int(t, sizeof t, "freecam", 1, 1);                       /* any case: VI-Patch matches without case */
    n = bundle_plan_vipatch(t, sizeof t, 0, &s, NULL);
    assert(n == 2 && get(t, "120 Hz") == 0 && get(t, "Freecam") == 0);
    assert(get(t, "No Vignette") == 0 && get(t, "No Bloom") == 1);

    /* classic layout: Gyro aim and Unlock hidden settings off every start */
    s.layout = LAYOUT_CLASSIC;
    n = bundle_plan_vipatch(t, sizeof t, 0, &s, NULL);
    assert(n == 2 && get(t, "Gyro aim") == 0 && get(t, "Unlock hidden settings") == 0);
    for (size_t i = 0; i < VIP_OFF_CLASSIC_N; ++i) assert(get(t, VIP_OFF_CLASSIC[i]) == 0);

    /* frame generation off: VI-Patch's own 60 FPS / 120 Hz are left as they are */
    s.framegen = 0; s.layout = LAYOUT_MOVED;
    kv_set_int(t, sizeof t, "60 FPS", 1, 1);
    kv_set_int(t, sizeof t, "Freecam", 1, 1);
    assert(bundle_plan_vipatch(t, sizeof t, 0, &s, NULL) == 0 && get(t, "60 FPS") == 1 && get(t, "Freecam") == 1);
    /* ...but No clothing (R3 + D-pad Down) stays off while first person uses those buttons */
    kv_set_int(t, sizeof t, "No clothing", 1, 1);
    assert(bundle_plan_vipatch(t, sizeof t, 0, &s, NULL) == 1 && get(t, "No clothing") == 0);
    s.fp_down = 0;
    kv_set_int(t, sizeof t, "No clothing", 1, 1);
    assert(bundle_plan_vipatch(t, sizeof t, 0, &s, NULL) == 0 && get(t, "No clothing") == 1);
    /* one weather fix */
    kv_set_int(t, sizeof t, "Weather fix Classic", 1, 1);
    assert(bundle_plan_vipatch(t, sizeof t, 0, &s, NULL) == 1 && get(t, "Weather fix Classic") == 0);
    kv_set_int(t, sizeof t, "Weather fix", 0, 1);
    kv_set_int(t, sizeof t, "Weather fix Classic", 1, 1);
    assert(bundle_plan_vipatch(t, sizeof t, 0, &s, NULL) == 0 && get(t, "Weather fix Classic") == 1);

    /* no vipatch.txt yet: the lines are added (VI-Patch adds the rest with its defaults) */
    bundle_settings_defaults(&s);
    t[0] = 0;
    n = bundle_plan_vipatch(t, sizeof t, 1, &s, NULL);
    assert(n == (int)(VIP_ON_FIRST_N + VIP_OFF_FIRST_N + VIP_OFF_FRAMEGEN_N + VIP_OFF_MOVED_N));
    assert(get(t, "60 FPS") == 0 && get(t, "120 Hz") == 0 && get(t, "Gyro aim") == 1);
    /* duplicated lines: VI-Patch takes the last one; all are set */
    strcpy(t, "Gyro aim=0\n120 Hz=1\ngyro AIM=0\n");
    assert(bundle_plan_vipatch(t, sizeof t, 1, &s, NULL) > 0);
    assert(strstr(t, "Gyro aim=1\n120 Hz=0\nGyro aim=1\n") == t);
    /* no room: text unchanged, -1 */
    char small[64] = "60 FPS=1\n";
    assert(bundle_plan_vipatch(small, sizeof small, 1, &s, NULL) == -1);

    /* fov.txt */
    char f[1024];
    assert(bundle_fov_text(f, sizeof f, 135) > 0 && kv_get_int(f, "fov", 0, 0) == 135);

    puts("test_cfg: ok");
    return 0;
}
