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
- `nx_hal`, `nx_threads`, `nx_ui`, `nx_i18n` are copies of oUnZeDoom's files (GPL-3.0-or-later; vkQuake is
  GPL-2.0-or-later, so the NRO as a whole is GPLv3), with the names made parameters. They go away when libounze lands.

SD layout and use: `sd/README-SD.txt`.
