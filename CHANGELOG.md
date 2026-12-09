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
- Known issue: quitting a game closes the program instead of returning to the launcher.
- The exit now logs every thread still running, to track that issue down.
