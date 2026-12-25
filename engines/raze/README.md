# oUnZe Raze

**Blood, Duke Nukem 3D, Shadow Warrior, Redneck Rampage, Exhumed / PowerSlave, NAM and World War II GI on the Nintendo Switch 2**, with [Raze](https://github.com/ZDoom/Raze) and Vulkan.

[All the ports](../../README.md) · [Downloads](https://github.com/nealcobu-1989/oUnZeDoom/releases) · [Credits](#thanks)

> Unofficial, and without game data: you need your own copy. Please report problems with this port here.

## Installing

1. Unzip the release at the root of the SD card.
2. Make one folder per game in `sdmc:/switch/raze/games/` and copy each game into its own.
3. Open it from the homebrew menu.

[Game files](../../docs/GAME-FILES.md#ounze-raze) lists what to copy, with sizes, and which editions work ([en español](../../docs/GAME-FILES.es.md#ounze-raze)).

## What it does

- Finds the games by themselves, by size and checksum, with their expansions: Cryptic Passage, Death Wish and Marrow for
  Blood; Duke it out in D.C., Caribbean and Nuclear Winter for Duke; Wanton Destruction and Twin Dragon for Shadow
  Warrior.
- Remembers what you played, with separate saves and favourites, and loads add-ons from `mods/`.
- Plays the games' cutscenes, including the `.ogv` videos of Blood's newer episodes, and rumbles when you are hit.
- A launcher in eleven languages, gyro aiming, and a choice of frame rate and resolution.
- Logs and a crash report on the SD card, to attach to a bug report.

## How it was built

Raze shares its foundations with UZDoom, so this port started from oUnZeDoom's platform layer.

- **One fixed commit of Raze** ([`scripts/build.sh`](scripts/build.sh) names it), patched by
  [`patches/apply.py`](patches/apply.py), plus our own files in [`patches/overlay`](patches/overlay). Every patch is tagged,
  and one that no longer matches stops the build.
- **Vulkan** through OunceVK, linked into the program and drawing on the console's own window.
- **Sound** through OpenAL Soft with our audio backend; music with ZMusic, FluidSynth and Raze's soundfont.
- **The launcher** reads `grpinfo.txt`, the table Raze itself uses to recognise games on a PC.
- **Blood: Refreshed Supply** keeps its episode and map titles in a file of its own engine. A small script,
  [`scripts/kexloc2csv.py`](scripts/kexloc2csv.py), turns yours into a table that Raze can read.

To build it, see [BUILDING.md](../../BUILDING.md). Settings, controls and logs: [README-SD.txt](README-SD.txt).

## Thanks

To **Christoph Oelckers** and Raze's contributors, and to the projects it is built on: **EDuke32** (Richard Gobeille and
its team), **NBlood** (Nuke.YKT and contributors), **PCExhumed**, and **BuildGDX** and its predecessors by Alexander Makarov
(M210). To **Ken Silverman** for Build. To **3D Realms, Monolith, Lobotomy, Xatrix and TNT Team** for the games. To
**Renan (Æon)** and **DidierSardine** for what their Switch ports taught us.

## Licence

Raze's own code is GPL-2.0. The code that comes from the Build engine is under Ken Silverman's
[BUILD licence](licenses/BUILDLIC.TXT): it may be shared for free over the internet, and **must not be sold**. The oUnZe
files in this folder are GPL-3.0-or-later or LGPL-2.0-or-later, as each one says. As an additional permission, their
authors allow combining them with code under the BUILD licence and distributing the result, as this port does.

