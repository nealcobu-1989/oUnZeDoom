# Doom on UZDoom for Switch 2: what goes where

UZDoom loads every kind of mod the desktop version loads. The library on the SD
card is split the way players think about it: **what** to play (a base game or a
campaign) and **how** to play it (gameplay mods).

```
sdmc:/switch/uzdoom/
  games/    base games (IWADs)
  levels/   campaigns, megawads, single maps
  mods/     gameplay mods, HUDs, music, graphics
```

Files in the wrong folder are spotted when the launcher starts, and it offers to
move them. `iwads/` from earlier versions still works as `games/`.

## Base games (`games/`)

| File | Game |
| --- | --- |
| `DOOM.WAD` | The Ultimate Doom (needed for Sigil and Sigil II) |
| `DOOM2.WAD` | Doom II (needed for most campaigns, MyHouse) |
| `PLUTONIA.WAD`, `TNT.WAD` | Final Doom |
| `HERETIC.WAD`, `HEXEN.WAD`, `STRIFE1.WAD` | The other id Tech 1 games |
| `freedoom1.wad`, `freedoom2.wad` | Free replacements (good for testing) |
| `*.ipk3` | Standalone games built on UZDoom/GZDoom |

The launcher reads what each file really is, so the name does not matter.
Files from the 2024 Doom + Doom II re-release work too.

## Campaigns (`levels/`)

Anything that brings levels: megawads (Eviternity, Ancient Aliens, Sunlust),
episodes (Sigil, Sigil II), single "experience" maps (MyHouse), and total
conversions with their own weapons and monsters (Ashes 2063, Golden Souls).

- The launcher works out which base game a campaign needs and picks it for you
  (the one you used with it last time, or the original game before Freedoom).
- It counts the levels and shows the campaign's title picture (TITLEPIC).
- Total conversions are marked: gameplay mods usually break them.
- A campaign with several files goes in one folder (for example
  `levels/SIGIL/SIGIL.wad` and `SIGIL_SHREDS.wad`). Everything loadable inside is
  loaded in alphabetical order, unless the folder has `load_order.txt` (one file
  name per line). Readme files and screenshots are ignored.

## Gameplay mods (`mods/`)

| Kind | Examples | Notes |
| --- | --- | --- |
| Gameplay overhauls | Brutal Doom, Project Brutality, Smooth Doom, Final Doomer | One at a time, unless one says it supports the other. |
| Weapon or monster packs | Russian Overkill, Colourful Hell | Same as above. |
| HUDs, crosshairs, small tweaks | Precise Crosshair, minimal HUDs | Load after the big mod. |
| Visual add-ons | HD textures, voxels, lighting packs | The engine already ships lights and brightmaps. |
| Music packs | IDKFA soundtrack | |
| DeHackEd patches | `.deh`, `.bex` | Keep them in the same folder as the `.wad` they belong to. |

Each mod gets a tag for the game it is made for (DOOM, DOOM II, HERETIC...).
With the base game chosen, the list shows only the mods that fit it (ZL shows
all of them).

## Load order

The launcher loads, in this order:

1. the base game,
2. the campaign,
3. the gameplay mods, in the order you set (Y moves one up).

Later files win, so the gameplay mod is not altered by the campaign's own
sounds or graphics. Put the big gameplay mod first and small add-ons (HUD,
crosshair) after it.

## Good to know

- A mod made only for Zandronum (the multiplayer fork) may not load.
- Brutal Doom style mods are heavy on the CPU, because their ZScript runs
  interpreted on ARM (there is no JIT on Switch). Test them at 60 fps first.
- Every combination you play is kept in RECENT with its own save folder:
  "SIGIL + Brutal Doom" and "SIGIL" alone never mix saves, which matters because
  a save made with mods does not load without them.
