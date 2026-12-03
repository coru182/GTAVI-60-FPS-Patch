# Changelog

## 2.0.2 (2026-12-03): the game crashed when frame generation started

Seen on a console on firmware 11.60 (moved layout): the VI-Patch tweaks worked, then GTA VI stopped with SIGSEGV,
*page fault (user write data, page not present)*, fault address `0xffffffffffffff60`, RIP `0x936b8bd`, right when
frame generation started.

- Cause: the PS5 Payload SDK's `kernel_proc_copyin` / `kernel_proc_copyout`. When the debugger copy (mdbg) is
  refused (as it evidently was here, for GTA VI's code) they copy through the game's page tables, and that path limits each piece
  by the whole length instead of what is left of it (`sdk/crt/kernel_procio.c`: `if(plen > len) plen = len;`).
  The injector's routine part 1 (2884 bytes from `0x936ab60`) crosses the page boundary at `0x936b000`, so 1184
  bytes went right and 2884 more were written from `0x936b000`: the rest of the routine plus part 2's code, over
  VI-Patch's *Unlock hidden settings* code at `0x936b880` and the third-buffer routine at `0x936b9a0`. When the game
  next ran VI-Patch's code it ran those bytes; decoded from `0x936b880` they reach `incl -0xdc(%r13,%r10,4)` at
  `0x936b8bd` with `r10 = 0xf`: with `r13 = 0` that is exactly `0xffffffffffffff60`.
  gk-lzp-lsfg's own (classic) addresses cross the same boundary and would have overwritten its third-buffer routine.
- Fix: every game-memory copy of the launcher, boot3 and the injector goes one 4 KB page at a time
  (`source/shared/game_exit_guard.h`); within a page the SDK copy is exact.
- `tests/test_proc_mem.c` reproduces the SDK copy and the overwrite of `0x936b880`, and checks page-by-page copies
  both ways; the launcher test's stand-in now refuses any copy that crosses a page.

## 2.0.1 (2026-12-03): hardening (not a fix)

The report that led to it (no message, nothing happened) was caused by gk-lzp-lsfg's own ELF in the console's
autoloader: the pack refuses to run next to another frame-generation launcher. These changes stay as precautions:

- Notifications through libkernel's `sceKernelSendNotificationRequest`, as VI-Patch, the FPS unlocker and PS5 KBM
  Bridge do, instead of libSceNotification's `sceNotificationSend`; `libSceNotification` is no longer linked (the
  SDK's start-up code stops a payload whose needed library cannot be loaded).
- The injector's `sceLncUtilGetAppIdOfRunningBigApp` (gk-lzp-lsfg, measured on 13.60) is a weak import with
  `sceSystemServiceGetAppIdOfRunningBigApp` (PS5 KBM Bridge, 11.60) as the fallback.
- *"…: starting"* appears as soon as the payload runs, and every launcher log line is also printed to the sender's
  connection.
- `tests/check_imports.py`: the payloads may only need the libraries those working payloads need.

## 2.0 (2026-12-03): new project

Replaces everything that was in this repository (1.0: a home-screen bundle of PS5 KBM Bridge, VI-Patch, the GTA VI
FPS Unlocker, ps5debug-NG and Leonida; last commit `91b0dd8`).

- One ELF: gk-lzp-lsfg v0.9 frame generation (fork of `gangouskhan/gk-lzp-lsfg` at `c15a08b`) + VI-Patch 1.9.1
  (downloaded at build time, sent to the loader by the payload) with 13 tweaks: Weather fix, Uncensored, First
  person, Skip intro logos, Unlock hidden settings, FOV, Gyro aim, No Vignette, No Dark Edges, No Motion Blur,
  No depth of field, No lens flare, No Camera Shake.
- VI-Patch's first person on R3 + D-pad Down (`first_person_keys=down`), after checking VI-Patch's routine by
  SHA-256.
- `settings.txt`: frame generation on / off, `layout=moved|classic`, VI-Patch on / off, first-person buttons, FOV.
- VI-Patch's patches that share game memory with frame generation are kept off every start.
- A `settings.txt` left by 1.x (same path) is kept as `settings-1.x.txt` and replaced.
- **Not tested on a console.**

### Changes to gk-lzp-lsfg (marked `GTAVI-60-FPS-Patch:` in the sources)

- `source/shared/layout.h` (new): every address frame generation uses, for two layouts. `moved`: the in-game
  routine split over two free areas (`tools/blob_split.py` shares its functions out), the third display buffer
  routine, the 120 Hz wrapper and the routine state moved off VI-Patch's tweaks; the render scale kept in the
  third-buffer record. `classic`: gk-lzp-lsfg v0.9's addresses.
- `mihawk/state.h`, `mihawk/main.c`, `boot3/main.c`, `boot3/mkcave3.py`, `boot3/force120.h`: use those addresses;
  both parts of the routine checked free, written, and read back in full; the state span checked per layout.
- `mihawk/blob.c`: if the state were ever wiped, the flip hook makes the game's own call instead of calling 0.
- `mihawk/main.c`: a render scale found at 0 gets the last good value back.
- `boot3/main.c`: its weather fix and motion-blur patch are not built (`GK_NO_WEATHER_FIX`, `GK_NO_MB_FIX`);
  VI-Patch's Weather fix and No Motion Blur switch are used.
- `shared/app_info.h`: GTA VI is found by its title anywhere in a 256-byte app-info buffer (only firmware 13.60's
  layout had been measured).
- `auto/main.c`: the launcher also writes VI-Patch's config, starts VI-Patch, changes the first-person buttons, and
  picks the layout; with one session per boot it keeps the first-person change working in later sessions.
- `build.sh`: new one-step build (both layouts, VI-Patch download, launcher); clang < 20 gets the SDK's `crt1.o`.
  gk-lzp-lsfg's release profile flags are kept.
- Removed from the fork: prebuilt ELFs, trial build scripts and test reports, images, `payloads.json`
  (see gk-lzp-lsfg's repository for those).
