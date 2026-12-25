oUnZe Raze (working name: ounze-raze) - Raze for Nintendo Switch 2
===================================================================

Raze plays Blood, Duke Nukem 3D, Shadow Warrior, Redneck Rampage, Exhumed / PowerSlave, NAM and World War II GI.
This is an early test build. No game data is included: you copy the games you own.


1. What goes on the SD card
---------------------------

Copy the folder "switch/raze" from this package to the root of the SD card, so that you have:

  sdmc:/switch/raze/raze.nro        the program (open it from the homebrew menu)
  sdmc:/switch/raze/games/          your games, ONE FOLDER PER GAME (you create these folders)
  sdmc:/switch/raze/mods/           add-ons: maps, episodes, hi-res packs (optional)
  sdmc:/switch/raze/licenses/       licence texts (GPL v2, BUILD licence)

The program creates config/, saves/, profiles/, logs/, cache/ and screenshots/ by itself.


1b. Ready-made folder (E:\UZDoom\ounze\SD-LISTO)
-----------------------------------------------

On Alejandro's PC, scripts/make-sd.sh fills E:\UZDoom\ounze\SD-LISTO\switch\raze\ with the program AND his games,
already in place (about 1.1 GB). Copy the folder "switch" from SD-LISTO to the root of the SD card and skip section 2.
It contains:
  games/Blood          Blood: Refreshed Supply (GOG): classic files, CD music, addons/ with Cryptic Passage,
                       Death Wish and MARROW
  games/Duke3D         Duke Nukem 3D Atomic Edition 1.5 + Duke it out in D.C., Caribbean, Nuclear Winter
  games/ShadowWarrior  Shadow Warrior (GOG Classic Complete) + Wanton Destruction + Twin Dragon + CD music
  games/Exhumed        Exhumed (European release) with its intro movie
  games/Redneck        Redneck Rampage
  games/RedneckRides   Redneck Rampage Rides Again
  games/NAM            NAM
  games/WW2GI          World War II GI
  mods/Blood New Sprites   a small sprite pack that was in the package (optional, untested)


2. Where your game files go
---------------------------

Make one folder per game inside sdmc:/switch/raze/games/ (any name you like) and copy the game's files into it.
The launcher recognises each game the same way Raze does on PC (file size and checksum), so you do not need to rename
anything. Copy whole folders: music, movies and add-ons that sit next to the game are found automatically.

  Blood: Refreshed Supply (GOG; the edition chosen for this port)
      Make the folder   games/Blood/   and copy into it, from the game's install folder
      (for example E:\UZDoom\Blood\Blood Refreshed Supply v3.1\):
          BLOOD.RFF  GUI.RFF  sounds.rff  surface.dat  tables.dat  voxel.dat  blood.ini
          tiles000.art ... tiles018.art
          blood02.ogg ... blood09.ogg          (the CD music)
          the whole folder  addons            (Cryptic Passage, Death Wish, MARROW; about 410 MB)
      Do NOT copy DOS, movie, vault, app, SC-55, __redist, commonappdata, the .exe/.dll files or the .kpf files:
      Raze does not use them (DOS alone is 3.4 GB). Total on the SD: about 500 MB.
      The launcher then shows four entries:
          BLOOD: One Unit Whole Blood     the original four episodes and Plasma Pak
          BLOOD: Cryptic Passage          from addons/Cryptic Passage (found the way Raze finds it on PC)
          BLOOD: Death Wish               from addons/Death Wish (started with its dw.ini)
          BLOOD: MARROW                   from addons/MARROW (started with its MARROW.ini)
      Death Wish and Marrow are classic Build maps. Their cutscenes are .ogv videos, which this port plays with
      FFmpeg (scaled to 720p). The episode and map titles come from the game's own localization: make-sd.sh writes
      games/Blood/language.csv from BloodEX.kpf (English, French, German, Italian, Spanish). Copying by hand, the
      classic cutscenes are DOS\BLOOD121\CS1.SMK ... CS6.SMK and CS1822M.WAV ... CS6822M.WAV, renamed to lower
      case into games/Blood/movie/.

  Blood: Fresh Supply (Steam or GOG)
      Copy everything in the install folder into   games/Blood/   (the same files as above; Cryptic Passage is in
      addons/Cryptic Passage). Fresh Supply has no Marrow or Death Wish: their free ModDB releases can be unzipped
      into games/Blood/addons/<name>/ (each with its .INI) and show up the same way.

  Duke Nukem 3D (20th Anniversary World Tour on Steam, Atomic Edition on GOG)
      Copy everything in the install folder into   games/Duke3D/
      Duke it out in D.C., Caribbean (Life's a Beach) and Nuclear Winter: put DUKEDC.GRP, VACATION.GRP or
      NWINTER.GRP in the same folder as DUKE3D.GRP.

  Shadow Warrior (Classic / Classic Redux)
      Copy everything into   games/ShadowWarrior/   (SW.GRP, plus WT.GRP and TD.GRP or the "dragon" folder for
      Wanton Destruction and Twin Dragon).

  Redneck Rampage (and Rides Again)
      Copy everything into   games/Redneck/   (REDNECK.GRP; Rides Again: RIDES.GRP, preferably in its own folder).

  Exhumed / PowerSlave (Steam "PowerSlave Exhumed": use its PWRSLAVE subfolder)
      Copy the contents of PWRSLAVE (STUFF.DAT, the .MAP files and the rest) into   games/Exhumed/

  NAM, World War II GI
      Copy NAM.GRP (and NAPALM.GRP) or WW2GI.GRP with the files beside them into their own folder.

Shareware and old versions also work if Raze knows them.


3. The launcher
---------------

  L / R        tabs: RECENT, PLAY, OPTIONS
  PLAY         pick a game (A), then tick add-ons from mods/ (A), order them (Y), launch options (ZR), play (+)
  RECENT       everything you played, with its own save folder and play time; X makes it a favourite
  OPTIONS      language (11 languages), frame rate, TV resolution, gyro, logging
  -            leave

Quitting from the game's menu brings the launcher back (see "Test switches" to return to the homebrew menu instead).


4. Controls in the game
-----------------------

  Left stick move / strafe     Right stick turn / look      Gyro aim (Options > Switch in the game's menu)
  ZR fire     ZL alt fire      A open / use     B jump      X crouch     Y quick kick (Duke)
  L / R previous / next weapon                D-pad: inventory (left/right/use), alternate weapon mode (up)
  + menu      - map            Left stick click: run       Right stick click: turn around
  Rumble when you take damage (strength: Options > Switch in the game's menu).
  Everything can be rebound in the game's Options > Customize Controls.


5. Logs (please send these with every report)
---------------------------------------------

  sdmc:/switch/raze/raze.log            the last session
  sdmc:/switch/raze/raze-err.log        errors and warnings
  sdmc:/switch/raze/logs/               the three sessions before, crash.txt, exit-trace.txt (every quit step)


6. Test switches (empty files you create in sdmc:/switch/raze/)
-----------------------------------------------------------------

  no-relaunch.txt           after quitting a game, return to the homebrew menu instead of the launcher
  no-sound.txt              start without sound (tells whether a problem is in the audio)
  exit-kill.txt             end the whole process at quit (for a crash after quitting)
  exit-skip-dtors.txt       skip the static destructors at quit
  exit-release-layer.txt    release the display layer right after Vulkan is closed


7. Licences
-----------

Raze: GPL v2 for the non-Build code; the Build engine code is under Ken Silverman's BUILD licence (licenses/BUILDLIC.TXT):
free distribution over the internet only, not for sale. The Switch platform layer comes from oUnZeDoom (UZDoom for
Switch 2). OpenAL Soft (LGPL), ZMusic, FluidSynth, FreeType; fonts under the SIL Open Font License.
