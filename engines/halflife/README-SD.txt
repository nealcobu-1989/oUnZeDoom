oUnZe Half-Life for Switch 2 (working name ounze-halflife) - Xash3D FWGS with Half-Life, Opposing Force and Blue Shift
====================================================================================================================

WHAT GOES WHERE (SD card)
  sdmc:/switch/halflife/halflife.nro      the program (open it from the homebrew menu)
  sdmc:/switch/halflife/valve/            Half-Life: copy here EVERYTHING inside your Steam "Half-Life\valve" folder.
                                          Keep the extras.pk3 that comes with this port inside it.
  sdmc:/switch/halflife/valve_hd/         optional: Steam's "valve_hd" folder (the high-definition models and sounds).
                                          It is used when valve/vfs.cfg has the line  fs_mount_hd "1"  (create that
                                          file if it is not there; without it the classic models are used).
  sdmc:/switch/halflife/gearbox/          Opposing Force, if you own it: Steam "Half-Life\gearbox" (whole folder)
  sdmc:/switch/halflife/bshift/           Blue Shift, if you own it: Steam "Half-Life\bshift" (whole folder)
  sdmc:/switch/halflife/valve_<language>/ optional: Steam's translations (valve_spanish...), used when the launcher's
                                          "Game text" option asks for your language
  Other mods: put their folder next to valve/. They run on Half-Life's game code (most simple map packs work; mods
  with their own code do not).

Your Steam copy is in "<Steam library>\steamapps\common\Half-Life". Opposing Force and Blue Shift install into that
same folder (as gearbox\ and bshift\) when you own them. Nothing from Steam comes with this port.

THE LAUNCHER
  L / R      switch between GAMES and OPTIONS
  Up / Down  choose;  A  start the game (GAMES) or change the option (OPTIONS);  +  quit to the homebrew menu
  Options: renderer (OpenGL through Zink, or software), frame limit 60/30, gyro aiming, game text language,
  launcher language (11 languages), logging.
  Leaving the game returns to the launcher.

IN THE GAME
  The engine's own controller bindings apply (Xash3D FWGS gamepad support). Gyro aiming uses the console's motion
  sensors: turn it off in the launcher, or set joy_gyro_pitch / joy_gyro_yaw (negative values flip a direction) in the
  console (~ key on a USB keyboard, or the in-game options).

LOGS (send these after a test)
  sdmc:/switch/halflife/halflife.log, halflife-err.log   this session
  sdmc:/switch/halflife/logs/                             the three sessions before, crash.txt, exit-trace.txt

TEST SWITCHES (empty files in sdmc:/switch/halflife/)
  no-relaunch.txt       quitting a game returns to the homebrew menu instead of the launcher
  exit-kill.txt         end the whole process at exit (to tell exit crashes apart)
  exit-skip-dtors.txt   skip static destructors at exit

LICENCES
  See licenses/README-LICENSES.txt. This build combines GPL code (the engine) with code under Valve's Half-Life SDK
  licence (the game code) in one program: it is for your own use only and must not be shared.
