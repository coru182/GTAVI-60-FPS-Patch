# GTAVI-60-FPS-Patch 2.0

**One payload for GTA VI on a jailbroken base PS5:** the 2× frame generation of
[gk-lzp-lsfg v0.9](https://github.com/gangouskhan/gk-lzp-lsfg) plus 13 tweaks from
[VI-Patch 1.9.1](https://github.com/ZiZc3/VI-Patch), with VI-Patch's first person on
**R3 + D-pad Down**.

> **Barely tested on a console.** 2.0 on firmware 11.60: the VI-Patch tweaks and first person on R3 + D-pad Down
> worked, frame generation crashed the game as it started; 2.0.2 fixes the cause found (see
> [CHANGELOG.md](CHANGELOG.md)) and has not been tried yet. gk-lzp-lsfg was tested by its author on firmware 13.60
> only. Read [Status](#status) before you use it.

Version 1.x of this repository (a bundle of PS5 KBM Bridge, VI-Patch, the FPS unlocker and Leonida) was removed;
this is a new project with a new history.

## What it does

| Part | What you get |
|---|---|
| Frame generation (gk-lzp-lsfg v0.9) | 2× LSFG frame generation, 40 real FPS target, game render scale 40–50% chosen live, 4K output at 120 Hz, SDR or HDR (Always On), close-error fix, lighter shadows / volumetrics / reflections / BVH. Needs your own `lossless.pack`. |
| VI-Patch 1.9.1 | Weather fix, Uncensored (experimental), First person, Skip intro logos, Unlock hidden settings, third-person FOV, Gyro aim, No vignette, No dark edges, No motion blur, No depth of field, No lens flare, No camera shake. |
| First person | R3 + D-pad Down toggles first / third person (VI-Patch's own combo is R3 + D-pad Right). |
| In-game switches | Settings → **VI-PATCH** tab (made by *Unlock hidden settings*): No Vignette, No Dark Edges, No DOF, No lens flare, Uncensored, No Motion Blur, No Bloom, No Camera Shake, Gyro aim, first-person FOV, color filter… Changes apply live. |

### Can the switches go into Settings → Display?

No. The game's Display page is built by the game's own code; adding rows to it would mean mapping and patching
that menu code, which needs the game's executable and testing on a console. VI-Patch's switches sit in their own
**VI-PATCH** tab in the same Settings menu, next to Display, and work live.

## Status

| | |
|---|---|
| Builds | Yes (PS5 Payload SDK, LLVM 18). |
| PC tests | Pass: memory map check, config logic, first-person change against VI-Patch 1.9.1's real code, launcher on a simulated console. |
| On a console | 2.0, FW 11.60: VI-Patch tweaks and R3 + D-pad Down work; frame generation crashed the game when it started (an SDK memory-copy bug, worked around in 2.0.2, which is **not tried yet**). |
| Frame generation, `layout=classic` | gk-lzp-lsfg v0.9's own addresses, tested by its author (base PS5, FW 13.60, LG C3). With them, VI-Patch's *Gyro aim* and *Unlock hidden settings* (and so the VI-PATCH tab) must stay off. |
| Frame generation, `layout=moved` (default) | Its code and data moved next to VI-Patch's tweaks so all 13 can run together. **Untested.** Every spot is checked before use; if one is taken, frame generation does not start and the game is left alone. |
| Firmware | gk-lzp-lsfg was only tested on 13.60. On other firmware (11.60 included) its 120 Hz switch, its Home-screen focus check and its game patches may behave differently. If something is not supported it logs it and frame generation stays off. |

## You need

- A **base PS5** with a jailbreak and **kstuff**, and **elfldr** listening on port **9021** (the usual payload loader).
- **GTA VI PPSA38500, version 01.002.001.**
- **Lossless Scaling** bought on Steam (you make your own `lossless.pack` from its DLL; nothing of it is shipped here).
- A TV or monitor with **4K at 120 Hz and VRR**.
- A **cold restart of the console after each game session** (gk-lzp-lsfg allows one frame-generation session per boot).

## Install and use

1. **Make your `lossless.pack`** (once). Download `gk-lzp-lsfg-dll-converter-v0.9.zip` from
   [gk-lzp-lsfg v0.9's release](https://github.com/gangouskhan/gk-lzp-lsfg/releases/tag/v0.9)
   (SHA-256 `e76c8d2b734a16ecf2c73c312a28de15f7f78a08b64fb1566b1f9efb045bc892`). Extract it, run
   `start-builder.bat` (Windows) or `sh start-builder.sh` (Linux/macOS; Python 3 needed), pick your
   `Lossless.dll` (`Steam/steamapps/common/Lossless Scaling/Lossless.dll`, not `lsfg-vk.dll`), wait for **Done**,
   click **Download lossless.pack**. The page loads Pyodide from jsDelivr, so it needs internet; your DLL stays on
   your computer.
2. **Copy the pack** to the PS5 as `/data/lpz/lossless.pack` (FTP or Web File Manager), with GTA VI closed.
   Keep it private.
3. **PS5 settings:** Screen and Video → Video Output: resolution **2160p (4K)**, **120 Hz Output: Automatic**,
   **VRR: Automatic**; turn VRR on in the TV too. HDR **Off** (SDR) or **Always On**.
4. **If you used version 1.x:** don't start its home-screen icon (PPSA51259) any more; it starts the FPS
   unlocker and the old setup. You can delete `/data/homebrew/PPSA51259`.
5. **Cold boot** the console, run your jailbreak chain (kstuff, elfldr on 9021).
   Do **not** load VI-Patch, the GTA VI FPS Unlocker, PS-Patch System, gk-lzp-lsfg or another frame generation
   payload yourself: this one starts VI-Patch itself and does the rest.
6. **Send `gtavi-60fps-patch.elf`** to port 9021 with GTA VI closed (same as any payload: your payload sender,
   Web File Manager, Payload Manager…). Wait for *“frame generation + VI-Patch ready. Start GTA VI”*.
7. **Start GTA VI** and load Story Mode. VI-Patch shows how many patches it applied, and *“First person: R3 +
   D-pad Down”* confirms the new buttons. Frame generation starts by itself once gameplay is on screen and the
   display has stayed the same for a few seconds.
8. **Play.** R3 + D-pad Down = first / third person. Settings → **VI-PATCH** for the switches. Third-person FOV:
   edit `/data/vi-patch/fov.txt` while you play (`fov=120` is set for you; 100 = the game's own).
9. **After closing the game, cold restart the console** before the next session. Without a restart the VI-Patch
   tweaks and the first-person buttons still work, but frame generation does not start again.

## Settings

`/data/gtavi-60fps/settings.txt` is written the first time (edit it over FTP; read when the payload starts):

| Key | Default | |
|---|---|---|
| `framegen` | `1` | `0` = VI-Patch tweaks only. |
| `layout` | `moved` | `classic` = gk-lzp-lsfg's tested addresses; VI-Patch's Gyro aim and Unlock hidden settings (the VI-PATCH tab) are then kept off. |
| `vipatch` | `1` | `0` = don't start VI-Patch. |
| `first_person_keys` | `down` | `right` = VI-Patch's own R3 + D-pad Right. |
| `fov` | `120` | Third-person FOV written to a new `/data/vi-patch/fov.txt` (only if there is none). |

The first time, the 13 tweaks are switched on in VI-Patch's `/data/vi-patch/vipatch.txt`; after that, what you
change in the VI-PATCH tab or in `vipatch.txt` is kept. Delete `settings.txt` to put the 13 back. A `settings.txt`
left by version 1.x (same folder) is renamed `settings-1.x.txt` and replaced.

### What is kept off, and why

Every start, with frame generation on, these VI-Patch patches are set to 0 in `vipatch.txt` because they write
the same game bytes as frame generation, or overlap it (checked by `tests/check_layout.py`):

| VI-Patch patch | Why |
|---|---|
| 60 FPS, 40 FPS | same frame-time code and values as frame generation's 40 FPS target |
| 120 Hz | same `sceVideoOutOpen` slot as frame generation's 120 Hz switch |
| 1080p, 720p | same render-scale function as frame generation's dynamic scale |
| PS5 preset on PS5 Pro (PSSR / TAA) | PS5 Pro graphics tiers; frame generation is for the base PS5 |
| Close game fix | frame generation has its own close fix (one owner) |
| No clothing, Mandy / Vicky replaces Lucia, Freecam, Custom radio | their code areas hold frame generation's code (both layouts); No clothing also uses R3 + D-pad Down |
| Gyro aim, Unlock hidden settings | `layout=classic` only |
| Weather fix Classic | while Weather fix is on (VI-Patch: use one of them) |

Frame generation's own weather fix (the same as VI-Patch's *Weather fix Classic*) and its motion-blur patch are
left out: VI-Patch's *Weather fix* and its *No Motion Blur* switch are used instead. Frame generation still forces
its lighter shadows, volumetrics, reflections and BVH, so the matching hidden graphics settings have no effect
while it runs.

## Logs

*"GTAVI-60-FPS-Patch 2.0.2: starting"* appears as soon as the payload runs. If it never appears, the payload did not
start: check that it went to port 9021 and was sent whole (it is about 9 MB). The launcher's lines are also printed
to the sender's connection (shown by `nc` and most PC senders).

- `/data/lpz/auto.txt`: this payload (settings, what was sent, first-person change)
- `/data/lpz/boot3.txt`, `/data/lpz/mihawk.txt`: frame generation (game patches, 120 Hz, injector)
- `/data/vi-patch/payload.log`: VI-Patch

If frame generation does not start, `mihawk.txt` or `boot3.txt` says why (for example *“another game patch uses the
same memory”*, *“focus preflight failed”*, *“120 Hz was not confirmed”*).

## Where frame generation lives (RVA)

| | moved (default) | classic (gk-lzp-lsfg v0.9) |
|---|---|---|
| in-game routine | `0x8f6ab60` (2.9 KB) + `0x8f69580` (1.6 KB) | `0x8f6a600` (4.5 KB) |
| third display buffer routine | `0x8f6b9a0` | `0x8f6bc00` |
| 120 Hz wrapper | `0x8f69380` | `0x8f69500` |
| routine state | `0xe7c5500`–`0xe7c6210`, past the game's `.bss` (ends `0xe7c54e8`) | `0xe7c7000`–`0xe7c7f00` |
| third-buffer record | `0xe7c6f80` (+`0x40`: render scale) | `0xe7c6f80` |

Both leave PS5 KBM Bridge's 1:1 aim (`0x4b97483`, `0x8f6a000`, `0xe7c2100`) alone. See
[source/shared/layout.h](source/shared/layout.h).

## Build

Linux or WSL with the [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk), clang / ld.lld / llvm-objcopy /
llvm-nm (LLVM 18 or newer), Python 3 and curl:

```sh
PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk ./build.sh     # -> out/gtavi-60fps-patch.elf
tests/run.sh                                        # PC tests
```

`build.sh` downloads VI-Patch 1.9.1's `vi-patch.elf` from ZiZc3's repository at a fixed commit and checks its
SHA-256 (`42d1d52c…48994`). VI-Patch publishes no licence, so it is never stored in this repository and **the
built ELF must not be shared**: build it yourself. The ELF contains no Lossless Scaling code.

## Tests

`tests/run.sh` (after `build.sh`):

- `check_layout.py`: every byte frame generation writes or keeps data in (both layouts), and every game patch
  site of boot3 and the injector, against every line of every VI-Patch 1.9.1 tweak and PS5 KBM Bridge's 1:1 aim.
  A shared byte is only allowed with a tweak the pack keeps off.
- `test_fp_remap.c`: the first-person change on a simulated game, with VI-Patch 1.9.1's own routine taken out of
  the downloaded `vi-patch.elf` (the fingerprint, the five masks, half-done and foreign cases).
- `test_cfg.c`: `settings.txt` and the `vipatch.txt` edits.
- `check_imports.py`: the payloads only need libraries that payloads known to run on firmware 11.60 need
  (the SDK's start-up code stops a payload whose library cannot load, before anything else runs).
- `test_launcher.py`: the launcher on a simulated console (fake loader, game and VI-Patch): what is sent and when,
  files written, first person, one session per boot, classic layout, missing pack, second copy.
- `drs40_controller.c`: gk-lzp-lsfg's render-scale controller.

## Licence and credits

GPL-3.0-or-later ([LICENSE](LICENSE)), as gk-lzp-lsfg and LPZ Framegen. VI-Patch is not part of this repository
(no licence published; downloaded at build time). Changes from gk-lzp-lsfg are marked `GTAVI-60-FPS-Patch:` in
the sources and listed in [CHANGELOG.md](CHANGELOG.md). Full credits: [CREDITS.md](CREDITS.md).

GTA VI is a trademark of Take-Two Interactive / Rockstar Games. Lossless Scaling belongs to THS. This project is
not affiliated with them, Sony, or the authors credited.
