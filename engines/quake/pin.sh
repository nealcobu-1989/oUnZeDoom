# SPDX-License-Identifier: GPL-2.0-or-later
# Pinned upstream sources of the Quake port. patches/apply.py and gen/ are written against exactly these.
VKQ_URL=https://github.com/Novum/vkQuake
VKQ_COMMIT=c7ed7272dd230175383b8870f9a6ef856febd903      # 2026-11-29, "Mods: Faster long-name scrolling"
SDL_URL=https://github.com/devkitPro/SDL
SDL_COMMIT=371ccb8dad5a274e01eabd863cd42d75ce89db54      # branch switch-sdl-2.28-audout (SDL 2.28.5, audout driver)
OGG_URL=https://github.com/xiph/ogg
OGG_COMMIT=v1.3.5
VORBIS_URL=https://github.com/xiph/vorbis
VORBIS_COMMIT=v1.3.7
PORT_VERSION=1.0.0
# Switch 1: QuakespasmNX by fgsfds (QuakeSpasm 0.93.2 + SDL2 + Mesa OpenGL), built as it is (scripts/build-s1-qsnx.sh).
QSNX_URL=https://github.com/fgsfdsfgs/QuakespasmNX
QSNX_COMMIT=85af2dc50e680c85a2ea36ebb8d6e0e802d9b426     # 2021-05-20
# Switch 1 (main build): QuakeSpasm with QuakespasmNX's Switch layer redone on it (s1/apply_qs.py).
QS_URL=https://github.com/sezero/quakespasm
QS_COMMIT=13f16f2b28f288ba29a0222c28bcf1e41d60cc5a       # 2026-11-20, 0.97.1 in progress (re-release + 2026 update)
