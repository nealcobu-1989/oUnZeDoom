# ounze-rtcw: iortcw single player for Switch 2 (and Switch)

Working name `ounze-rtcw`. Engine: [iortcw](https://github.com/iortcw/iortcw) at the commit in `UPSTREAM.txt`, single
player (`SP/`), original OpenGL renderer (`renderer/`, "GL1"). GPLv3.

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
