<div align="center">

# oUnZeDoom

**UZDoom for Switch 2.** An unofficial homebrew port of [UZDoom](https://github.com/UZDoom/uzdoom), the modern Doom source port,
to the Nintendo Switch 2. It runs natively on the console's GPU through Vulkan and comes with its own
launcher for base games, campaigns and gameplay mods.

[Español](README.es.md) · [SD card guide](docs/SD-GUIDE.txt) · [What goes where](docs/MODS.md) ·
[Building](BUILDING.md) · [How it works](docs/ARCHITECTURE.md) · [Credits](CREDITS.md)

</div>

> **Unofficial.** This project is not affiliated with, endorsed by or supported by the UZDoom Team,
> id Software, Bethesda or Nintendo. Please report problems with this port here, not to UZDoom.
> No commercial game data is included: bring your own `DOOM.WAD`, `DOOM2.WAD` and so on, or use
> [Freedoom](https://freedoom.github.io/), which is free.

The name joins **Ounce** (libounce and OunceVK, the Switch 2 homebrew libraries it runs on) and
**UZDoom**. In the homebrew menu it shows as oUnZeDoom; on the SD card it keeps UZDoom's names
(`sdmc:/switch/uzdoom/uzdoom.nro`).

It has siblings on other engines: Blood, Duke Nukem 3D, Quake, Quake II, Hexen II and more. They are in
[the other ports](#the-other-ports).

## Features

- **The full UZDoom engine** (5.1 development line), with the Vulkan renderer running on OunceVK, the
  open Vulkan driver for Switch 2. Dynamic lights, 3D floors, ZScript, DECORATE, ACS and the rest of
  UZDoom's modding features work as on PC.
- **Handheld and docked.** 60 fps, 120 fps on the console's own screen, or a 40/30 fps battery saver.
  On a TV: the TV's native resolution (up to 4K), 1440p or 1080p.
- **Controls made for the console**: both Joy-Con, Pro Controller, gyro aiming (always, never, or while
  holding ZL), rumble, and USB or Bluetooth keyboards. Buttons follow their label or their position.
- **The re-releases too**: Heretic + Hexen (2025), Doom 64 CE and Strife: Veteran Edition are recognised by
  the launcher.
- **A graphical launcher** that organises the SD card into base games, campaigns and gameplay mods,
  recognises what each file is (which game, how many levels, title picture, total conversion or not),
  remembers every combination you played with its own saves, and offers favourites and launch options.
- **In eleven languages**: the launcher, the in-game Switch menu and the error screen speak English,
  Spanish, French, Portuguese (Brazil), German, Italian, Russian, Japanese, Simplified Chinese, Korean
  and Dutch. The language follows the console's; OPTIONS › Language picks another one, and UZDoom's own
  menus follow it too unless you choose a language inside the game. Chinese, Japanese and Korean letters
  come from the console's built-in fonts.
- **Sound and music**: OpenAL Soft with a native audio backend, FluidSynth MIDI with UZDoom's soundfont,
  OPL/OPN emulation, and Ogg, FLAC, MP3 and WAV music and sounds.
- **Sturdy on a console**: a CPU fault or a
  freeze of more than three minutes closes UZDoom cleanly instead of hanging the system, and the
  last sessions' logs are kept for bug reports.

Every build was tested on a real Switch 2 during development. Played on the console so far:

| Base game | Campaign | Gameplay mods |
| --- | --- | --- |
| The Ultimate Doom | (none) | Brutal Doom v22 test 6, IDKFA soundtrack v2, Precise Crosshair |
| The Ultimate Doom | Sigil | Brutal Doom, Sigil "Shreds" soundtrack (Buckethead), Precise Crosshair |
| The Ultimate Doom | Sigil II | Brutal Doom, Sigil II soundtrack (Thorr), Precise Crosshair |
| Doom II | (none) | Brutal Doom, Doom Metal Vol. 5, Precise Crosshair |
| Doom II | No Rest for the Living | Brutal Doom, Doom Metal Vol. 5, Precise Crosshair |
| Doom II | Eviternity | Precise Crosshair |
| Doom II | Eviternity II | Precise Crosshair |
| Doom II | Legacy of Rust | Precise Crosshair |

## Requirements

- A Nintendo Switch 2 that can run homebrew `.nro` files from the SD card. This project does not cover
  how to get there.
- Game data (IWADs) you own, or Freedoom.

## Installing

1. Download the latest zip from [Releases](https://github.com/nealcobu-1989/oUnZeDoom/releases). There are two:
   - `ounzedoom-<version>.zip`: the port alone.
   - `ounzedoom-<version>-freedoom.zip`: the same, plus Freedoom Phase 1 and Phase 2, ready to play.
2. Unzip it at the root of the SD card. You get `sdmc:/switch/uzdoom/uzdoom.nro` (plus
   `sdmc:/switch/uzdoom/games/` with Freedoom in the second zip).
3. Put your IWADs in `sdmc:/switch/uzdoom/games/`, campaigns in `levels/` and gameplay mods in `mods/`.
   The launcher creates these folders on first start and offers to move files that are in the wrong one.
4. Start **oUnZeDoom** from the homebrew menu.

The [SD card guide](docs/SD-GUIDE.txt) explains every folder, the launcher and the profile files, and
[What goes where](docs/MODS.md) helps sort campaigns and mods.

## Controls

| In the launcher | |
| --- | --- |
| L / R | Switch between the RECENT, PLAY and OPTIONS tabs |
| A / B | Choose / back |
| + | Play right away with the last setup |
| X | Save the combination as a favourite (with a name) |
| Y | Launch options: skill, start map, fast monsters, extra arguments (in the mod list: move a mod up) |
| ZL | Show only the mods made for the chosen game, or all of them |
| ZR | Change the mods (RECENT) or open the launch options (PLAY) |
| − | Close UZDoom |

In the game the controls follow UZDoom's defaults for gamepads. **Options › Switch 2** holds gyro
aiming, sensitivity, button layout, frame rate and TV resolution.

## Known issues

- If something goes wrong, `sdmc:/switch/uzdoom/uzdoom.log`, `logs/` and `logs/crash.txt` say what
  happened: please attach them to an issue.
- VP8/VP9 cutscene movies are not supported (no Doom game needs them).
- There is no on-screen PC launcher, crash window or system cursor: the port has its own launcher and
  error screen.

## Game files

[Game files](docs/GAME-FILES.md) lists what to copy, where, and which editions have been checked.

## Building from source

The port is a set of patches and new platform files applied to a pinned UZDoom commit, plus build
scripts for devkitPro. [BUILDING.md](BUILDING.md) has the full steps; in short:

```sh
./scripts/setup-devkitpro.sh   # once: devkitA64, libounce, OunceVK, portlibs, host tools
./scripts/build-all.sh         # fetch sources, host tools, OpenAL, UZDoom -> out/switch/uzdoom/uzdoom.nro
```

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) explains what each part of the port does.

## Credits and thanks

**UZDoom** is made by the UZDoom Team and its contributors, building on **ZDoom** by Marisa Heit,
**GZDoom** by Christoph Oelckers and the GZDoom maintainers, and the original **Doom** by id Software.
This port exists only because of their decades of open work: thank you. The UZDoom logo was designed by
Carlos "Cardboard Marty" Sanchez.

The port stands on **devkitPro** and the **libnx** authors (switchbrew), **libounce** and **OunceVK**
by ouncebrew (OunceVK is built on Mesa's NVK), **OpenAL Soft** by Chris Robinson, **FreeType**,
**HarfBuzz**, **stb** by Sean Barrett and **dr_libs** by David Reid. The way the launcher's
translations are keyed by their English text comes from DidierSardine's UZDoom NX2 launcher, and several
performance and stability fixes come from **RDoom NX** (Renan, Æon) and **UZDoom NX2** (DidierSardine). Freedoom is by the Freedoom project.
The full list, with licenses, is in [CREDITS.md](CREDITS.md) and [THIRD_PARTY.md](THIRD_PARTY.md).

### To Didier

Special thanks to **DidierSardine**, author of **[UZDoom NX2](https://github.com/DidierSardine/UZDoom-NX2)**, another port of
UZDoom to the same console. We got talking on Reddit, and he let us study his code and use it. From it,
and from **RDoom NX** by **Renan (Æon)**, which it builds on, came a good part of the performance and stability work in 1.0:
how work is handed to the GPU, the frame rate stabilizer, the dynamic light limit, the bounded waits, and the order in which
Vulkan is closed on quitting.

### Made with Claude

This port was developed with **Claude**, Anthropic's AI model, working through Claude's coding tools.
Claude wrote most of the code, patches, build scripts and documentation; the project's maintainer
directed the work, decided what the port should be, and tested every build on a real Switch 2.

## The other ports

- [oUnZe-Raze](https://github.com/nealcobu-1989/oUnZe-Raze): Blood, Duke Nukem 3D, Shadow Warrior and more
- [oUnZe-Quake](https://github.com/nealcobu-1989/oUnZe-Quake): Quake
- [oUnZe-Quake2](https://github.com/nealcobu-1989/oUnZe-Quake2): Quake II
- [oUnZe-Hexen2](https://github.com/nealcobu-1989/oUnZe-Hexen2): Hexen II
- [oUnZe-RTCW](https://github.com/nealcobu-1989/oUnZe-RTCW): Return to Castle Wolfenstein
- [libounze](https://github.com/nealcobu-1989/libounze): the library they share, for anyone porting another engine

## License

The port's own code is licensed under the **GNU General Public License v3.0 or later**, the same as
UZDoom ([LICENSE](LICENSE)). The OpenAL Soft backend in `port/openal/` is LGPL-2.0-or-later, like OpenAL
Soft. The icon and launcher art derive from the UZDoom logo and are licensed **CC BY-SA 4.0**. Launcher
fonts are under the SIL Open Font License 1.1. Third-party components keep their own licenses, collected
in [`licenses/`](licenses) and described in [THIRD_PARTY.md](THIRD_PARTY.md).

Nintendo Switch is a trademark of Nintendo. Doom is a trademark of id Software. They are mentioned only
to say what this software runs on and runs.
