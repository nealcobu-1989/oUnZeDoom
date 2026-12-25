# Game files: what to copy and which versions work

[Español](GAME-FILES.es.md) · [Back to oUnZeDoom](../README.md)

No commercial game data is included: you copy it from your own copy (Steam, GOG or the original discs). "Checked" means that the
maintainer's own console was set up with exactly these files. "Should work" means that UZDoom supports them, but nobody has
tried them on this port: if you do, tell us how it went.

Base games go in `sdmc:/switch/uzdoom/games/`, campaigns in `levels/` and gameplay mods in `mods/`. File names do not
matter: the launcher reads what each file is.

| Game | Copy to `games/` | Where it comes from | Status |
| --- | --- | --- | --- |
| The Ultimate Doom | `doom.wad` | Doom + Doom II (2024), or any older edition | Checked |
| Doom II | `doom2.wad` | The same | Checked |
| Final Doom | `plutonia.wad`, `tnt.wad` | The same | Checked |
| Extras of the 2024 edition | `extras.wad`, `id24res.wad` | Doom + Doom II (2024) | Checked |
| Heretic, Hexen | `heretic.wad`, `hexen.wad` | Heretic + Hexen (2025), or the 1990s versions | Checked with 2025 |
| Strife | `strife1.wad`, `voices.wad` | Original or Veteran Edition | Checked |
| Strife: Veteran Edition | the two above and `SVE.wad` | Steam or GOG | Should work |
| Chex Quest 3 | `chex3.wad` | Free | Checked |
| Doom 64 CE 4.0 | `DOOM64.CE.ipk3`, the `DOOM64.IWAD` its installer makes from your `DOOM64.WAD`, and its `.pk3` add-ons | [Doom 64 CE](https://www.moddb.com/mods/doom-64-ce), with your Doom 64 from Steam or GOG | Checked |
| Freedoom | `freedoom1.wad`, `freedoom2.wad` | Free; one of the two downloads already has it | Checked |

- **Sigil, Sigil II, Eviternity, Legacy of Rust, No Rest for the Living** and other campaigns go in `levels/`.
- **The new content of Heretic + Hexen (2025)** needs a community patch in `mods/`. The
  [SD card guide](SD-GUIDE.txt) lists the files; the launcher says which one is missing.
- [What goes where](MODS.md) helps with mods.
