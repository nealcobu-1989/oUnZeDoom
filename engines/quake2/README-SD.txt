oUnZe Quake II for Switch 2 (working name)  -  first test build
================================================================

Q2PRO (a Quake II engine) with four game codes linked in:
  - the 2023 re-release's game code (q2pro-rerelease-dll): Quake II, The Reckoning, Ground Zero, Quake II 64 and
    Call of the Machine, as in the enhanced edition;
  - the original game code for the 1997 data: baseq2 (Q2PRO), xatrix and rogue (Yamagi Quake II).
Graphics: OpenGL ES 3 (or OpenGL) through Zink on OunceVK, the console's Vulkan driver.
No game data comes with it: you copy the files of your own copy (Steam or GOG).


1. WHAT GOES ON THE SD CARD
---------------------------

Copy this whole folder to the SD card so you end up with:

  sdmc:/switch/quake2/ounze-quake2.nro
  sdmc:/switch/quake2/README-SD.txt
  sdmc:/switch/quake2/licenses/...
  sdmc:/switch/quake2/rerelease/        <- the enhanced edition goes here (recommended)
  sdmc:/switch/quake2/classic/          <- the original edition goes here (optional)

The enhanced edition (Steam: "steamapps/common/Quake 2/rerelease"):

  sdmc:/switch/quake2/rerelease/Q2Game.kpf
  sdmc:/switch/quake2/rerelease/baseq2/pak0.pak
  sdmc:/switch/quake2/rerelease/baseq2/music/      (the .ogg tracks)
  sdmc:/switch/quake2/rerelease/baseq2/video/      (the .ogv cinematics, optional)

  Copy Q2Game.kpf and the baseq2 folder. Leave out the .exe and .dll files and any other program files: they are for
  Windows and are not used. If your rerelease/baseq2 has more .pak files, copy them too.

The original edition (Steam: "steamapps/common/Quake 2"), optional:

  sdmc:/switch/quake2/classic/baseq2/pak0.pak, pak1.pak, pak2.pak (and players/, video/ if you have them)
  sdmc:/switch/quake2/classic/xatrix/pak0.pak      (The Reckoning)
  sdmc:/switch/quake2/classic/rogue/pak0.pak       (Ground Zero)
  Music of the original edition: the .ogg files in each folder's music/ subfolder, as Steam/GOG have them.

The launcher only shows what it finds, and tells you what is missing.


2. FIRST TEST
-------------

1. Start ounze-quake2.nro from the homebrew menu.
2. The launcher opens on PLAY. Pick "Quake II" (ENHANCED) and press A. The game starts at base1.
   L / R change tabs (PLAY, MODS, OPTIONS). X changes the skill. Minus leaves.
3. In the game: Plus opens the game's menu, where "Quit" goes back to the homebrew menu.
4. After the test, please send these files from sdmc:/switch/quake2/:
     quake2.log, quake2-err.log, logs/exit-trace.txt, logs/crash.txt (if there is one)
   The first start compiles shaders (a few seconds of stutter in each new place); they are kept in cache/.

Controls (change them in the game: Options > Keys; each button has a name such as PAD_ZR):
  Left stick   move           Right stick / gyro   look
  ZR           fire           ZL                    crouch
  A            jump           B                     last weapon
  L / R        previous / next weapon
  X            use item       Y                     inventory
  D-pad        left/right: choose item, up: use item, down: drop item
  Minus        help computer  Plus                  menu
  L3           walk           R3                    center view
In menus: A confirms, B goes back (swap them in OPTIONS > Confirm button), D-pad or left stick moves.
A USB keyboard works as on a PC (the ` key opens the console).


3. MODS
-------

A mod is a folder next to baseq2 with .pak or .pkz files or a maps/ folder:
  sdmc:/switch/quake2/rerelease/<mod>/   for the enhanced edition (most new maps are made for it)
  sdmc:/switch/quake2/classic/<mod>/     for the original edition
The MODS tab lists them with their maps; pick a map and press A. Loose files (textures, sounds, maps) in a mod
folder override the ones in the .pak files.
Mods that bring their own game code (a gamex86.dll / game.so) cannot run on Switch 2 (it cannot load code at run
time); maps, textures, models and sounds work.


4. OPTIONS
----------

Language (the launcher; the game itself stays in English), frame rate (60, 120 handheld, 40/30), resolution,
gyro (off / always / while ZL is held) and its sensitivity, right stick speed, invert look, confirm button,
graphics API (OpenGL ES 3 or OpenGL), what happens after quitting, logging.
The launcher's settings are in profiles/_launcher.txt. The game's own settings, saves, screenshots and demos are in
home/rerelease/ and home/classic/ (one per edition, so the two never mix).


5. TEST SWITCHES (empty files in sdmc:/switch/quake2/)
-------------------------------------------------------

  no-sound.txt            start without sound
  no-relaunch.txt         after quitting, always go to the homebrew menu
  exit-release-layer.txt  release the display layer after the GL driver shuts down
  exit-skip-dtors.txt     skip the static destructors at exit
  exit-kill.txt           end the whole process at exit instead of returning to the loader
Use them only if quitting crashes, one at a time, and send logs/exit-trace.txt.


6. CREDITS AND LICENCES
-----------------------

Q2PRO: Andrey Nazarov and contributors (GPL-2.0). Quake II game code: id Software (GPL-2.0). q2pro-rerelease-dll:
the re-release's game code by id Software, Nightdive Studios and MachineGames, ported to C by Andrey Nazarov
(GPL-2.0). The Reckoning and Ground Zero original game code: Yamagi Quake II (GPL-2.0). The port: oUnZe
(Switch 2 platform layer from oUnZeDoom). Fonts: OFL. Details in licenses/.
Quake II is a trademark of id Software / ZeniMax. This is an unofficial port; it needs your own copy of the game.
