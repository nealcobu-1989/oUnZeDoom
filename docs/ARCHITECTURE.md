# How the port works

UZDoom already runs on Windows, Linux and macOS through SDL2. The Switch 2 has no SDL2 build that fits
here, no dynamic libraries and no desktop OpenGL, so the port gives UZDoom a new platform layer of its
own and keeps the engine itself untouched wherever possible.

```
        ┌─────────────────────── UZDoom (unchanged engine, renderer, ZScript, ZMusic) ───────────────────────┐
        │                                                                                                    │
  launcher (nx_launcher, nx_ui, nx_wadinfo)    video (switchvideo)    input (nx_input)    paths, system (i_*)  │
        │                                          │                       │                     │            │
        └──────────────────────────────── nx_hal: the only code that talks to libounce ─────────────────────────┘
                                                   │
            libounce (libnx for Switch 2)    OunceVK (Vulkan)    OpenAL Soft + audout backend    romfs / sdmc
```

## How the source is organised

| Path | Contents |
| --- | --- |
| `port/patches/apply.py` | Small, tagged text replacements in UZDoom's own files (CMake, volk, abseil, menus...). Idempotent: each patch has an `NX2PORT` tag and is applied once. A patch that no longer matches stops the build with a clear message. |
| `port/patches/overlay/` | New files, copied into UZDoom's tree at the same paths: the platform layer in `src/common/platform/posix/switch2/` and the built-in audio decoders in `libraries/ZMusic/`. |
| `port/openal/` | The OpenAL Soft audio backend for the console (`nxaudio.cpp`) and the script that adds it to OpenAL Soft. |
| `port/launcher/`, `port/icon.jpg` | Launcher art and fonts, packed into the NRO's romfs; the homebrew menu icon. |
| `scripts/` | Fetching, building and packaging. |

The patches are applied to one pinned UZDoom commit (see [BUILDING.md](../BUILDING.md)), so a build
from this repository is reproducible.

## Start-up and the launcher

`i_main.cpp` replaces UZDoom's SDL `main`:

1. `nxhal_init` mounts the romfs, creates `sdmc:/switch/uzdoom/` and its folders, opens the log and the
   crash log, and starts the system services the port uses.
2. `NX_RunLauncher` shows the graphical launcher. It returns the command line for the chosen
   combination (`-iwad`, `-file`, `-savedir`, skill, start map and any extra arguments), or nothing if
   the player pressed −.
3. `GameMain()` runs UZDoom as on any other platform. The engine's own data (`uzdoom.pk3`, lights,
   brightmaps, the soundfont, the FM banks) is read from `romfs:/`.
4. When the player quits from the game's menu, the NRO asks the homebrew loader to start it again
   (`envSetNextLoad`), which brings back a fresh launcher. UZDoom's engine is not designed to restart
   inside one process, so starting over is the reliable way back. (In 0.9 this step does not work yet:
   the program closes instead. See the next section.)

### The launcher

- `nx_ui.cpp` is a small software 2D renderer: RGBA images through stb_image, alpha blending, and text
  through FreeType, drawn into a libnx framebuffer. The launcher does not need the engine's renderer.
- `nx_launcher.cpp` holds the three tabs (RECENT, PLAY, OPTIONS), profiles, favourites, play time and
  launch options. A profile is a plain text file in `profiles/`, so it can also be written by hand.
  Each combination gets its own save folder.
- `nx_wadinfo.cpp` reads WAD directories, PK3/ZIP central directories and a few text lumps (GAMEINFO,
  MAPINFO, DECORATE/ZScript actor names) to work out what each file is: which base game an IWAD
  really is, which game a campaign or mod is made for, how many levels it has, whether it is a total
  conversion, and its title picture. Results are cached in `profiles/_scan.txt` and `_thumbs/` and
  rebuilt when a file changes.
- Base games, campaigns and mods are passed to the engine with `-iwad`, `-file` and `-savedir`, plus
  `-skill`, `+map`, `-fast` and the other launch options.

## Video

`switchvideo.cpp` replaces `sdlglvideo.cpp`. It creates UZDoom's Vulkan framebuffer on the console's
default window (`NWindow`) through `VK_NN_vi_surface`. There is no OpenGL or GLES renderer in this port.

- **volk and OunceVK.** UZDoom loads Vulkan through volk, which normally opens `libvulkan.so` at run
  time. On the console the driver is linked statically. OunceVK exports every `vk*` function, which
  would collide with volk's own symbols, so the build makes a copy of the library where everything
  except `vkGetInstanceProcAddr` is local, renames that one to `ounce_vkGetInstanceProcAddr`, and the
  patched volk takes its entry point from there.
- **Resolution and frame rate.** Handheld, the game renders at the screen's resolution. Docked, it uses
  the TV's resolution (up to 4K), 1440p or 1080p. The frame rate is 60, 120 (handheld screen only) or
  a 40/30 battery saver, set on the `NWindow`.
- **Options › Switch 2**, a menu added to UZDoom's `menudef.txt`, changes these settings in game.

## Input

`nx_input.cpp` replaces SDL's `i_input.cpp` and `i_joystick.cpp`:

- Handheld mode, a pair of Joy-Con and the Pro Controller appear to the engine as one gamepad, with
  both sticks as axes. Buttons can follow their printed label or their position.
- Gyro aiming (always, off, or while ZL is held) turns the six-axis sensor's rates into mouse-like
  movement, with its own sensitivity and choice of axis.
- Rumble uses the vibration devices of whichever controller style is in use.
- USB and Bluetooth keyboards are read as HID usage codes and turned into engine key events.

## Sound and music

- **OpenAL Soft** is built as a static library with a new backend, `nxaudio.cpp`. It mixes on its own
  thread into a small ring of aligned buffers and queues them to the console's `audout` service.
- **MIDI** plays through FluidSynth with UZDoom's own soundfont from the romfs, or through the OPL/OPN
  emulators. One patch makes FluidSynth split its soundfont list at `;` (as on Windows), because on the
  console every path starts with a device name (`romfs:/...`) and a `:` separator cut it in two.
- **Ogg, FLAC, MP3 and WAV.** On PC, ZMusic loads libsndfile and libmpg123 at run time, which the
  console cannot do. `nx_drdecoder.cpp` decodes these formats in-process with stb_vorbis and dr_libs,
  so mod music and sounds in those formats play.

## Files and paths

- Everything the player touches lives under `sdmc:/switch/uzdoom/` (`i_specialpaths.cpp`): `games/`,
  `levels/`, `mods/`, `profiles/`, `saves/`, `config/` and `screenshots/`.
- A patch teaches UZDoom that a full path may start with a device (`sdmc:/`), so `-iwad sdmc:/...` is
  taken as a path rather than a name to search for.

## Reliability on a console

A desktop program that crashes just closes. On a console, a crash in homebrew can leave the system
hanging, so the port is defensive about leaving:

- A **CPU fault** goes to libnx's user exception handler, which writes one line to `logs/crash.txt`
  and ends the process: the console returns to the homebrew menu.
- A **watchdog** thread does the same if the main loop stops for three minutes.
- On exit, the port stops its own threads and checks that only the main thread is left. The kernel's
  thread list is not available to homebrew started this way, so `nx_threads.c` keeps its own: the link
  wraps libnx's `threadCreate`, `threadExit` and `threadClose` and newlib's `pthread_create`, recording
  each thread's entry point and the call stack that created it. If any thread is still running, the log
  lists them and the whole process ends instead of returning to the loader, because a thread left
  running on code that is gone would crash the system.
- **Exit trace.** Every exit step goes to `logs/exit-trace.txt`, fsync'ed line by line with timestamps,
  also after `main()` returns: a constructor of priority 101 registers the first `atexit` handler, which
  therefore runs after every static destructor; `userAppExit` marks the start of libounce's `__appExit`;
  the link wraps `__nx_gpu_exit` (the graphics driver's hook), `__nx_win_exit` and `fsdevUnmountAll`,
  the last point where the SD card can be written. The Vulkan renderer, ZVulkan's device, instance,
  surface and swapchain, and the OpenAL device log their own teardown steps. Test switches (files on
  the SD card, `docs/SD-GUIDE.txt`) change the quit path without a rebuild.
- **Logs.** `uzdoom.log` has the session; `uzdoom-err.log` errors and warnings; `logs/` keeps the three
  previous sessions. The launcher's OPTIONS tab sets logging to off, normal or verbose (audio driver
  details and the engine's developer messages).

## Performance and stability

Ported from UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon), tagged `NX2PORT perf-*` and
`NX2PORT stab-*` in `apply.py`. Both consoles unless noted. All of them are console variables, so they
can be changed from the console and are kept in the config.

| Setting | Default | What it does |
|---|---|---|
| `r_ticstability` | off | No busy wait on frames without a new tic. Older configs are migrated once (`nx_cfgrev`). |
| `vk_submit_size` | 300 | Vulkan: the frame goes to the GPU in blocks of 300 draws (UZDoom: 1000). |
| `rd_vk_earlysubmit` | on | Vulkan: the 3D scene is submitted before post-processing, so it does not wait for the display. |
| `nx_dynlight_max` | 0 (no limit) | Only the N dynamic lights nearest to the camera are used; the others fade out. |
| `nx_dynlight_dist` | 0 (no limit) | Lights further than this (map units) fade out. |
| `nx_stabilizer` | 30 on Switch 1, 0 (off) on Switch 2 | Target FPS. While frames miss it, fewer lights, shorter sprite shadows and, at the higher levels, no dynamic light on sprites; detail comes back slowly. `nx_stabilizer_debug 1` prints the changes. |

Identical light data uploaded twice in a row reuses the first copy in the light buffer.

Stability: waits for the GPU are bounded (4 x 5 seconds, then a fatal error "GPU hang" instead of a
frozen console, and Vulkan is torn down without waiting for a hung device). On Switch 2 the fatal error
handler releases Vulkan first, because the swapchain holds the display layer and the error screen would
stay hidden. The drivers' shader cache (`MESA_SHADER_CACHE_DIR`) is `sdmc:/switch/uzdoom/cache/`.

## Smaller adjustments

Other patches in `apply.py` make VP8/VP9 movie support optional (no libvpx), adapt abseil to newlib
(no in-memory ELF image, no `tm_gmtoff`), remove the PC launcher and error windows (ZWidget has no
display on the console; the port has its own), provide stubs for dynamic loading and POSIX user
lookups, and add a few log lines around Vulkan start-up and engine shutdown for bug reports.
