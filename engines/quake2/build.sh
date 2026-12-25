#!/bin/bash
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# build.sh [switch2|switch] [clean] [vk|gl] - builds the Quake II port in devkitPro's MSYS2 (the PC's build queue).
#   Switch 2: quake2/quake2.nro (Vulkan: Yamagi Quake II Remaster + ref_vk on OunceVK, SDL2 with Vulkan) and
#             quake2-gl/quake2-gl.nro (OpenGL ES / OpenGL through Zink: Q2PRO + the re-release's game code).
#   Switch:   quake2-gl/quake2-gl.nro only (Q2PRO on devkitPro's Mesa).
# "vk" or "gl" builds only that one. Upstream sources come at the commits in pins.sh into
# $Q2_WORK/upstream; build trees stay between runs. Q2_WORK defaults to work/quake2 in this repository. Result: $Q2_WORK/sd/switch/quake2/
# (Switch 2) or sd1/switch/quake2/ (Switch).
set -o pipefail
TARGET=switch2; ONLY=""
for a in "$@"; do case $a in switch|switch2) TARGET=$a;; vk|gl|all) ONLY=$a;; esac; done
# On Switch 2 the Yamagi build (Vulkan and OpenGL ES 3) is the port; the Q2PRO one is built only when asked for (gl, all).
[ -z "$ONLY" ] && ONLY=vk; [ "$ONLY" = all ] && ONLY=""
HERE=$(cd "$(dirname "$0")" && pwd)          # engines/quake2 in the port's clone
REPO=$(cd "$HERE/../.." && pwd)
W=${Q2_WORK:-$REPO/work/quake2}
UP=$W/upstream; L=$W/logs
mkdir -p $UP $L
source $HERE/pins.sh
if [ $TARGET = switch2 ]; then
  source /opt/devkitpro/switch2vars.sh
  TC=/opt/devkitpro/libounce/cmake/Switch2.cmake
  GFX="-lEGL"   # OunceVK's EGL + GL + GLES (Zink); libEGL.a is a linker script for libouncevk-gl.a
  SD=$W/sd/switch/quake2
else
  source /opt/devkitpro/switchvars.sh
  TC=/opt/devkitpro/cmake/Switch.cmake
  GFX="-lEGL;-lglapi;-ldrm_nouveau"
  SD=$W/sd1/switch/quake2
  ONLY=gl
fi
for a in "$@"; do [ "$a" = clean ] && rm -rf $W/build/$TARGET $W/build/$TARGET-vk $W/build/sdl2 $W/sdl2-install; done
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1"; grep -E "error|Error|FAILED|undefined|multiple definition" $2 | head -80; exit 2; }
PY=$(command -v python3)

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
fetch stb $STB_URL $STB_COMMIT
if [ "$ONLY" != vk ]; then
  fetch q2pro $Q2PRO_URL $Q2PRO_COMMIT
  fetch q2rr $Q2RR_URL $Q2RR_COMMIT
  fetch xatrix $XATRIX_URL $XATRIX_COMMIT
  fetch rogue $ROGUE_URL $ROGUE_COMMIT
  python3 $HERE/apply_q2.py $UP/q2pro > $L/apply.log 2>&1; tail -1 $L/apply.log | grep -q ALL_OK || { cat $L/apply.log; exit 1; }
fi
if [ "$ONLY" != gl ]; then
  fetch yq2 $YQ2_URL $YQ2_COMMIT
  ZD=""; [ "$ZAERO" = 1 ] && { fetch zaero $ZAERO_URL $ZAERO_COMMIT; ZD=$UP/zaero; }
  python3 $HERE/yq2/apply_yq2.py $UP/yq2 > $L/apply-yq2.log 2>&1; tail -1 $L/apply-yq2.log | grep -q ALL_OK || { cat $L/apply-yq2.log; exit 1; }
  python3 $HERE/yq2/rr/apply_rr.py $UP/yq2 > $L/apply-rr.log 2>&1; tail -1 $L/apply-rr.log | grep -q ALL_OK || { cat $L/apply-rr.log; exit 1; }
  fetch rrgame $RRGAME_URL $RRGAME_COMMIT
  fetch fmt $FMT_URL $FMT_COMMIT
  fetch jsoncpp $JSONCPP_URL $JSONCPP_COMMIT
  python3 $HERE/yq2/rrgame/apply_rrgame.py $UP/rrgame/rerelease > $L/apply-rrgame.log 2>&1 || { cat $L/apply-rrgame.log; exit 1; }
  if [ -n "$ZD" ]; then python3 $HERE/yq2/apply_zaero.py $ZD > $L/apply-zaero.log 2>&1 || { cat $L/apply-zaero.log; exit 1; }; fi
fi
mkdir -p $SD/licenses $SD/rerelease $SD/classic

# ---------------------------------------------------------------- OpenGL build: Q2PRO
if [ "$ONLY" != vk ]; then
  B=$W/build/$TARGET
  step "configure GL ($TARGET)"
  if [ ! -f $B/build.ninja ]; then
    cmake -S $HERE -B $B -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release \
      -DQ2PRO_DIR=$UP/q2pro -DQ2RR_DIR=$UP/q2rr -DXATRIX_DIR=$UP/xatrix -DROGUE_DIR=$UP/rogue -DSTB_DIR=$UP/stb \
      -DPython3_EXECUTABLE=$PY -DQ2PRO_COMMIT=${Q2PRO_COMMIT:0:7} -DQ2RR_COMMIT=${Q2RR_COMMIT:0:7} "-DNX_EXTRA_LIBS=$GFX" \
      > $L/cmake-$TARGET.log 2>&1 || { tail -40 $L/cmake-$TARGET.log; exit 3; }
  fi
  step "build GL"
  ninja -C $B -k 0 > $L/build-$TARGET.log 2>&1 || fail "build GL" $L/build-$TARGET.log
  grep -E "entry points" $L/build-$TARGET.log | sed 's/needs:.*//'
  ROMFS=$B/romfs
  rm -rf $ROMFS && mkdir -p $ROMFS/launcher
  cp $REPO/port/launcher/* $ROMFS/launcher/
  cp $UP/q2pro/src/client/ui/q2pro.menu $ROMFS/
  $DEVKITPRO/tools/bin/nacptool --create "oUnZe Quake II (OpenGL)" "Q2PRO / id Software; oUnZe port" "$PORT_VERSION" $B/quake2.nacp
  GLSD=$(dirname $SD)/quake2-gl; mkdir -p $GLSD; rm -f $SD/ounze-quake2-gl.nro
  $DEVKITPRO/tools/bin/elf2nro $B/ounze-quake2-gl.elf $GLSD/quake2-gl.nro --icon=$HERE/icon-gl.jpg --nacp=$B/quake2.nacp \
    --romfsdir=$ROMFS > $L/nro-gl.log 2>&1 || { cat $L/nro-gl.log; exit 4; }
  cp $UP/q2pro/LICENSE $SD/licenses/Q2PRO-GPL-2.0.txt
  cp $UP/q2rr/LICENSE.txt $SD/licenses/q2pro-rerelease-dll-GPL-2.0.txt
  cp $UP/xatrix/LICENSE $SD/licenses/yquake2-xatrix-GPL-2.0.txt
  cp $UP/rogue/LICENSE $SD/licenses/yquake2-rogue-GPL-2.0.txt
  ls -la $GLSD/quake2-gl.nro
fi

# ---------------------------------------------------------------- Vulkan build: Yamagi Quake II Remaster
if [ "$ONLY" != gl ]; then
  step "SDL2 for Switch 2 with Vulkan and gyro"
  SDLS=$W/src-sdl/sdl2; SDLI=$W/sdl2-install
  if [ "$(cat $W/src-sdl/.patched 2>/dev/null)" != "$SDL_PATCH_V" ]; then
    fetch sdl2 $SDL_URL $SDL_COMMIT
    rm -rf $W/src-sdl $W/build/sdl2 $SDLI; mkdir -p $SDLS
    git -C $UP/sdl2 archive HEAD | tar -x -C $SDLS || { echo "SDL2: no sources"; exit 3; }
    python3 $HERE/sdl2/apply_sdl.py $SDLS > $L/sdl-apply.log 2>&1 && python3 $HERE/sdl2/apply_sdl_gyro.py $SDLS >> $L/sdl-apply.log 2>&1 \
      || { cat $L/sdl-apply.log; exit 3; }
    echo $SDL_PATCH_V > $W/src-sdl/.patched
  fi
  if [ ! -f $SDLI/lib/libSDL2.a ]; then
    cmake -S $SDLS -B $W/build/sdl2 -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_PTHREADS=ON \
      -DSDL_PTHREADS_SEM=ON -DSDL_OFFSCREEN=OFF -DSDL_DUMMYVIDEO=OFF -DCMAKE_INSTALL_PREFIX=$SDLI > $L/sdl2.cfg 2>&1 \
      || fail "SDL2 configure" $L/sdl2.cfg
    ninja -C $W/build/sdl2 install > $L/sdl2.log 2>&1 || fail "SDL2 build" $L/sdl2.log
  fi
  ls -la $SDLI/lib/libSDL2.a
  BV=$W/build/$TARGET-vk
  step "configure VK"
  if [ ! -f $BV/build.ninja ] || ! grep -q "^ZAERO_DIR:PATH=$ZD\$" $BV/CMakeCache.txt || ! grep -q "^RRGAME_DIR:PATH=." $BV/CMakeCache.txt; then
    cmake -S $HERE/yq2 -B $BV -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE=$PY \
      -DYQ2_DIR=$UP/yq2 -DSDL2_DIR=$SDLI -DSTB_DIR=$UP/stb -DYQ2_COMMIT=${YQ2_COMMIT:0:7} -DZAERO_DIR=$ZD \
      -DRRGAME_DIR=$UP/rrgame/rerelease -DFMT_DIR=$UP/fmt -DJSONCPP_DIR=$UP/jsoncpp > $L/cmake-vk.log 2>&1 \
      || { tail -40 $L/cmake-vk.log; exit 3; }
  fi
  step "build VK"
  ninja -C $BV -k 0 > $L/build-vk.log 2>&1 || fail "build VK" $L/build-vk.log
  grep -E "entry points" $L/build-vk.log | sed 's/needs:.*//'
  ROMFS=$BV/romfs
  rm -rf $ROMFS && mkdir -p $ROMFS/launcher
  cp $REPO/port/launcher/* $ROMFS/launcher/
  mkdir -p $ROMFS/wheel && cp $HERE/yq2/wheel/*.png $ROMFS/wheel/
  $DEVKITPRO/tools/bin/nacptool --create "oUnZe Quake II" "Yamagi Quake II / id Software; oUnZe port" "$PORT_VERSION" $BV/quake2.nacp
  rm -f $SD/ounze-quake2.nro
  $DEVKITPRO/tools/bin/elf2nro $BV/ounze-quake2.elf $SD/quake2.nro --icon=$HERE/icon.jpg --nacp=$BV/quake2.nacp \
    --romfsdir=$ROMFS > $L/nro-vk.log 2>&1 || { cat $L/nro-vk.log; exit 4; }
  cp $UP/yq2/LICENSE $SD/licenses/yquake2remaster-GPL-2.0.txt
  cp $SDLS/LICENSE.txt $SD/licenses/SDL2-zlib.txt
  cp $UP/rrgame/LICENSE.txt $SD/licenses/quake2-rerelease-dll-GPL-2.0.txt
  cp $UP/fmt/LICENSE $SD/licenses/fmt-MIT.txt; cp $UP/jsoncpp/LICENSE $SD/licenses/jsoncpp-MIT.txt
  ls -la $SD/quake2.nro
fi

# ---------------------------------------------------------------- the rest of the SD folder
cp $HERE/README-SD.txt $SD/README-SD.txt
cp $HERE/sd/rerelease-PUT-FILES-HERE.txt $SD/rerelease/PUT-FILES-HERE.txt
cp $HERE/sd/classic-PUT-FILES-HERE.txt $SD/classic/PUT-FILES-HERE.txt
cp $HERE/CREDITS.txt $SD/licenses/CREDITS.txt
cp $HERE/sd/THIRD-PARTY.txt $SD/licenses/THIRD-PARTY.txt
cp $REPO/port/launcher/OFL-*.txt $SD/licenses/
if [ $TARGET = switch2 ]; then
  cp /opt/devkitpro/libounce/licenses/*.txt $SD/licenses/ 2>/dev/null
  cp /opt/devkitpro/portlibs/switch2/share/licenses/ouncevk/mesa-license.rst $SD/licenses/OunceVK-Mesa-license.rst 2>/dev/null
fi
echo "SD folder: $SD"; ls -la $SD
