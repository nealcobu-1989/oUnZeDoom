# SPDX-License-Identifier: GPL-3.0-or-later
# Shared settings for the build scripts. Every path can be overridden from the environment.
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
WORK=${WORK:-$REPO/work}          # sources and build trees (not committed)
OUT=${OUT:-$REPO/out}             # what goes on the SD card
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}

# Pinned upstream sources. The patches in port/ are written against exactly these.
UZDOOM_URL=https://github.com/UZDoom/uzdoom
UZDOOM_COMMIT=f7b7f0cf83c31f1d8a5ea4c183612077518fa9d1   # 2026-12-04, "added compat_gapsqueeze flag"
OPENAL_URL=https://github.com/kcat/openal-soft
OPENAL_TAG=1.24.3

# Which console: switch2 (default; libounce, Vulkan through OunceVK) or switch1 (libnx, OpenGL through Mesa,
# plus Vulkan through Mesa's NVK when that SDK is installed). Both share the patched sources and host tools.
TARGET=${TARGET:-switch2}
case "$TARGET" in
  switch2) TOOLCHAIN=$DEVKITPRO/libounce/cmake/Switch2.cmake; TARGET_VARS=$DEVKITPRO/switch2vars.sh; SFX="" ;;
  switch1) TOOLCHAIN=$DEVKITPRO/cmake/Switch.cmake; TARGET_VARS=$DEVKITPRO/switchvars.sh; SFX="-switch1" ;;
  *) echo "TARGET must be switch2 or switch1"; exit 1 ;;
esac

SRC=$WORK/uzdoom                  # UZDoom source tree (patched in place)
OPENAL_SRC=$WORK/openal-soft
BUILD=$WORK/build/uzdoom$SFX
OPENAL_BUILD=$WORK/build/openal$SFX
OPENAL_PREFIX=$WORK/build/openal-install$SFX
OUT_DIR=$OUT${SFX:+/switch1}      # out/ for Switch 2, out/switch1/ for Switch
HOST=$WORK/build/host             # lemon and ImportExecutables.cmake
LOGS=$WORK/logs
PORT_VERSION=$(cat "$REPO/VERSION")
mkdir -p "$WORK" "$LOGS"

# Paths written into files that Windows programs read (ImportExecutables.cmake) need the C:/ style on Windows.
winpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
