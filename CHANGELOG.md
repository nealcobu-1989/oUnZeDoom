# Changelog

Changes in oUnZeDoom (the UZDoom port). The other ports have their own release notes.

## 1.0.0 (December 2026)

- **Quitting a game returns to the launcher.** The program used to close: its built-in files (romfs) were unmounted while
  the engine still had some open. They now stay available until the last step of the exit.
- The launcher recognises Heretic + Hexen (2025), Doom 64 CE (with its installer's `DOOM64.IWAD` and add-ons) and
  Strife: Veteran Edition.
- Performance and stability changes from UZDoom NX2 (DidierSardine) and RDoom NX (Renan, Æon): smaller Vulkan
  submissions, the 3D scene sent before post-processing, no busy wait between tics. See `docs/ARCHITECTURE.md`.
- Launcher, in-game Switch menu and error screen in eleven languages.
- Exit trace (`logs/exit-trace.txt`) and quit test switches, and the Vulkan teardown order from RDoom NX.
- The source also builds for the original Switch. That build is not in the releases: it has not been tested on a console.

## 0.9.0 (beta, 9 December 2026)

First public release, as oUnZeDoom.

- UZDoom (commit `f7b7f0cf`, 5.1 development line) running natively on Switch 2 with Vulkan (OunceVK).
- Graphical launcher: base games, campaigns and gameplay mods; automatic detection of games, levels,
  title pictures and total conversions; recent combinations, favourites, play time and launch options.
- Handheld and docked modes: 60/120/40-30 fps, TV output up to 4K.
- Joy-Con, Pro Controller, gyro aiming, rumble and keyboards; Options › Switch 2 menu in game.
- OpenAL Soft with a native audout backend; FluidSynth MIDI with UZDoom's soundfont; built-in Ogg,
  FLAC, MP3 and WAV decoding.
- Crash and freeze handling, session logs.
- Known issue: quitting a game closes the program instead of returning to the launcher (fixed in 1.0.0).
