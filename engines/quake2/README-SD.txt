oUnZe Quake II for Switch 2 (working name)  -  test build
=========================================================

Two programs share this folder and the game data:

  quake2/quake2.nro       YAMAGI (recommended). Yamagi Quake II Remaster. Launcher > Options > Graphics API picks its
                        renderer: Vulkan (default) or OpenGL ES 3 (through Zink). Vulkan runs natively on
                        OunceVK, the console's Vulkan driver. Its game code plays the original game, both mission packs
                        and the re-release's units (Quake II 64, Call of the Machine), but it is still in development
                        upstream; we added the re-release features it still lacked (see "Known gaps").
  quake2-gl/quake2-gl.nro OPENGL. Q2PRO with the re-release's own game code (q2pro-rerelease-dll): the most faithful
                        re-release single player, drawn with OpenGL ES 3 / OpenGL through Zink on top of the same Vulkan
                        driver. Use it if a unit or map does not work in the Vulkan build.

Both have the same launcher, the same data folders and separate saves (home/vk-... and home/gl-...).
No game data comes with them: you copy the files of your own copy (Steam or GOG).


1. WHAT GOES ON THE SD CARD
---------------------------

Copy this whole folder to the SD card so you end up with:

  sdmc:/switch/quake2/quake2.nro
  sdmc:/switch/quake2-gl/quake2-gl.nro   (the OpenGL build; it reads the same data in switch/quake2/)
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
  The Steam install of the enhanced edition has no music for the original one: copy track02.ogg ... track11.ogg
  from rerelease/baseq2/music/ to classic/baseq2/music/ (they are the base game's ten CD tracks).

The launcher only shows what it finds, and tells you what is missing.


2. FIRST TEST
-------------

1. Start quake2/quake2.nro ("oUnZe Quake II", Vulkan) from the homebrew menu.
2. The launcher opens on PLAY. Pick "Quake II" (ENHANCED) and press A. The game starts at base1.
   L / R change tabs (PLAY, MODS, OPTIONS). X changes the skill. Minus leaves.
3. In the game: Plus opens the game's menu, where "Quit" goes back to the homebrew menu.
4. After the test, please send these files from sdmc:/switch/quake2/:
     quake2.log, quake2-err.log, logs/exit-trace.txt, logs/crash.txt (if there is one)
   The first start compiles shaders (a few seconds of stutter in each new place); they are kept in cache/.
5. Then the same with quake2-gl/quake2-gl.nro ("oUnZe Quake II (OpenGL)"); its logs are quake2-gl.log and quake2-gl-err.log.

Controls (change them in the game's menu; Vulkan build: Options > Gamepad, OpenGL build: Options > Keys):
  Left stick   move           Right stick / gyro   look
  ZR           fire           ZL                    crouch
  A            jump           B                     last weapon
  L / R        previous / next weapon
  X            use item       Y                     inventory
  D-pad        left/right: choose item, up: use item, down: drop item
  Minus        help computer  Plus                  menu
  L3           walk           R3                    center view
In menus: A confirms, B goes back (swap them in OPTIONS > Confirm button), D-pad or left stick moves.
Vulkan build: with "Gyro aiming: while ZL is held", ZL turns the gyro on and crouch moves to L3.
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
graphics API (quake2: Vulkan or OpenGL ES 3; quake2-gl: OpenGL ES 3 or OpenGL), what happens after quitting, logging.
The launcher's settings are in profiles/_launcher.txt (shared by both programs). The game's own settings, saves,
screenshots and demos are in home/vk-rerelease/, home/vk-classic/ (Vulkan) and home/gl-rerelease/, home/gl-classic/
(OpenGL): one per program and edition, so they never mix. In the Vulkan build, home/vk-*/baseq2/yq2.cfg (controller
bindings) and nx_launch.cfg (the launcher's choices) are rewritten at every start; your own settings go in autoexec.cfg.

Re-release features added in our copy of the Vulkan build (not yet upstream; written to be offered upstream): the
re-release's cinematics (.ogv, through FFmpeg) with their subtitles (.srt) in the launcher's language (English,
Spanish, French, German, Italian or Russian; the other languages get English; "cl_subtitles 0" turns them off), boss
health bars (target_healthbar), seamless level changes (info_landmark, with the re-release's harmless first landing),
func_eye, info_world_text (logic only: the re-release shows its text only in a debug view), target_poi (accepted;
there is no compass to show it on), the Guardian's laser, blaster and heat-seeking rockets as in the re-release, and
correct Arachnid and Shambler animations (their frame numbers were off by one). The launcher's language also picks
the language of the re-release's in-game texts.
Known gaps of the Vulkan build: saves from earlier test builds cannot be loaded (the save format changed; the game
says so), and saves may change format between upstream versions. Everything else of the five campaigns is expected
to play; please report what does not.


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

Yamagi Quake II Remaster: the Yamagi Quake II team and contributors (GPL-2.0), with the Vulkan renderer of vkQuake2
by Krzysztof Kondrak. SDL 2 (zlib). Q2PRO: Andrey Nazarov and contributors (GPL-2.0). Quake II game code: id Software (GPL-2.0). q2pro-rerelease-dll:
the re-release's game code by id Software, Nightdive Studios and MachineGames, ported to C by Andrey Nazarov
(GPL-2.0). The Reckoning and Ground Zero original game code: Yamagi Quake II (GPL-2.0). The port: oUnZe
(Switch 2 platform layer from oUnZeDoom). Fonts: OFL. Details in licenses/.
Quake II is a trademark of id Software / ZeniMax. This is an unofficial port; it needs your own copy of the game.
