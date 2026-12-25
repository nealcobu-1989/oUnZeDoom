# Changelog

## 0.9.0 (beta, unreleased)

First public release, as oUnZeDoom.

- UZDoom (commit `f7b7f0cf`, 5.1 development line) running natively on Switch 2 with Vulkan (OunceVK).
- Graphical launcher: base games, campaigns and gameplay mods; automatic detection of games, levels,
  title pictures and total conversions; recent combinations, favourites, play time and launch options.
- Handheld and docked modes: 60/120/40-30 fps, TV output up to 4K.
- Joy-Con, Pro Controller, gyro aiming, rumble and keyboards; Options › Switch 2 menu in game.
- OpenAL Soft with a native audout backend; FluidSynth MIDI with UZDoom's soundfont; built-in Ogg,
  FLAC, MP3 and WAV decoding.
- Crash and freeze handling, session logs.
- Eleven languages for the launcher, the in-game Switch menu and the error screen (English, Spanish,
  French, Portuguese (Brazil), German, Italian, Russian, Japanese, Simplified Chinese, Korean, Dutch),
  chosen from the console's language or in OPTIONS › Language. UZDoom's own menus follow the same
  language unless one is picked in the game. Letters missing from the launcher fonts (Cyrillic in the
  title fonts, Chinese, Japanese, Korean) come from Noto Sans or the console's shared fonts, and long
  texts shrink or wrap to fit.
- Known issue: quitting a game closes the program instead of returning to the launcher.
- The exit now logs every thread still running, to track that issue down.
- Exit trace (`logs/exit-trace.txt`) and quit test switches (`no-sound.txt`, `exit-release-layer.txt`,
  `exit-skip-dtors.txt`, `exit-kill.txt`, besides `no-relaunch.txt`) to find where quitting a game
  crashes. The Vulkan teardown empties its delete lists while the descriptor pools still exist (from
  RDoom NX patch 0062 by Renan / Aeon, via UZDoom NX2 by DidierSardine).
