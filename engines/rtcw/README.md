# oUnZe RTCW

**Return to Castle Wolfenstein (single player) on the Nintendo Switch 2**, with [iortcw](https://github.com/iortcw/iortcw).

[All the ports](../../README.md) · [Downloads](https://github.com/nealcobu-1989/oUnZeDoom/releases) · [Credits](CREDITS.txt)

> Unofficial, and without game data: you need your own copy. Please report problems with this port here.

## Installing

1. Unzip the release at the root of the SD card.
2. Copy `pak0.pk3`, `sp_pak1.pk3`, `sp_pak2.pk3` and `sp_pak3.pk3` from the game's `Main` folder into `sdmc:/switch/rtcw/main/`, and add iortcw's `sp_pak4.pk3`.
3. Open it from the homebrew menu.

[Game files](../../docs/GAME-FILES.md#ounze-rtcw) lists what to copy, with sizes, and which editions work ([en español](../../docs/GAME-FILES.es.md#ounze-rtcw)).

## What it does

- Plays the whole campaign, with saves, cutscenes and the mission notes, all with the controller. The on-screen keyboard
  opens only when you edit a text field.
- Data-only single-player mods.
- A launcher in eleven languages, gyro aiming, and a choice of frame rate and resolution.
- Logs and a crash report on the SD card, to attach to a bug report.

Not included: multiplayer, and mods with their own program code. The first time each effect appears its shader is compiled,
with a short stutter; the next runs are smoother.

## Thanks

To the **iortcw** team and to **ioquake3**, on whose work it stands; to **Gray Matter Interactive, Nerve Software and id
Software** for the game and for releasing its source; and to the **Mesa** developers, whose Zink makes an OpenGL game of
2001 run on this console. Details in [CREDITS.txt](CREDITS.txt).

## How it was built

The engine is iortcw at the commit in `UPSTREAM.txt`, single player (`SP/`), with its original OpenGL renderer.


## Renderer decision
iortcw has only OpenGL renderers. On Switch 2, OunceVK ships Mesa's OpenGL frontend on Zink (OpenGL over NVK's
Vulkan) as a static `libEGL.a` (`portlibs/switch2/lib/libouncevk-gl.a`); our PokeDaisy port already drew through it
(SDL's `opengles2` renderer). So the engine keeps its renderer and gets a desktop OpenGL compatibility context through
SDL's EGL. That is far less work than moving WolfPro's or Quake3e's Vulkan renderer into iortcw SP (a renderer port
across two code bases with different render APIs, plus RTCW SP's extras: fog, flares, the cmesh and mdc models,
zombie effects). If Zink's per-draw CPU cost turns out to be the limit, the Quake3e/WolfPro Vulkan renderer stays the
upgrade path (see the engine report).

## Layout
- `patches/apply.py` - the changes to iortcw files (platform block, built-in game modules, main loop hook, OpenGL
  profile, controller keys, gyro hook). Idempotent, tagged `OUNZE <name>`.
- `overlay/code/sys/` - `sys_switch.c` (from `sys_unix.c`), `net_switch.c` (loopback only), `con_switch.c`,
  `sys_static_vm.c` (the built-in modules and their data reset at every load).
- `overlay/code/switch/` - console layer from oUnZeDoom (`nx_hal.c`, `nx_threads.c`, `nx_ui.cpp`: crash handler,
  watchdog, exit trace, thread tracker, test switches, log rotation), `nx_i18n.c` (11 languages), `nx_launcher.cpp`,
  `nx_rtcw.c` (main, gyro, menu pointer, pad keys).
- `tools/isolate_module.sh` + `module_sections.ld` - each game module (qagame, cgame, ui) becomes one object with only
  `<name>_dllEntry`, `<name>_vmMain` and its data/bss bounds global. `tools/native_stubs.c` - PC link check.
- `sdl/` - SDL 2.28 changes for Switch 2 (from the PokeDaisy port), applied over devkitPro's `switch-sdl-2.28`.
- `build.sh [switch2|switch1]` - the whole build on the PC (devkitPro MSYS2). `sd/` - README for the SD card.

## PC link check (no console libraries)
    cmake -S engines/rtcw -B /tmp/m -G Ninja -DSTAGE=modules -DIORTCW=<patched iortcw> -DCMAKE_C_FLAGS=-D__SWITCH__
    (then isolate_module.sh with the host's gcc/objcopy/nm, and STAGE=engine with -DRTCW_NATIVE_TEST=ON)
