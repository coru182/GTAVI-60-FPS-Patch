# Changelog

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
