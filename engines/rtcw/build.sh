#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# build.sh [switch2|switch1] [clean] - builds ounze-rtcw (iortcw single player) on the PC, in devkitPro's MSYS2.
# Work folder: E:\UZDoom\ounze\rtcw (this branch is cloned into src/repo by the queue job). Result:
#   switch2: E:\UZDoom\ounze\rtcw\sd\switch\rtcw\    switch1: E:\UZDoom\ounze\rtcw\sd1\switch\rtcw\
# Steps: iortcw at its pinned commit -> patches/apply.py + overlay/ -> (Switch 2) SDL2 for libounce -> the game modules
# as static libraries -> tools/isolate_module.sh -> the program -> NRO and the SD card folder.
TARGET=${1:-switch2}
E=${RTCW_WORK:-/e/UZDoom/ounze/rtcw}
P=$(cd "$(dirname "$0")" && pwd)
IORTCW_PIN=$(sed -n 's/^iortcw *//p' "$P/UPSTREAM.txt")
SDL_PIN=$(sed -n 's/^sdl *//p' "$P/UPSTREAM.txt")
if [ "$TARGET" = switch2 ]; then
  source /opt/devkitpro/switch2vars.sh
  TC=/opt/devkitpro/libounce/cmake/Switch2.cmake
  SDOUT=$E/sd/switch/rtcw
  ICON=$DEVKITPRO/libounce/default_icon.jpg
else
  source /opt/devkitpro/switchvars.sh
  TC=$DEVKITPRO/cmake/Switch.cmake
  SDOUT=$E/sd1/switch/rtcw
  ICON=$DEVKITPRO/libnx/default_icon.jpg
fi
B=$E/build/$TARGET; L=$E/logs/$TARGET; S=$E/src
mkdir -p "$B" "$L" "$S"
for a in "$@"; do [ "$a" = clean ] && rm -rf "$B"/*; done
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1 (log: $2)"; grep -E "error|Error|FAILED|undefined|multiple definition" "$2" | grep -v "Werror\|error_\|errors\.c\|-Wno-error" | head -60; exit 2; }
COMMON="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5"

# A shallow copy of one commit of a GitHub repository.
fetch_pin() {   # $1 url, $2 commit, $3 folder
  if [ "$(git -C "$3" rev-parse HEAD 2>/dev/null)" != "$2" ]; then
    rm -rf "$3"; mkdir -p "$3"
    git -C "$3" init -q && git -C "$3" remote add origin "$1" &&
      git -C "$3" fetch -q --depth 1 origin "$2" && git -C "$3" checkout -q FETCH_HEAD || { echo "cannot fetch $1 $2"; exit 1; }
  fi
}

step "iortcw $IORTCW_PIN"
fetch_pin https://github.com/iortcw/iortcw.git "$IORTCW_PIN" "$S/iortcw"
# A fresh patched copy in stage/, then only the files that changed go to the build tree (sp/), so a job rebuilds only
# what its changes touch.
rm -rf "$S/stage" && mkdir -p "$S/stage"
git -C "$S/iortcw" archive HEAD SP | tar -x -C "$S/stage" || exit 1
python3 "$P/patches/apply.py" "$S/stage" > "$L/apply.log" || { cat "$L/apply.log"; exit 1; }
tail -1 "$L/apply.log"
cp -r "$P/overlay/code/." "$S/stage/SP/code/"
python3 - "$S/stage" "$S/sp" <<'EOF'
import os, sys, shutil, filecmp
src, dst = sys.argv[1], sys.argv[2]
n = 0
for root, dirs, files in os.walk(src):
    rel = os.path.relpath(root, src)
    os.makedirs(os.path.join(dst, rel), exist_ok=True)
    for f in files:
        a, b = os.path.join(root, f), os.path.join(dst, rel, f)
        if not os.path.exists(b) or not filecmp.cmp(a, b, shallow=False):
            shutil.copyfile(a, b); n += 1
print(f"{n} files updated in the build tree")
EOF
IORTCW=$S/sp

if [ "$TARGET" = switch2 ]; then
  step "SDL2 for Switch 2 ($SDL_PIN)"
  fetch_pin https://github.com/devkitPro/SDL.git "$SDL_PIN" "$S/sdl2"
  python3 "$P/sdl/apply_sdl.py" "$S/sdl2" > "$L/apply_sdl.log"; tail -1 "$L/apply_sdl.log" | grep -q ALL_OK || { cat "$L/apply_sdl.log"; exit 1; }
  SDL_V="$SDL_PIN 1"
  if [ "$(cat "$B/.sdl" 2>/dev/null)" != "$SDL_V" ] || [ ! -f "$B/sdl-install/lib/libSDL2.a" ]; then
    rm -rf "$B/sdl" "$B/sdl-install"
    cmake -S "$S/sdl2" -B "$B/sdl" $COMMON -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_PTHREADS=ON \
      -DSDL_PTHREADS_SEM=ON -DSDL_OFFSCREEN=OFF -DSDL_DUMMYVIDEO=OFF -DCMAKE_INSTALL_PREFIX="$B/sdl-install" \
      > "$L/sdl.cfg" 2>&1 || fail "SDL configure" "$L/sdl.cfg"
    ninja -C "$B/sdl" install > "$L/sdl.log" 2>&1 || fail "SDL build" "$L/sdl.log"
    echo "$SDL_V" > "$B/.sdl"
  else
    # Patched files (apply_sdl.py) newer than the library are rebuilt.
    ninja -C "$B/sdl" install > "$L/sdl.log" 2>&1 || fail "SDL build" "$L/sdl.log"
  fi
  SDL_INC=$B/sdl-install/include/SDL2
  SDL_LIBS="$B/sdl-install/lib/libSDL2.a"
  # OunceVK's libEGL.a: EGL, OpenGL and OpenGL ES (Mesa's Zink on NVK) with the driver in it.
  GL_LIBS="-L$DEVKITPRO/portlibs/switch2/lib;-lEGL;-lnx;-lm"
else
  step "SDL2 and Mesa for Switch (devkitPro's packages)"
  PKGC=$DEVKITPRO/portlibs/switch/bin/aarch64-none-elf-pkg-config
  SDL_INC=$DEVKITPRO/portlibs/switch/include/SDL2
  SDL_LIBS=$($PKGC --static --libs sdl2 | tr ' ' ';')
  [ -n "$SDL_LIBS" ] || { echo "switch-sdl2 is missing (pacman -S switch-sdl2)"; exit 1; }
  GL_LIBS=$( ($PKGC --static --libs egl glesv2 2>/dev/null || echo "-lEGL -lglapi -ldrm_nouveau") | tr ' ' ';');
  GL_LIBS="$GL_LIBS;-lnx;-lm"
fi
echo "SDL: $SDL_LIBS"; echo "GL: $GL_LIBS"

step "game modules"
if [ ! -f "$B/modules/build.ninja" ]; then
  cmake -S "$P" -B "$B/modules" $COMMON -DSTAGE=modules -DIORTCW="$IORTCW" > "$L/modules.cfg" 2>&1 || fail "modules configure" "$L/modules.cfg"
fi
ninja -C "$B/modules" -k 0 > "$L/modules.log" 2>&1 || fail "modules" "$L/modules.log"
for m in qagame cgame ui; do
  if [ ! -f "$B/core_$m.o" ] || [ "$B/modules/librtcw_$m.a" -nt "$B/core_$m.o" ]; then
    bash "$P/tools/isolate_module.sh" $m "$B/modules/librtcw_$m.a" "$B/core_$m.o" "$P/tools/module_sections.ld" \
      aarch64-none-elf-gcc aarch64-none-elf-objcopy aarch64-none-elf-nm || exit 3
    echo "  needs from outside: $(tr '\n' ' ' < "$B/core_$m.o.undef")"
  fi
done

step "engine"
if [ ! -f "$B/engine/build.ninja" ] || [ "$P/CMakeLists.txt" -nt "$B/engine/build.ninja" ]; then
  cmake -S "$P" -B "$B/engine" $COMMON -DSTAGE=engine -DIORTCW="$IORTCW" -DRTCW_TARGET=$TARGET \
    -DSDL2_INCLUDE_DIR="$SDL_INC" "-DSDL2_LIBS=$SDL_LIBS" "-DGL_LIBS=$GL_LIBS" \
    "-DMODULE_OBJECTS=$B/core_qagame.o;$B/core_cgame.o;$B/core_ui.o" > "$L/engine.cfg" 2>&1 || fail "engine configure" "$L/engine.cfg"
fi
ninja -C "$B/engine" -k 0 > "$L/engine.log" 2>&1 || fail "engine" "$L/engine.log"
ELF=$B/engine/rtcw.elf
ls -la "$ELF"

step "NRO and SD folder"
mkdir -p "$SDOUT/licenses" "$SDOUT/main"
$DEVKITPRO/tools/bin/nacptool --create "ounze-rtcw" "iortcw team; Switch port: oUnZe" "1.51c" "$B/rtcw.nacp" || exit 6
$DEVKITPRO/tools/bin/elf2nro "$ELF" "$SDOUT/rtcw.nro" --icon="$ICON" --nacp="$B/rtcw.nacp" || exit 6
cp "$P/sd/README-SD.txt" "$SDOUT/README.txt"
cp "$P/sd/PUT-GAME-FILES-HERE.txt" "$SDOUT/main/"
cp "$S/iortcw/SP/COPYING.txt" "$SDOUT/licenses/iortcw-COPYING-GPL-3.0.txt"
cp "$S/iortcw/LICENCE.md" "$SDOUT/licenses/iortcw-LICENCE.md" 2>/dev/null
cp "$P/CREDITS.txt" "$SDOUT/licenses/CREDITS.txt"
# SDL (zlib licence; on Switch devkitPro's build of the same source), libnx/libounce (ISC), Mesa/OunceVK (MIT),
# FreeType (FTL, the launcher's text; iortcw's copy carries no licence file, so it is fetched).
cp "$S/sdl2/LICENSE.txt" "$SDOUT/licenses/SDL2-zlib.txt" 2>/dev/null
if [ "$TARGET" = switch2 ]; then
  cp /opt/devkitpro/libounce/licenses/*.txt "$SDOUT/licenses/" 2>/dev/null
  cp $DEVKITPRO/portlibs/switch2/share/licenses/ouncevk/* "$SDOUT/licenses/" 2>/dev/null
  rm -f "$SDOUT/licenses/README.md"
else
  cp /opt/devkitpro/libounce/licenses/libnx-ISC.txt "$SDOUT/licenses/" 2>/dev/null
  cp $DEVKITPRO/portlibs/switch2/share/licenses/ouncevk/mesa-license.rst "$SDOUT/licenses/" 2>/dev/null
fi
[ -f "$S/FTL.TXT" ] || curl -fsSL -o "$S/FTL.TXT" https://raw.githubusercontent.com/freetype/freetype/VER-2-9/docs/FTL.TXT || rm -f "$S/FTL.TXT"
cp "$S/FTL.TXT" "$SDOUT/licenses/FreeType-FTL.txt" 2>/dev/null
ls -la "$SDOUT" "$SDOUT/rtcw.nro"
md5sum "$SDOUT/rtcw.nro"
echo "BUILD_OK $TARGET"
