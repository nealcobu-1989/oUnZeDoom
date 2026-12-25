<div align="center">

# oUnZeDoom

**UZDoom para Switch 2.** Port homebrew no oficial de [UZDoom](https://github.com/UZDoom/uzdoom), el port moderno de Doom, para
Nintendo Switch 2. Corre de forma nativa en la GPU de la consola con Vulkan y trae su propio launcher
para juegos base, campañas y mods de gameplay.

[English](README.md) · [Guía de la SD (inglés)](docs/SD-GUIDE.txt) · [Qué va dónde (inglés)](docs/MODS.md) ·
[Compilar](BUILDING.md) · [Cómo funciona](docs/ARCHITECTURE.md) · [Créditos](CREDITS.md)

</div>

> **No oficial.** Este proyecto no está afiliado, respaldado ni soportado por el equipo de UZDoom,
> id Software, Bethesda ni Nintendo. Los problemas de este port se reportan aquí, no a UZDoom.
> No incluye datos de juegos comerciales: usa tus propios `DOOM.WAD`, `DOOM2.WAD`, etc., o
> [Freedoom](https://freedoom.github.io/), que es libre.

El nombre junta **Ounce** (libounce y OunceVK, las librerías homebrew de Switch 2 sobre las que corre)
y **UZDoom**. En el menú homebrew aparece como oUnZeDoom; en la SD conserva los nombres de UZDoom
(`sdmc:/switch/uzdoom/uzdoom.nro`).

Tiene hermanos con otros motores: Blood, Duke Nukem 3D, Quake, Quake II, Hexen II y más. Están en
[los otros ports](#los-otros-ports).

## Qué trae

- **El motor completo de UZDoom** (línea de desarrollo 5.1), con el renderizador Vulkan sobre OunceVK,
  el driver Vulkan abierto para Switch 2. Luces dinámicas, pisos 3D, ZScript, DECORATE, ACS y el resto
  de lo que permite UZDoom para mods funcionan igual que en PC.
- **Portátil y en dock.** 60 fps, 120 fps en la pantalla de la consola, o ahorro de batería a 40/30 fps.
  En el televisor: la resolución nativa del TV (hasta 4K), 1440p o 1080p.
- **Controles pensados para la consola**: Joy-Con, Pro Controller, apuntado con giroscopio (siempre,
  nunca o mientras se sostiene ZL), vibración y teclados USB o Bluetooth.
- **También las reediciones**: el launcher reconoce Heretic + Hexen (2025), Doom 64 CE y Strife: Veteran
  Edition.
- **Un launcher gráfico** que organiza la SD en juegos base, campañas y mods de gameplay, reconoce qué es
  cada archivo (de qué juego es, cuántos niveles tiene, imagen de título, si es una conversión total),
  recuerda cada combinación jugada con sus propias partidas guardadas, y ofrece favoritos y opciones de
  arranque.
- **En once idiomas**: el launcher, el menú Switch dentro del juego y la pantalla de error están en
  español, inglés, francés, portugués de Brasil, alemán, italiano, ruso, japonés, chino simplificado,
  coreano y neerlandés. El idioma sigue al de la consola; OPCIONES › Idioma permite elegir otro, y los
  menús propios de UZDoom también lo siguen salvo que elijas un idioma dentro del juego.
- **Sonido y música**: OpenAL Soft con un backend de audio nativo, MIDI con FluidSynth y el soundfont de
  UZDoom, emulación OPL/OPN, y música y sonidos en Ogg, FLAC, MP3 y WAV.
- **Estable en consola**: un fallo de CPU o un
  congelamiento de más de tres minutos cierra UZDoom limpiamente en vez de colgar el sistema, y los
  logs de las últimas sesiones quedan guardados para reportar errores.

Cada versión se probó en una Switch 2 real durante el desarrollo. Jugado en la consola hasta ahora:

| Juego base | Campaña | Mods de gameplay |
| --- | --- | --- |
| The Ultimate Doom | (ninguna) | Brutal Doom v22 test 6, IDKFA banda sonora v2, Precise Crosshair |
| The Ultimate Doom | Sigil | Brutal Doom, Sigil "Shreds" banda sonora (Buckethead), Precise Crosshair |
| The Ultimate Doom | Sigil II | Brutal Doom, Sigil II banda sonora (Thorr), Precise Crosshair |
| Doom II | (ninguna) | Brutal Doom, Doom Metal Vol. 5, Precise Crosshair |
| Doom II | No Rest for the Living | Brutal Doom, Doom Metal Vol. 5, Precise Crosshair |
| Doom II | Eviternity | Precise Crosshair |
| Doom II | Eviternity II | Precise Crosshair |
| Doom II | Legacy of Rust | Precise Crosshair |

## Requisitos

- Una Nintendo Switch 2 que pueda correr homebrew `.nro` desde la SD. Este proyecto no explica cómo
  llegar a eso.
- Datos de juego (IWADs) que tengas, o Freedoom.

## Instalación

1. Descarga el zip más reciente en [Releases](https://github.com/nealcobu-1989/oUnZeDoom/releases). Hay dos:
   - `ounzedoom-<versión>.zip`: solo el port.
   - `ounzedoom-<versión>-freedoom.zip`: lo mismo, más Freedoom Phase 1 y Phase 2, listo para jugar.
2. Descomprímelo en la raíz de la SD. Queda `sdmc:/switch/uzdoom/uzdoom.nro` (y, en el segundo zip,
   `sdmc:/switch/uzdoom/games/` con Freedoom).
3. Pon tus IWADs en `sdmc:/switch/uzdoom/games/`, las campañas en `levels/` y los mods de gameplay en
   `mods/`. El launcher crea estas carpetas la primera vez y ofrece mover los archivos que estén en la
   carpeta equivocada.
4. Abre **oUnZeDoom** desde el menú homebrew.

## Controles del launcher

| Botón | Acción |
| --- | --- |
| L / R | Cambiar entre las pestañas RECENT, PLAY y OPTIONS |
| A / B | Elegir / volver |
| + | Jugar de inmediato con la última configuración |
| X | Guardar la combinación como favorita (con nombre) |
| Y | Opciones de arranque: dificultad, mapa inicial, monstruos rápidos, argumentos extra (en la lista de mods: subir un mod) |
| ZL | Mostrar solo los mods hechos para el juego elegido, o todos |
| ZR | Cambiar los mods (RECENT) o abrir las opciones de arranque (PLAY) |
| − | Cerrar UZDoom |

Dentro del juego, **Opciones › Switch 2** tiene el giroscopio, la sensibilidad, la distribución de
botones, los fps y la resolución en TV.

## Problemas conocidos

- Si algo falla, `sdmc:/switch/uzdoom/uzdoom.log`, `logs/` y `logs/crash.txt` dicen qué ocurrió:
  adjúntalos en un issue.
- No soporta videos VP8/VP9 (ningún juego de Doom los necesita).

## Archivos de los juegos

[Archivos de los juegos](docs/GAME-FILES.es.md) dice qué copiar, a dónde y qué ediciones están verificadas.

## Compilar

El port es un conjunto de parches y archivos de plataforma que se aplican sobre un commit fijo de
UZDoom, más scripts de compilación para devkitPro. Los pasos completos están en
[BUILDING.md](BUILDING.md) (en inglés):

```sh
./scripts/setup-devkitpro.sh   # una vez: devkitA64, libounce, OunceVK, portlibs, herramientas
./scripts/build-all.sh         # fuentes, herramientas, OpenAL, UZDoom -> out/switch/uzdoom/uzdoom.nro
```

## Créditos y agradecimientos

**UZDoom** es obra del equipo de UZDoom y sus colaboradores, sobre la base de **ZDoom** de Marisa Heit,
**GZDoom** de Christoph Oelckers y sus mantenedores, y el **Doom** original de id Software. Este port
existe gracias a décadas de trabajo abierto de todos ellos: gracias. El logo de UZDoom lo diseñó Carlos
"Cardboard Marty" Sanchez.

El port se apoya en **devkitPro**, los autores de **libnx** (switchbrew), **libounce** y **OunceVK** de
ouncebrew (OunceVK está construido sobre NVK de Mesa), **OpenAL Soft**, **FreeType**, **HarfBuzz**,
**stb** de Sean Barrett y **dr_libs** de David Reid. Freedoom es del proyecto Freedoom. La lista
completa, con licencias, está en [CREDITS.md](CREDITS.md) y [THIRD_PARTY.md](THIRD_PARTY.md).

### A Didier

Un agradecimiento especial a **DidierSardine**, autor de **[UZDoom NX2](https://github.com/DidierSardine/UZDoom-NX2)**, otro
port de UZDoom para la misma consola. Nos conocimos por Reddit, y nos dejó estudiar su código y usarlo.
De ahí, y de **RDoom NX** de **Renan (Æon)**, en el que se apoya, salieron buena parte de las mejoras de rendimiento y
estabilidad de la 1.0: cómo se le entrega el trabajo a la GPU, el estabilizador de fps, el límite de luces dinámicas, las
esperas acotadas y el orden de cierre de Vulkan al salir.

### Hecho con Claude

Este port se desarrolló con **Claude**, el modelo de IA de Anthropic, a través de sus herramientas de
programación. Claude escribió la mayor parte del código, los parches, los scripts de compilación y la
documentación; el mantenedor del proyecto dirigió el trabajo, decidió qué debía ser el port y probó
cada compilación en una Switch 2 real.

## Los otros ports

- [oUnZe-Raze](https://github.com/nealcobu-1989/oUnZe-Raze): Blood, Duke Nukem 3D, Shadow Warrior y más
- [oUnZe-Quake](https://github.com/nealcobu-1989/oUnZe-Quake): Quake
- [oUnZe-Quake2](https://github.com/nealcobu-1989/oUnZe-Quake2): Quake II
- [oUnZe-Hexen2](https://github.com/nealcobu-1989/oUnZe-Hexen2): Hexen II
- [oUnZe-RTCW](https://github.com/nealcobu-1989/oUnZe-RTCW): Return to Castle Wolfenstein
- [libounze](https://github.com/nealcobu-1989/libounze): la librería que comparten, para quien quiera traer otro motor

## Licencia

El código propio del port tiene licencia **GNU General Public License v3.0 o posterior**, igual que
UZDoom ([LICENSE](LICENSE)). El backend de OpenAL Soft en `port/openal/` es LGPL-2.0 o posterior, como
OpenAL Soft. El ícono y el arte del launcher derivan del logo de UZDoom y tienen licencia
**CC BY-SA 4.0**. Las fuentes del launcher usan la SIL Open Font License 1.1. Los componentes de
terceros conservan sus licencias, reunidas en [`licenses/`](licenses) y descritas en
[THIRD_PARTY.md](THIRD_PARTY.md).

Nintendo Switch es una marca de Nintendo. Doom es una marca de id Software. Se mencionan solo para
decir en qué corre este software y qué corre.
