# oUnZe Quake II

**Quake II on the Nintendo Switch 2**: the 2023 re-release and the 1997 original, with [Yamagi Quake II Remaster](https://github.com/yquake2/yquake2remaster), Vulkan or OpenGL ES 3, and id Software's own 2023 game code as an option.

[All the ports](../../README.md) · [Downloads](https://github.com/nealcobu-1989/oUnZeDoom/releases) · [Credits](CREDITS.txt)

> Unofficial, and without game data: you need your own copy. Please report problems with this port here.

## Installing

1. Unzip the release at the root of the SD card.
2. Copy `Q2Game.kpf` and the `baseq2` folder from the `rerelease` folder of your Quake II into `sdmc:/switch/quake2/rerelease/`.
3. Open it from the homebrew menu.

[Game files](../../docs/GAME-FILES.md#ounze-quake-ii) lists what to copy, with sizes, and which editions work ([en español](../../docs/GAME-FILES.es.md#ounze-quake-ii)).

## What it does

- Plays Quake II, The Reckoning, Ground Zero, Quake II 64 and Call of the Machine.
- The re-release's **weapon and item wheels** (hold R or L), cinematics with subtitles in six languages, boss health bars
  and controller layout.
- **id Software's 2023 game code** (Options › Enemies and rules), with the **compass** and monsters that find their way
  around obstacles.
- **Matches against bots**, on the re-release's maps or on community maps.
- Community maps and mods that do not bring their own program.
- A launcher in eleven languages, gyro aiming, and a choice of frame rate and resolution.
- Logs and a crash report on the SD card, to attach to a bug report.

Network play, OpenGL ES 3 and id's game code have had less testing than the rest. Bots still fall into the lava now and
then on the maps that have the most of it.

## How it was built

This port grew the most, because no open engine played the re-release with everything it has.

**1. The base: Yamagi Quake II Remaster.** The Yamagi team's branch for the re-release already opened its maps, models and
textures, and its game library joined all the campaigns in one. We took one fixed commit ([`pins.sh`](pins.sh)) and gave it
a console: SDL 2 with Vulkan and gyro sensors for the Switch 2 ([`sdl2/`](sdl2)), start-up, logs and exit
([`nx/`](nx)), and the game library built into the program, because homebrew cannot load a DLL.

**2. Two renderers.** Vulkan on OunceVK by default; OpenGL ES 3 through Mesa's Zink as the alternative. Each one is
chosen in the launcher.

**3. What the re-release has and the engine lacked** ([`yq2/rr/`](yq2/rr)): `.ogv` cinematics through FFmpeg and their
subtitles, boss health bars, level changes that keep your exact position, the Guardian's laser, blaster and heat-seeking
rockets, and the right animations for the Arachnid and the Shambler. The logic follows id's published source.

**4. The wheels** ([`yq2/wheel/`](yq2/wheel)), after those in Q2PRO's re-release branch. Their icons are read from your copy
of the game.

**5. id's own game code on Yamagi's engine** ([`yq2/rrgame/`](yq2/rrgame)). In 2023 id Software published the re-release's
game code: C++, and written for the KEX engine, whose interface is nothing like the one of a 1997 engine.
`rr_bridge.cpp` is an adapter between the two. It translates entities, sounds, messages, saves and the 2023 network
fields in both directions, and leaves the engine as it was. On top of it:

- **Movement.** The client predicts with id's own movement code, so what you see and what the server decides match.
- **Navigation.** It reads the re-release's own navigation files, in five versions of their format. If a map has none, it
  makes a network for it in a moment.
- **The compass**, which follows that network to the next objective.
- **Bots.** id published the game but not its bots, so their brain is ours: finding weapons, choosing whom to attack,
  jumping, riding lifts and taking flags.

It was tested on a PC before reaching the console: all 104 campaign maps and the 11 of the N64 Jam II open, save and load
with id's code, 29 of them were played for several minutes, and the bots ran on the 40 official deathmatch maps.

Along the way we also fixed three reads outside of memory in the engine's own code (light grid, shadow lights and
negative skin numbers), which could crash it with either game code.

To build it, see [BUILDING.md](../../BUILDING.md). Settings, controls and logs: [README-SD.txt](README-SD.txt).

### Zaero

The port can also run Zaero (1998), but its game code has a limited licence that is not the GPL. It is not in the
downloads. If you own Zaero you can build a copy for yourself, not to share, with `ZAERO=1`.

## Thanks

- **The Yamagi Quake II team**, and above all the people of Yamagi Quake II Remaster. This port is their engine.
- **Krzysztof Kondrak**, for vkQuake2, where its Vulkan renderer comes from.
- **id Software, Nightdive Studios and MachineGames**, for publishing the re-release's game code under the GPL.
- **Andrey Nazarov**, for Q2PRO and for porting that code to C. It was our map of the re-release's features.
- **Paril** and **Frank Richter (res2k)**, for the wheels and compass of Q2PRO's re-release branch and for documenting the
  navigation files.
- **fgsfds**, for NXQuake2 on the original Switch.
- **Victor Zverovich** ({fmt}), **Baptiste Lepilleur** (JsonCpp), and the authors of SDL and FFmpeg.

The complete list is in [CREDITS.txt](CREDITS.txt).

## Licence

GPL-2.0, like the engine and id's game code. The port's own files are GPL-2.0-or-later.

