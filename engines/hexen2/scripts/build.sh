#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds ounze-hexen2 for one console and puts the SD card files in place.
# Usage: [TARGET=switch2|switch1] build.sh [clean]
#   Env: WORK (sources and build trees), OUT (the SD folder, e.g. .../sd or .../sd1). Defaults below.
# Fetches uHexen2 and stb at the commits pinned in ../upstream.env, applies ../patches/apply.py, configures with
# libounce's Switch2.cmake (Switch 2) or devkitPro's Switch.cmake (Switch), builds and packs hexen2.nro with its
# romfs (launcher fonts and art from oUnZeDoom's port/launcher, h2patch's delta files).
set -e
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)     # engines/hexen2
REPO=$(cd "$HERE/../.." && pwd)                            # the oUnZeDoom clone
source "$HERE/upstream.env"
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
TARGET=${TARGET:-switch2}
WORK=${WORK:-$HERE/work}
case "$TARGET" in
  switch2) TOOLCHAIN=$DEVKITPRO/libounce/cmake/Switch2.cmake; VARS=$DEVKITPRO/switch2vars.sh; OUT=${OUT:-$HERE/out/sd} ;;
  switch1) TOOLCHAIN=$DEVKITPRO/cmake/Switch.cmake; VARS=$DEVKITPRO/switchvars.sh; OUT=${OUT:-$HERE/out/sd1} ;;
  *) echo "TARGET must be switch2 or switch1"; exit 1 ;;
esac
source "$VARS"
BUILD=$WORK/build-$TARGET
mkdir -p "$WORK"

# --- Pinned sources (fetched once, then only checked)
fetch() {   # $1 dir, $2 url, $3 commit
  if [ "$(git -C "$1" rev-parse HEAD 2>/dev/null)" != "$3" ]; then
    rm -rf "$1"; mkdir -p "$1"
    git -C "$1" init -q
    git -C "$1" fetch -q --depth 1 "$2" "$3"
    git -C "$1" checkout -q FETCH_HEAD
  fi
  echo "== $(basename "$1") at $(git -C "$1" rev-parse --short HEAD)"
}
fetch "$WORK/uhexen2" "$UHEXEN2_URL" "$UHEXEN2_COMMIT"
fetch "$WORK/stb" "$STB_URL" "$STB_COMMIT"
python3 "$HERE/patches/apply.py" "$WORK/uhexen2"

for a in "$@"; do [ "$a" = clean ] && rm -rf "$BUILD"; done

# --- Configure and build
GEN="Unix Makefiles"; command -v ninja >/dev/null 2>&1 && GEN=Ninja
LAUNCH=()
command -v cygpath >/dev/null 2>&1 && LAUNCH=(-DCMAKE_CXX_LINKER_LAUNCHER="$REPO/scripts/rsplink.sh")
if [ ! -f "$BUILD/CMakeCache.txt" ]; then
  cmake -S "$HERE" -B "$BUILD" -G "$GEN" -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DCMAKE_BUILD_TYPE=Release \
    -DUHEXEN2="$WORK/uhexen2" -DSTB="$WORK/stb" "${LAUNCH[@]}"
fi
echo "== Building $TARGET ($GEN)"
if ! cmake --build "$BUILD" -j"${JOBS:-$(nproc)}" > "$WORK/build-$TARGET.log" 2>&1; then
  grep -E "error|undefined reference|multiple definition" "$WORK/build-$TARGET.log" | head -80
  tail -5 "$WORK/build-$TARGET.log"
  echo "Build failed, see $WORK/build-$TARGET.log"; exit 4
fi
grep -c "warning:" "$WORK/build-$TARGET.log" | sed 's/^/== warnings: /' || true
ELF=$BUILD/hexen2.elf
[ -f "$ELF" ] || { echo "No hexen2.elf"; exit 4; }

# --- Pack the NRO: romfs with the launcher's fonts and art (oUnZeDoom's, OFL texts included) and h2patch's deltas
ROMFS=$BUILD/romfs
rm -rf "$ROMFS"; mkdir -p "$ROMFS/launcher" "$ROMFS/patchdat/data1"
for f in Cinzel-ExtraBold.ttf NewRocker-Regular.ttf noto-sans.ttf MPLUS1Code-Bold.ttf OFL-Cinzel.txt OFL-NewRocker.txt \
         OFL-NotoSans.txt OFL-MPLUS1Code.txt bg.jpg row.png row_sel.png panel.png btn_A.png btn_B.png btn_X.png \
         btn_Y.png btn_plus.png; do
  cp "$REPO/port/launcher/$f" "$ROMFS/launcher/"
done
cp "$WORK"/uhexen2/gamecode/patch111/patchdat/data1/*.xd3 "$ROMFS/patchdat/data1/"
VERSION=$(cat "$HERE/VERSION")
"$DEVKITPRO/tools/bin/nacptool" --create "oUnZe Hexen II" "uHexen2 team / ounze port" "$VERSION" "$BUILD/hexen2.nacp"
DEST=$OUT/switch/hexen2
mkdir -p "$DEST/licenses"
"$DEVKITPRO/tools/bin/elf2nro" "$ELF" "$DEST/hexen2.nro" --icon="$HERE/icon.jpg" --nacp="$BUILD/hexen2.nacp" --romfsdir="$ROMFS"
cp "$HERE/README-SD.txt" "$DEST/"
cp "$WORK/uhexen2/docs/COPYING" "$DEST/licenses/GPL-2.0-uHexen2.txt"
cp "$REPO/LICENSE" "$DEST/licenses/GPL-3.0-oUnZeDoom.txt"
cp "$HERE/CREDITS.md" "$DEST/licenses/CREDITS.md"
cp "$REPO"/port/launcher/OFL-*.txt "$DEST/licenses/"
cp "$WORK/stb/LICENSE" "$DEST/licenses/stb-LICENSE.txt"
ls -la "$DEST/hexen2.nro" "$ELF"
aarch64-none-elf-size "$ELF" || true
