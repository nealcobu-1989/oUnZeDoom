#!/bin/bash
# Builds libounze for Switch 2 and Switch, our SDL2 with Vulkan for Switch 2, and the test NROs. Runs on the PC in
# devkitPro's MSYS2 (from a queue job, after the branch was fetched into /e/UZDoom/ounze/libounze/src).
# Usage: build.sh [clean] [nosdl] [no1]
# Copyright (c) 2026 oUnZe contributors. SPDX-License-Identifier: Zlib
set -u
W=/e/UZDoom/ounze/libounze
S=$W/src/engines/libounze
OUT=$W/out
LOGS=$W/logs
mkdir -p $OUT $LOGS
for a in "$@"; do [ "$a" = clean ] && rm -rf $W/build2 $W/build1 $W/build-sdl2 $OUT; done
mkdir -p $OUT
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1"; grep -E "error|Error|FAILED|undefined|multiple definition" "$2" | head -60; exit 2; }

# ---------------------------------------------------------------- Switch 2
(
source /opt/devkitpro/switch2vars.sh
TC=/opt/devkitpro/libounce/cmake/Switch2.cmake
SDL_PREFIX=$OUT/switch2/sdl2
if [[ " $* " != *" nosdl "* ]]; then
  step "SDL2 for Switch 2 with Vulkan"
  SDLS=$W/src-sdl/sdl2
  if [ ! -d "$SDLS" ]; then
    mkdir -p $W/src-sdl
    tar -xzf "/e/PokeDaisy NX2/port/pd-sdl.tgz" -C $W/src-sdl || { echo "no pd-sdl.tgz"; exit 3; }
  fi
  python3 $S/sdl2/apply_sdl.py $SDLS > $LOGS/sdl-apply.log 2>&1
  tail -1 $LOGS/sdl-apply.log | grep -q ALL_OK || { cat $LOGS/sdl-apply.log; exit 3; }
  cmake -S $SDLS -B $W/build-sdl2 -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_PTHREADS=ON \
    -DSDL_PTHREADS_SEM=ON -DSDL_OFFSCREEN=OFF -DSDL_DUMMYVIDEO=OFF -DCMAKE_INSTALL_PREFIX=$SDL_PREFIX > $LOGS/sdl2.cfg 2>&1 ||
    fail "SDL2 configure" $LOGS/sdl2.cfg
  grep -E "SDL_VIDEO_VULKAN|Vulkan" $W/build-sdl2/include/SDL_config.h $W/build-sdl2/include-config-release/SDL2/SDL_config.h 2>/dev/null | head -3
  ninja -C $W/build-sdl2 install > $LOGS/sdl2.log 2>&1 || fail "SDL2 build" $LOGS/sdl2.log
  ls -la $SDL_PREFIX/lib/libSDL2.a
  aarch64-none-elf-nm $SDL_PREFIX/lib/libSDL2.a 2>/dev/null | grep -E " T (SWITCH_Vulkan_CreateSurface|SDL_Vulkan_CreateSurface)$"
fi
step "libounze for Switch 2"
SDLOPT=""
[ -f $SDL_PREFIX/lib/libSDL2.a ] && SDLOPT="-DOUNZE_SDL2_DIR=$SDL_PREFIX"
cmake -S $S -B $W/build2 -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=$OUT/switch2 $SDLOPT > $LOGS/build2.cfg 2>&1 || fail "configure (Switch 2)" $LOGS/build2.cfg
ninja -C $W/build2 > $LOGS/build2.log 2>&1 || fail "build (Switch 2)" $LOGS/build2.log
ninja -C $W/build2 install > /dev/null
grep -i -E "warning" $LOGS/build2.log | grep -v "stb_" | head -20
ls -la $OUT/switch2/lib/ $W/build2/*.nro
) || exit $?

# ---------------------------------------------------------------- Switch
if [[ " $* " != *" no1 "* ]]; then
(
source /opt/devkitpro/switchvars.sh
step "libounze for Switch"
cmake -S $S -B $W/build1 -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=$OUT/switch1 -DOUNZE_VK=OFF > $LOGS/build1.cfg 2>&1 || fail "configure (Switch)" $LOGS/build1.cfg
ninja -C $W/build1 > $LOGS/build1.log 2>&1 || fail "build (Switch)" $LOGS/build1.log
ninja -C $W/build1 install > /dev/null
ls -la $OUT/switch1/lib/ $W/build1/*.nro
) || exit $?
fi

# ---------------------------------------------------------------- SD folders
step "SD folders"
T2=$W/sd/switch/ounze-test; T1=$W/sd1/switch/ounze-test
mkdir -p $T2 $T1
for n in chain_a chain_b hellovk hellovk-sdl glinfo; do [ -f $W/build2/$n.nro ] && cp $W/build2/$n.nro $T2/; done
for n in chain_a chain_b; do [ -f $W/build1/$n.nro ] && cp $W/build1/$n.nro $T1/; done
cp $S/tests/README-SD.txt $T2/README.txt; cp $S/tests/README-SD.txt $T1/README.txt
cp $S/LICENSE $T2/LICENSE-libounze.txt; cp $S/LICENSE $T1/LICENSE-libounze.txt
ls -la $T2 $T1
echo "== done $(date +%T)"
