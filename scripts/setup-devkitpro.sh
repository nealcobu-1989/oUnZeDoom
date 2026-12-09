#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Installs what the build needs into devkitPro. Run it in devkitPro's MSYS2 shell on Windows
# (or with dkp-pacman on Linux/macOS: PACMAN=dkp-pacman ./scripts/setup-devkitpro.sh).
#
# libounce and OunceVK come from ouncebrew. Either add their [ounce] pacman repository first
# (https://github.com/ouncebrew/pacman), or pass the downloaded package files as arguments:
#   ./scripts/setup-devkitpro.sh libounce-20261127-1-any.pkg.tar.zst ouncevk-20261123.1-1-any.pkg.tar.zst
set -e
PACMAN=${PACMAN:-pacman}
SUDO=""
if [ "$PACMAN" != pacman ] && [ "$(id -u)" != 0 ]; then SUDO=sudo; fi

if [ $# -gt 0 ]; then
  $SUDO $PACMAN -U --needed --noconfirm "$@"
else
  $SUDO $PACMAN -S --needed --noconfirm libounce ouncevk
fi
# devkitA64, libnx, NRO tools and the Switch portlibs the engine links (zlib, bzip2, libpng, HarfBuzz/FreeType),
# plus Mesa (EGL/OpenGL) for the original Switch build
$SUDO $PACMAN -S --needed --noconfirm devkitA64 libnx switch-tools switch-cmake \
  switch-zlib switch-bzip2 switch-libpng switch-freetype switch-harfbuzz \
  switch-mesa switch-libdrm_nouveau switch-pkg-config
# Host tools: a native C compiler for lemon, re2c, Python for zipdir.py, CMake, Ninja, git
if [ "$PACMAN" = pacman ]; then
  $SUDO $PACMAN -S --needed --noconfirm gcc re2c python cmake ninja git
else
  echo "Install gcc (or clang), re2c, python3, cmake, ninja and git with your system's package manager."
fi
$PACMAN -Q libounce ouncevk devkitA64 2>/dev/null || true
