ounze-hexen2 - Hexen II (Hammer of Thyrion / uHexen2) for Switch 2 and Switch
==============================================================================

Early test build. Software renderer (the CPU draws every pixel), audout sound, music from OGG files,
a launcher in eleven languages. No game data is included: use your own copy of Hexen II.

1. What goes on the SD card
---------------------------
  sdmc:/switch/hexen2/hexen2.nro            <- this program (Switch 2 build, or the Switch 1 build on a Switch)
  sdmc:/switch/hexen2/data1/pak0.pak        <- from your Hexen II (GOG or Steam: the data1 folder)
  sdmc:/switch/hexen2/data1/pak1.pak
  sdmc:/switch/hexen2/data1/progs.dat       <- and progs2.dat, hexen.rc, strings.txt (loose files of data1)
  sdmc:/switch/hexen2/data1/music/          <- optional: GOG's "music" folder (track02.ogg ... ), see 3
  sdmc:/switch/hexen2/portals/pak3.pak      <- optional: Portal of Praevus, from its CD
  sdmc:/switch/hexen2/<mod>/                <- optional: mods, each in its own folder next to data1

  Also copy the game's loose game-code files that sit next to the paks: data1/progs.dat, progs2.dat, hexen.rc and
  strings.txt; for Portal of Praevus, portals/progs.dat, hexen.rc, strings.txt, puzzles.txt, infolist.txt and
  default.cfg. Without progs.dat the game stops with "PR_LoadProgs: couldn't load progs.dat". The .exe, .dll,
  config.cfg, autoexec.cfg and other PC files are not needed.

2. Which copy of the game
-------------------------
  GOG and Steam both sell Hexen II at version 1.11, the version the engine needs:
    pak0.pak  22704056 bytes
    pak1.pak  75601170 bytes
  GOG is the easier one: DRM-free, and it includes the CD music as OGG files.
  A CD copy is version 1.03 (pak0.pak 21714275 bytes): the launcher shows "not ready" and offers to update
  it with X (uHexen2's h2patch, built in; it takes a minute or two and rewrites the two paks on the card).
  Neither GOG nor Steam sells Portal of Praevus: its pak3.pak comes from the mission pack's CD
  (md5 77ae298dd0dcd16ab12f4a68067ff2c3). It needs no patch.

3. Music
--------
  Launcher > Options > Music:
    CD tracks (default): data1/music/track02.ogg ... (the GOG edition's music folder; the program moves a
      "music" folder found next to data1 into data1 by itself). For Portal of Praevus, ripped CD tracks go in
      portals/music/trackNN.ogg.
    MIDI names: data1/music/casa1.ogg and so on, named after the game's MIDI songs.
    Off.

4. Controls
-----------
  Left stick move, right stick look, ZR attack, ZL or A jump, B crouch, L / R inventory, X use item,
  Y or D-pad right next weapon, D-pad left previous weapon, D-pad down drop item, - character screen, + menu,
  left stick click walk, right stick click center view. Every button can be changed in the game's
  Options > Customize Controls. Gyro aiming can be turned on in the launcher.

5. The launcher
---------------
  Hexen II, Portal of Praevus, every mod folder, Benchmark, Options, Quit.
  A starts, Y on a mod switches it between the original game and Portal of Praevus, + quits.
  Options: render size (640x360, 640x400, 960x540, 1280x720), scaling (by the system or by the CPU),
  frame rate (60, 40 on the Switch 2 screen / 30 on a TV, 30), music, gyro, language, log.
  Quitting the game comes back to the launcher.
  sdmc:/switch/hexen2/args.txt (optional) holds extra engine arguments, e.g. "-heapsize 65536" or "+skill 2".

  IF THE PICTURE DOES NOT FILL THE SCREEN (or looks wrong): Options > Scaling > By the CPU.
  "By the system" lets the display enlarge the picture and costs no CPU; whether it works on Switch 2 is
  one of the things this test build is here to find out.

6. Benchmark (please run it once and send the log)
---------------------------------------------------
  Launcher > Benchmark loads the first map and draws 96 frames in every render size, with both kinds of
  scaling. The results are in sdmc:/switch/hexen2/hexen2.log, lines starting with "Bench:". During normal
  play a "Perf:" line every ten seconds tells the frame rate and where the time goes.

7. Logs and reports
-------------------
  sdmc:/switch/hexen2/hexen2.log, hexen2-err.log      this session
  sdmc:/switch/hexen2/logs/                          the three sessions before, crash.txt, exit-trace.txt
  After a crash, keep crash.txt and exit-trace.txt; after a freeze on exit, exit-trace.txt tells the last step.

8. Test switches (an empty file of that name in sdmc:/switch/hexen2/)
----------------------------------------------------------------------
  no-launcher.txt     start the last choice directly, without the launcher
  no-relaunch.txt     quitting goes to the homebrew menu instead of back to the launcher
  no-sound.txt        no sound at all
  exit-kill.txt       end the whole process on quit (svcExitProcess) instead of returning to the loader
  exit-skip-dtors.txt skip the C library's exit handlers on quit

Credits and licences: licenses/ (GPL; uHexen2 by O. Sezer and contributors; Switch layer started from
HeXen2NX by hazevauks; oUnZeDoom's platform code; stb; OFL fonts).
