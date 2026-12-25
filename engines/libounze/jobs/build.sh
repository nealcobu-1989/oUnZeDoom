#!/bin/bash
# Builds libounze for Switch 2 and Switch, our SDL2 with Vulkan for Switch 2, and the test NROs. Runs on the PC in
# devkitPro's MSYS2 or on Linux. Work folder: $OUNZE_WORK (work/libounze in this repository unless you set it).
# Usage: build.sh [clean] [nosdl] [no1]
# Copyright (c) 2026 oUnZe contributors. SPDX-License-Identifier: Zlib
set -u
S=$(cd "$(dirname "$0")/.." && pwd)
W=${OUNZE_WORK:-$(cd "$S/../.." && pwd)/work/libounze}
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
    # devkitPro's SDL 2.28.5 (branch switch-sdl-2.28), the commit our patches are written for
    git init -q $SDLS && git -C $SDLS fetch -q --depth 1 https://github.com/devkitPro/SDL 0738d3c9f6993875e2f3dd0e8cc0bb4ae4440b4e &&
      git -C $SDLS checkout -q FETCH_HEAD || { rm -rf $SDLS; echo "SDL2: no sources"; exit 3; }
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
# The overrides and wrappers made it into the programs (T = defined here).
for e in $W/build2/chain_a.elf $W/build2/hellovk.elf; do
  [ -f $e ] && { echo "-- $(basename $e)"; aarch64-none-elf-nm $e | grep -E " [Tt] (userAppExit|__libnx_exception_handler|__wrap_threadCreate|__wrap_pthread_create|__wrap___nx_gpu_exit|__wrap___nx_win_exit|__wrap_fsdevUnmountAll|__nx_gpu_exit)$"; }
done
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
for n in chain_a chain_b hellovk hellovk-sdl glinfo isotest demo; do [ -f $W/build2/$n.nro ] && cp $W/build2/$n.nro $T2/; done
for n in chain_a chain_b isotest demo; do [ -f $W/build1/$n.nro ] && cp $W/build1/$n.nro $T1/; done
[ -f $OUT/switch1/lib/libounze_s1gpl.a ] && aarch64-none-elf-nm $OUT/switch1/lib/libounze_s1gpl.a | grep " T ounze_s1compat_install"
cp $S/tests/README-SD.txt $T2/README.txt; cp $S/tests/README-SD.txt $T1/README.txt
cp $S/LICENSE $T2/LICENSE-libounze.txt; cp $S/LICENSE $T1/LICENSE-libounze.txt
ls -la $T2 $T1
echo "== done $(date +%T)"

# ---------------------------------------------------------------- UZDoom launcher changes (engine/uzdoom-extras)
# A compile check of the launcher files with the real toolchain (a full UZDoom build is the main port's job).
if [[ " $* " == *" uzextras "* ]]; then
(
source /opt/devkitpro/switch2vars.sh
step "UZDoom launcher files (engine/uzdoom-extras)"
X=$W/src-uzextras
if [ -d $X/.git ]; then git -C $X fetch -q origin engine/uzdoom-extras && git -C $X reset -q --hard FETCH_HEAD
else git clone -q --depth 1 -b engine/uzdoom-extras https://github.com/nealcobu-1989/oUnZeDoom.git $X || exit 4; fi
git -C $X log --oneline -1
D=$X/port/patches/overlay/src/common/platform/posix/switch2
ok=0
for f in nx_rerelease.cpp nx_launcher.cpp nx_wadinfo.cpp nx_i18n.cpp; do
  aarch64-none-elf-g++ $CPPFLAGS $CXXFLAGS -std=gnu++17 -Wall -fsyntax-only -I$D -I$X/port/patches/overlay/src -I$S/third_party/stb $D/$f \
    > $LOGS/uzextras-$f.log 2>&1 && echo "ok $f" || { echo "FAILED $f"; grep -E "error" $LOGS/uzextras-$f.log | head -20; ok=1; }
done
exit $ok
) || exit $?
fi
