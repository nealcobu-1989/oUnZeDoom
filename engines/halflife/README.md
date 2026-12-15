# oUnZe Half-Life (working name `ounze-halflife`)

Half-Life, Opposing Force and Blue Shift on Nintendo Switch 2 (and Switch 1) with
[Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) and [hlsdk-portable](https://github.com/FWGS/hlsdk-portable).
Part of oUnZeDoom's multi-engine work.

**For personal use only. Do not distribute the Switch 2 binary**: it links GPL code and Valve SDK code into one
program (see "Licences" below). The sources here (patches, scripts, our own files) can be shared; each person builds
their own binary.

## Status (2026-12-14)

- Switch 2: builds and links on the PC (queue job halflife-15, `halflife.nro` 31.2 MB). Not run on a console yet.
- Switch 1: upstream port builds (halflife-16): `xash.nro` 12.7 MB plus renderer, menu, file system and the three
  games' libraries as separate `.so` files.
- Half-Life data is not installed on the PC (none of the Steam libraries has it).

## Layout

| Path | What |
|---|---|
| `pins.sh` | Upstream commits: Xash3D FWGS `f31b8c3` (2026-12-10), hlsdk-portable `mobile_hacks` (valve), `opfor` (gearbox), `bshift` |
| `build_nx2.sh` | Switch 2 build (runs on the PC through the oUnZe build queue) |
| `build_nx1.sh` | Switch 1 build: upstream's own Switch port, unchanged |
| `patches/patch_xash.py` | Our changes to Xash3D FWGS (idempotent, tagged `NX2PORT`) |
| `patches/patch_hlsdk.py` | hlsdk-portable as static archives |
| `overlay/xash/` | Files added to the engine tree: `lib_static.c` (module loader), `nx2_modules.h`, `sys_nx2.c` |
| `tools/xmod.py` | Turns one module into one isolated relocatable object plus its symbol table |
| `nx/` | Switch 2 front end: `nx_hal`, `nx_threads`, `nx_ui`, `nx_i18n` (copied from the UZDoom port, same names, for the future `libounze`), `hl_main.cpp`, `hl_launcher.cpp`, `nx_i18n_strings.inc` (11 languages) |
| `sdl/` | SDL 2.28 patches for Switch 2, copied from the PokeDaisy port |
| `romfs/launcher/` | Launcher fonts (OFL) and button pictures |
| `README-SD.txt`, `LICENSE-NOTICE.txt` | Go to the SD card |

## How the Switch 2 build works

Switch 2 homebrew is linked statically here (the brief's rule: no code loaded at run time). Xash3D normally loads six
kinds of modules with `dlopen`: the file system, the renderers, the menu, and per game a client and a server library.

1. **waf** (Xash3D's build system) builds the engine and every engine module as static archives. `--nswitch` with
   `XASH_NX2=1` in the environment targets libounce (Cortex-A78C flags, `libounce/switch.specs`, no libsolder).
2. **CMake** builds hlsdk-portable three times (valve, gearbox, bshift) as static archives, with
   `-fvisibility=hidden` so only the `EXPORT`ed entry points keep default visibility.
3. **`tools/xmod.py`** makes each module one relocatable object (`gcc -r`) and renames *every* symbol it defines to
   `PREFIX__name`, local symbols and COMDAT group signatures included. Three games define the same C++ classes with
   different layouts; without renaming, the final link would merge their inline functions and vtables (a test with
   two layouts of one class crashed exactly that way). Weak C++ library instantiations keep their names (shared, as
   they must be); a module's own strong definitions of library names (hlsdk's `operator new`) are renamed. It writes
   a table per module: the exports by original name, and for server modules every function.
4. **`lib_static.c`** (replaces upstream's) is the engine's `dlopen`/`dlsym`: it picks a module by name, the
   client/server of the current game directory (or, for a mod, the game whose server library name it uses), and
   resolves save-game function names through the server table, so **save games store names as on every other
   platform** (not build-dependent offsets).
5. One link: front end + 4 engine modules + 6 game modules + engine archive + SDL2 + OunceVK (EGL/GL via Zink) +
   FreeType, into `halflife.nro`.

Tested in the cloud (x86-64, same tools): the real valve and opfor server and client modules link into one program
and both `GetEntityAPI` calls fill separate function tables.

### Front end (nx/)

- Logs in `sdmc:/switch/halflife/halflife.log` and `-err.log`, three previous sessions in `logs/`, `crash.txt` from
  the exception handler, a watchdog (180 s without a frame), the exit trace (`logs/exit-trace.txt`) and the UZDoom
  test switches.
- Exit path: Host_Main returns (Xash3D longjmps out of its frame loop), the thread tracker reports leftover threads
  (if any, the process ends instead of returning to the loader), then the homebrew loader is asked to start the NRO
  again so the player lands back in the launcher.
- "Change game" inside the engine: Switch 1 chains NROs with `envSetNextLoad`; on Switch 2 the new arguments go to
  `next-start.txt` and the next start runs them directly.
- Gyro: SDL's Switch driver has no sensors, so `sys_nx2.c` reads libounce's six-axis sensor every frame and feeds
  Xash3D's own gyro code (`joy_gyro_*` cvars). Switch sensors are factory-calibrated: no calibration pass.
- Launcher: game folders found on the SD card (valve, gearbox, bshift, mods), renderer (OpenGL through Zink, or
  software), frame limit, gyro, game text language (Steam's `valve_<language>` folders), launcher language
  (EN, ES-419, FR, PT-BR, DE, IT, RU, JA, ZH-Hans, KO, NL), logging.

### Renderer

OunceVK provides OpenGL and OpenGL ES through Zink with EGL on the default window (OunceVK `switch2/README.md`), and
the PokeDaisy port showed SDL2 reaching a working GL renderer on Switch 2 (`Video backend: opengles2`). So the
upstream GL renderer (`ref_gl`, desktop GL) is the default, through SDL's Switch video driver; `ref_soft` (8-bit
software renderer) is built in as the fallback. Both are in the same NRO (`-ref gl` / `-ref soft`).

## Licences

- Xash3D FWGS and mainui: GPL v3 or later. Our files: GPL v3 or later (compatible with the engine).
- hlsdk-portable: Valve's Half Life 1 SDK License: free use "to develop a modified Valve game running on the
  Half-Life 1 engine", distribution "only for free", with the licence file. It is not GPL-compatible (it restricts
  commercial use; GPL v3 section 10 forbids further restrictions).
- FWGS's own porting guide: platforms that cannot load dynamic libraries are unsupported because "supporting
  full-static ports are violating the GPL license in various ways"
  ([engine-porting-guide.md](https://github.com/FWGS/xash3d-fwgs/blob/master/Documentation/development/engine-porting-guide.md)).
- GPL FAQ: a main program and plug-ins that form one combined program need GPL-compatible plug-ins; a GPL-incompatible
  library needs an exception from the copyright holders; private modification and use without release is allowed
  ([GPL FAQ](https://www.gnu.org/licenses/old-licenses/gpl-2.0-faq)).

Conclusion: building and running this static binary for your own use is fine. Distributing it is not. How upstream
handles it: its ports load the game code from separate libraries at run time (Switch 1 and Vita through their own
loaders, libsolder and vrtld; upstream's Switch CI packs the engine NRO and `hl_nswitch_arm64.so` as separate files),
and FWGS publishes hlsdk binaries from a separate repository (hlsdk-portable / hlsdk-mega-build).

A distributable Switch 2 layout would follow upstream: engine NRO (GPL) plus game libraries as separate files loaded
at run time. libounce gained `dlopen` for NRO shared libraries on 2026-11-24 (libounce PR #11, "Dynamic linking:
libounce.so, shared libraries and dlopen"); the PC's libounce has `dlfcn.h` and `switch_shared.specs`. That path is
untested here and would need the libounce runtime files on the SD card.

## Half-Life 2 (research only, no code)

See the report to the coordinator (Dec 2026). Short version: no legal open engine exists. Source SDK 2013 is game
code only (engine binaries closed, x86 only, SDK licence requires Valve's Source engine). Native ARM64 builds
(`nillerusr/source-engine` and its Raspberry Pi / Android uses) come from Valve's leaked code and are rejected. The
one non-leaked route is static recompilation of the player's own Linux binaries (`kanapitsas/source-recomp`, GPL-3.0
tooling, macOS/iPhone today): private use only, large effort to bring to Switch 2.
