#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds the Quake port (vkQuake) for Switch 2 or Switch, in devkitPro's MSYS2 on Windows (or any devkitPro shell).
# Usage: build.sh [switch2|switch1] [clean]
# Work tree: $WORK (default work/quake/work in this repository). Result: $OUT_ROOT/sd/switch/quake/ (Switch 2) or
# $OUT_ROOT/sd1/switch/quake/ (Switch), with the NRO, README-SD.txt and the licences.
set -o pipefail
TARGET=${1:-switch2}
E=$(cd "$(dirname "$0")/.." && pwd)              # engines/quake in the clone of oUnZeDoom
REPO=$(cd "$E/../.." && pwd)
source "$E/pin.sh"
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)
W=${WORK:-$REPO_ROOT/work/quake/work}
OUT_ROOT=${OUT_ROOT:-$REPO_ROOT/work/quake}
case "$TARGET" in
  switch2) TC=$DEVKITPRO/libounce/cmake/Switch2.cmake; VARS=$DEVKITPRO/switch2vars.sh; B=$W/build-s2; OUT=$OUT_ROOT/sd/switch/quake ;;
  switch1) TC=$DEVKITPRO/cmake/Switch.cmake; VARS=$DEVKITPRO/switchvars.sh; B=$W/build-s1; OUT=$OUT_ROOT/sd1/switch/quake ;;
  *) echo "usage: build.sh [switch2|switch1] [clean]"; exit 1 ;;
esac
source "$VARS"
for a in "$@"; do [ "$a" = clean ] && rm -rf "$B"; done
L=$W/logs; mkdir -p "$W/src" "$B" "$L" "$OUT"
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1"; [ -f "$2" ] && grep -E "error|Error|FAILED|undefined reference|multiple definition" "$2" | grep -v "Werror\|-Wno-error" | head -80; exit 2; }

# A source tree at its pinned commit (a shallow fetch of just that commit or tag).
fetch() {   # $1 dir, $2 url, $3 commit or tag
  local d=$W/src/$1
  if [ ! -d "$d/.git" ]; then git init -q "$d" && git -C "$d" remote add origin "$2"; fi
  if [ "$(git -C "$d" rev-parse -q --verify HEAD 2>/dev/null)" != "$(git -C "$d" rev-parse -q --verify "$3^{commit}" 2>/dev/null)" ] ||
     [ -z "$(git -C "$d" rev-parse -q --verify HEAD 2>/dev/null)" ]; then
    git -C "$d" fetch -q --depth 1 origin "$3" || return 1
    git -C "$d" checkout -q -f FETCH_HEAD || return 1
  fi
}

CM="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5"

step "sources"
fetch vkquake "$VKQ_URL" "$VKQ_COMMIT" || fail "vkQuake download"
fetch sdl2 "$SDL_URL" "$SDL_COMMIT" || fail "SDL download"
fetch ogg "$OGG_URL" "$OGG_COMMIT" || fail "libogg download"
fetch vorbis "$VORBIS_URL" "$VORBIS_COMMIT" || fail "libvorbis download"

step "SDL2 (no video: Vulkan goes to the console's window directly)"
if [ ! -f "$B/sdl-install/lib/libSDL2.a" ]; then
  cmake -S "$W/src/sdl2" -B "$B/sdl" $CM -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_VIDEO=OFF -DSDL_RENDER=OFF \
    -DSDL_PTHREADS=ON -DSDL_PTHREADS_SEM=ON -DSDL_OFFSCREEN=OFF -DSDL_DUMMYVIDEO=OFF -DCMAKE_INSTALL_PREFIX="$B/sdl-install" \
    > "$L/sdl-cfg.log" 2>&1 || fail "SDL configure" "$L/sdl-cfg.log"
  ninja -C "$B/sdl" install > "$L/sdl.log" 2>&1 || fail "SDL build" "$L/sdl.log"
fi

step "libogg and libvorbis"
if [ ! -f "$B/vorbis-install/lib/libvorbisfile.a" ]; then
  cmake -S "$W/src/ogg" -B "$B/ogg" $CM -DBUILD_SHARED_LIBS=OFF -DINSTALL_DOCS=OFF -DBUILD_TESTING=OFF \
    -DCMAKE_INSTALL_PREFIX="$B/vorbis-install" > "$L/ogg-cfg.log" 2>&1 || fail "libogg configure" "$L/ogg-cfg.log"
  ninja -C "$B/ogg" install > "$L/ogg.log" 2>&1 || fail "libogg build" "$L/ogg.log"
  cmake -S "$W/src/vorbis" -B "$B/vorbis" $CM -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF \
    -DCMAKE_PREFIX_PATH="$B/vorbis-install" -DOGG_INCLUDE_DIR="$B/vorbis-install/include" -DOGG_LIBRARY="$B/vorbis-install/lib/libogg.a" \
    -DCMAKE_INSTALL_PREFIX="$B/vorbis-install" > "$L/vorbis-cfg.log" 2>&1 || fail "libvorbis configure" "$L/vorbis-cfg.log"
  ninja -C "$B/vorbis" install > "$L/vorbis.log" 2>&1 || fail "libvorbis build" "$L/vorbis.log"
fi

step "patching vkQuake"
git -C "$W/src/vkquake" checkout -q -f "$VKQ_COMMIT" 2>/dev/null || git -C "$W/src/vkquake" checkout -q -f FETCH_HEAD
python3 "$E/patches/apply.py" "$W/src/vkquake" > "$L/apply.log" 2>&1
tail -1 "$L/apply.log" | grep -q ALL_OK || { cat "$L/apply.log"; fail "patches"; }
python3 "$E/scripts/bin2c.py" shaders "$E/gen/shaders" "$B/gen/shaders" || fail "shader C files"
python3 "$E/scripts/bin2c.py" pak "$E/gen" "$B/gen/embedded_pak.c" || fail "embedded pak"

step "libounze"
# A copy of libounze's install (its own queue job builds it from the engine/libounze branch), as its README asks.
OUNZE_SRC=${OUNZE_SRC:-$REPO_ROOT/work/libounze/out/$TARGET}
[ -f "$OUNZE_SRC/lib/libounze.a" ] || fail "libounze is not built at $OUNZE_SRC"
rm -rf "$B/libounze" && cp -r "$OUNZE_SRC" "$B/libounze" || fail "libounze copy"
ls -la "$B/libounze/lib/libounze.a"

step "graphics and font libraries"
if [ "$TARGET" = switch2 ]; then
  GFX="$DEVKITPRO/portlibs/switch2/lib/libouncevk.a"
else
  # Switch: Mesa's NVK from the Mesa SDK, as oUnZeDoom's scripts/build.sh links it.
  MESA_SDK=${MESA_SDK:-$DEVKITPRO/portlibs/switch-mesa-sdk}
  [ -f "$MESA_SDK/lib/libvulkan.a" ] || fail "no Mesa SDK with Vulkan at $MESA_SDK"
  GFX="-Wl,--allow-multiple-definition -Wl,--start-group"
  for l in vulkan mesa_util_c11 blake3 mesa_util mesa_util_simd; do [ -f "$MESA_SDK/lib/lib$l.a" ] && GFX="$GFX $MESA_SDK/lib/lib$l.a"; done
  GFX="$GFX -lexpat -lelf -lzstd -lz -lstdc++ -lm -lnx -Wl,--end-group -Wl,-u,vk_icdGetInstanceProcAddr"
fi
PKGC=$(command -v aarch64-none-elf-pkg-config || echo "$PORTLIBS_PREFIX/bin/aarch64-none-elf-pkg-config")
FT=$("$PKGC" --libs --static freetype2 2>/dev/null) || FT="-lfreetype -lpng16 -lbz2 -lz"
FTI=$("$PKGC" --cflags-only-I freetype2 2>/dev/null | sed "s/^ *-I//; s/ .*//")
[ -d "$FTI" ] || FTI=$DEVKITPRO/portlibs/switch/include/freetype2

step "vkQuake"
cmake -S "$E" -B "$B/quake" $CM -DVKQ_SRC="$W/src/vkquake" -DGEN_C="$B/gen" -DSDL2_DIR="$B/sdl-install" \
  -DVORBIS_DIR="$B/vorbis-install" -DGFX_LIBS="$GFX" -DFT_LIBS="$FT" -DFT_INCLUDE="$FTI" -DOUNZE_DIR="$B/libounze" > "$L/quake-cfg-$TARGET.log" 2>&1 ||
  fail "vkQuake configure" "$L/quake-cfg-$TARGET.log"
ninja -C "$B/quake" -k 0 > "$L/quake-$TARGET.log" 2>&1 || fail "vkQuake build" "$L/quake-$TARGET.log"
tail -2 "$L/quake-$TARGET.log"

step "packaging"
R=$B/romfs; rm -rf "$R"; mkdir -p "$R/launcher"
for f in row.png row_sel.png tab_on.png tab_off.png check_0.png check_1.png btn_A.png btn_B.png btn_X.png btn_Y.png \
         btn_L.png btn_R.png btn_plus.png btn_minus.png Cinzel-ExtraBold.ttf NewRocker-Regular.ttf noto-sans.ttf \
         MPLUS1Code-Bold.ttf OFL-Cinzel.txt OFL-NewRocker.txt OFL-NotoSans.txt OFL-MPLUS1Code.txt; do
  cp "$REPO/port/launcher/$f" "$R/launcher/" || fail "launcher art $f"
done
"$DEVKITPRO/tools/bin/nacptool" --create "oUnZe Quake" "vkQuake team / ${TARGET/switch/Switch } port" "$PORT_VERSION" "$B/quake.nacp"
"$DEVKITPRO/tools/bin/elf2nro" "$(ls -t "$B"/quake/quake.elf "$B"/quake/quake 2>/dev/null | head -1)" "$OUT/quake.nro" --icon="$E/sd/icon.jpg" --nacp="$B/quake.nacp" --romfsdir="$R" ||
  fail "elf2nro"
cp "$E/sd/README-SD.txt" "$OUT/"
mkdir -p "$OUT/licenses"
cp "$W/src/vkquake/LICENSE.txt" "$OUT/licenses/vkQuake-GPL-2.0.txt"
cp "$W/src/sdl2/LICENSE.txt" "$OUT/licenses/SDL2-zlib.txt"
cp "$W/src/ogg/COPYING" "$OUT/licenses/libogg-BSD.txt"
cp "$W/src/vorbis/COPYING" "$OUT/licenses/libvorbis-BSD.txt"
cp "$W/src/vkquake/Quake/third_party/mimalloc/LICENSE" "$OUT/licenses/mimalloc-MIT.txt" 2>/dev/null
cp "$E/CREDITS.txt" "$OUT/licenses/" 2>/dev/null
ls -la "$OUT/quake.nro"
echo "BUILD OK ($TARGET)"
