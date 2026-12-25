# engines/quake: vkQuake for Switch 2 (and Switch)

vkQuake at a pinned commit (`pin.sh`), patched by `patches/apply.py`, with the port's own files in `overlay/`
(copied into the vkQuake tree as `Quake/platform/nx/`). `scripts/build.sh` fetches the sources, builds SDL2
(devkitPro's 2.28 with the audout driver, video off), libogg/libvorbis and vkQuake, and packages `quake.nro`.

- Video: Vulkan on OunceVK. vkQuake's SDL window and `SDL_Vulkan_*` calls go to `nxq_video.h`, which creates the
  surface with `VK_NN_vi_surface` on libnx's default window. SDL is used for input, audio, threads and timers.
- Threads: vkQuake's task workers are pinned one per core (`Sys_PinCurrentThread`) and joined at exit
  (`Tasks_Shutdown`, patch `tasks-*`). `nx_threads.c` counts every thread; `nxhal_leave` ends the process if any is left.
- Ray tracing: off (`no-rt`). Downloads: off (`nocurl`). Network: loopback only (`net_nx.c`).
- Shaders: SPIR-V in `gen/shaders` (made by `tools/gen_shaders.py` with glslangValidator; the PC has none), turned
  into C at build time by `scripts/bin2c.py`. Same for vkQuake's embedded pak (`gen/vkquake.pak.deflate`).
- Launcher: `nxq_launcher.cpp` (GAMES, MODS, OPTIONS), drawn with `nx_ui`, texts in 11 languages (`tools/strings.py`).
- Platform: libounze (zlib), linked from a copy of its install. The port keeps calling `nx_hal.h`; `nx_hal_ounze.c`
  implements it over libounze (start-up, logs, crash report, watchdog, thread tracker, exit trace, pads, window).
  The launcher's `nx_ui` and `nx_i18n` are copies of oUnZeDoom's (GPL-3.0-or-later); with vkQuake and QuakeSpasm
  (GPL-2.0-or-later) the NROs as a whole are GPLv3. Network play is left out (decided).

## Switch 1 (`s1/`, `scripts/build-s1.sh`)

QuakeSpasm at a pinned commit (0.97.1 in progress: it plays the 2021 re-release and its 2026 update) with the Switch
layer of QuakespasmNX (fgsfds) redone on it by `s1/apply_qs.py`: glad as the GL loader (devkitPro's switch-mesa has no
libGL), a GL 3.2 compatibility context, no window moves, Nintendo-label buttons, gyro aiming, and the same launcher,
`nx_hal` and exit path as the Switch 2 build (`NXQ_QS` selects QuakeSpasm's cvars). `scripts/build-s1-qsnx.sh` builds
QuakespasmNX as it was (classic data only), kept for comparison.

SD layout and use: `sd/README-SD.txt` (Switch 2), `sd/README-SD1.txt` (Switch 1).
