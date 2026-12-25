ounze-rtcw - Return to Castle Wolfenstein (single player) for Nintendo Switch 2 and Switch
=======================================================================================
Engine: iortcw (GPLv3), single-player game, with its original OpenGL renderer. Switch 2: OpenGL through OunceVK's
Zink (Mesa's OpenGL on the console's Vulkan driver). Switch: devkitPro's Mesa. Working name, not final.

No game data comes with this program. You need your own copy of the game (Steam or GOG).

1. What goes on the SD card
---------------------------
  sdmc:/switch/rtcw/rtcw.nro          the program (start it from the homebrew menu)
  sdmc:/switch/rtcw/main/             the game's files (below)
  sdmc:/switch/rtcw/README.txt        this file
  sdmc:/switch/rtcw/licenses/         licences of the engine and libraries

Game files: from the PC game's "Main" folder (Steam: ...\steamapps\common\Return to Castle Wolfenstein\Main,
GOG: the game's folder\Main) copy these four files to sdmc:/switch/rtcw/main/ :
  pak0.pk3   sp_pak1.pk3   sp_pak2.pk3   sp_pak3.pk3
Then sp_pak4.pk3: it is in iortcw's patch-data-141.zip (github.com/iortcw/iortcw, "Releases"); take the file
main/sp_pak4.pk3 out of the zip and copy it to the same folder. The game starts without it, but iortcw's menus and
fixes expect it (the Switch 1 port of 2020 crashed without it).
Copy nothing else: the mp_*.pk3 files are multiplayer, which this build does not have.

2. The launcher
---------------
Shown at every start. Up/Down choose, Left/Right change, A or + starts, B leaves. Settings are kept in
sdmc:/switch/rtcw/launcher.cfg.
  Game            the original campaign, or a mod: any folder next to main/ with .pk3 files in it
                  (sdmc:/switch/rtcw/<mod>/). Single-player mods that need their own program code
                  (a qagame/cgame library) cannot work: only data mods.
  Frame rate      60, 40 (on the Switch 2 screen at 120 Hz; 30 on a 60 Hz TV) or 30 fps
  Resolution      1920x1080, 1600x900 or 1280x720 (the picture is scaled to the screen)
  Right stick     turn speed of the right stick, 0.1 to 2.0 (1.0 is the port's default)
  Gyro aiming     on/off, sensitivity 0.1 to 2.0, invert up/down
  Language        the launcher's language (eleven); "console language" follows the system
  Log files       off / normal / detailed (see 5)

3. Controls (first start; change them in the game's Options > Controls)
---------------------------------------------------------------------
  Left stick move            Right stick look (and gyro, see the launcher)
  ZR fire                    ZL alternate fire / scope
  R next weapon              L previous weapon
  B jump                     A use (doors, switches)
  Y reload                   X kick
  Left stick press: sprint   Right stick press: crouch
  D-pad up: binoculars       D-pad down: use item   D-pad left/right: choose item
  - notebook                 + menu (Escape), also skips cutscenes
Menus: left stick (or right stick, or touch) moves the pointer, D-pad = arrow keys, A confirms (after the D-pad it
takes the lit item, after moving the pointer it clicks under it), B goes back, Y = Enter.
After a map loads, the mission notes wait for the arrow at the bottom right: A (or Y, or +) clicks it.
The on-screen keyboard opens by itself when a text field is edited (a saved game's name) and closes with OK.
X opens it in the console. A USB keyboard works too (` opens the console).
The layout is written to main/ounze_pad.cfg and used once, on the first start; the game then keeps it in
main/wolfconfig.cfg.

4. Saves and configuration
--------------------------
  sdmc:/switch/rtcw/main/save/        saved games
  sdmc:/switch/rtcw/main/wolfconfig.cfg   the game's settings
Delete wolfconfig.cfg to get the first-start controller layout again.

5. Logs and reporting a problem
-------------------------------
  sdmc:/switch/rtcw/rtcw.log          the engine's output (this session)
  sdmc:/switch/rtcw/rtcw-err.log      warnings and errors
  sdmc:/switch/rtcw/logs/             the last three sessions, crash.txt (a crash or a hang), exit-trace.txt
                                      (every step of quitting, for a crash after quitting)
  sdmc:/switch/rtcw/main/crashlog.txt the game's console text when it stops with an error
Please send rtcw.log, rtcw-err.log, logs/crash.txt and logs/exit-trace.txt.

Test switches (empty files in sdmc:/switch/rtcw/):
  no-sound.txt         start without sound
  exit-kill.txt        when quitting, end the whole process at once (tells a crash in the normal exit apart)
  exit-skip-dtors.txt  when quitting, skip the C library's exit handlers

6. Quitting
-----------
Quit from the game's main menu (Exit). The program returns to the homebrew menu. If any thread is still running at
that point the program ends the whole process instead (safer), and says so in logs/exit-trace.txt.

7. Known limits of this first build
-----------------------------------
- Untested on the console when this was written: the first run is the test.
- Single player only. No network, no multiplayer.
- OpenGL runs through Zink on Switch 2: the first time each effect is drawn its shader is compiled (short stutters);
  the shader cache in sdmc:/switch/rtcw/cache/ makes the next runs smoother.
