oUnZe Quake II for Switch 2 (working name)  -  test build
=========================================================

  quake2/quake2.nro     Yamagi Quake II Remaster. Launcher > OPTIONS > Graphics API picks its renderer: Vulkan (default,
                        on OunceVK, the console's Vulkan driver) or OpenGL ES 3 (through Zink). Its game code plays the
                        original game, both mission packs and the re-release's units (Quake II 64, Call of the Machine);
                        it is still in development upstream, and we added re-release features it lacked (see "Known gaps").

quake2-gl/quake2-gl.nro (Q2PRO) is retired: the program above has both renderers. Its saves (home/gl-...) stay its own.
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
5. Then the same with OPTIONS > Graphics API on OpenGL ES 3.

Controls (change them in the game's menu; Vulkan build: Options > Gamepad, OpenGL build: Options > Keys):
  Left stick   move           Right stick / gyro   look
  ZR           fire           ZL or B               jump
  A or L3      crouch         R3                    center view
  R (hold)     weapon wheel: aim with the right stick, let go of R to take it
  L (hold)     item wheel, the same way
  D-pad        left / right: weapon list; up / down: choose item
  X            use item       Minus                 inventory
  Y            help computer  Plus                  menu
These are the re-release's own controller settings, with its wheels: the game slows down while one is open (alone; "cl_wheel_slowmo 0"
in autoexec.cfg turns that off). On other people's servers L / R just change item / weapon.
In menus: A confirms, B goes back (swap them in OPTIONS > Confirm button), D-pad or left stick moves.
Vulkan build: with "Gyro aiming: while ZL is held", ZL turns the gyro on (B still jumps).
A USB keyboard works as on a PC (the ` key opens the console).


3. MODS
-------

A mod is a folder next to baseq2 with .pak or .pkz files or a maps/ folder:
  sdmc:/switch/quake2/rerelease/<mod>/   for the enhanced edition (most new maps are made for it)
  sdmc:/switch/quake2/classic/<mod>/     for the original edition
The MODS tab lists them with their maps; pick a map and press A. Maps put in baseq2/maps (or in another .pak or .pkz in
baseq2) are listed there too, as "Added maps". Loose files (textures, sounds, maps) in a mod
folder override the ones in the .pak files.
Mods that bring their own game code (a gamex86.dll / game.so) cannot run on Switch 2 (it cannot load code at run
time); maps, textures, models and sounds work.
Two that are known to work, every map opened, saved and loaded in tests:
  N64 Jam II (Map-Center): copy n64jam2.pak, mapdb.json, music and video to rerelease/n64jam2/. A mapdb.json in
    a mod gives its name and first map: open it in MODS and press PLAY.
  Zaero (1998): copy pak0.pak, pak1.pak, pak2.pak, sprites and video to classic/zaero/. Its game code is built in, so
    it appears in PLAY next to the other campaigns. It needs the original edition in classic/baseq2/. That code has a
    non-commercial licence of its own: a build with it is for private use.


4. OPTIONS
----------

Language (the launcher; the game itself stays in English), frame rate (60, 120 handheld, 40/30), resolution,
gyro (off / always / while ZL is held) and its sensitivity, right stick speed, invert look, confirm button,
enemies and rules (see below), graphics API (quake2: Vulkan or OpenGL ES 3; quake2-gl: OpenGL ES 3 or OpenGL), what happens after quitting, logging.
The launcher's settings are in profiles/_launcher.txt (shared by both programs). The game's own settings, saves,
screenshots and demos are in home/vk-rerelease/, home/vk-classic/ (Vulkan) and home/gl-rerelease/, home/gl-classic/
(OpenGL): one per program and edition, so they never mix. In the Vulkan build, home/vk-*/baseq2/yq2.cfg (controller
bindings) and nx_launch.cfg (the launcher's choices) are rewritten at every start; your own settings go in autoexec.cfg.

Enemies and rules (enhanced edition and its mods; new, still being tested) picks the game code: "Yamagi" (default) is the
one this program always had; "id Software (2023)" is the re-release's own, published by id and connected to this engine by
yq2/rrgame/rr_bridge.cpp. Each has its own saves: home/vk-rerelease/ and home/id-rerelease/, whose settings start as a
copy of the first one's. What only id's has:
  - the compass, in the item wheel (hold L): a trail of arrows and an icon show the way to the next objective.
  - monsters that find their way around obstacles with the re-release's navigation files.
  - bots for deathmatch, team deathmatch and capture the flag.

Bot match (PLAY tab): deathmatch against five bots, with id's game code whatever that option says. Left / right choose one
of the re-release's maps, X the skill; 20 frags win. For other maps, more or fewer bots or other rules: the game's menu,
Multiplayer > Start network server (with id's game code it has "bots" and "bot skill"). In the console: sv addbot [name],
sv removebot [name | all], bot_minclients N, bot_skill 0-5. The bots' brain is ours: id published the game's code, not
its bots. Maps without a navigation file (most community maps) get a network made on the spot, for the bots and the compass.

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
