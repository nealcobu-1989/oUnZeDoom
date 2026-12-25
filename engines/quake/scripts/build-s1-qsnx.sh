#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Switch 1 build: QuakespasmNX (fgsfds) at its last commit, unchanged, with libogg/libvorbis built here (devkitPro's
# portlibs have none) and without MP3 (no libmpg123 either). OpenGL through devkitPro's switch-mesa, SDL2 from
# devkitPro's portlibs. Plays the classic data (id1/pak0.pak, pak1.pak, hipnotic, rogue); it predates the 2021
# re-release, whose progs need newer engines. -std=gnu11: GCC 16 defaults to C23, where QuakeSpasm 0.93's
# "typedef enum { false, true } qboolean" no longer compiles.
# Result: $OUT_ROOT/sd1/switch/quake/quakespasmnx.nro
set -o pipefail
E=$(cd "$(dirname "$0")/.." && pwd)
source "$E/pin.sh"
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)
W=${WORK:-$REPO_ROOT/work/quake/work}
OUT_ROOT=${OUT_ROOT:-$REPO_ROOT/work/quake}
OUT=$OUT_ROOT/sd1/switch/quake
B=$W/build-s1q
source "$DEVKITPRO/switchvars.sh"
L=$W/logs; mkdir -p "$W/src" "$B" "$L" "$OUT"
fail() { echo "FAILED: $1"; [ -f "$2" ] && grep -E "error|Error|undefined reference" "$2" | head -60; exit 2; }
fetch() {
  local d=$W/src/$1
  if [ ! -d "$d/.git" ]; then git init -q "$d" && git -C "$d" remote add origin "$2"; fi
  if [ "$(git -C "$d" rev-parse -q --verify HEAD 2>/dev/null)" != "$3" ]; then
    git -C "$d" fetch -q --depth 1 origin "$3" && git -C "$d" checkout -q -f FETCH_HEAD || return 1
  fi
}
fetch qsnx "$QSNX_URL" "$QSNX_COMMIT" || fail "QuakespasmNX download"
fetch ogg "$OGG_URL" "$OGG_COMMIT" || fail "libogg download"
fetch vorbis "$VORBIS_URL" "$VORBIS_COMMIT" || fail "libvorbis download"
CM="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5"
V=$B/vorbis-install
if [ ! -f "$V/lib/libvorbisfile.a" ]; then
  echo "== libogg and libvorbis (Switch)"
  cmake -S "$W/src/ogg" -B "$B/ogg" $CM -DBUILD_SHARED_LIBS=OFF -DINSTALL_DOCS=OFF -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$V" \
    > "$L/s1-ogg.log" 2>&1 && ninja -C "$B/ogg" install >> "$L/s1-ogg.log" 2>&1 || fail "libogg" "$L/s1-ogg.log"
  cmake -S "$W/src/vorbis" -B "$B/vorbis" $CM -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DCMAKE_PREFIX_PATH="$V" \
    -DOGG_INCLUDE_DIR="$V/include" -DOGG_LIBRARY="$V/lib/libogg.a" -DCMAKE_INSTALL_PREFIX="$V" \
    > "$L/s1-vorbis.log" 2>&1 && ninja -C "$B/vorbis" install >> "$L/s1-vorbis.log" 2>&1 || fail "libvorbis" "$L/s1-vorbis.log"
fi
echo "== QuakespasmNX"
cd "$W/src/qsnx/quakespasm" || fail "no quakespasm folder"
make -f Makefile.nx -j"$(nproc)" \
  DEFINES="-std=gnu11 -DUSE_SDL2 -DUSE_CODEC_VORBIS -DUSE_CODEC_WAVE -DSDL_FRAMEWORK" \
  LIBS="-lSDL2 -lEGL -lglapi -ldrm_nouveau -lvorbisfile -lvorbis -logg -lnx -lm" \
  LIBDIRS="$DEVKITPRO/portlibs/switch $DEVKITPRO/libnx $V" > "$L/s1-qsnx.log" 2>&1 || fail "QuakespasmNX build" "$L/s1-qsnx.log"
cp quakespasmnx.nro "$OUT/" || fail "no NRO"
cp "$E/sd/README-SD1.txt" "$OUT/README-SD.txt"
mkdir -p "$OUT/licenses"; cp LICENSE.txt "$OUT/licenses/QuakeSpasm-GPL-2.0.txt"
cp "$W/src/ogg/COPYING" "$OUT/licenses/libogg-BSD.txt"; cp "$W/src/vorbis/COPYING" "$OUT/licenses/libvorbis-BSD.txt"
ls -la "$OUT/quakespasmnx.nro"
echo "BUILD OK (switch1, QuakespasmNX)"
