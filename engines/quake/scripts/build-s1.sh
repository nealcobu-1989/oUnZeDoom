#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Switch 1 build: QuakeSpasm (current, plays the 2021 re-release and its 2026 update) with QuakespasmNX's Switch layer
# (s1/apply_qs.py), the port's launcher and exit path, OpenGL through devkitPro's switch-mesa, SDL2 from devkitPro's
# portlibs, libogg/libvorbis built here. Result: $OUT_ROOT/sd1/switch/quake/quake.nro
set -o pipefail
E=$(cd "$(dirname "$0")/.." && pwd)
REPO=$(cd "$E/../.." && pwd)
source "$E/pin.sh"
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)
W=${WORK:-$REPO_ROOT/work/quake/work}
OUT_ROOT=${OUT_ROOT:-$REPO_ROOT/work/quake}
OUT=$OUT_ROOT/sd1/switch/quake
B=$W/build-s1
source "$DEVKITPRO/switchvars.sh"
for a in "$@"; do [ "$a" = clean ] && rm -rf "$B"; done
L=$W/logs; mkdir -p "$W/src" "$B" "$L" "$OUT"
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1"; [ -f "$2" ] && grep -E "error|Error|FAILED|undefined reference|multiple definition" "$2" | head -80; exit 2; }
fetch() {
  local d=$W/src/$1
  if [ ! -d "$d/.git" ]; then git init -q "$d" && git -C "$d" remote add origin "$2"; fi
  if [ "$(git -C "$d" rev-parse -q --verify HEAD 2>/dev/null)" != "$(git -C "$d" rev-parse -q --verify "$3^{commit}" 2>/dev/null)" ] ||
     [ -z "$(git -C "$d" rev-parse -q --verify HEAD 2>/dev/null)" ]; then
    git -C "$d" fetch -q --depth 1 origin "$3" && git -C "$d" checkout -q -f FETCH_HEAD || return 1
  fi
}
CM="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5"

step "sources"
fetch quakespasm "$QS_URL" "$QS_COMMIT" || fail "QuakeSpasm download"
fetch ogg "$OGG_URL" "$OGG_COMMIT" || fail "libogg download"
fetch vorbis "$VORBIS_URL" "$VORBIS_COMMIT" || fail "libvorbis download"
fetch vkquake "$VKQ_URL" "$VKQ_COMMIT" || fail "vkQuake download (stb_image for the launcher)"

V=$B/vorbis-install
if [ ! -f "$V/lib/libvorbisfile.a" ]; then
  step "libogg and libvorbis"
  cmake -S "$W/src/ogg" -B "$B/ogg" $CM -DBUILD_SHARED_LIBS=OFF -DINSTALL_DOCS=OFF -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$V" \
    > "$L/s1-ogg.log" 2>&1 && ninja -C "$B/ogg" install >> "$L/s1-ogg.log" 2>&1 || fail "libogg" "$L/s1-ogg.log"
  cmake -S "$W/src/vorbis" -B "$B/vorbis" $CM -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DCMAKE_PREFIX_PATH="$V" \
    -DOGG_INCLUDE_DIR="$V/include" -DOGG_LIBRARY="$V/lib/libogg.a" -DCMAKE_INSTALL_PREFIX="$V" \
    > "$L/s1-vorbis.log" 2>&1 && ninja -C "$B/vorbis" install >> "$L/s1-vorbis.log" 2>&1 || fail "libvorbis" "$L/s1-vorbis.log"
fi

step "patching QuakeSpasm"
git -C "$W/src/quakespasm" checkout -q -f "$QS_COMMIT" 2>/dev/null || git -C "$W/src/quakespasm" checkout -q -f FETCH_HEAD
python3 "$E/s1/apply_qs.py" "$W/src/quakespasm" > "$L/s1-apply.log" 2>&1
tail -1 "$L/s1-apply.log" | grep -q ALL_OK || { cat "$L/s1-apply.log"; fail "patches"; }

step "libounze"
OUNZE_SRC=${OUNZE_SRC:-$REPO_ROOT/work/libounze/out/switch1}
[ -f "$OUNZE_SRC/lib/libounze.a" ] || fail "libounze is not built at $OUNZE_SRC"
rm -rf "$B/libounze" && cp -r "$OUNZE_SRC" "$B/libounze" || fail "libounze copy"
ls -la "$B/libounze/lib/libounze.a"

step "QuakeSpasm"
PKGC=$(command -v aarch64-none-elf-pkg-config || echo "$DEVKITPRO/portlibs/switch/bin/aarch64-none-elf-pkg-config")
FT=$("$PKGC" --libs --static freetype2 2>/dev/null) || FT="-lfreetype -lpng16 -lbz2 -lz"
FTI=$("$PKGC" --cflags-only-I freetype2 2>/dev/null | sed "s/^ *-I//; s/ .*//")
[ -d "$FTI" ] || FTI=$DEVKITPRO/portlibs/switch/include/freetype2
cmake -S "$E/s1" -B "$B/quake" $CM -DQS_SRC="$W/src/quakespasm" -DVORBIS_DIR="$V" -DSTB_DIR="$W/src/vkquake/Quake" \
  -DFT_INCLUDE="$FTI" -DFT_LIBS="$FT" -DOUNZE_DIR="$B/libounze" -DPORTLIBS="$DEVKITPRO/portlibs/switch" > "$L/s1-cfg.log" 2>&1 || fail "configure" "$L/s1-cfg.log"
ninja -C "$B/quake" -k 0 > "$L/s1-quake.log" 2>&1 || fail "QuakeSpasm build" "$L/s1-quake.log"
tail -2 "$L/s1-quake.log"

step "packaging"
R=$B/romfs; rm -rf "$R"; mkdir -p "$R/launcher"
for f in row.png row_sel.png tab_on.png tab_off.png check_0.png check_1.png btn_A.png btn_B.png btn_X.png btn_Y.png \
         btn_L.png btn_R.png btn_plus.png btn_minus.png Cinzel-ExtraBold.ttf NewRocker-Regular.ttf noto-sans.ttf \
         MPLUS1Code-Bold.ttf OFL-Cinzel.txt OFL-NewRocker.txt OFL-NotoSans.txt OFL-MPLUS1Code.txt; do
  cp "$REPO/port/launcher/$f" "$R/launcher/" || fail "launcher art $f"
done
"$DEVKITPRO/tools/bin/nacptool" --create "oUnZe Quake" "QuakeSpasm team, fgsfds / Switch port" "$PORT_VERSION" "$B/quake.nacp"
ELF=$(ls -t "$B"/quake/quake.elf "$B"/quake/quake 2>/dev/null | head -1)
"$DEVKITPRO/tools/bin/elf2nro" "$ELF" "$OUT/quake.nro" --icon="$E/sd/icon.jpg" --nacp="$B/quake.nacp" --romfsdir="$R" ||
  fail "elf2nro"
rm -f "$OUT/quakespasmnx.nro"   # the earlier Switch 1 build (QuakespasmNX as it was), replaced by this one
cp "$E/sd/README-SD1.txt" "$OUT/README-SD.txt"
mkdir -p "$OUT/licenses"; rm -f "$OUT/licenses/"*
cp "$W/src/quakespasm/LICENSE.txt" "$OUT/licenses/QuakeSpasm-GPL-2.0.txt"
cp "$W/src/ogg/COPYING" "$OUT/licenses/libogg-BSD.txt"; cp "$W/src/vorbis/COPYING" "$OUT/licenses/libvorbis-BSD.txt"
cp "$E/CREDITS.txt" "$OUT/licenses/"
ls -la "$OUT/quake.nro"
echo "BUILD OK (switch1, QuakeSpasm $QS_COMMIT)"
