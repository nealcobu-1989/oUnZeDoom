# Third-party components

Everything below is either compiled into `uzdoom.nro`, packaged inside it, or used to build it.
License texts are in [`licenses/`](licenses).

## Inside uzdoom.nro

| Component | License | Notes and license file |
| --- | --- | --- |
| UZDoom (engine, `uzdoom.pk3`, `lights.pk3`, ZMusic, ZVulkan, ZWidget, and the libraries it bundles: abseil, cppdap, lzma, libwebp, FreeType 2.13.3, HarfBuzz 7.3.0, FluidSynth, game_music_emu, DUMB, and others) | GPL-3.0-or-later, with components under BSD, MIT, zlib, LGPL and other licenses | `licenses/uzdoom/` (UZDoom's own `docs/licenses`, see its `README.TXT`), `licenses/FreeType-FTL.txt`, `licenses/HarfBuzz-COPYING.txt` |
| `brightmaps.pk3`, `game_support.pk3`, `game_widescreen_gfx.pk3` | Based on copyrighted game content, with restrictions (no sale) | Shipped by UZDoom itself; see `licenses/uzdoom/README.TXT`. Omitted with `-DBUILD_NONFREE=no`. |
| UZDoom soundfont (`uzdoom.sf2`) and FM banks (`fm_banks/`) | As distributed with UZDoom | The FM banks carry their own readme files inside the package. |
| UZDoom logo and branding | CC BY-SA 4.0, © UZDoom Team, designed by Carlos "Cardboard Marty" Sanchez | `licenses/UZDoom-BRANDING-LICENSE.md` |
| Port icon and launcher art (`port/icon.jpg`, `port/launcher/*.png`, `*.jpg`) | CC BY-SA 4.0 | Derived from the UZDoom logo. <https://creativecommons.org/licenses/by-sa/4.0/> |
| Launcher fonts: Cinzel, New Rocker, Noto Sans, M PLUS 1 Code | SIL Open Font License 1.1 | `port/launcher/OFL-*.txt` |
| OpenAL Soft 1.24.3 (static) and the port's audout backend | LGPL-2.0-or-later | `licenses/openal-soft-COPYING.txt`. The complete source and build scripts are in this repository, so the program can be rebuilt with a modified OpenAL Soft. |
| stb_vorbis 1.25 (Sean Barrett), dr_flac, dr_mp3, dr_wav (David Reid) | Public domain or MIT-0 | License text at the end of each file in `port/patches/overlay/libraries/ZMusic/thirdparty/drlibs/` |
| stb_image (Sean Barrett) | Public domain or MIT | Bundled with UZDoom |
| libounce (libnx for Switch 2) and mimalloc | ISC; mimalloc MIT | `licenses/libounce-ISC.txt`, `licenses/mimalloc-MIT.txt`. libnx is by switchbrew and its contributors. |
| OunceVK (NVK, Mesa's Vulkan driver for NVIDIA GPUs, for Switch 2) | MIT, with Mesa components under other permissive licenses | `licenses/ouncevk-MIT.txt`, `licenses/ouncevk-mesa-license.rst` |
| devkitPro portlibs: zlib, bzip2, libpng, HarfBuzz | zlib, bzip2, libpng and Old MIT licenses | `licenses/zlib.txt`, `licenses/bzip2.txt`, `licenses/libpng-LICENSE.txt`, `licenses/HarfBuzz-COPYING.txt` |
| newlib and the GCC runtime (devkitA64) | Various permissive licenses; GCC Runtime Library Exception | Part of devkitPro's toolchain |

## Optional download: Freedoom

The `-freedoom` release zip also contains Freedoom 0.13.0 (`freedoom1.wad`, `freedoom2.wad`), unchanged
from <https://github.com/freedoom/freedoom/releases/tag/v0.13.0>, by the Freedoom project, under the
BSD 3-Clause license (`licenses/freedoom-BSD-3-Clause.txt`; in the zip, Freedoom's `COPYING.txt`,
`CREDITS.txt` and `CREDITS-MUSIC.txt` are in `switch/uzdoom/licenses/freedoom/`). Freedoom is not part of this repository's source.

## Used only to build

devkitPro (devkitA64, switch-tools, CMake files), the libounce CMake toolchain and `switch2vars.sh`
(MIT, `licenses/libounce-toolchain-MIT.txt`), CMake, Ninja, Python, re2c, and UZDoom's `lemon`.
