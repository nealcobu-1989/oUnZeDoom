#!/bin/bash
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# build.sh [switch2|switch] [clean] - builds the Quake II port in devkitPro's MSYS2 (the PC's build queue).
# Upstream sources come at the commits in pins.sh, into /e/UZDoom/ounze/quake2/upstream; the build trees stay between
# runs (incremental). Result: /e/UZDoom/ounze/quake2/sd/switch/quake2/ (Switch 2) or sd1/switch/quake2/ (Switch).
set -o pipefail
TARGET=${1:-switch2}
HERE=$(cd "$(dirname "$0")" && pwd)          # engines/quake2 in the port's clone
REPO=$(cd "$HERE/../.." && pwd)
W=/e/UZDoom/ounze/quake2
UP=$W/upstream; B=$W/build/$TARGET; L=$W/logs
mkdir -p $UP $B $L
for a in "$@"; do [ "$a" = clean ] && rm -rf $B/*; done
source $HERE/pins.sh
if [ $TARGET = switch2 ]; then
  source /opt/devkitpro/switch2vars.sh
  TC=/opt/devkitpro/libounce/cmake/Switch2.cmake
  # OunceVK's EGL, OpenGL and OpenGL ES (Zink over NVK). libEGL.a is a linker script for libouncevk-gl.a, which also
  # holds the Vulkan driver: no libvulkan.a next to it.
  GFX="-lEGL"
  SD=$W/sd/switch/quake2
else
  source /opt/devkitpro/switchvars.sh
  TC=/opt/devkitpro/cmake/Switch.cmake
  # devkitPro's Mesa for Switch (switch-mesa: EGL, desktop GL and GLES through nouveau).
  GFX="-lEGL;-lglapi;-ldrm_nouveau"
  SD=$W/sd1/switch/quake2
fi
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1"; grep -E "error|Error|FAILED|undefined|multiple definition" $2 | head -80; exit 2; }

fetch() {   # fetch NAME URL COMMIT: a clean checkout of that commit
  local d=$UP/$1
  if [ "$(git -C $d rev-parse HEAD 2>/dev/null)" != "$3" ]; then
    rm -rf $d; mkdir -p $d
    git -C $d init -q && git -C $d remote add origin $2 && git -C $d fetch -q --depth 1 origin $3 && git -C $d checkout -q FETCH_HEAD \
      || { echo "fetch $1 failed"; exit 1; }
  else
    git -C $d reset -q --hard && git -C $d clean -qfd
  fi
}
step "sources"
fetch q2pro $Q2PRO_URL $Q2PRO_COMMIT
fetch q2rr $Q2RR_URL $Q2RR_COMMIT
fetch xatrix $XATRIX_URL $XATRIX_COMMIT
fetch rogue $ROGUE_URL $ROGUE_COMMIT
fetch stb $STB_URL $STB_COMMIT
python3 $HERE/apply_q2.py $UP/q2pro > $L/apply.log 2>&1; tail -1 $L/apply.log | grep -q ALL_OK || { cat $L/apply.log; exit 1; }

step "configure ($TARGET)"
if [ ! -f $B/build.ninja ]; then
  cmake -S $HERE -B $B -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release \
    -DQ2PRO_DIR=$UP/q2pro -DQ2RR_DIR=$UP/q2rr -DXATRIX_DIR=$UP/xatrix -DROGUE_DIR=$UP/rogue -DSTB_DIR=$UP/stb \
    -DPython3_EXECUTABLE=$(command -v python3) -DQ2PRO_COMMIT=${Q2PRO_COMMIT:0:7} -DQ2RR_COMMIT=${Q2RR_COMMIT:0:7} "-DNX_EXTRA_LIBS=$GFX" > $L/cmake-$TARGET.log 2>&1 \
    || { tail -40 $L/cmake-$TARGET.log; exit 3; }
fi
step "build"
ninja -C $B -k 0 > $L/build-$TARGET.log 2>&1 || fail "build" $L/build-$TARGET.log
grep -E "entry points" $L/build-$TARGET.log | sed 's/needs:.*//'

step "NRO"
ROMFS=$B/romfs
rm -rf $ROMFS && mkdir -p $ROMFS/launcher
cp $REPO/port/launcher/* $ROMFS/launcher/          # oUnZeDoom's launcher art and fonts (OFL texts included)
cp $UP/q2pro/src/client/ui/q2pro.menu $ROMFS/
$DEVKITPRO/tools/bin/nacptool --create "oUnZe Quake II" "Q2PRO / id Software; oUnZe port" "0.1-${Q2PRO_COMMIT:0:7}" $B/quake2.nacp
mkdir -p $SD/licenses $SD/rerelease $SD/classic
$DEVKITPRO/tools/bin/elf2nro $B/ounze-quake2.elf $SD/ounze-quake2.nro --icon=$HERE/icon.jpg --nacp=$B/quake2.nacp --romfsdir=$ROMFS || exit 4
cp $HERE/README-SD.txt $SD/README-SD.txt
cp $HERE/sd/rerelease-PUT-FILES-HERE.txt $SD/rerelease/PUT-FILES-HERE.txt
cp $HERE/sd/classic-PUT-FILES-HERE.txt $SD/classic/PUT-FILES-HERE.txt
cp $UP/q2pro/LICENSE $SD/licenses/Q2PRO-GPL-2.0.txt
cp $UP/q2rr/LICENSE.txt $SD/licenses/q2pro-rerelease-dll-GPL-2.0.txt
cp $UP/xatrix/LICENSE $SD/licenses/yquake2-xatrix-GPL-2.0.txt
cp $UP/rogue/LICENSE $SD/licenses/yquake2-rogue-GPL-2.0.txt
cp $HERE/CREDITS.txt $SD/licenses/CREDITS.txt
cp $REPO/port/launcher/OFL-*.txt $SD/licenses/
cp $HERE/sd/THIRD-PARTY.txt $SD/licenses/THIRD-PARTY.txt
if [ $TARGET = switch2 ]; then
  cp /opt/devkitpro/libounce/licenses/*.txt $SD/licenses/ 2>/dev/null
  cp /opt/devkitpro/portlibs/switch2/share/licenses/ouncevk/mesa-license.rst $SD/licenses/OunceVK-Mesa-license.rst 2>/dev/null
fi
ls -la $SD/ounze-quake2.nro $B/ounze-quake2.elf
echo "SD folder: $SD"
