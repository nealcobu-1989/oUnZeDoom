# Building the ports

First install the tools (steps 1 to 3 below, the same for every port). Then:

| Port | Command, from the root of the repository | Result |
| --- | --- | --- |
| UZDoom | `./scripts/build-all.sh` | `out/switch/uzdoom/` |
| Raze | `engines/raze/scripts/build.sh` | `work/raze/sd/switch/raze/` |
| libounze (Quake needs it) | `engines/libounze/jobs/build.sh nosdl no1` | `work/libounze/out/switch2/` |
| Quake | `engines/quake/scripts/build.sh switch2` | `work/quake/sd/switch/quake/` |
| Quake II | `engines/quake2/build.sh switch2` | `work/quake2/sd/switch/quake2/` |
| Hexen II | `engines/hexen2/scripts/build.sh` | `engines/hexen2/out/sd/switch/hexen2/` |
| RTCW | `engines/rtcw/build.sh switch2` | `work/rtcw/sd/switch/rtcw/` |

Each script downloads its engine at a fixed commit, applies the patches and packages the `.nro`. The releases were built on
Windows, in devkitPro's MSYS2 shell. Linux and macOS have not been tried for all of them. Copies of the sources and build
trees stay in `work/`; the variables at the top of each script move them elsewhere.

The rest of this page is about UZDoom.

# UZDoom for Switch 2

The port does not carry a copy of UZDoom. The scripts download one pinned UZDoom commit, apply the
port's patches and new files to it, build OpenAL Soft and UZDoom with devkitPro, and package an `.nro`.

The steps below were used on Windows with devkitPro's MSYS2 shell. The scripts also run on Linux and
macOS with devkitPro's `dkp-pacman`, but that path has not been tested yet.

## What gets built

| Piece | Version | Source |
| --- | --- | --- |
| UZDoom | commit `f7b7f0cf83c31f1d8a5ea4c183612077518fa9d1` (2026-12-04) | <https://github.com/UZDoom/uzdoom> |
| OpenAL Soft | 1.24.3 | <https://github.com/kcat/openal-soft> |
| devkitA64 | GCC 16.1.0 | devkitPro |
| libounce | 20261127-1 (commit `00c83479fa02`) | <https://github.com/ouncebrew/libounce> |
| OunceVK | 20261123.1-1 (commit `97d70925dcd8`) | <https://github.com/ouncebrew/ouncevk> |

`scripts/common.sh` holds the pinned versions. The patches are written against that exact UZDoom
commit: a newer one will likely need the patches adjusted (`apply.py` reports which ones no longer
match).

## 1. Install devkitPro

Install devkitPro with the Switch development tools (on Windows, the graphical installer; elsewhere,
`dkp-pacman`). See <https://devkitpro.org/wiki/Getting_Started>.

## 2. Install libounce and OunceVK

libounce (libnx for Switch 2) and OunceVK (the Vulkan driver) come from ouncebrew. Either:

- add their `[ounce]` pacman repository as explained in <https://github.com/ouncebrew/pacman>, or
- download the package files from the libounce and OunceVK GitHub releases.

You only need `libounce` and `ouncevk`.

## 3. Install the rest

From devkitPro's MSYS2 shell (Windows), at the root of this repository:

```sh
./scripts/setup-devkitpro.sh                      # with the [ounce] repository configured
./scripts/setup-devkitpro.sh libounce-*.pkg.tar.zst ouncevk-*.pkg.tar.zst   # or with downloaded packages
```

On Linux or macOS: `PACMAN=dkp-pacman ./scripts/setup-devkitpro.sh`, then install `gcc` (or `clang`),
`re2c`, `python3`, `cmake`, `ninja` and `git` with the system's package manager.

## 4. Build

```sh
./scripts/build-all.sh
```

This runs four scripts, which can also be run one by one:

| Script | What it does |
| --- | --- |
| `fetch-sources.sh` | Clones the pinned UZDoom commit and OpenAL Soft tag into `work/`. |
| `build-host-tools.sh` | Builds UZDoom's `lemon` parser generator for the PC and writes `ImportExecutables.cmake`, so the cross build runs `lemon` and `re2c` on the PC. |
| `build-openal.sh` | Adds the Switch audio backend to OpenAL Soft (`port/openal/`) and builds it as a static library. |
| `build.sh` | Applies `port/patches/apply.py`, configures UZDoom for Switch 2, builds it and packages `out/switch/uzdoom/uzdoom.nro`. |

`build.sh configure` re-runs CMake; `build.sh clean` starts the UZDoom build from scratch. A full build
takes a while (UZDoom is large); later builds only recompile what changed.

Useful variables: `WORK` (sources and build trees, default `work/`), `OUT` (default `out/`), `JOBS`
(parallel compile jobs), `DEVKITPRO`, and `NACP_AUTHOR` (the author shown in the homebrew menu).

Logs are in `work/logs/`: `apply.log` (patches), `openal.log` and `ninja.log` (compiler output).

## 5. Install

Copy `out/switch/` to the root of the SD card. See [docs/SD-GUIDE.txt](docs/SD-GUIDE.txt).

## Changing the port

- New platform files go in `port/patches/overlay/`, mirroring UZDoom's tree; `apply.py` copies them.
- Changes to UZDoom's own files go in `port/patches/apply.py` as text replacements. Each one carries an
  `NX2PORT` tag so it is applied exactly once and fails loudly if UZDoom's code changed underneath it.
- After editing, run `./scripts/build.sh`: it re-applies the patches before building.

## Notes

- **Linking on Windows.** The final link command is longer than Windows allows, so `scripts/rsplink.sh`
  passes it through a response file. It is only used when `cygpath` is present (MSYS2).
- **Vulkan symbols.** OunceVK exports the whole `vk*` API, which clashes with volk, UZDoom's Vulkan
  loader. `build.sh` makes a copy of the library where only `ounce_vkGetInstanceProcAddr` is visible, and
  the port hands that function to volk.
- **Non-free resources.** Like official UZDoom builds, the package includes `brightmaps.pk3`,
  `game_support.pk3` and `game_widescreen_gfx.pk3`, which are based on content from the original games
  and carry restrictions (see `licenses/uzdoom/README.TXT`). Configure with `-DBUILD_NONFREE=no` to
  leave them out.
