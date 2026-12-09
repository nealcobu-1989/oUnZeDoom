#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Patches, configures, builds and packages UZDoom for Switch 2.
# Usage: build.sh [configure] [clean]     Result: out/switch/uzdoom/uzdoom.nro
source "$(dirname "$0")/common.sh"
source "$DEVKITPRO/switch2vars.sh"
[ -f "$OPENAL_PREFIX/lib/libopenal.a" ] || { echo "Build OpenAL first: scripts/build-openal.sh"; exit 1; }
[ -f "$HOST/ImportExecutables.cmake" ] || { echo "Build the host tools first: scripts/build-host-tools.sh"; exit 1; }

echo "== Patching $SRC"
python3 "$REPO/port/patches/apply.py" "$SRC" > "$LOGS/apply.log" || { cat "$LOGS/apply.log"; exit 1; }
tail -1 "$LOGS/apply.log"
for a in "$@"; do [ "$a" = clean ] && rm -rf "$BUILD"; done

# libdl does not exist on the console: an empty archive satisfies the link line.
mkdir -p "$BUILD/nx2libs"
[ -f "$BUILD/nx2libs/libdl.a" ] || aarch64-none-elf-ar rc "$BUILD/nx2libs/libdl.a"
# OunceVK exports vkGetInstanceProcAddr and the whole vk* API, which would clash with volk
# (UZDoom's Vulkan loader). Only ounce_vkGetInstanceProcAddr stays visible; volk loads the rest.
if [ ! -f "$BUILD/nx2libs/libvulkan_nx.a" ]; then
  aarch64-none-elf-objcopy --redefine-sym vkGetInstanceProcAddr=ounce_vkGetInstanceProcAddr \
    "$DEVKITPRO/portlibs/switch2/lib/libouncevk.a" "$BUILD/nx2libs/tmp.a" &&
  aarch64-none-elf-objcopy -w -L 'vk*' "$BUILD/nx2libs/tmp.a" "$BUILD/nx2libs/libvulkan_nx.a" &&
  rm -f "$BUILD/nx2libs/tmp.a" || exit 3
fi

# Windows refuses the very long link command line: link through a response file there.
LAUNCHER=()
command -v cygpath >/dev/null 2>&1 && LAUNCHER=(-DCMAKE_CXX_LINKER_LAUNCHER="$REPO/scripts/rsplink.sh")

if [ ! -f "$BUILD/build.ninja" ] || [[ " $* " == *" configure "* ]]; then
  cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/libounce/cmake/Switch2.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DFORCE_CROSSCOMPILE=ON \
    -DIMPORT_EXECUTABLES="$(winpath "$HOST/ImportExecutables.cmake")" \
    -DHAVE_VULKAN=ON -DHAVE_GLES2=OFF -DDYN_OPENAL=OFF -DNO_OPENAL=OFF -DUSE_PCH=OFF \
    -DOPENAL_INCLUDE_DIR="$OPENAL_PREFIX/include/AL" -DOPENAL_LIBRARY="$OPENAL_PREFIX/lib/libopenal.a" \
    -DSEND_ANON_STATS=OFF -DPK3_QUIET_ZIPDIR=ON "${LAUNCHER[@]}" || exit 2
fi

echo "== Building (log: $LOGS/ninja.log)"
ninja -C "$BUILD" -j"${JOBS:-$(nproc)}" zdoom > "$LOGS/ninja.log" 2>&1; rc=$?
tail -2 "$LOGS/ninja.log"
if [ $rc != 0 ]; then
  grep -E "^FAILED|error:|undefined reference" "$LOGS/ninja.log" | head -60
  echo "Build failed, see $LOGS/ninja.log"; exit 4
fi
ELF=$(ls -t "$BUILD/uzdoom.elf" "$BUILD/uzdoom" 2>/dev/null | head -1)
[ -n "$ELF" ] || { echo "No executable was produced."; exit 4; }

echo "== Packaging $ELF"
ROMFS=$BUILD/romfs; DEST=$OUT/switch/uzdoom
rm -rf "$ROMFS" && mkdir -p "$ROMFS/soundfonts" "$ROMFS/launcher" "$DEST"
cp "$BUILD"/*.pk3 "$ROMFS/"                      # engine resources built from wadsrc*
cp "$SRC"/soundfont/*.sf2 "$ROMFS/soundfonts/"   # FluidSynth soundfont shipped with UZDoom
cp -r "$SRC/fm_banks" "$ROMFS/"                  # OPL/OPN banks shipped with UZDoom
cp "$REPO"/port/launcher/* "$ROMFS/launcher/"    # launcher art and fonts (OFL texts included)
"$DEVKITPRO/tools/bin/nacptool" --create "oUnZeDoom" "${NACP_AUTHOR:-UZDoom Team / Switch 2 port}" "$PORT_VERSION" "$BUILD/uzdoom.nacp"
"$DEVKITPRO/tools/bin/elf2nro" "$ELF" "$DEST/uzdoom.nro" --icon="$REPO/port/icon.jpg" --nacp="$BUILD/uzdoom.nacp" --romfsdir="$ROMFS"
ls -la "$DEST/uzdoom.nro"
