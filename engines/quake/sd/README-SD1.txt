oUnZe Quake for the original Switch (QuakeSpasm) - SD card guide
================================================================

Engine: QuakeSpasm (current version, GPL-2.0-or-later) with the Switch layer of QuakespasmNX by fgsfds, OpenGL
through Mesa. It plays the 2021 re-release (Quake, both mission packs, Dimension of the Past, Dimension of the
Machine, Dawn of the Machine) and the classic files. No game data is included.

1. The program: copy the folder "switch/quake" of this package to the root of the SD card:
       sdmc:/switch/quake/quake.nro

2. The game data, the same layout as the Switch 2 build: copy everything inside Quake's "rerelease" folder
   (Steam/GOG) into sdmc:/switch/quake/, so that you have
       sdmc:/switch/quake/QuakeEX.kpf
       sdmc:/switch/quake/id1/pak0.pak, hipnotic/, rogue/, dopa/, mg1/, mg3/   (ctf/ is not needed: no network play)
   Or the classic files: sdmc:/switch/quake/id1/pak0.pak and pak1.pak (+ hipnotic, rogue), lower-case names.
   Both: the re-release in sdmc:/switch/quake/ and the classic files in sdmc:/switch/quake/classic/.
   Mods: one folder each next to id1.

3. Start "oUnZe Quake" from the homebrew menu. The launcher works as on Switch 2 (GAMES, MODS, OPTIONS);
   frame rate 60 or 30, render resolution 100 %, 50 % or 33 %, gyro aiming, language of the launcher.
   The game's own texts are in English (QuakeSpasm reads only the re-release's English localization).

Memory: the big re-release maps want plenty of RAM. Start the homebrew menu by holding R while opening a game
(full RAM), not from the album applet, if a map does not load. Logs: sdmc:/switch/quake/quake.log.
No network play.
