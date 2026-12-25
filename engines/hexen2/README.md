# oUnZe Hexen II

**Hexen II and Portal of Praevus on the Nintendo Switch 2**, with [Hammer of Thyrion (uHexen2)](https://sourceforge.net/projects/uhexen2/).

[All the ports](../../README.md) · [Downloads](https://github.com/nealcobu-1989/oUnZeDoom/releases) · [Credits](CREDITS.md)

> Unofficial, and without game data: you need your own copy. Please report problems with this port here.

## Installing

1. Unzip the release at the root of the SD card.
2. Copy the `data1` folder of your Hexen II (paks, `progs.dat`, `progs2.dat`, `hexen.rc` and `strings.txt`) into `sdmc:/switch/hexen2/`.
3. Open it from the homebrew menu.

[Game files](../../docs/GAME-FILES.md#ounze-hexen-ii) lists what to copy, with sizes, and which editions work ([en español](../../docs/GAME-FILES.es.md#ounze-hexen-ii)).

## What it does

- Plays Hexen II 1.11 and the expansion, with CD music from OGG files, and mods.
- Updates an original CD copy (1.03) to 1.11 on the console, with uHexen2's own patcher.
- Draws with the original software renderer, in four sizes from 640x360 to 1280x720. It has a benchmark to compare them.
- Network play over UDP. It is new and has had little testing.
- A launcher in eleven languages, gyro aiming, and a choice of frame rate and resolution.
- Logs and a crash report on the SD card, to attach to a bug report.

## Thanks

To **Ozkan Sezer, Steven Atkinson** and everyone behind Hammer of Thyrion and Anvil of Thyrion, who have kept this game
alive; to **hazevauks**, whose HeXen2NX is where our platform layer started; to **Joshua MacDonald** for xdelta3; and to
**Raven Software** and **id Software**. Details in [CREDITS.md](CREDITS.md).

## How it was built


## Layout

| Path | What |
|---|---|
| `upstream.env` | Pinned uHexen2 commit (cdf6788, 2026-11-20) and stb commit |
| `patches/apply.py` | The 14 small changes to uHexen2, each marked `NXH2` (platform detection, sockets, no user dirs, audout driver registration, button names, console defaults, CD music from files, h2patch delta path) |
| `src/` | Platform layer: `sys_nx.c` (main, engine thread, exit), `vid_nx.c` (framebuffer presenter, render sizes, `nx_bench`), `in_nx.c`, `snd_nx.c` (audout), `cd_nx.c` + `snd_vorbis_nx.c` (music), `nx_data.c` (file layout, pak version), `nx_h2patch.c` (1.03 to 1.11 on the console), `nx_launcher.cpp`; copied from oUnZeDoom with the same names: `nx_hal.*`, `nx_threads.c`, `nx_ui.*`, `nx_i18n.*` |
| `scripts/build.sh` | Fetch, patch, configure, build, pack the NRO and the SD folder (TARGET=switch2 or switch1) |
| `scripts/make_strings.py` | The launcher's translations, writes `src/nx_i18n_strings.inc` |
| `README-SD.txt` | For the SD card |

## Where it started from

[HeXen2NX](https://github.com/hazevauks/HeXen2NX) (hazevauks, GPL-2.0-or-later, Nov 2026) is a Switch 1 port of
uHexen2's software renderer through a libnx framebuffer, untested on hardware by its own account. Its platform
layer is small and clean, so ours starts from it (credited in each file and in CREDITS.md) and adds: Switch 2 through
libounce, the oUnZeDoom exit path (thread tracker, exit trace, watchdog, crash.txt with a backtrace), render-size
and scaling choices with timing, a benchmark, the launcher, h2patch on the console, CD music from OGG without
renaming files, gyro aiming. No other Switch or Switch 2 port of Hexen II was found.

## Rendering

The software renderer draws 8-bit pixels; `vid_nx.c` expands them through the palette into a framebuffer:

- scale 0 "system": window and framebuffer at the render size; the display scales it (cheapest, unverified on Switch 2);
- scale 1 "cpu": framebuffer at 1920x1080 (Switch 2) or 1280x720/1920x1080 (Switch), nearest-pixel scaling with the
  shape kept.

On Switch 2, libounce's `framebufferEnd` converts the linear buffer to the display's block-linear layout on the CPU,
so its cost grows with the framebuffer size: that is why "system" matters. `nx_bench` (launcher: Benchmark) logs
render, write, end and vsync-wait times per frame for 640x360, 640x400, 960x540 and 1280x720 in both scalings.
A "Perf:" line every ten seconds does the same during play.

`glhexen2` (OpenGL 1.x fixed function) is not built: see the report for the GL question on Switch 2.

## Exit path

The engine runs on its own 8 MB-stack thread; `Sys_Quit`/`Sys_Error` longjmp back to it, `Host_Shutdown` joins the
sound thread and closes the framebuffer, main joins the engine thread, the watchdog is stopped, `nxhal_leave`
counts the threads left (none expected) and the NRO starts itself again for the launcher (`envSetNextLoad`), or
returns to the homebrew menu after an error, a HOME-menu close, or with `no-relaunch.txt`.
