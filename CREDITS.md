# Credits

This page covers UZDoom and what the ports share. Each of the others has its own list:
[Raze](engines/raze/README.md#thanks), [Quake](engines/quake/CREDITS.txt), [Quake II](engines/quake2/CREDITS.txt),
[Hexen II](engines/hexen2/CREDITS.md) and [RTCW](engines/rtcw/CREDITS.txt).

## UZDoom and its history

This port is UZDoom. All of the engine, and nearly everything a player sees, is the work of:

- **The UZDoom Team** and every UZDoom contributor (<https://github.com/UZDoom/uzdoom>, see its
  `CONTRIBUTORS` file).
- **Christoph Oelckers** and the **GZDoom** maintainers and contributors.
- **Marisa Heit**, creator of **ZDoom**.
- **id Software**, for Doom and for releasing its source code.
- **Carlos "Cardboard Marty" Sanchez**, designer of the UZDoom logo, from which this port's icon and
  launcher art are derived.

Copyright notices carried from UZDoom's sources: 1993-1996 id Software; 1999-2016 Marisa Heit;
2002-2016 Christoph Oelckers; 2017-2025 GZDoom Maintainers and Contributors; 2025-2026 UZDoom
Maintainers and Contributors.

Thank you for keeping Doom alive and open for more than thirty years.

## The Switch 2 homebrew stack

- **devkitPro** and its maintainers: the toolchain, switch-tools and portlibs.
- **switchbrew** and the **libnx** authors.
- **ouncebrew**: **libounce** (libnx for Switch 2) and **OunceVK** (NVK for Switch 2).
- The **Mesa** and **NVK** developers, whose Vulkan driver OunceVK is built on.
- **RDoom NX** by **Renan (Æon)** and **UZDoom NX2** by **DidierSardine** (both GPLv3): fixes learned on
  hardware and ported here, among them the Vulkan teardown order at quit (RDoom NX patch 0062), the
  performance and stability changes, and the original Switch's Vulkan workarounds.

## Libraries and assets

- **OpenAL Soft** by Chris Robinson and contributors.
- **FreeType**, **HarfBuzz**, **zlib**, **bzip2**, **libpng**, **mimalloc**.
- **stb_vorbis** and **stb_image** by Sean Barrett; **dr_flac**, **dr_mp3** and **dr_wav** by David Reid.
- Fonts, all under the SIL Open Font License 1.1: **Cinzel** (The Cinzel Project Authors),
  **New Rocker** (Pablo Impallari and Brenda Gallo), **Noto Sans** (The Noto Project Authors),
  **M PLUS 1 Code** (The M+ FONTS Project Authors).
- **Freedoom** by the Freedoom project, in the `-freedoom` release.

## This port

The Switch 2 port was developed with **Claude** (Anthropic). Claude wrote most of the platform code,
the patches, the build scripts and the documentation; the maintainer directed the work, chose what the
port should do, and tested each build on a Switch 2.

Licenses for all of the above: [THIRD_PARTY.md](THIRD_PARTY.md).
