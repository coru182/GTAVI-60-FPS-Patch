/* GTAVI-60-FPS-Patch 2.0 launcher: gk-lzp-lsfg's resident launcher ("Menoli auto", LPZ Framegen) plus VI-Patch.
 *
 * gk-lzp-lsfg (GPL-3.0): stays running; sends boot3 (waits for GTA VI and applies the heap, third display buffer,
 * 120 Hz and timing patches at launch) and, once the third buffer is registered, the frame generation injector.
 * Added here:
 *   - settings.txt (/data/gtavi-60fps): frame generation on / off, which memory layout, VI-Patch on / off,
 *     first-person buttons, FOV for a new fov.txt;
 *   - VI-Patch's vipatch.txt is set before VI-Patch starts (the 13 tweaks the first time; every start, what
 *     would fight frame generation is switched off), then VI-Patch's own ELF is sent to the loader;
 *   - while GTA VI runs, VI-Patch's first person is moved to R3 + D-pad Down (source/bundle/fp_remap.c).
 * Every payload goes from this ELF's memory (.incbin) to the local loader (elfldr, 127.0.0.1:9021). */
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <errno.h>
#include <sys/time.h>
#include <ps5/kernel.h>
#ifdef GK_EXIT_GUARD
#include "../shared/game_exit_guard.h"
#define kernel_proc_copyin game_exit_guard_copyin
#define kernel_proc_copyout game_exit_guard_copyout
#endif
#include "../shared/fps_compat.h"
#include "../shared/app_info.h"
#include "../bundle/bundle_cfg.h"
#include "../bundle/fp_remap.h"
int sceKernelGetAppInfo(pid_t pid, app_info_t *info);
int sceNotificationSend(int userId, bool isLogged, const char *payload);
static void notify(const char *msg) {
  char buf[512];
  snprintf(buf, sizeof buf, "{\"rawData\":{\"viewTemplateType\":\"InteractiveToastTemplateB\",\"channelType\":\"Downloads\",\"useCaseId\":\"IDC\",\"toastOverwriteType\":\"No\",\"isImmediate\":true,\"priority\":100,\"viewData\":{\"message\":{\"body\":\"%s\"}},\"platformViews\":{}},\"createdDateTime\":\"2026-01-01T00:00:00.000Z\",\"expirationDuration\":0,\"queueType\":\"NotificationQueue\",\"viewTemplateType\":\"InteractiveToastTemplateB\",\"localNotificationId\":\"lpzfg\"}", msg);
  sceNotificationSend(0xFE, true, buf);
}
static pid_t find_game(void) {
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}; size_t sz = 0; pid_t found = -1;
  if (sysctl(mib, 4, NULL, &sz, NULL, 0)) return -1;
  void *buf = malloc(sz); if (!buf || sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
  for (char *p = buf; p < (char *)buf + sz;) { struct kinfo_proc *ki = (struct kinfo_proc *)p; p += ki->ki_structsize;
    app_info_t ai; memset(&ai, 0, sizeof ai);
    if (!sceKernelGetAppInfo(ki->ki_pid, &ai) && !strcmp(ki->ki_comm, "eboot.bin") && app_info_has_title(&ai, GTA6_TITLE_ID)) { found = ki->ki_pid; break; } }
  free(buf); return found;
}
#define BASE 0x400000
/* boot3's third-buffer record: the same address in both layouts (source/shared/layout.h GKL_CAVE_STATE_RVA;
 * tests/check_layout.py checks it) */
#define CAVE_STATE_RVA 0xE7C6F80
#ifndef LPZ_VERSION
#define LPZ_VERSION "dev"   /* build.sh passes the version */
#endif
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
static FILE *g_log;
static void logf2(const char *msg) { if (g_log) { fprintf(g_log, "%s\n", msg); fflush(g_log); } }
static void logv(const char *fmt, ...) {
  if (!g_log) return;
  va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
  fputc('\n', g_log); fflush(g_log);
}
/* the embedded payloads (paths passed by build.sh) */
#define STR2(x) #x
#define STR(x) STR2(x)
#define EMBED(name, file) __asm__(".section .rodata\n.balign 16\n.global " #name "\n" #name ":\n.incbin \"" file "\"\n" \
  ".global " #name "_end\n" #name "_end:\n.previous\n"); extern const unsigned char name[], name##_end[];
EMBED(elf_boot3_moved, STR(BOOT3_MOVED_ELF))
EMBED(elf_mihawk_moved, STR(MIHAWK_MOVED_ELF))
EMBED(elf_boot3_classic, STR(BOOT3_CLASSIC_ELF))
EMBED(elf_mihawk_classic, STR(MIHAWK_CLASSIC_ELF))
EMBED(elf_vipatch, STR(VIPATCH_ELF))
/* manda um ELF (da memoria) para o carregador local (elfldr) */
static int launch(const unsigned char *p, const unsigned char *end) {
  int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return -2;
  struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9021); a.sin_addr.s_addr = htonl(0x7f000001);
  if (connect(s, (struct sockaddr *)&a, sizeof a)) { close(s); return -3; }
  int rc = 0;
  while (p < end) { size_t n = end - p > 65536 ? 65536 : (size_t)(end - p); ssize_t w = write(s, p, n); if (w <= 0) { rc = -4; break; } p += w; }
  close(s); return rc;
}
/* Third display buffer: 2 = ready in either SDR or HDR; 3 = HDR was blocked. */
static uint32_t third_buffer_state(pid_t pid) {
  uint32_t st = 0; kernel_proc_copyout(pid, BASE + CAVE_STATE_RVA, &st, 4); return st;
}
/* o desbloqueador (gtavi-unlockfps: FPS 30, resolucao, sombras, volumetricos, motion blur, correcoes) ja roda? */
static int unlocker_running(void) {
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}; size_t sz = 0; int found = 0;
  if (sysctl(mib, 4, NULL, &sz, NULL, 0)) return 0;
  void *buf = malloc(sz); if (!buf || sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return 0; }
  for (char *p = buf; p < (char *)buf + sz;) { struct kinfo_proc *ki = (struct kinfo_proc *)p; p += ki->ki_structsize;
    if (strstr(ki->ki_comm, "gtavi_fps") || strstr(ki->ki_comm, "unlockfps")) { found = 1; break; } }
  free(buf); return found;
}
/* one launcher at a time: a second one (loaded again without a full restart; rest mode keeps payloads alive) would run its
 * own boot3 and injector on the same game - they race, one fakes a crash for the other (p13+p14, p16+p17). The running
 * launcher stamps /data/lpz/auto.pid with its pid, the boot time and the time, every few seconds; a fresh stamp from this
 * boot means one is running. (A process-name check did not work on the console.) gk-lzp-lsfg's own launcher uses the
 * same file, so loading it next to this pack is refused too. */
static long boot_time(void) {
  int mib[2] = {CTL_KERN, KERN_BOOTTIME}; struct timeval tv; size_t sz = sizeof tv;
  return sysctl(mib, 2, &tv, &sz, NULL, 0) ? 0 : (long)tv.tv_sec;
}
static void heartbeat(void) {   /* at most every 5 s: a 40-byte file */
  static long last; long now = (long)time(NULL); if (last && now - last < 5) return; last = now;
  FILE *pf = fopen("/data/lpz/auto.pid", "w"); if (pf) { fprintf(pf, "%d %ld %ld\n", getpid(), boot_time(), (long)time(NULL)); fclose(pf); }
}
static int another_launcher(void) {
  FILE *pf = fopen("/data/lpz/auto.pid", "r"); int op = 0; long ob = 0, ot = 0;
  if (pf) { if (fscanf(pf, "%d %ld %ld", &op, &ob, &ot) != 3) op = 0; fclose(pf); }
  long now = (long)time(NULL);
  if (op > 0 && op != getpid() && ob && ob == boot_time() && now - ot >= 0 && now - ot < 15) return 1;
  heartbeat(); return 0;
}

/* ------------------------------------------------------------------ GTAVI-60-FPS-Patch additions */
static BundleSettings g_set;
static int g_first_run;

/* whole small text file, with room to grow; NULL if it is not there */
static char *read_text(const char *path, size_t room, size_t *cap) {
  FILE *f = fopen(path, "rb"); if (!f) return NULL;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n < 0 || n > (1 << 20)) { fclose(f); return NULL; }
  *cap = (size_t)n + room + 1;
  char *t = calloc(1, *cap);
  if (t && fread(t, 1, (size_t)n, f) != (size_t)n) { free(t); t = NULL; }
  fclose(f);
  if (t) t[n] = 0;
  return t;
}
static int write_text(const char *path, const char *text) {   /* new file next to it, then rename: never half a file */
  char tmp[256]; snprintf(tmp, sizeof tmp, "%s.new", path);
  FILE *f = fopen(tmp, "wb"); if (!f) return -1;
  size_t n = strlen(text); int ok = fwrite(text, 1, n, f) == n; ok &= !fclose(f);
  if (!ok || rename(tmp, path)) { unlink(tmp); return -1; }
  return 0;
}
static int exists(const char *path) { struct stat st; return !stat(path, &st); }

static void load_settings(void) {
  bundle_settings_defaults(&g_set);
  mkdir(BUNDLE_DIR, 0777);
  size_t cap = 0; char *t = read_text(BUNDLE_SETTINGS, 0, &cap);
  if (t && bundle_settings_is_v1(t)) {    /* 1.x bundle's settings.txt, same path: kept aside, replaced */
    free(t); t = NULL;
    logv("settings.txt: from the 1.x bundle, renamed %s", rename(BUNDLE_SETTINGS, BUNDLE_DIR "/settings-1.x.txt") ? "(failed)" : "to settings-1.x.txt");
  }
  g_first_run = !t || !exists(VIP_CFG);
  if (t) { int n = bundle_settings_parse(t, &g_set); logv("settings.txt: %d settings read", n); free(t); }
  else if (write_text(BUNDLE_SETTINGS, bundle_settings_template())) logv("settings.txt: could not be written");
  else logv("settings.txt: written with the defaults");
  logv("settings: framegen=%d layout=%s vipatch=%d first_person_keys=%s fov=%d%s", g_set.framegen,
       bundle_layout_name(g_set.layout), g_set.vipatch, g_set.fp_down ? "down" : "right", g_set.fov,
       g_first_run ? " (first run: the pack's VI-Patch tweak list goes in)" : "");
}

/* VI-Patch reads vipatch.txt when it starts and again at every GTA VI launch: set it before either. */
static void prepare_vipatch(void) {
  mkdir(VIP_DIR, 0777);
  size_t cap = 0; char *t = read_text(VIP_CFG, 8192, &cap);
  if (!t) { cap = 8192; t = calloc(1, cap); }
  if (!t) return;
  int r = bundle_plan_vipatch(t, cap, g_first_run, &g_set, logv);
  if (r < 0) logv("vipatch.txt: not changed (too long)");
  else if (r > 0 && write_text(VIP_CFG, t)) logv("vipatch.txt: could not be written");
  else logv("vipatch.txt: %d line(s) changed", r);
  free(t);
  if (!exists(VIP_FOV)) {
    char fov[768]; bundle_fov_text(fov, sizeof fov, g_set.fov);
    logv("fov.txt: %s (fov=%d)", write_text(VIP_FOV, fov) ? "could not be written" : "written", g_set.fov);
  }
}
/* VI-Patch 1.9.1 holds UDP 127.0.0.1:47991 while it runs (its single-instance lock) */
static int vipatch_running(void) {
  int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
  struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(47991); a.sin_addr.s_addr = htonl(0x7f000001);
  int busy = bind(s, (struct sockaddr *)&a, sizeof a) != 0 && errno == EADDRINUSE;
  close(s); return busy;
}

/* first person on R3 + D-pad Down. Reads go through the same guarded calls as the rest of the launcher. Writes never
 * change page protection (gk's write_code does, and boot3 or the injector may be doing that on the same 16 KB code
 * page at that moment): first the debugger copy (kernel_proc_copyin), else the game's own page tables through the
 * kernel direct map, the way VI-Patch writes this very routine (and PS5 KBM Bridge its code). */
static uint64_t proc_cr3(pid_t pid, uint64_t *dmap) {
  intptr_t proc = kernel_get_proc(pid);
  if (!proc || !KERNEL_OFFSET_VMSPACE_VM_PMAP) return 0;   /* firmware without the offset: not supported, say so */
  uint64_t vms = kernel_getlong(proc + KERNEL_OFFSET_PROC_P_VMSPACE), d[2];
  if (!vms || kernel_copyout((intptr_t)(vms + KERNEL_OFFSET_VMSPACE_VM_PMAP + 32), d, sizeof d)) return 0;
  if (dmap) *dmap = d[0] - d[1];
  return d[1];
}
static uint64_t v2p(uint64_t cr3, uint64_t dmap, uint64_t va, uint64_t *lim) {
  uint64_t e = cr3 & 0x000ffffffffff000ull;
  for (int sh = 39; sh >= 12; sh -= 9) {
    e = kernel_getlong((intptr_t)(dmap + e + ((va >> sh) & 0x1ff) * 8));
    if (!(e & 1)) return (uint64_t)-1;
    if ((e & 0x80) || sh == 12) {
      e &= (1ull << 52) - (1ull << sh);
      e |= va & ((1ull << sh) - 1);
      *lim = (e | ((1ull << sh) - 1)) + 1;
      return e;
    }
    e &= 0x000ffffffffff000ull;
  }
  return (uint64_t)-1;
}
static int phys_write(pid_t pid, uint64_t va, const uint8_t *p, size_t len) {
  uint64_t dmap = 0, cr3 = proc_cr3(pid, &dmap);
  if (!cr3) return -1;
  while (len) {
#ifdef GK_EXIT_GUARD
    if (game_exit_guard_blocked(pid)) return -1;
#endif
    if (proc_cr3(pid, NULL) != cr3) return -1;          /* never walk the page tables of a game that closed */
    uint64_t lim = 0, pa = v2p(cr3, dmap, va, &lim);
    if (pa == (uint64_t)-1) return -1;
    size_t c = (size_t)(lim - pa); if (c > len) c = len;
    if (kernel_copyin(p, (intptr_t)(dmap + pa), c)) return -1;
    va += c; p += c; len -= c;
  }
  return 0;
}
static int fp_read(void *ctx, uint64_t rva, void *buf, size_t n) { return kernel_proc_copyout(*(pid_t *)ctx, BASE + rva, buf, n); }
static int fp_write(void *ctx, uint64_t rva, const void *buf, size_t n) {
  pid_t pid = *(pid_t *)ctx;
  if (find_game() != pid) return -1;
  if (!kernel_proc_copyin(pid, buf, BASE + (intptr_t)rva, n)) return 0;
  int r = phys_write(pid, BASE + rva, buf, n);
  logv("first person: debugger write refused, page-table write rc=%d", r);
  return r;
}
static void fp_tick(pid_t pid) {
  static pid_t seen = -1; static int last = -1, stop;
  if (!g_set.fp_down || pid <= 0) return;   /* also when VI-Patch was started some other way */
  if (pid != seen) { seen = pid; last = -1; stop = 0; }
  if (stop) return;
  fp_mem m = { fp_read, fp_write, &pid };
  int r = fp_remap_try(&m, FP_MASK_DOWN, FP_HASH_VIPATCH_191);
  if (r != last) { logv("first person (pid %d): %s", pid, fp_result_name(r)); last = r; }
  if (r == FPR_DONE) notify("First person: R3 + D-pad Down");
  if (r == FPR_FOREIGN) stop = 1;          /* not VI-Patch 1.9.1's: leave it for this game session */
}
/* every wait of the launcher: heartbeat + the first-person check (about every 2 s) */
static void nap(unsigned s) {
  while (s) {
    heartbeat();
    if (g_set.fp_down) fp_tick(find_game());
    unsigned k = s < 2 ? s : 2; sleep(k); s -= k;
  }
}

int main(void) {
  mkdir("/data/lpz", 0777);
  if (another_launcher()) {
    notify(BUNDLE_NAME ": already running (or gk-lzp-lsfg is) - restart the console to load another copy");
    return 1;
  }
  g_log = fopen("/data/lpz/auto.txt", "w");
  logf2(BUNDLE_NAME " " BUNDLE_VERSION " (gk-lzp-lsfg v0.9 + VI-Patch 1.9.1) launcher " LPZ_VERSION ": resident");
  load_settings();
  const unsigned char *boot3 = g_set.layout == LAYOUT_CLASSIC ? elf_boot3_classic : elf_boot3_moved;
  const unsigned char *boot3_end = g_set.layout == LAYOUT_CLASSIC ? elf_boot3_classic_end : elf_boot3_moved_end;
  const unsigned char *mihawk = g_set.layout == LAYOUT_CLASSIC ? elf_mihawk_classic : elf_mihawk_moved;
  const unsigned char *mihawk_end = g_set.layout == LAYOUT_CLASSIC ? elf_mihawk_classic_end : elf_mihawk_moved_end;

  /* 1. VI-Patch: its settings first, then its own ELF (it stays running and patches every GTA VI launch) */
  prepare_vipatch();
  if (!g_set.vipatch) logf2("VI-Patch: off in settings.txt (vipatch.txt still set, in case it runs anyway)");
  else if (vipatch_running()) logf2("VI-Patch: already running; it reads vipatch.txt again when GTA VI starts");
  else { int r = launch(elf_vipatch, elf_vipatch_end); logv("VI-Patch 1.9.1 sent to the loader rc=%d", r); if (!r) sleep(1); }

  /* 2. frame generation (gk-lzp-lsfg): only if it can run this boot */
  int framegen = g_set.framegen;
  if (framegen && unlocker_running()) {
    /* o que a frame gen precisa do GTA VI FPS Unlocker agora vem no proprio LPZ (boot3); juntos brigariam */
    logf2("GTA VI FPS Unlocker already running; frame generation stays off");
    notify(BUNDLE_NAME ": stop the separate FPS Unlocker to use frame generation");
    framegen = 0;
  }
#ifdef GK_LSFG_ONLY
  if (framegen) {
    /* Check the private pack before boot3 changes GTA VI's render heap or
     * display buffers. The injector performs the full bounds check later. */
    FILE *pack = fopen("/data/lpz/lossless.pack", "rb");
    char magic[8] = {0}; uint32_t abi = 0;
    int pack_ok = pack && fread(magic, 1, sizeof magic, pack) == sizeof magic &&
        fread(&abi, 1, sizeof abi, pack) == sizeof abi &&
        !memcmp(magic, "LPZPACK1", sizeof magic) && abi == 2;
    if (pack) fclose(pack);
    if (!pack_ok) {
      logf2("private lossless.pack missing or wrong ABI; frame generation stays off");
      notify(BUNDLE_NAME ": no frame generation - copy your lossless.pack to /data/lpz first");
      framegen = 0;
    }
  }
#endif
  if (!framegen) {
    if (g_set.vipatch) notify(BUNDLE_NAME " " BUNDLE_VERSION ": VI-Patch tweaks only. Start GTA VI");
    logf2("frame generation off this boot; first person check keeps running");
    for (;;) nap(10);
  }
  if (find_game() > 0) notify(BUNDLE_NAME ": close GTA VI and start it again for frame generation");
  else notify(BUNDLE_NAME " " BUNDLE_VERSION ": frame generation + VI-Patch ready. Start GTA VI");
  logv("frame generation: layout %s", bundle_layout_name(g_set.layout));

  for (int ciclo = 1; ; ciclo++) {
    char line[160];
    /* 1. sem jogo: dispara o boot3 (ele espera o jogo para sempre) */
    while (find_game() > 0) nap(2);              /* (se ligou com o jogo aberto, espera ele fechar) */
    int r = launch(boot3, boot3_end);
    snprintf(line, sizeof line, "ciclo %d: boot3 (%s) disparado rc=%d", ciclo, bundle_layout_name(g_set.layout), r); logf2(line);
    if (r) { nap(10); continue; }
    /* 2. espera o jogo abrir e o 3o buffer ser registrado */
    pid_t pid = -1;
    for (;;) { pid = find_game(); if (pid > 0) break; nap(1); }
    int ok = 0;
    /* rede de seguranca: o boot3 congela o jogo (SIGSTOP) para aplicar as correcoes; se ele cair no meio, o jogo
     * ficaria parado para sempre. Nos primeiros 30 s, manda SIGCONT a cada segundo (sem efeito se ja esta rodando). */
    int hdr = 0;
    for (int t = 0; t < 600 && find_game() == pid; t++) {
      if (t >= 3 && t < 30) kill(pid, SIGCONT);
      uint32_t st = third_buffer_state(pid);
      if (st == 2) { ok = 1; break; }
      if (st == 3) { hdr = 1; break; }
      nap(1);
    }
    uint8_t display_fmt = 0;
    if (ok) kernel_proc_copyout(pid, BASE + 0xE7BBA94, &display_fmt, sizeof display_fmt);
    snprintf(line, sizeof line, "ciclo %d: jogo pid=%d 3o buffer=%d hdr_bloqueado=%d formato=%u (%s)",
             ciclo, pid, ok, hdr, display_fmt, display_fmt == 24 ? "HDR" : display_fmt == 28 ? "SDR" : "unknown"); logf2(line);
    if (hdr) {
#ifdef GK_HDR_AUTO
      notify("gk-lpz: HDR display buffer was rejected; frame generation left off");
#else
      notify("LPZ Framegen: HDR is not supported yet - turn off HDR in PS5 settings");
#endif
    } else if (ok) {
      nap(8);                                     /* deixa a abertura assentar */
      if (find_game() == pid) {
#ifdef GK_HDR_AUTO
        /* boot3 confirms HDMI 120 Hz and the game divider patch before the
         * generator can choose SDR or HDR. A 60 Hz fallback stays untouched. */
        uint32_t ready120 = 0;
        for (int t = 0; t < 15 && find_game() == pid; t++) {
          if (!kernel_proc_copyout(pid, BASE + CAVE_STATE_RVA + 0x28, &ready120, sizeof ready120) &&
              ready120 == 0x12001200u) break;
          nap(1);
        }
        if (ready120 != 0x12001200u) {
          logf2("120 Hz was not confirmed; frame generation left off in this game session");
          notify("gk-lpz: 120 Hz could not be confirmed; frame generation left off");
        } else {
#endif
        r = launch(mihawk, mihawk_end);
        snprintf(line, sizeof line, "ciclo %d: frame gen (%s) disparada rc=%d", ciclo, bundle_layout_name(g_set.layout), r); logf2(line);
#ifdef GK_HDR_AUTO
        }
#endif
      }
    } else {
      notify("LPZ Framegen: third buffer missing, frame generation not started");
    }
    /* 3. espera o jogo fechar */
    while (find_game() == pid) nap(2);
    snprintf(line, sizeof line, "ciclo %d: jogo fechou", ciclo); logf2(line);
#ifdef GK_ONE_SESSION
    logf2("one-session mode: no new boot3 or injector until a cold reboot (VI-Patch and the first person check go on)");
    notify(BUNDLE_NAME ": restart the console before the next frame generation session");
    for (;;) nap(10);  /* keep auto.pid fresh, preventing a second launcher */
#endif
    nap(2);
  }
  return 0;
}
