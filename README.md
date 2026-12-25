<div align="center">

<img src="docs/img/ports.png" alt="Icons of the six ports: UZDoom, Raze, Quake, Quake II, Hexen II and RTCW" width="780">

# oUnZe

**Classic first-person shooters, running natively on the Nintendo Switch 2.**
Six unofficial homebrew ports of open-source engines, each with its own launcher.

[Español](README.es.md) · [Downloads](../../releases) · [Game files](docs/GAME-FILES.md) · [How they were built](#how-they-were-built) · [Thanks](#thanks) · [Building](BUILDING.md) · [Credits](CREDITS.md)

</div>

> **Unofficial.** Not affiliated with, endorsed by or supported by the engines' teams, id Software, Bethesda, Raven,
> 3D Realms, Nintendo or anyone else named here. Please report problems with these ports here, not to the engines'
> authors. **No game data is included:** you need your own copy of each game.

The name joins **Ounce** (libounce and OunceVK, the Switch 2 homebrew libraries everything here runs on) and
**UZDoom**, the first port, which is why the repository is called oUnZeDoom.

## The ports

| Port | Games | Engine | Graphics | Guide |
| --- | --- | --- | --- | --- |
| **oUnZeDoom** | Doom, Doom II, Heretic, Hexen, Strife, Doom 64 CE, campaigns and mods | [UZDoom](https://github.com/UZDoom/uzdoom) | Vulkan | [Read](docs/UZDOOM.md) |
| **oUnZe Raze** | Blood, Duke Nukem 3D, Shadow Warrior, Redneck Rampage, Exhumed / PowerSlave, NAM, WWII GI | [Raze](https://github.com/ZDoom/Raze) | Vulkan | [Read](engines/raze/README.md) |
| **oUnZe Quake** | Quake (2021 re-release or 1996), its expansions and mods | [vkQuake](https://github.com/Novum/vkQuake) | Vulkan | [Read](engines/quake/README.md) |
| **oUnZe Quake II** | Quake II (2023 re-release or 1997), its expansions, Quake II 64, Call of the Machine | [Yamagi Quake II Remaster](https://github.com/yquake2/yquake2remaster) + id Software's 2023 game code | Vulkan or OpenGL ES 3 | [Read](engines/quake2/README.md) |
| **oUnZe Hexen II** | Hexen II, Portal of Praevus | [Hammer of Thyrion](https://sourceforge.net/projects/uhexen2/) | Software | [Read](engines/hexen2/README.md) |
| **oUnZe RTCW** | Return to Castle Wolfenstein (single player) | [iortcw](https://github.com/iortcw/iortcw) | OpenGL | [Read](engines/rtcw/README.md) |

All six have been played on a real Switch 2. Each guide says what has had less testing.

## Installing

1. You need a Switch 2 that can already run homebrew `.nro` files from the SD card. This project does not cover how
   to get there.
2. Download the zip of the port you want from [Releases](../../releases). Every port has its own release.
3. Unzip it at the root of the SD card. Each one goes to its own folder: `sdmc:/switch/<port>/`.
4. Copy your game's files. **[Game files: what to copy and which versions work](docs/GAME-FILES.md)** has a table for every port, with file names and sizes.
5. Open it from the homebrew menu.

### Which editions work

| Port | Editions |
| --- | --- |
| UZDoom | Doom + Doom II (2024) and every older edition, Final Doom, Heretic + Hexen (2025) and the originals, Strife, Chex Quest 3, Doom 64 CE, Freedoom |
| Raze | Blood (Refreshed Supply recommended), Duke Nukem 3D 1.5, Shadow Warrior, Redneck Rampage and Rides Again, Exhumed / PowerSlave (DOS), NAM, WWII GI |
| Quake | The 2021 re-release, up to its 2026 update (recommended), and the 1996 version |
| Quake II | The 2023 re-release (recommended) and the 1997 version (3.20) |
| Hexen II | Version 1.11 (GOG, Steam) or the 1.03 CD, updated on the console. Portal of Praevus from its CD |
| RTCW | The PC version, from GOG or Steam, plus one free file from iortcw |

## What they share

- **A launcher** that finds your games, expansions and mods, in eleven languages (English, Spanish, French, Brazilian
  Portuguese, German, Italian, Russian, Japanese, Simplified Chinese, Korean and Dutch).
- **Handheld and docked**, with a choice of frame rate and resolution.
- **Joy-Con and Pro Controller**, with gyro aiming.
- **Careful exits and logs.** A crash or a freeze closes the program and leaves a report on the SD card instead of
  hanging the console.

## How they were built

None of these engines knew what a Switch 2 was. Each port is a set of patches plus a new platform layer, applied to
one exact version of the original engine. This repository never carries a copy of the engines: the build scripts
download them, so it is always clear what is theirs and what is ours.

| Port | The interesting part |
| --- | --- |
| **UZDoom** | A new platform layer (window, input, sound, files, launcher) with no SDL. Vulkan is linked into the program, because homebrew cannot load drivers at run time. The longest hunt was the crash on quitting, solved in 1.0. |
| **Raze** | UZDoom's platform layer moved to its sister engine. The launcher recognises each game by size and checksum, as Raze does on PC. Blood's cutscenes play through FFmpeg. |
| **Quake** | vkQuake drawing straight to the console's window, its worker threads pinned one per core, and shaders compiled ahead of time. |
| **Quake II** | The biggest one: see below. |
| **Hexen II** | The software renderer, with every pixel drawn by the CPU and the picture scaled by the display. It can update an original CD copy to version 1.11 on the console itself. |
| **RTCW** | The original OpenGL renderer, translated to Vulkan by Mesa's Zink. The three game libraries the PC loads as DLLs are built into the program and kept apart from each other. |

### Quake II: Yamagi, taken all the way to the re-release

There was no open engine that played the 2023 re-release with everything it has. We started from **Yamagi Quake II
Remaster**, which already opened its maps and models, and added what was missing:

- **Cinematics and subtitles** of the re-release, boss health bars, seamless level changes and the Guardian's
  complete attacks.
- **The weapon and item wheels**, with the slow motion, drawn with the pictures from your own copy.
- **id Software's own 2023 game code**, as an option. id published it as C++ written for a different engine, so we
  wrote an adapter that lets Yamagi's engine run it. With it come **the compass**, monsters that walk around
  obstacles with the official navigation files, and the re-release's own movement.
- **Bots.** id published the game but not its bots' brain, so we wrote one. They play deathmatch, team deathmatch and
  capture the flag. A map without a navigation file gets one made on the spot.
- **Two renderers in one program**: Vulkan and OpenGL ES 3, chosen in the launcher.

The full story is in [its guide](engines/quake2/README.md).

## Thanks

These ports are a thin layer on top of decades of other people's work, given away for free. Thank you to:

- **id Software**, **Raven Software**, **3D Realms**, **Monolith**, **Gray Matter**, **Nerve**, **Xatrix**, **Rogue**,
  **Nightdive Studios** and **MachineGames** for the games, and to those who released their source code. **Ken
  Silverman** for the Build engine.
- **UZDoom, GZDoom and ZDoom**: the UZDoom Team, Christoph Oelckers, Marisa Heit and every contributor. **Raze**:
  Christoph Oelckers and contributors, on the work of the **EDuke32**, **NBlood** and **BuildGDX** projects.
- **vkQuake** (Axel Gneiting), **QuakeSpasm** (Ozkan Sezer, Eric Wasylishen and others) and **FitzQuake** (John
  Fitzgibbons).
- **The Yamagi Quake II team**, and very specially those behind Yamagi Quake II Remaster. **Krzysztof Kondrak** for
  vkQuake2's Vulkan renderer. **Andrey Nazarov** for Q2PRO and his port of the re-release's code to C. **Paril** and
  **Frank Richter (res2k)** for the wheels and for documenting the navigation files.
- **Hammer of Thyrion** (Ozkan Sezer, Steven Atkinson and others) and **hazevauks** for HeXen2NX.
- **iortcw** and **ioquake3**.
- **fgsfds**, whose Switch 1 ports of Quake and Quake II showed the way.
- **Renan (Æon)** and **DidierSardine**, for RDoom NX and UZDoom NX2, and for what they learned on real hardware.
- **ouncebrew**, for libounce and OunceVK: without them there would be nothing here. **switchbrew** and **devkitPro**
  for libnx and the toolchain, and the **Mesa** and **NVK** developers.
- The authors of SDL, OpenAL Soft, FluidSynth, FFmpeg, FreeType, HarfBuzz, stb, dr_libs, {fmt} and JsonCpp, and of the
  Cinzel, New Rocker, Noto Sans and M PLUS 1 Code fonts.

Names, links and licences for each port are in [CREDITS.md](CREDITS.md) and in each engine's folder.

### Made with Claude

The ports were developed with **Claude**, Anthropic's AI model. Claude wrote most of the code, the patches, the build
scripts and the documentation. The project's maintainer directed the work, decided what each port should be, and
tested the builds on a real Switch 2.

## Building

[BUILDING.md](BUILDING.md) has the steps. Every engine has its own folder in [`engines/`](engines), except UZDoom, which
lives in [`port/`](port) and [`scripts/`](scripts). [`engines/libounze`](engines/libounze) is a small zlib-licensed library
with the console code the ports have in common, for anyone who wants to bring another engine over.

The source also builds for the original Switch. Those builds are not published, because they have not been tested on
a console.

## Licences

Each port keeps the licence of its engine:

| Port | Licence of the program |
| --- | --- |
| UZDoom, Quake, Hexen II, RTCW | GPL-3.0 (GPL-2.0-or-later engines with this project's GPL-3.0-or-later code; iortcw is GPL-3.0 with id's additional terms) |
| Quake II | GPL-2.0 |
| Raze | GPL-2.0 code and Ken Silverman's [BUILD licence](engines/raze/licenses/BUILDLIC.TXT): free distribution only, **not for sale** |
| libounze | zlib |

Unless a file says otherwise, this project's own code is GPL-3.0-or-later ([LICENSE](LICENSE)). The launcher art derives
from the UZDoom logo and is CC BY-SA 4.0. Third-party components are listed in [THIRD_PARTY.md](THIRD_PARTY.md).

All names and trademarks belong to their owners and are used only to say what this software runs, and on what.
