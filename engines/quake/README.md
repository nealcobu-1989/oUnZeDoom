# oUnZe Quake

**Quake on the Nintendo Switch 2**, with [vkQuake](https://github.com/Novum/vkQuake) and Vulkan: the 2021 re-release with all its expansions, the 1996 version, and mods.

[All the ports](../../README.md) · [Downloads](https://github.com/nealcobu-1989/oUnZeDoom/releases) · [Credits](CREDITS.txt)

> Unofficial, and without game data: you need your own copy. Please report problems with this port here.

## Installing

1. Unzip the release at the root of the SD card.
2. Copy what is inside the `rerelease` folder of your Quake into `sdmc:/switch/quake/`.
3. Open it from the homebrew menu.

[Game files](../../docs/GAME-FILES.md#ounze-quake) lists what to copy, with sizes, and which editions work ([en español](../../docs/GAME-FILES.es.md#ounze-quake)).

## What it does

- Plays Quake, both original mission packs, Dimension of the Past, Dimension of the Machine and Dawn of the Machine, with
  music and translations.
- Lists mods and starts them on the game they need.
- Network play over the local network or the internet (IPv4). It is new and has had little testing.
- A launcher in eleven languages, gyro aiming, and a choice of frame rate and resolution.
- Logs and a crash report on the SD card, to attach to a bug report.

Not included: Capture the Flag, downloading add-ons inside the game, and ray-traced shadows.

## Thanks

To **Axel Gneiting** and vkQuake's contributors; to **Ozkan Sezer, Eric Wasylishen, Sander van Dijk, Steven Atkinson** and
everyone behind QuakeSpasm; to **John Fitzgibbons** for FitzQuake; to **Andrei Drexler** for Ironwail; to **fgsfds** for
QuakespasmNX, the Switch 1 port we learned from; and to **id Software**. Details in [CREDITS.txt](CREDITS.txt).

## How it was built


vkQuake at a pinned commit (`pin.sh`), patched by `patches/apply.py`, with the port's own files in `overlay/`
(copied into the vkQuake tree as `Quake/platform/nx/`). `scripts/build.sh` fetches the sources, builds SDL2
(devkitPro's 2.28 with the audout driver, video off), libogg/libvorbis and vkQuake, and packages `quake.nro`.

- Video: Vulkan on OunceVK. vkQuake's SDL window and `SDL_Vulkan_*` calls go to `nxq_video.h`, which creates the
  surface with `VK_NN_vi_surface` on libnx's default window. SDL is used for input, audio, threads and timers.
- Threads: vkQuake's task workers are pinned one per core (`Sys_PinCurrentThread`) and joined at exit
  (`Tasks_Shutdown`, patch `tasks-*`). `nx_threads.c` counts every thread; `nxhal_leave` ends the process if any is left.
- Ray tracing: off (`no-rt`). Downloads: off (`nocurl`). Network: vkQuake's datagram and UDP drivers over IPv4.
- Shaders: SPIR-V in `gen/shaders` (made by `tools/gen_shaders.py` with glslangValidator; the PC has none), turned
  into C at build time by `scripts/bin2c.py`. Same for vkQuake's embedded pak (`gen/vkquake.pak.deflate`).
- Launcher: `nxq_launcher.cpp` (GAMES, MODS, OPTIONS), drawn with `nx_ui`, texts in 11 languages (`tools/strings.py`).
- Platform: libounze (zlib), linked from a copy of its install. The port keeps calling `nx_hal.h`; `nx_hal_ounze.c`
  implements it over libounze (start-up, logs, crash report, watchdog, thread tracker, exit trace, pads, window).
  The launcher's `nx_ui` and `nx_i18n` are copies of oUnZeDoom's (GPL-3.0-or-later); with vkQuake and QuakeSpasm
  (GPL-2.0-or-later) the NROs as a whole are GPLv3.

## Original Switch: source only, not tested on a console (`s1/`, `scripts/build-s1.sh`)

QuakeSpasm at a pinned commit (0.97.1 in progress: it plays the 2021 re-release and its 2026 update) with the Switch
layer of QuakespasmNX (fgsfds) redone on it by `s1/apply_qs.py`: glad as the GL loader (devkitPro's switch-mesa has no
libGL), a GL 3.2 compatibility context, no window moves, Nintendo-label buttons, gyro aiming, and the same launcher,
`nx_hal` and exit path as the Switch 2 build (`NXQ_QS` selects QuakeSpasm's cvars). `scripts/build-s1-qsnx.sh` builds
QuakespasmNX as it was (classic data only), kept for comparison.

SD layout and use: `sd/README-SD.txt` (Switch 2), `sd/README-SD1.txt` (Switch 1).
