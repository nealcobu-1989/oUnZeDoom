# libounze

The shared platform layer of the oUnZe engines for Nintendo Switch 2 (libounce, OunceVK) and Switch (libnx). It
grew out of oUnZeDoom's `port/patches/overlay/src/common/platform/posix/switch2/`, rewritten as a static library
with a C API (C++ inside) under the **zlib licence** (Alejandro's decision, 2026-12-14), so every engine, GPL-2.0-only
ones included, can link it. See `LICENSE-AUDIT.md` for
what was relicensed, what was left out and why.

| Part | Header | Library |
|---|---|---|
| Start-up, folders, logs, crash report, watchdog, exit path, thread tracker, controllers, window | `ounze/ounze.h` | `libounze.a` |
| Framebuffer UI (text with the console's fonts, rectangles, images, button badges) | `ounze/ounze_ui.h` | `libounze.a` |
| Translations (11 languages) | `ounze/ounze_i18n.h` | `libounze.a` |
| Loading bar: progress model and drawing through the engine's own 2D calls (header only) | `ounze/ounze_loadbar.h` | - |
| Generic launcher (RECENT, PLAY + mods, OTHER GAMES, OPTIONS, file browser) | `ounze/ounze_launcher.h` | `libounze.a` |
| "Other games" registry (`sdmc:/switch/ounze/registry.txt`) | `ounze/ounze_registry.h` | `libounze.a` |
| dlopen/dlsym over game modules linked into the program | `ounze/ounze_dl.h` | `libounze.a` |
| Vulkan surface on the console's window (OunceVK, Mesa NVK) | `ounze/ounze_vk.h` | `libounze_vk.a` |
| SDL2 helper (logging, window, GL attributes, exit trace) | `ounze/ounze_sdl.h` | `libounze_sdl.a` |
| SDL2 for Switch 2 with `SDL_Vulkan_*` | `sdl2/` (patches for devkitPro's SDL 2.28) | `libSDL2.a` |
| Static-module tool | `tools/ounze-isolate.py` | - |
| OpenAL Soft audout backend (LGPL) | `openal/` | - |
| **Optional, GPL-3.0:** Switch 1 add-on (TPIDR_EL0 bridge, window reset) | `ounze/ounze_s1compat.h` | `libounze_s1gpl.a` |

## Build

On the PC the queue job does everything (`jobs/build.sh`). By hand, in devkitPro's MSYS2:

```sh
source /opt/devkitpro/switch2vars.sh
cmake -S engines/libounze -B build2 -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/libounce/cmake/Switch2.cmake \
      -DCMAKE_INSTALL_PREFIX=out/switch2 [-DOUNZE_SDL2_DIR=<our SDL2 prefix>]
ninja -C build2 install
# Switch: source switchvars.sh, toolchain /opt/devkitpro/cmake/Switch.cmake, -DOUNZE_VK=OFF, prefix out/switch1
```

Installed on the PC (after the job): `E:\UZDoom\ounze\libounze\out\switch2\` and `out\switch1\` with `lib/`,
`include/ounze/`, `share/ounze/ounze.cmake` and `share/ounze/ounze.mk`. Our SDL2 with Vulkan:
`out\switch2\sdl2\` (`lib/libSDL2.a`, `include/SDL2/`). Take a copy into your own engine folder (or build libounze in
your job from this branch) rather than linking another engine's folder.

## Adopting libounze in an engine

1. **Link it.** CMake: `include(<prefix>/share/ounze/ounze.cmake)` and `target_link_libraries(engine PRIVATE
   ounze::ounze)` (+ `ounze::vk`, `ounze::sdl`). Make: `include <prefix>/share/ounze/ounze.mk`, then
   `$(OUNZE_INCLUDE)`, `$(OUNZE_LDFLAGS)`, `$(OUNZE_LIBS)` before `-lnx`. The **link flags are required**:

   ```
   -Wl,--wrap=threadCreate,--wrap=threadClose,--wrap=threadExit,--wrap=pthread_create
   -Wl,--wrap=__nx_gpu_exit,--wrap=__nx_win_exit,--wrap=fsdevUnmountAll
   ```

   libounze defines `userAppExit` and `__libnx_exception_handler`: do not define them in the engine (use
   `ounze_set_app_exit_hook`). It is C++ inside: link with g++ or add `-lstdc++`.
2. **Start and end main() through it.**

   ```c
   int main(int argc, char **argv)
   {
       ounze_config cfg = { .engine = "vkquake", .title = "vkQuake",
                            .folders = (const char *const[]){ "id1/", "rerelease/", NULL } };
       ounze_init(&cfg);                 // sdmc:/switch/vkquake/, logs, crash.txt, watchdog
       ounze_set_args(argc, argv);
       ounze_launch l;
       if (ounze_launcher_run(&my_launcher, argc, argv, &l) != OUNZE_LAUNCH_PLAY) { ounze_leave(0); return 0; }
       char *av[64]; av[0] = argv[0];
       int ac = 1 + ounze_split_args(l.args, av + 1, 63);
       ounze_window_prepare();
       int rc = engine_main(ac, av);     // call ounze_applet_loop() (or ounze_heartbeat()) every frame
       ounze_launcher_session_end();
       // join every thread the engine started, close audio, destroy Vulkan/EGL, then:
       ounze_video_released();
       ounze_relaunch(NULL);             // back to the launcher next (or skip it: back to the homebrew menu)
       ounze_leave(rc);                  // reports threads still running; ends the process if any are left
       return rc;
   }
   ```
3. **Exit rules** (what we learned on UZDoom): every thread must be joined before `main` returns, the renderer
   must release the GPU before `ounze_video_released()`, and the engine must not keep running code after `main`
   (static destructors included). The thread tracker lists every thread still alive with the call stack that made
   it (`<log>.log`, lines "Exit:"), and `logs/exit-trace.txt` shows the last step reached. Add your own
   `ounze_trace("...")` lines around the engine's shutdown steps.
4. **Settings and language.** The launcher writes `profiles/_launcher.txt`; read values with
   `ounze_setting("fps", 0)`, `ounze_setting("gyro", 1)` or your own option keys. Call `ounze_video_mode(tvres, fps)`
   before the renderer starts. `ounze_i18n_set()` already ran: `ounze_i18n_tag()` gives "es-419", "zh-Hans"... for
   the engine's own language setting, and `LANG` is set to it.
5. **Translate your own strings** with a table like `src/i18n_strings.inc` (`ounze_tr_row`, 11 columns) and
   `ounze_i18n_add(rows, n)`, then `ounze_tr("English text")`, `ounze_trf(buf, size, "{0} of {1}", a, b, NULL)`,
   `ounze_trn(buf, size, "{0} map|{0} maps", n, NULL)`. Real translations, not transliterations; keep product names.

### SD card layout an engine gets

```
sdmc:/switch/<engine>/          <engine>.nro, <engine>.log, <engine>-err.log
    logs/                       <engine>.1-3.log (the previous sessions), crash.txt, exit-trace.txt
    profiles/                   one .txt per played setup, _launcher.txt, _stats.txt, _pending.txt
    config/ saves/ cache/       (cache/ = MESA_SHADER_CACHE_DIR, the driver's shader cache)
sdmc:/switch/ounze/registry.txt the games of every engine, for OTHER GAMES
```

### Test switches (empty files in the engine's root)

| File | Effect |
|---|---|
| `no-relaunch.txt` | `ounze_relaunch()` refuses: quitting returns to the homebrew menu |
| `no-chain.txt` | `ounze_chain()` refuses |
| `exit-release-layer.txt` | Switch 2: `ounze_video_released()` withdraws the frame-rate request and releases the display layer |
| `exit-skip-dtors.txt` | `ounze_leave()` calls `_Exit`: no atexit handlers or static destructors (the system library's exit still runs) |
| `exit-kill.txt` | `ounze_leave()` ends the whole process (`svcExitProcess`) instead of returning to the loader |
| your own | list them in `ounze_config.test_switches`: they are logged at start; test with `ounze_test_switch()` |

## API summary

**ounze.h** - `ounze_init(cfg)`, `ounze_set_args`, `ounze_root()` (`sdmc:/switch/<engine>/`, or `cfg.root`),
`ounze_path(buf, n, rel)`, `ounze_mkdirs`, `ounze_self_path`; logging `ounze_log`, `ounze_logv`,
`ounze_log_level`/`_set_level`/`_read_setting`; exit trace `ounze_trace`, `ounze_trace_heap`; `ounze_test_switch`;
loop `ounze_applet_loop`, `ounze_heartbeat`, `ounze_watchdog_suspend` (long loads), `ounze_docked`, `ounze_yield`,
`ounze_time_ns`, `ounze_show_error`; next NRO `ounze_can_chain`, `ounze_chain(nro, args)`, `ounze_relaunch(args)`;
exit `ounze_leave`, `ounze_video_released`, `ounze_set_app_exit_hook`; threads `ounze_threads_running`,
`ounze_threads_report`, `ounze_threads_set_start_hook`; input `ounze_input_init`, `ounze_pad_read` (buttons
`OUNZE_B_*`, sticks -1..1 with y down), `ounze_pad_menu` (presses with key repeat), `ounze_gyro_read` (degrees/s),
`ounze_rumble(low, high)`, `ounze_pad_name`, `ounze_keyboard_read` (HID codes); window `ounze_window` (NWindow*),
`ounze_video_mode(tvres, fps)`, `ounze_window_size`, `ounze_set_window_prepare_hook`, `ounze_window_prepare`.

**ounze_ui.h** - `ounze_ui_init(cfg)` (fonts: optional TTF paths, else the console's shared fonts; CJK, Cyrillic
covered), `ounze_ui_begin`/`_end` per frame, `ounze_ui_clear`, `_rect`, `_frame`, `_vgradient`, `_text`,
`_text_width`, `_fit_size`, `_ellipsize`, `_wrap` (word wrap, CJK aware), `_button` (a drawn A/B/X/Y/L/R/ZL/ZR/+/-
badge), `_image_load` (PNG/JPEG), `_blit`, `ounze_ui_set_language`, `ounze_ui_shutdown` (before Vulkan/EGL takes the
window). 1920x1080 RGBA.

**ounze_loadbar.h** - header only, no platform code (engines carry a copy): `ounze_loadbar_begin/end`, `_add(units)` (work known), `_step(units)` (work done), `_due(now)` (at most 15 loading frames a second), `_fraction`, `_rect(w, h)` (half the width, low in the middle, as oUnZeDoom's start screen) and `_draw` / `_paint` through a rectangle callback with four roles (frame, trough, fill, shine). Without units the bar creeps on with time and slows down; it never goes back during one load. Used by Quake, Quake II (both), Hexen II and Half-Life.

**ounze_i18n.h** - see "Translate your own strings" above; `ounze_i18n_set/choice/lang/console/tag/name/code/
from_code`; C++: `ounze::T`, `ounze::F`, `ounze::N`.

**ounze_launcher.h** - fill an `ounze_launcher` (title, tagline, accent colour, `scan_games`, optional `scan_mods`,
`build_args`, extra `ounze_option`s, credits, mod file filter) and call `ounze_launcher_run`. Profiles, play time,
favourites, the mods step (on/off, load order, "add from SD"), OPTIONS (language, frame rate, TV resolution,
gyro, logging + yours) and OTHER GAMES come with it. `ounze_browse` (file/folder picker) and `ounze_ask_text`
(system keyboard) are usable on their own. Starting from another engine: `--ounze-game <id>` on the command line
or `profiles/_pending.txt` skips the menus.

**ounze_registry.h** - written by the launcher after each scan; `ounze_registry_read`, `ounze_registry_start`
(chains when `envHasNextLoad`, else leaves `_pending.txt` in the other engine's folder and says what to open).

**ounze_vk.h** - `ounze_vk_instance_extensions` (`VK_KHR_surface`, `VK_NN_vi_surface`), `ounze_vk_create_surface
(instance, gipa, &surface)`, `ounze_vk_drawable_size`, `ounze_vk_log_device`, `ounze_vk_loader()`.

**ounze_sdl.h** - `ounze_sdl_init(flags)`, `ounze_sdl_window(title, flags)`, `ounze_sdl_gl_request(es, major,
minor)`, `ounze_sdl_gl_log`, `ounze_sdl_quit`.

**ounze_dl.h** - `ounze_dlopen/dlsym/dlclose/dlerror` over modules registered by the tables `ounze-isolate.py`
generates; `ounze_dl_report`.

## Vulkan

OunceVK's static driver (`-lvulkan`, which is `libouncevk.a`) defines the Vulkan 1.0-1.4 commands,
`VK_KHR_surface`, `VK_KHR_swapchain` and `VK_NN_vi_surface`. There is no loader.

- **Engines that call vk\* directly** (or get them through `vkGetInstanceProcAddr`): link `-lvulkan` and use
  `ounze_vk_create_surface(instance, vkGetInstanceProcAddr, &surface)`. If the engine never calls a vk\* function by
  name (everything through a proc-addr pointer from SDL), add `-Wl,-u,vkGetInstanceProcAddr` or the driver is not
  linked.
- **Engines with volk** (it defines its own `vk*` globals): make a copy of the driver with only
  `ounce_vkGetInstanceProcAddr` global, `tools/ounze-vk-localize.sh $DEVKITPRO/portlibs/switch2/lib/libouncevk.a
  build/libvulkan_nx.a`, link that copy, and start volk with `volkInitializeCustom(ounze_vk_loader())`. No patch to
  volk.c is needed (oUnZeDoom patches it; `volkInitializeCustom` does the same job).
- NVK quirks on Switch 1 and the OunceVK notes are in oUnZeDoom's `docs/ARCHITECTURE.md`.

## SDL2 with Vulkan, and what OpenGL there is (Switch 2)

**Our SDL2** is devkitPro's SDL 2.28 for Switch (`switch-sdl-2.28`), as the PokeDaisy port builds it, plus Vulkan:
`sdl2/apply_sdl.py <SDL source>` applies PokeDaisy's changes (audout audio, 1080p handheld, Joy-Con 2 mouse, touch,
keyboard) and ours: `SDL_switchvulkan.c` gives `SDL_Vulkan_LoadLibrary`, `SDL_Vulkan_GetInstanceExtensions`,
`SDL_Vulkan_CreateSurface` (a `VK_NN_vi_surface` on `nwindowGetDefault()`), `SDL_Vulkan_GetDrawableSize` and
`SDL_Vulkan_GetVkGetInstanceProcAddr`. A window created with `SDL_WINDOW_VULKAN` gets no EGL surface, so the
swapchain owns the window. SDL finds the driver through weak references: `ounce_vkGetInstanceProcAddr` (a localized
copy) first, else `vkGetInstanceProcAddr`. Link SDL programs with `-lEGL` (it contains the Vulkan driver too, see
below) and `-Wl,-u,vkGetInstanceProcAddr`. vkQuake's `SDL_Vulkan_CreateSurface` call then works unchanged.

**The OpenGL path PokeDaisy used.** PokeDaisy's `app.log` said `Video backend: opengles2`. That is SDL's
**OpenGL ES 2 renderer** (`SDL_VIDEO_RENDER_OGL_ES2`) on SDL's **Switch video driver**, which always goes through
**EGL** (`SDL_EGL` linked statically, `SDL_VIDEO_STATIC_ANGLE`, default context profile ES 2.0). The EGL it links is
`-lEGL` from `portlibs/switch2`. On the PC that `libEGL.a` is a linker script, `INPUT(-louncevk-gl -lstdc++ -lm)`:

- **The library is `libouncevk-gl.a` from OunceVK** (ouncevk 20261123.1; installed Nov 24). It is Mesa built with
  `-Dgallium-drivers=zink -Dopengl=true -Dgles2=enabled -Degl=enabled -Dplatforms=horizon`. So the GL is **Mesa's
  Zink (OpenGL on Vulkan) on top of OunceVK's own NVK**, with EGL on the default `NWindow`. It contains a full copy of
  the Vulkan driver too: link `-lEGL` *or* `-lvulkan`, not both expecting two drivers (linking both is harmless: the
  first definition wins).
- **Versions.** OunceVK's README says Zink gives **OpenGL ES 3.1** "at the time of writing" **and desktop OpenGL**,
  with EGL. GLES 1 is disabled. The exact desktop GL version (core and compatibility) is decided by Zink at run time
  from the Vulkan features NVK reports. `tests/glinfo` asks for every version from GL 4.6 / GLES 3.2 down and writes
  the answers to `sdmc:/switch/ounze-test/glinfo.txt`: run it once on the console and this question is settled.
- **What this means for GL-only engines** (RTCW/iortcw, Q2PRO, Xash3D's GL renderer, QuakespasmNX): they can run on
  Switch 2 through EGL with no new renderer, at Zink's CPU cost (GL calls translated into Vulkan on the CPU, which is
  the scarce resource). SDL2 programs ask for it with `ounze_sdl_gl_request(false, 3, 3)` (desktop core) or
  `(true, 3, 0)` (GLES) before `SDL_CreateWindow(..., SDL_WINDOW_OPENGL)`. Programs without SDL use EGL directly:
  `eglGetDisplay(EGL_DEFAULT_DISPLAY)`, `eglCreateWindowSurface(..., nwindowGetDefault(), ...)`.
- Old fixed-function GL 1.x engines need a compatibility profile; whether Zink offers one here is one of the lines
  in glinfo.txt.

## Static modules (Quake II, RTCW, Half-Life)

`tools/ounze-isolate.py` links a game library into one relocatable object and keeps its symbols from clashing with
the program's or another module's, then writes a C table that registers its exports with `ounze_dlopen`:

```sh
# Quake II: three game libraries that all call themselves "game"; the folder tells them apart.
python3 -I tools/ounze-isolate.py --name baseq2/game --export GetGameAPI --resettable \
    --cc aarch64-none-elf-gcc --objcopy aarch64-none-elf-objcopy --nm aarch64-none-elf-nm \
    --out build/q2_baseq2.o --table build/q2_baseq2_table.c build/baseq2/libgame.a
python3 -I tools/ounze-isolate.py --name xatrix/game --export GetGameAPI --resettable ... build/xatrix/libgame.a
# RTCW single player: qagame, cgame, ui each export dllEntry and vmMain.
python3 -I tools/ounze-isolate.py --name qagame --export dllEntry --export vmMain ... libqagame.a
# Half-Life: the server library exports the entity classes by name (LINK_ENTITY_TO_CLASS), so export them all.
python3 -I tools/ounze-isolate.py --name hl --export-unmangled ... libhl.a
```

- Link each `.o` and compile each generated `_table.c` into the program (with `-I<libounze>/include`).
- Build the engine with `-Ddlopen=ounze_dlopen -Ddlsym=ounze_dlsym -Ddlclose=ounze_dlclose -Ddlerror=ounze_dlerror`
  (only its module loader files), or edit its `Sys_LoadLibrary`.
- **Names:** `dlopen("…/xatrix/game_aarch64.so")` tries `xatrix/game_aarch64`, then `xatrix/game`, then
  `game_aarch64`, then `game` (extension and folders dropped, architecture tail cut at `_` or `.`).
- **`--mode rename`** (default) prefixes every symbol the module defines (`<name>__`), C++ inline functions,
  vtables and templates included, so hlsdk-based mods with the same class names keep their own code. Symbols of the
  C++ standard library stay shared. `--mode localize` is the old `isolate_core.sh` behaviour, for C only.
- **`--resettable`** puts the module's writable data in its own sections: `dlopen` after `dlclose` restores the
  values it had when first opened and clears its bss, like loading it again (Quake II reloads its game library for a
  new game). Do not use it for modules with C++ static constructors (they ran once, at program start).
- `tools/test-isolate.sh` is a host test (Linux gcc): two C modules with clashing names, two C++ modules sharing a
  class name with different layouts, reload with fresh data. It passes (`ALL OK`).
- **An alternative to try:** libounce 20261127 (installed on the PC) has **dynamic linking**: `libounce.so`,
  `dlopen`/`dlsym` of shared libraries built as NROs (`OUNCE_SHARED=ON` in its CMake toolchain, `-specs=
  switch_shared.specs`), `RTLD_LOCAL` keeping two plugins' symbols apart. That is how the engines load game
  libraries on PC. It needs the program itself to be dynamically linked and the loader on the console to support
  it; it has not been tried with any oUnZe engine. The static route above works without it.

## OpenAL

`openal/` has the audout backend of OpenAL Soft (LGPL-2.0-or-later, like OpenAL Soft) and `apply_openal.py`. Build
OpenAL Soft statically as oUnZeDoom's `scripts/build-openal.sh` does. Close the OpenAL device before
`ounze_leave()`: its mixer thread is a thread like any other.

## Test programs and test plans

Built by the job into `E:\UZDoom\ounze\libounze\sd\switch\ounze-test\` (Switch 2) and `sd1\...` (Switch 1: chain,
demo and isotest). Copy the `ounze-test` folder to `sdmc:/switch/ounze-test/`.

**Chaining (chain_a.nro, chain_b.nro).**
1. Open `chain_a` from the homebrew menu. Its screen shows "envHasNextLoad: yes/no".
2. Press A. Expected: `chain_b` opens and shows `--round 1 --from A` in "started with". If the screen says
   "envSetNextLoad refused", chaining is not available: stop here.
3. In `chain_b`, press A: `chain_a` opens again with `--round 1 --from B`.
4. Press B to quit to the homebrew menu. Check that the console does not crash afterwards.
5. Stress: create an empty `chain-auto.txt` in the folder, open `chain_a`, do not touch anything: A and B pass
   control 5 times each and A stops on "auto test finished". Delete `chain-auto.txt` afterwards.
6. Report `chain-results.txt` (one line per start and per hand-over), `chain_a.log`, `chain_b.log`.
   If step 2 or 5 works, the hub (option A of the FPS plan) is possible, and OTHER GAMES chains directly.

**hello Vulkan (hellovk.nro, hellovk-sdl.nro).**
1. Open `hellovk`: about 1 s of a framebuffer screen (as a launcher), then 4 s of Vulkan frames fading from blue to
   red, then it returns to the homebrew menu. + or B ends early.
2. Back in the homebrew menu, open another homebrew program, then `hellovk` again. The crash after quitting a
   Vulkan game shows up here, if it is not UZDoom's own.
3. Whatever happens, report `logs/exit-trace.txt` (its last line is the last step reached), `hellovk.log` and
   `hellovk-results.txt` (frames presented).
4. Repeat with each switch on its own (create the empty file, test, delete it): `exit-release-layer.txt`,
   `exit-skip-dtors.txt`, `exit-kill.txt`, `hellovk-leak.txt` (Vulkan objects left for the driver's exit hook),
   `hellovk-no-ui.txt` (no framebuffer before Vulkan), `hellovk-relaunch.txt` (hellovk starts itself again after
   quitting, as UZDoom returns to its launcher).
5. Same with `hellovk-sdl` (SDL2's Vulkan path; its log is `hellovk-sdl.log`).
   Reading the results: if `hellovk` exits cleanly every time, the quit crash is inside UZDoom (its threads or its
   Vulkan teardown). If it crashes too, the trace shows in which system step, without UZDoom in the way.

**Launcher demo (demo.nro).** Open it. Check: the text is readable in every language (OPTIONS > Language, L/R
to change tabs; Japanese, Chinese, Korean and Russian use the console's fonts), the button badges in the footer,
PLAY > a game > the mods step (A on/off, Y load earlier, X add a file from the SD card), RECENT after a start
(X names it as a favourite with the system keyboard), OTHER GAMES (empty until another libounze program published
games). Each PLAY ends the program and appends the command line to `demo-results.txt`. Report anything unreadable
or misplaced with a photo.

**Static modules (isotest.nro).** Open it; it returns at once. `isotest-results.txt` must say `ALL OK`
(details in `isotest.log`).

**GL info (glinfo.nro).** Open it; it cycles through the GL versions (a few coloured frames each) and returns to the
homebrew menu. Report `glinfo.txt`.

## Switch 1 GPL add-on (libounze_s1gpl)

Switch 1 programs that use Mesa (EGL/OpenGL or NVK Vulkan from the Mesa SDK) need two things libounze's zlib core
does not have, because they are RDoom NX code (patches 0013/0014/0016, kept in UZDoom NX2), GPL-3.0:

- the **TPIDR_EL0 bridge** (Mesa's Rust shader compiler reads the hardware thread pointer libnx leaves at 0);
- the **window reset** after the launcher's framebuffer (else the compositor never shows the GL/Vulkan image).

They are in a separate library, `libounze_s1gpl.a` (`s1gpl/`, GPL-3.0-or-later, built for Switch 1 only), credited
to RDoom NX (Renan, Aeon) and UZDoom NX2 (DidierSardine). Use: link it with libounze, call
`ounze_s1compat_install()` first in `main()`, and `ounze_window_prepare()` before the renderer takes the window.
On Switch 2 neither is needed. Alejandro has asked Renan and Didier to allow them under zlib; until they agree in
writing, the add-on stays separate.

| Engine (Switch 1 build) | Its licence | May link libounze_s1gpl? |
|---|---|---|
| UZDoom (oUnZeDoom), iortcw (RTCW) | GPL-3.0 | **Yes** |
| vkQuake, uHexen2, Yamagi Quake II, Quake3e, Q2PRO | GPL-2.0-or-later where every file says "or later" | **Only if the whole program is distributed as GPL-3**: check that no file is GPL-2.0-only first |
| Engines with GPL-2.0-only files (some id Tech code is "version 2" only), Raze (GPLv2 + BUILDLIC: Build code has its own terms) | GPL-2.0-only / mixed | **No** |
| Xash3D + HLSDK (Half-Life), anything with non-GPL game code | mixed | **No** |
| Switch 2 builds of any engine | - | Not needed |

Engines that may not link it can run on Switch 1 only without Mesa (software rendering through the framebuffer),
or must wait for the relicence.

## Status and gaps

- Built on the PC (jobs libounze-1 to -4, rc 0): `libounze.a`, `libounze_vk.a`, `libounze_sdl.a` and our
  `libSDL2.a` with `SDL_Vulkan_CreateSurface` for Switch 2; `libounze.a` for Switch; the test NROs (chain_a/b, demo, isotest
  for both consoles; hellovk, hellovk-sdl, glinfo for Switch 2). The ELFs define `userAppExit`,
  `__libnx_exception_handler` and the `__wrap_*` functions (checked with nm in the job). Nothing has run on a
  console yet.
- Switch 1 with Mesa (GL or NVK) needs the TPIDR_EL0 bridge and the window reset: they are in the optional GPL-3.0
  add-on `libounze_s1gpl.a`, not in the zlib core (see above and `LICENSE-AUDIT.md`).
- The launcher has no thumbnails or per-game art: engines can pass fonts; a drawn, neutral look is the default.
