<div align="center">

<img src="docs/img/ports.png" alt="Íconos de los seis ports: UZDoom, Raze, Quake, Quake II, Hexen II y RTCW" width="780">

# oUnZe

**Shooters clásicos corriendo de forma nativa en la Nintendo Switch 2.**
Seis ports homebrew no oficiales de motores de código abierto, cada uno con su propio launcher.

[English](README.md) · [Descargas](../../releases) · [Archivos de los juegos](docs/GAME-FILES.es.md) · [Cómo se construyeron](#cómo-se-construyeron) · [Agradecimientos](#agradecimientos) · [Compilar](BUILDING.md) · [Créditos](CREDITS.md)

</div>

> **No oficial.** Sin afiliación ni respaldo de los equipos de los motores, id Software, Bethesda, Raven, 3D Realms,
> Nintendo ni nadie más nombrado aquí. Los problemas de estos ports se reportan aquí, no a los autores de los motores.
> **No incluye datos de los juegos:** necesitas tu propia copia de cada uno.

El nombre junta **Ounce** (libounce y OunceVK, las librerías homebrew de Switch 2 sobre las que corre todo esto) y
**UZDoom**, el primer port. Por eso el repositorio se llama oUnZeDoom.

## Los ports

| Port | Juegos | Motor | Gráficos | Guía |
| --- | --- | --- | --- | --- |
| **oUnZeDoom** | Doom, Doom II, Heretic, Hexen, Strife, Doom 64 CE, campañas y mods | [UZDoom](https://github.com/UZDoom/uzdoom) | Vulkan | [Leer](docs/UZDOOM.es.md) |
| **oUnZe Raze** | Blood, Duke Nukem 3D, Shadow Warrior, Redneck Rampage, Exhumed / PowerSlave, NAM, WWII GI | [Raze](https://github.com/ZDoom/Raze) | Vulkan | [Leer](engines/raze/README.md) (inglés) |
| **oUnZe Quake** | Quake (reedición de 2021 o 1996), sus expansiones y mods | [vkQuake](https://github.com/Novum/vkQuake) | Vulkan | [Leer](engines/quake/README.md) (inglés) |
| **oUnZe Quake II** | Quake II (reedición de 2023 o 1997), sus expansiones, Quake II 64, Call of the Machine | [Yamagi Quake II Remaster](https://github.com/yquake2/yquake2remaster) + el código de juego de id Software de 2023 | Vulkan u OpenGL ES 3 | [Leer](engines/quake2/README.md) (inglés) |
| **oUnZe Hexen II** | Hexen II, Portal of Praevus | [Hammer of Thyrion](https://sourceforge.net/projects/uhexen2/) | Software | [Leer](engines/hexen2/README.md) (inglés) |
| **oUnZe RTCW** | Return to Castle Wolfenstein (un jugador) | [iortcw](https://github.com/iortcw/iortcw) | OpenGL | [Leer](engines/rtcw/README.md) (inglés) |

Los seis se han jugado en una Switch 2 real. Cada guía dice qué ha tenido menos pruebas.

## Instalación

1. Necesitas una Switch 2 que ya pueda correr homebrew `.nro` desde la SD. Este proyecto no explica cómo llegar a eso.
2. Descarga el zip del port que quieras en [Releases](../../releases). Cada port tiene su propio release.
3. Descomprímelo en la raíz de la SD. Cada uno queda en su carpeta: `sdmc:/switch/<port>/`.
4. Copia los archivos de tu juego. **[Archivos de los juegos: qué copiar y qué versiones sirven](docs/GAME-FILES.es.md)** trae una tabla por port, con nombres y tamaños.
5. Ábrelo desde el menú homebrew.

### Qué ediciones sirven

| Port | Ediciones |
| --- | --- |
| UZDoom | Doom + Doom II (2024) y todas las anteriores, Final Doom, Heretic + Hexen (2025) y los originales, Strife, Chex Quest 3, Doom 64 CE, Freedoom |
| Raze | Blood (recomendada: Refreshed Supply), Duke Nukem 3D 1.5, Shadow Warrior, Redneck Rampage y Rides Again, Exhumed / PowerSlave (DOS), NAM, WWII GI |
| Quake | La reedición de 2021, hasta su actualización de 2026 (recomendada), y la versión de 1996 |
| Quake II | La reedición de 2023 (recomendada) y la versión de 1997 (3.20) |
| Hexen II | La versión 1.11 (GOG, Steam) o el CD 1.03, que se actualiza en la consola. Portal of Praevus, desde su CD |
| RTCW | La versión de PC, de GOG o Steam, más un archivo gratuito de iortcw |

## Qué comparten

- **Un launcher** que encuentra tus juegos, expansiones y mods, en once idiomas, español incluido.
- **Portátil y en dock**, con fps y resolución a elección.
- **Joy-Con y Pro Controller**, con apuntado por giroscopio.
- **Salidas cuidadas y registros.** Una falla o un congelamiento cierra el programa y deja un reporte en la SD, en vez de
  colgar la consola.

## Cómo se construyeron

Ninguno de estos motores sabía qué era una Switch 2. Cada port es un conjunto de parches y una capa de plataforma nueva,
aplicados sobre una versión exacta del motor original. El repositorio nunca lleva una copia de los motores: los scripts
los descargan, así siempre queda claro qué es de ellos y qué es nuestro.

| Port | Lo interesante |
| --- | --- |
| **UZDoom** | Una capa de plataforma nueva (ventana, controles, sonido, archivos, launcher), sin SDL. Vulkan va enlazado dentro del programa, porque el homebrew no puede cargar drivers al vuelo. Lo más largo de resolver fue la caída al salir, corregida en la 1.0. |
| **Raze** | La capa de UZDoom llevada a su motor hermano. El launcher reconoce cada juego por tamaño y checksum, como hace Raze en PC. Las cinemáticas de Blood corren con FFmpeg. |
| **Quake** | vkQuake dibujando directo en la ventana de la consola, con sus hilos repartidos uno por núcleo y los shaders compilados de antemano. |
| **Quake II** | El más grande: sigue abajo. |
| **Hexen II** | El renderizador por software: la CPU dibuja cada píxel y la pantalla escala la imagen. Puede actualizar una copia original en CD a la versión 1.11 en la propia consola. |
| **RTCW** | El renderizador OpenGL original, traducido a Vulkan por Zink, de Mesa. Las tres librerías que el PC carga como DLL van dentro del programa, aisladas entre sí. |

### Quake II: Yamagi, llevado hasta la reedición completa

No había un motor abierto que jugara la reedición de 2023 con todo lo que trae. Partimos de **Yamagi Quake II Remaster**,
que ya abría sus mapas y modelos, y le agregamos lo que faltaba:

- **Las cinemáticas y los subtítulos** de la reedición, las barras de vida de los jefes, los cambios de nivel sin corte y
  los ataques completos del Guardian.
- **Las ruedas de armas y objetos**, con su cámara lenta, dibujadas con las imágenes de tu propia copia.
- **El código de juego de id Software de 2023**, como opción. id lo publicó en C++ y escrito para otro motor, así que
  hicimos un adaptador para que el motor de Yamagi lo corra. Con él llegan **la brújula**, los monstruos que rodean
  obstáculos con los archivos de navegación oficiales y el movimiento propio de la reedición.
- **Bots.** id publicó el juego, pero no el cerebro de sus bots, así que escribimos uno. Juegan a muerte, por equipos y
  captura la bandera. Un mapa sin archivo de navegación recibe uno hecho al momento.
- **Dos renderizadores en un solo programa**: Vulkan y OpenGL ES 3, a elección en el launcher.

La historia completa está en [su guía](engines/quake2/README.md) (en inglés).

## Agradecimientos

Estos ports son una capa delgada sobre décadas de trabajo ajeno, regalado. Gracias a:

- **id Software**, **Raven Software**, **3D Realms**, **Monolith**, **Gray Matter**, **Nerve**, **Xatrix**, **Rogue**,
  **Nightdive Studios** y **MachineGames** por los juegos, y a quienes liberaron su código. A **Ken Silverman** por el
  motor Build.
- **UZDoom, GZDoom y ZDoom**: el equipo de UZDoom, Christoph Oelckers, Marisa Heit y todos sus colaboradores. **Raze**:
  Christoph Oelckers y colaboradores, sobre el trabajo de los proyectos **EDuke32**, **NBlood** y **BuildGDX**.
- **vkQuake** (Axel Gneiting), **QuakeSpasm** (Ozkan Sezer, Eric Wasylishen y otros) y **FitzQuake** (John Fitzgibbons).
- **El equipo de Yamagi Quake II**, y muy especialmente a quienes hacen Yamagi Quake II Remaster. **Krzysztof Kondrak** por
  el renderizador Vulkan de vkQuake2. **Andrey Nazarov** por Q2PRO y por llevar a C el código de la reedición. **Paril** y
  **Frank Richter (res2k)** por las ruedas y por documentar los archivos de navegación.
- **Hammer of Thyrion** (Ozkan Sezer, Steven Atkinson y otros) y **hazevauks** por HeXen2NX.
- **iortcw** e **ioquake3**.
- **fgsfds**, cuyos ports de Quake y Quake II para la primera Switch mostraron el camino.
- **Renan (Æon)** y **DidierSardine**, por RDoom NX y UZDoom NX2, y por lo que aprendieron en consolas reales.
- **ouncebrew**, por libounce y OunceVK: sin ellos no habría nada aquí. **switchbrew** y **devkitPro** por libnx y las
  herramientas, y a los desarrolladores de **Mesa** y **NVK**.
- Los autores de SDL, OpenAL Soft, FluidSynth, FFmpeg, FreeType, HarfBuzz, stb, dr_libs, {fmt} y JsonCpp, y de las fuentes
  Cinzel, New Rocker, Noto Sans y M PLUS 1 Code.

Los nombres, enlaces y licencias de cada port están en [CREDITS.md](CREDITS.md) y en la carpeta de cada motor.

### Hecho con Claude

Los ports se desarrollaron con **Claude**, el modelo de IA de Anthropic. Claude escribió la mayor parte del código, los
parches, los scripts y la documentación. El mantenedor del proyecto dirigió el trabajo, decidió qué debía ser cada port y
probó las versiones en una Switch 2 real.

## Compilar y licencias

Los pasos están en [BUILDING.md](BUILDING.md) (en inglés). Cada port conserva la licencia de su motor: la tabla está en
[el README en inglés](README.md#licences). Raze incluye código bajo la licencia BUILD de Ken Silverman, que permite
distribuirlo gratis, pero **no venderlo**.

Todos los nombres y marcas son de sus dueños y se mencionan solo para decir qué corre este software, y en qué.
