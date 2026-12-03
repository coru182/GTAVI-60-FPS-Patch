/* Stop remote game-memory access once the target starts exiting.
 * Keep this behind GK_EXIT_GUARD so existing release artifacts are unchanged. */
#pragma once
#include <errno.h>
#include <stddef.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <ps5/kernel.h>

#ifndef P_WEXIT
#define P_WEXIT 0x02000
#endif
#ifndef SZOMB
#define SZOMB 5
#endif
#if defined(GK_EXIT_GUARD_SUSPEND)
#ifndef SSTOP
#define SSTOP 4
#endif
#ifndef P_STOPPED
#define P_STOPPED (0x20000 | 0x40000 | 0x80000)
#endif
#endif

static pid_t g_exit_guard_gone_pid;
static int game_exit_guard_blocked(pid_t pid) {
  if (pid <= 0 || pid == g_exit_guard_gone_pid) return 1;
  union { struct kinfo_proc ki; char raw[4096]; } result;
  size_t n = sizeof result;
  int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, pid };
  /* A failed or undersized query cannot establish that remote memory is safe. */
  if (sysctl(mib, 4, &result, &n, NULL, 0) ||
      n < offsetof(struct kinfo_proc, ki_pid) + sizeof result.ki.ki_pid ||
      n < offsetof(struct kinfo_proc, ki_stat) + sizeof result.ki.ki_stat ||
      n < offsetof(struct kinfo_proc, ki_flag) + sizeof result.ki.ki_flag ||
      result.ki.ki_pid != pid) return 1;
  if ((result.ki.ki_flag & P_WEXIT) || result.ki.ki_stat == SZOMB) {
    g_exit_guard_gone_pid = pid;
    return 1;
  }
#ifdef GK_EXIT_GUARD_SUSPEND
  /* The injector does not SIGSTOP the game. Its memory polling can wait while
   * ShellUI has the process suspended, then resume if the player returns. */
  if (result.ki.ki_stat == SSTOP || (result.ki.ki_flag & P_STOPPED)) return 1;
#endif
  return 0;
}

/* GTAVI-60-FPS-Patch: never more than one 4 KB page per SDK call. When the SDK's debugger copy (mdbg) is refused
 * (on firmware 11.60 it is, for GTA VI's code pages), kernel_proc_copyin / kernel_proc_copyout copy through the game's
 * page tables, and that path limits each piece by the whole length instead of what is left of it: a copy that
 * crosses a page boundary writes (or reads) up to a page past its end. In 2.0 the injector's routine (2884 bytes
 * from 0x936ab60) ran over 0x936b000 that way, onto VI-Patch's code at 0x936b880 and the third-buffer routine, and
 * the game crashed in VI-Patch's code. Within one page the SDK copy is exact. */
#define GK_PROC_PAGE 0x1000u
static inline int game_exit_guard_copyin(pid_t pid, const void *src, uintptr_t dst, size_t len) {
  if (game_exit_guard_blocked(pid)) return -1;
  const unsigned char *p = (const unsigned char *)src;
  while (len) {
    size_t n = GK_PROC_PAGE - (dst & (GK_PROC_PAGE - 1));
    if (n > len) n = len;
    if (kernel_proc_copyin(pid, p, dst, n)) return -1;
    p += n; dst += n; len -= n;
  }
  return 0;
}
static inline int game_exit_guard_copyout(pid_t pid, uintptr_t src, void *dst, size_t len) {
  if (game_exit_guard_blocked(pid)) return -1;
  unsigned char *p = (unsigned char *)dst;
  while (len) {
    size_t n = GK_PROC_PAGE - (src & (GK_PROC_PAGE - 1));
    if (n > len) n = len;
    if (kernel_proc_copyout(pid, src, p, n)) return -1;
    p += n; src += n; len -= n;
  }
  return 0;
}
