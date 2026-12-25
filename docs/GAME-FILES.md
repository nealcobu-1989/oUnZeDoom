# Game files: what to copy and which versions work

[Español](GAME-FILES.es.md) · [Back to the ports](../README.md)

None of the ports includes game data. You copy it from your own copy of each game (Steam, GOG or the original discs).

**Three rules for every port**

1. Unzip the port at the root of the SD card first, then add the game files to its folder.
2. Copy only what the tables list. Windows programs (`.exe`, `.dll`) are never used.
3. Keep the folder names as written here, in lower case where they are in lower case.

"Checked" means that the maintainer's own console was set up with exactly these files. "Should work" means that the engine
supports them, but nobody has tried them on this port: if you do, tell us how it went.

Jump to: [Doom and friends](#ounzedoom-uzdoom) · [Blood, Duke, Shadow Warrior](#ounze-raze) · [Quake](#ounze-quake) ·
[Quake II](#ounze-quake-ii) · [Hexen II](#ounze-hexen-ii) · [Return to Castle Wolfenstein](#ounze-rtcw)

---

## oUnZeDoom (UZDoom)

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

---

## oUnZe Raze

One folder per game inside `sdmc:/switch/raze/games/`, with any name. The launcher recognises each game by the size and
checksum of its files, as Raze does on PC, so the `.GRP` files may have any name.

| Game | Make this folder | Copy into it | Status |
| --- | --- | --- | --- |
| **Blood: Refreshed Supply** | `games/Blood/` | `BLOOD.RFF`, `GUI.RFF`, `sounds.rff`, `surface.dat`, `tables.dat`, `voxel.dat`, `blood.ini`, `tiles000.art` to `tiles018.art`, `blood02.ogg` to `blood09.ogg`, and the whole `addons` folder (Cryptic Passage, Death Wish, Marrow) | Checked (GOG) |
| Blood: Fresh Supply, One Unit Whole Blood | `games/Blood/` | The whole install folder | Should work |
| **Duke Nukem 3D** | `games/Duke3D/` | Atomic Edition 1.5: `DUKE3D.GRP` (44,356,548 bytes) and `DUKE.RTS`. Expansions beside it: Duke it out in D.C., Caribbean, Nuclear Winter | Checked (1.5) |
| Duke Nukem 3D: World Tour | `games/Duke3D/` | The whole install folder | Should work |
| **Shadow Warrior** | `games/ShadowWarrior/` | `SW.GRP`, `SW.RTS`, the music `track02.ogg` to `track14.ogg`; `WT.GRP` (Wanton Destruction) and `TwinDrag.grp` (Twin Dragon) | Checked (GOG Classic Complete) |
| **Exhumed / PowerSlave** | `games/Exhumed/` | `STUFF.DAT` and `BOOK.MOV`. On Steam or GOG they are in the DOS version's folder, for example `PWRSLAVE` | Checked (European Exhumed) |
| **Redneck Rampage** | `games/Redneck/` | `REDNECK.GRP` | Checked |
| **Redneck Rampage Rides Again** | `games/RedneckRides/` | Its own `REDNECK.GRP` and `REDNECK.RTS`. Keep it apart from the first game | Checked |
| **NAM** | `games/NAM/` | `NAM.GRP`, `NAM.RTS`, `GAME.CON` | Checked |
| **World War II GI** | `games/WW2GI/` | `WW2GI.GRP`, `WW2GI.RTS` | Checked |

- **Blood: Refreshed Supply** also ships folders that Raze does not use: `DOS`, `movie`, `vault`, `app`, `SC-55` and the
  `.kpf` files. Leave them out (the `DOS` folder alone is 3.4 GB).
- **"PowerSlave Exhumed"**, the 2022 remaster, is a different game made with another engine. Only the DOS version works.
- Maps, episodes and sprite packs go in `sdmc:/switch/raze/mods/`.

---

## oUnZe Quake

Everything goes in `sdmc:/switch/quake/`.

**Recommended: the 2021 re-release (Steam or GOG).** Open the game's folder on your PC and then the one called
`rerelease`. Copy from it:

| File | What it is | Size of the checked file |
| --- | --- | --- |
| `QuakeEX.kpf` | Menus, fonts and translations | 14 MB |
| `id1/` | Quake | `pak0.pak`, 221,523,533 bytes |
| `hipnotic/` | Scourge of Armagon | `pak0.pak`, 80,692,636 bytes |
| `rogue/` | Dissolution of Eternity | `pak0.pak`, 44,490,612 bytes |
| `dopa/` | Dimension of the Past | `pak0.pak`, 40,600,041 bytes |
| `mg1/` | Dimension of the Machine | `pak0.pak`, 496,862,633 bytes |
| `mg3/` | Dawn of the Machine (2026 update) | `pak0.pak`, 468,849,179 bytes |

Copy each folder whole, with its `music` folder. You only need `id1`; the rest are optional. If your copy is older and has no
`mg3`, everything else works the same.

**The 1996 version** should work too: `id1/pak0.pak` and `id1/pak1.pak`, plus `hipnotic/pak0.pak` and `rogue/pak0.pak`. The
shareware version has only `pak0.pak`. To keep both editions, put the old one in `sdmc:/switch/quake/classic/`.

**Mods:** each one in its own folder next to `id1`, for example `sdmc:/switch/quake/ad/` for Arcane Dimensions. Add-ons
downloaded by the re-release (Quake 64 and others) are on your PC in `Saved Games\Nightdive Studios\Quake\`.

---

## oUnZe Quake II

There are two editions, each in its own folder. You can have one or both.

**The 2023 re-release (Steam or GOG), recommended.** Open the game's folder on your PC and then `rerelease`:

| Copy | To | What it brings |
| --- | --- | --- |
| `Q2Game.kpf` | `sdmc:/switch/quake2/rerelease/` | Fonts and translations |
| `baseq2/pak0.pak` (1.7 GB) | `sdmc:/switch/quake2/rerelease/baseq2/` | Quake II, The Reckoning, Ground Zero, Quake II 64 and Call of the Machine, all in one file |
| `baseq2/music/` | the same folder | Music |
| `baseq2/video/` | the same folder | Cinematics (optional) |

**The 1997 version**, optional:

| Copy | To |
| --- | --- |
| `baseq2/pak0.pak`, `pak1.pak`, `pak2.pak`, `maps.lst`, `players/`, `video/` | `sdmc:/switch/quake2/classic/baseq2/` |
| `xatrix/pak0.pak` (The Reckoning) | `sdmc:/switch/quake2/classic/xatrix/` |
| `rogue/pak0.pak` (Ground Zero) | `sdmc:/switch/quake2/classic/rogue/` |

It must be updated to version 3.20, which is what Steam and GOG sell (it has the three `pak` files). For its music, copy
`track02.ogg` to `track11.ogg` from the re-release's `baseq2/music/` to `classic/baseq2/music/`.

**Mods and maps** go in their own folder next to `baseq2`. Those that only bring maps, models or sounds work. Those that
bring their own program (a `.dll`) do not. Loose maps go in `baseq2/maps/`.

---

## oUnZe Hexen II

Everything goes in `sdmc:/switch/hexen2/`. The engine needs **version 1.11** of the game.

| Copy | To | Size of the checked file |
| --- | --- | --- |
| `data1/pak0.pak` | `sdmc:/switch/hexen2/data1/` | 22,704,056 bytes |
| `data1/pak1.pak` | the same folder | 75,601,170 bytes |
| `data1/progs.dat`, `progs2.dat`, `hexen.rc`, `strings.txt` | the same folder | **Do not forget these:** the game does not start without `progs.dat` |
| `music/` (GOG) | `sdmc:/switch/hexen2/data1/music/` | Optional |

- **GOG and Steam** sell version 1.11. GOG's also includes the CD music.
- **An original CD** has version 1.03 (`pak0.pak` of 21,714,275 bytes). Copy it anyway: the launcher offers to update it on the
  console with X. This path has had less testing.
- **Portal of Praevus**, the expansion, is not sold today. It comes from its CD: copy the `portals` folder with `pak3.pak`,
  `progs.dat`, `hexen.rc`, `strings.txt`, `puzzles.txt`, `infolist.txt` and `default.cfg`. Checked.

---

## oUnZe RTCW

Everything goes in `sdmc:/switch/rtcw/main/`. On your PC, the files are in the game's `Main` folder (Steam or GOG).

| Copy | Size of the checked file |
| --- | --- |
| `pak0.pk3` | 315,823,656 bytes |
| `sp_pak1.pk3` | 293,887,431 bytes |
| `sp_pak2.pk3` | 11,026,123 bytes |
| `sp_pak3.pk3` | 152,544 bytes |
| `sp_pak4.pk3` | 15,532,040 bytes. It is not in your game: download `patch-data-141.zip` from [iortcw's releases](https://github.com/iortcw/iortcw/releases) and take `main/sp_pak4.pk3` out of it |

- Checked with the GOG version. Steam's should work: the engine asks for the same files.
- Leave out the `mp_*.pk3` files: they are for multiplayer, which this port does not have.
- **Mods** that only bring data go in their own folder next to `main`. Those with their own program do not work.
