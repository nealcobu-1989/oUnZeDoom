oUnZe Quake (vkQuake for Switch 2) - SD card guide
===================================================

Engine: vkQuake (GPL-2.0-or-later), Vulkan through OunceVK.
This program does not include any game data: you need your own copy of Quake (Steam or GOG, 2021 re-release).

1. The program
--------------
Copy the folder "switch/quake" from this package to the root of the SD card, so that you have:

    sdmc:/switch/quake/quake.nro
    sdmc:/switch/quake/README-SD.txt
    sdmc:/switch/quake/licenses/...

Start "oUnZe Quake" from the homebrew menu.

2. The game data (choose ONE layout)
------------------------------------
A) Recommended: the 2021 re-release, copied as it is.
   On the PC, open the Quake install folder (Steam: steamapps/common/Quake) and then its "rerelease" folder.
   Copy EVERYTHING inside "rerelease" into sdmc:/switch/quake/ . You should end up with:

    sdmc:/switch/quake/QuakeEX.kpf          (menus, fonts and translations of the re-release)
    sdmc:/switch/quake/id1/pak0.pak         (Quake)
    sdmc:/switch/quake/hipnotic/pak0.pak    (Scourge of Armagon)
    sdmc:/switch/quake/rogue/pak0.pak       (Dissolution of Eternity)
    sdmc:/switch/quake/dopa/pak0.pak        (Dimension of the Past)
    sdmc:/switch/quake/mg1/pak0.pak         (Dimension of the Machine)
    sdmc:/switch/quake/mg3/pak0.pak         (Dawn of the Machine, from the 2026 update)

   You do not need the .exe and .dll files, or ctf/ (Capture the Flag, an online mode). Music (the "music" folders) is used if present.
   Add-ons that the re-release downloaded (Quake 64 and others) live in your Windows user folder:
   "Saved Games\Nightdive Studios\Quake\" (for example the "q64" folder). Copy those folders next to id1 too:
    sdmc:/switch/quake/q64/...

B) Classic layout (the 1996 files): sdmc:/switch/quake/id1/pak0.pak and pak1.pak (lower-case names),
   plus hipnotic/pak0.pak and rogue/pak0.pak for the mission packs. Steam and GOG include these files too
   (in the Quake install folder itself, outside "rerelease"). Music: id1/music/track02.ogg ... track11.ogg.

   If you want both, put the re-release in sdmc:/switch/quake/ and the classic files in
   sdmc:/switch/quake/classic/ (classic/id1/pak0.pak, ...). The launcher then offers "Edition" in OPTIONS.

Why the re-release is the default: it holds everything in one copy (Quake, both mission packs, Dimension of the
Past, Dimension of the Machine, Dawn of the Machine, Quake 64 as an add-on), and mods made for classic Quake run on top of it too.
A mod is simply another folder next to id1, exactly as on the PC.

3. Mods
-------
Put each mod in its own folder: sdmc:/switch/quake/<modname>/ (for example "ad" for Arcane Dimensions).
In the launcher, MODS tab: choose the mod, then start the game it needs from GAMES (usually Quake).
vkQuake's own "Mods" and "Maps" menus also work inside the game.

4. Launcher
-----------
L / R: tabs (GAMES, MODS, OPTIONS). A: play / choose / change. +: play. B or -: back to the homebrew menu.
OPTIONS: edition, frame rate (60, 40 handheld / 30 TV, 30), render resolution (100 % to 50 %), TV resolution,
graphics ("Fast" turns off anti-aliasing and ambient occlusion), gyro aiming, language (11 languages), logging.
Quitting the game from its menu returns to the launcher.

5. Files the program writes
---------------------------
    sdmc:/switch/quake/quake.log, quake-err.log   this session's log (logs/ keeps the three previous ones)
    sdmc:/switch/quake/logs/crash.txt            one line per crash (address of the fault)
    sdmc:/switch/quake/logs/exit-trace.txt       the last steps of the last exit
    sdmc:/switch/quake/profiles/_launcher.txt    launcher settings
    sdmc:/switch/quake/id1/vkQuake.cfg, saves    vkQuake's own settings and saved games (per game folder)

6. Test switches (only for testing; create an empty file with that name in sdmc:/switch/quake/)
------------------------------------------------------------------------------------------------
    no-relaunch.txt          quitting goes to the homebrew menu instead of the launcher
    exit-kill.txt            quitting ends the whole process at once
    exit-skip-dtors.txt      quitting skips the C++ static destructors
    exit-release-layer.txt   releases the display layer after Vulkan closes
    exit-keep-vulkan.txt     quitting leaves the Vulkan device to the driver's own exit (no teardown)

Network play: the game's own Multiplayer menu works over the local network or the internet (IPv4) when the console is
connected. It is new and has had little testing.
What is not in this version: downloading add-ons from the internet (copy them from the PC), ray-traced shadows.
