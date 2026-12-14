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


2. Where your game files go
---------------------------

Make one folder per game inside sdmc:/switch/raze/games/ (any name you like) and copy the game's files into it.
The launcher recognises each game the same way Raze does on PC (file size and checksum), so you do not need to rename
anything. Copy whole folders: music, movies and add-ons that sit next to the game are found automatically.

  Blood (Fresh Supply, Steam or GOG)
      Copy EVERYTHING in the game's install folder into   games/Blood/
      (BLOOD.RFF, GUI.RFF, SOUNDS.RFF, TILES000-017.ART, SURFACE.DAT, VOXEL.DAT, BLOOD.INI, the music .ogg files,
      the movie folder and the folder "addons" with Cryptic Passage inside).
      The launcher then shows two entries: "BLOOD: One Unit Whole Blood" and "BLOOD: Cryptic Passage".

  Blood (Refreshed Supply, Nightdive 2025)
      Its new engine data (KEX) cannot be read by Raze. The install also carries the classic DOS version:
      copy everything inside   DOS\BLOOD121\   into   games/Blood/
      and also the music files blood02.ogg ... blood09.ogg from the main install folder into the same games/Blood/.
      If the launcher shows the folder as "Not recognized", Raze still tries to start it; please send the log
      (see 5) so the detection can be fixed.

  Blood fan episodes: Marrow, Death Wish (free downloads on ModDB; the same campaigns Refreshed Supply includes)
      Unzip each into its own folder in   mods/   (for example mods/MARROW/ and mods/Death Wish/), keeping the
      episode's .INI file inside its folder (MARROW.INI, DW.INI). In the launcher choose Blood, then tick the
      episode in the add-on list. The launcher passes the folder and its .INI to Raze.
      Untested on the console: these episodes were made for NBlood/Fresh Supply; their authors report that Raze
      plays them, with a few small Raze-specific issues.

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

Quitting from the game's menu returns to the homebrew menu (see "Test switches" for returning to the launcher).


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

  relaunch.txt              after quitting a game, start the launcher again instead of the homebrew menu
  no-sound.txt              start without sound (tells whether a problem is in the audio)
  exit-kill.txt             end the whole process at quit (for a crash after quitting)
  exit-skip-dtors.txt       skip the static destructors at quit
  exit-release-layer.txt    release the display layer right after Vulkan is closed


7. Licences
-----------

Raze: GPL v2 for the non-Build code; the Build engine code is under Ken Silverman's BUILD licence (licenses/BUILDLIC.TXT):
free distribution over the internet only, not for sale. The Switch platform layer comes from oUnZeDoom (UZDoom for
Switch 2). OpenAL Soft (LGPL), ZMusic, FluidSynth, FreeType; fonts under the SIL Open Font License.
