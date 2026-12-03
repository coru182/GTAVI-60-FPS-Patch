# Credits

GTAVI-60-FPS-Patch 2.0 puts together other people's work. Thank you all.

| Project | Author(s) | Licence | Used for |
|---|---|---|---|
| [gk-lzp-lsfg](https://github.com/gangouskhan/gk-lzp-lsfg) v0.9 | **gangouskhan** | GPL-3.0-or-later | the frame generation: this repository is a fork of it (`source/`, `tools/`, `tests/drs40_controller.c`) |
| [LPZ Framegen](https://github.com/Lilpez/LPZ-Framegen) | **Lilpez** | GPL-3.0-or-later | gk-lzp-lsfg's base: payload architecture, LSFG pack builder, display hook, GPU presentation path |
| MihawkGen / PS5_FrameGen | **Mihawk** | GPL-3.0-or-later | shaders and weights in `source/mihawk` ([licence](third_party/MihawkGen-LICENSE.md)) |
| [Lossless Scaling](https://store.steampowered.com/app/993090/Lossless_Scaling/) | **THS** | proprietary | the LSFG shaders, taken from **your own** DLL into your private `lossless.pack`; none of it is here |
| [GTA VI FPS Unlocker](https://github.com/HSgod/ps5-fpsunlocker-gta6) | **HSgod** | GPL-3.0 | patch locations for timing, graphics, 120 Hz and the close fix (in gk-lzp-lsfg) |
| [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg) | **Swordpdf** | GPL-3.0 | motion-artifact research (in gk-lzp-lsfg) |
| [VI-Patch](https://github.com/ZiZc3/VI-Patch) 1.9.1 | **ZiZc3**, with Criminal, [Eizovoid](https://github.com/Eizovoid/gta-vi-ps5-patches), [idarius](https://github.com/idarius) & [TaPiOn-](https://github.com/TaPiOn-) (Weather fix), [OverkillLabs3](https://github.com/OverkillLabs3) (No Dark Edges), [Kemerd / VIctory](https://github.com/Kemerd/VIctory-NVIDIA-RT) (FOV method), [SoftCastleCode](https://github.com/SoftCastleCode) (Freecam, Color filter), [gfgerard / Gyro4All](https://github.com/gfgerard/Gyro4All) (Gyro aim method), [lowbit](https://github.com/lowbit) | none published | `vi-patch.elf`, downloaded at build time and put in your build only; the 13 tweaks and the VI-PATCH tab. Only addresses and lengths of its patches are in `tests/data/` |
| [ps5-gta6-rawaim](https://github.com/soldsawn/ps5-gta6-rawaim) | **soldsawn** | — | the 1:1 aim areas kept free, and the end of GTA VI's `.bss` (`0xe7c54e8`, from its section table) |
| [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk), [elfldr](https://github.com/ps5-payload-dev/elfldr) | **John Törnblom** and contributors | GPL-3.0 | building, and the loader the payloads are sent to |

The way the first-person change writes game code (the game's page tables through the kernel direct map, when the
debugger copy is refused) follows VI-Patch and PS5 KBM Bridge.

GTA VI is a trademark of Take-Two Interactive / Rockstar Games. This project is not affiliated with them, Sony,
THS, or any of the authors above.
