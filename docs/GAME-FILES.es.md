# Archivos de los juegos: qué copiar y qué versiones sirven

[English](GAME-FILES.md) · [Volver a los ports](../README.es.md)

Ningún port incluye datos de los juegos. Los copias de tu propia copia (Steam, GOG o los discos originales).

**Tres reglas para todos**

1. Primero descomprime el port en la raíz de la SD y después agrega los archivos del juego en su carpeta.
2. Copia solo lo que dicen las tablas. Los programas de Windows (`.exe`, `.dll`) nunca se usan.
3. Respeta los nombres de carpeta como están aquí, en minúsculas donde van en minúsculas.

"Verificado" quiere decir que la consola del mantenedor se armó con esos mismos archivos. "Debería servir" quiere decir que
el motor los soporta, pero nadie los ha probado en este port: si lo haces, cuéntanos cómo te fue.

Ir a: [Doom y compañía](#ounzedoom-uzdoom) · [Blood, Duke, Shadow Warrior](#ounze-raze) · [Quake](#ounze-quake) ·
[Quake II](#ounze-quake-ii) · [Hexen II](#ounze-hexen-ii) · [Return to Castle Wolfenstein](#ounze-rtcw)

---

## oUnZeDoom (UZDoom)

Los juegos base van en `sdmc:/switch/uzdoom/games/`, las campañas en `levels/` y los mods en `mods/`. El nombre del archivo
no importa: el launcher lee qué es cada uno.

| Juego | Copia a `games/` | De dónde sale | Estado |
| --- | --- | --- | --- |
| The Ultimate Doom | `doom.wad` | Doom + Doom II (2024) o cualquier edición anterior | Verificado |
| Doom II | `doom2.wad` | Lo mismo | Verificado |
| Final Doom | `plutonia.wad`, `tnt.wad` | Lo mismo | Verificado |
| Extras de la edición 2024 | `extras.wad`, `id24res.wad` | Doom + Doom II (2024) | Verificado |
| Heretic, Hexen | `heretic.wad`, `hexen.wad` | Heretic + Hexen (2025) o las versiones de los noventa | Verificado con 2025 |
| Strife | `strife1.wad`, `voices.wad` | Original o Veteran Edition | Verificado |
| Strife: Veteran Edition | los dos anteriores y `SVE.wad` | Steam o GOG | Debería servir |
| Chex Quest 3 | `chex3.wad` | Gratis | Verificado |
| Doom 64 CE 4.0 | `DOOM64.CE.ipk3`, el `DOOM64.IWAD` que su instalador crea con tu `DOOM64.WAD`, y sus complementos `.pk3` | [Doom 64 CE](https://www.moddb.com/mods/doom-64-ce), con tu Doom 64 de Steam o GOG | Verificado |
| Freedoom | `freedoom1.wad`, `freedoom2.wad` | Gratis; una de las dos descargas ya lo trae | Verificado |

- **Sigil, Sigil II, Eviternity, Legacy of Rust, No Rest for the Living** y otras campañas van en `levels/`.
- **El contenido nuevo de Heretic + Hexen (2025)** necesita un parche de la comunidad en `mods/`. La
  [guía de la SD](SD-GUIDE.txt) (inglés) lista los archivos; el launcher dice cuál falta.
- [Qué va dónde](MODS.md) (inglés) ayuda con los mods.

---

## oUnZe Raze

Una carpeta por juego dentro de `sdmc:/switch/raze/games/`, con el nombre que quieras. El launcher reconoce cada juego por
el tamaño y el checksum de sus archivos, como hace Raze en PC, así que los `.GRP` pueden llamarse de cualquier forma.

| Juego | Crea esta carpeta | Copia adentro | Estado |
| --- | --- | --- | --- |
| **Blood: Refreshed Supply** | `games/Blood/` | `BLOOD.RFF`, `GUI.RFF`, `sounds.rff`, `surface.dat`, `tables.dat`, `voxel.dat`, `blood.ini`, de `tiles000.art` a `tiles018.art`, de `blood02.ogg` a `blood09.ogg`, y la carpeta `addons` completa (Cryptic Passage, Death Wish, Marrow) | Verificado (GOG) |
| Blood: Fresh Supply, One Unit Whole Blood | `games/Blood/` | Toda la carpeta de instalación | Debería servir |
| **Duke Nukem 3D** | `games/Duke3D/` | Atomic Edition 1.5: `DUKE3D.GRP` (44.356.548 bytes) y `DUKE.RTS`. Las expansiones van al lado: Duke it out in D.C., Caribbean, Nuclear Winter | Verificado (1.5) |
| Duke Nukem 3D: World Tour | `games/Duke3D/` | Toda la carpeta de instalación | Debería servir |
| **Shadow Warrior** | `games/ShadowWarrior/` | `SW.GRP`, `SW.RTS`, la música de `track02.ogg` a `track14.ogg`; `WT.GRP` (Wanton Destruction) y `TwinDrag.grp` (Twin Dragon) | Verificado (GOG Classic Complete) |
| **Exhumed / PowerSlave** | `games/Exhumed/` | `STUFF.DAT` y `BOOK.MOV`. En Steam o GOG están en la carpeta de la versión DOS, por ejemplo `PWRSLAVE` | Verificado (Exhumed europeo) |
| **Redneck Rampage** | `games/Redneck/` | `REDNECK.GRP` | Verificado |
| **Redneck Rampage Rides Again** | `games/RedneckRides/` | Sus propios `REDNECK.GRP` y `REDNECK.RTS`. Mantenlo aparte del primero | Verificado |
| **NAM** | `games/NAM/` | `NAM.GRP`, `NAM.RTS`, `GAME.CON` | Verificado |
| **World War II GI** | `games/WW2GI/` | `WW2GI.GRP`, `WW2GI.RTS` | Verificado |

- **Blood: Refreshed Supply** trae carpetas que Raze no usa: `DOS`, `movie`, `vault`, `app`, `SC-55` y los `.kpf`. No las
  copies (solo `DOS` pesa 3,4 GB).
- **"PowerSlave Exhumed"**, la remasterización de 2022, es otro juego, hecho con otro motor. Solo sirve la versión DOS.
- Los mapas, episodios y paquetes de sprites van en `sdmc:/switch/raze/mods/`.

---

## oUnZe Quake

Todo va en `sdmc:/switch/quake/`.

**Recomendada: la reedición de 2021 (Steam o GOG).** Abre la carpeta del juego en tu PC y luego la que se llama
`rerelease`. De ahí copia:

| Archivo | Qué es | Tamaño del archivo verificado |
| --- | --- | --- |
| `QuakeEX.kpf` | Menús, fuentes y traducciones | 14 MB |
| `id1/` | Quake | `pak0.pak`, 221.523.533 bytes |
| `hipnotic/` | Scourge of Armagon | `pak0.pak`, 80.692.636 bytes |
| `rogue/` | Dissolution of Eternity | `pak0.pak`, 44.490.612 bytes |
| `dopa/` | Dimension of the Past | `pak0.pak`, 40.600.041 bytes |
| `mg1/` | Dimension of the Machine | `pak0.pak`, 496.862.633 bytes |
| `mg3/` | Dawn of the Machine (actualización de 2026) | `pak0.pak`, 468.849.179 bytes |

Copia cada carpeta completa, con su `music`. Solo `id1` es obligatoria; las demás son opcionales. Si tu copia es más vieja y
no trae `mg3`, todo lo demás funciona igual.

**La versión de 1996** también debería servir: `id1/pak0.pak` e `id1/pak1.pak`, más `hipnotic/pak0.pak` y `rogue/pak0.pak`. La
versión shareware solo tiene `pak0.pak`. Para tener las dos ediciones, pon la vieja en `sdmc:/switch/quake/classic/`.

**Mods:** cada uno en su carpeta junto a `id1`, por ejemplo `sdmc:/switch/quake/ad/` para Arcane Dimensions. Los que baja la
reedición (Quake 64 y otros) quedan en tu PC en `Saved Games\Nightdive Studios\Quake\` (Juegos guardados).

---

## oUnZe Quake II

Hay dos ediciones, cada una en su carpeta. Puedes tener una o las dos.

**La reedición de 2023 (Steam o GOG), recomendada.** Abre la carpeta del juego en tu PC y luego `rerelease`:

| Copia | A | Qué trae |
| --- | --- | --- |
| `Q2Game.kpf` | `sdmc:/switch/quake2/rerelease/` | Fuentes y traducciones |
| `baseq2/pak0.pak` (1,7 GB) | `sdmc:/switch/quake2/rerelease/baseq2/` | Quake II, The Reckoning, Ground Zero, Quake II 64 y Call of the Machine, todo en un archivo |
| `baseq2/music/` | la misma carpeta | Música |
| `baseq2/video/` | la misma carpeta | Cinemáticas (opcional) |

**La versión de 1997**, opcional:

| Copia | A |
| --- | --- |
| `baseq2/pak0.pak`, `pak1.pak`, `pak2.pak`, `maps.lst`, `players/`, `video/` | `sdmc:/switch/quake2/classic/baseq2/` |
| `xatrix/pak0.pak` (The Reckoning) | `sdmc:/switch/quake2/classic/xatrix/` |
| `rogue/pak0.pak` (Ground Zero) | `sdmc:/switch/quake2/classic/rogue/` |

Debe estar actualizada a la versión 3.20, que es la que venden Steam y GOG (tiene los tres `pak`). Para la música, copia de
`track02.ogg` a `track11.ogg` desde `baseq2/music/` de la reedición a `classic/baseq2/music/`.

**Mods y mapas:** van en su propia carpeta junto a `baseq2`. Sirven los que solo traen mapas, modelos o sonidos. Los que traen
programa propio (un `.dll`) no. Los mapas sueltos van en `baseq2/maps/`.

---

## oUnZe Hexen II

Todo va en `sdmc:/switch/hexen2/`. El motor necesita la **versión 1.11** del juego.

| Copia | A | Tamaño del archivo verificado |
| --- | --- | --- |
| `data1/pak0.pak` | `sdmc:/switch/hexen2/data1/` | 22.704.056 bytes |
| `data1/pak1.pak` | la misma carpeta | 75.601.170 bytes |
| `data1/progs.dat`, `progs2.dat`, `hexen.rc`, `strings.txt` | la misma carpeta | **No los olvides:** sin `progs.dat` el juego no arranca |
| `music/` (GOG) | `sdmc:/switch/hexen2/data1/music/` | Opcional |

- **GOG y Steam** venden la versión 1.11. La de GOG trae además la música del CD.
- **Un CD original** tiene la versión 1.03 (`pak0.pak` de 21.714.275 bytes). Cópialo igual: el launcher ofrece actualizarlo en la
  consola con X. Ese camino ha tenido menos pruebas.
- **Portal of Praevus**, la expansión, hoy no se vende. Sale de su CD: copia la carpeta `portals` con `pak3.pak`, `progs.dat`,
  `hexen.rc`, `strings.txt`, `puzzles.txt`, `infolist.txt` y `default.cfg`. Verificado.

---

## oUnZe RTCW

Todo va en `sdmc:/switch/rtcw/main/`. En tu PC, los archivos están en la carpeta `Main` del juego (Steam o GOG).

| Copia | Tamaño del archivo verificado |
| --- | --- |
| `pak0.pk3` | 315.823.656 bytes |
| `sp_pak1.pk3` | 293.887.431 bytes |
| `sp_pak2.pk3` | 11.026.123 bytes |
| `sp_pak3.pk3` | 152.544 bytes |
| `sp_pak4.pk3` | 15.532.040 bytes. No viene en tu juego: baja `patch-data-141.zip` de los [releases de iortcw](https://github.com/iortcw/iortcw/releases) y saca `main/sp_pak4.pk3` |

- Verificado con la versión de GOG. La de Steam debería servir: el motor pide los mismos archivos.
- No copies los `mp_*.pk3`: son del multijugador, que este port no tiene.
- **Los mods** que solo traen datos van en su carpeta junto a `main`. Los que traen programa propio no sirven.
