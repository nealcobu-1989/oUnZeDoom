# Archivos de los juegos: qué copiar y qué versiones sirven

[English](GAME-FILES.md) · [Volver a oUnZeDoom](../README.es.md)

No incluye datos de juegos comerciales: los copias de tu propia copia (Steam, GOG o los discos originales). "Verificado" quiere
decir que la consola del mantenedor se armó con esos mismos archivos. "Debería servir" quiere decir que UZDoom los soporta, pero
nadie los ha probado en este port: si lo haces, cuéntanos cómo te fue.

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
