#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Fetches, patches, builds and packages Raze for Switch 2 (default) or Switch (TARGET=switch1).
# Runs in devkitPro's MSYS2 on Windows (the oUnZe build queue) or on Linux with devkitPro.
# Usage: [TARGET=switch1] build.sh [configure] [clean] [nopackage]
# Every step is incremental: sources, host tools, OpenAL and the build tree are kept between runs.
set -o pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)            # engines/raze in our repository
BASE=${BASE:-$HERE/../../work/raze}                                # work area: sources, build trees, result
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}

# Pinned upstream sources. The patches are written against exactly these.
RAZE_URL=https://github.com/ZDoom/Raze
RAZE_COMMIT=fa99ac62924d5b2cbb67f46b932bd6acf8952b63      # 2026-11-01, "Fix lost camera input at low frame rates (#1213)"
UZDOOM_URL=https://github.com/UZDoom/uzdoom               # only for its vendored ZMusic 1.3.0
UZDOOM_COMMIT=f7b7f0cf83c31f1d8a5ea4c183612077518fa9d1    # the commit oUnZeDoom is built from
OPENAL_URL=https://github.com/kcat/openal-soft
OPENAL_TAG=1.24.3

TARGET=${TARGET:-switch2}
case "$TARGET" in
  switch2) TOOLCHAIN=$DEVKITPRO/libounce/cmake/Switch2.cmake; VARS=$DEVKITPRO/switch2vars.sh; SFX=""; SD=$BASE/sd ;;
  switch1) TOOLCHAIN=$DEVKITPRO/cmake/Switch.cmake; VARS=$DEVKITPRO/switchvars.sh; SFX="-switch1"; SD=$BASE/sd1 ;;
  *) echo "TARGET must be switch2 or switch1"; exit 1 ;;
esac
WORK=$BASE/work; SRC=$WORK/raze; ZM=$WORK/uzdoom-zmusic; OAL=$WORK/openal-soft
BUILD=$BASE/build/raze$SFX; HOST=$BASE/build/host; OALB=$BASE/build/openal$SFX; OALP=$BASE/build/openal-install$SFX
LOGS=$BASE/logs; DEST=$SD/switch/raze
mkdir -p "$WORK" "$LOGS" "$BASE/build"
winpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
step() { echo "== $(date +%H:%M:%S) $*"; }

# ------------------------------------------------------------------ sources
if [ ! -d "$SRC/.git" ]; then
  step "Raze $RAZE_COMMIT"
  git init -q "$SRC" && git -C "$SRC" remote add origin "$RAZE_URL"
  git -C "$SRC" fetch -q --depth 1 origin "$RAZE_COMMIT" || exit 10
  git -C "$SRC" -c advice.detachedHead=false checkout -q FETCH_HEAD || exit 10
fi
[ "$(git -C "$SRC" rev-parse HEAD)" = "$RAZE_COMMIT" ] || { echo "work/raze is not at $RAZE_COMMIT"; exit 10; }
if [ ! -f "$ZM/libraries/ZMusic/CMakeLists.txt" ]; then
  step "ZMusic from UZDoom $UZDOOM_COMMIT"
  rm -rf "$ZM"; git init -q "$ZM" && git -C "$ZM" remote add origin "$UZDOOM_URL"
  git -C "$ZM" sparse-checkout set libraries/ZMusic || exit 11
  git -C "$ZM" fetch -q --depth 1 --filter=blob:none origin "$UZDOOM_COMMIT" || git -C "$ZM" fetch -q --depth 1 origin "$UZDOOM_COMMIT" || exit 11
  git -C "$ZM" -c advice.detachedHead=false checkout -q FETCH_HEAD || exit 11
fi
if [ ! -d "$SRC/libraries/ZMusic" ]; then cp -r "$ZM/libraries/ZMusic" "$SRC/libraries/ZMusic" || exit 11; fi
# A pristine copy (a git worktree of the same commit) that apply.py patches from, so the build tree only changes
# where the patches change.
PRIS=$WORK/raze-pristine
if [ ! -f "$PRIS/CMakeLists.txt" ]; then
  rm -rf "$PRIS"; git -C "$SRC" worktree prune
  git -C "$SRC" worktree add -q --detach "$PRIS" "$RAZE_COMMIT" || exit 10
fi
if [ ! -d "$PRIS/libraries/ZMusic" ]; then cp -r "$ZM/libraries/ZMusic" "$PRIS/libraries/ZMusic" || exit 11; fi
if [ ! -d "$OAL/.git" ]; then
  step "OpenAL Soft $OPENAL_TAG"
  git clone -q --depth 1 --branch "$OPENAL_TAG" "$OPENAL_URL" "$OAL" || exit 12
fi

# ------------------------------------------------------------------ host tools (lemon, zipdir; re2c from MSYS2)
if [ ! -f "$HOST/ImportExecutables.cmake" ]; then
  step "Host tools"
  ( unset CC CXX CFLAGS CXXFLAGS LDFLAGS CPPFLAGS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR
    PATH=/usr/bin:$PATH
    cmake -S "$HERE/host" -B "$HOST" -G Ninja -DRAZE_SRC="$SRC" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_COMPILER=/usr/bin/gcc -DCMAKE_CXX_COMPILER=/usr/bin/g++ > "$LOGS/host.log" 2>&1 &&
    ninja -C "$HOST" lemon zipdir >> "$LOGS/host.log" 2>&1 ) || { tail -40 "$LOGS/host.log"; exit 13; }
  EXE=""; command -v cygpath >/dev/null 2>&1 && EXE=.exe
  RE2C=$(command -v re2c); [ -n "$RE2C" ] || { echo "re2c not found (pacman -S re2c)"; exit 13; }
  [ -n "$EXE" ] && [[ "$RE2C" != *.exe ]] && RE2C=$RE2C.exe
  cp "$SRC/tools/lemon/lempar.c" "$HOST/"
  cat > "$HOST/ImportExecutables.cmake" <<CMAKE
add_executable(lemon IMPORTED)
set_property(TARGET lemon PROPERTY IMPORTED_LOCATION "$(winpath "$HOST/lemon$EXE")")
add_executable(re2c IMPORTED)
set_property(TARGET re2c PROPERTY IMPORTED_LOCATION "$(winpath "$RE2C")")
add_executable(zipdir IMPORTED)
set_property(TARGET zipdir PROPERTY IMPORTED_LOCATION "$(winpath "$HOST/zipdir$EXE")")
CMAKE
  cat "$HOST/ImportExecutables.cmake"
fi

source "$VARS"

# ------------------------------------------------------------------ OpenAL Soft with our audout backend
if [ ! -f "$OALP/lib/libopenal.a" ]; then
  step "OpenAL Soft ($TARGET)"
  python3 "$HERE/openal/apply_openal.py" "$OAL" || exit 14
  cmake -S "$OAL" -B "$OALB" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$OALP" \
    -DLIBTYPE=STATIC -DALSOFT_UTILS=OFF -DALSOFT_EXAMPLES=OFF -DALSOFT_TESTS=OFF \
    -DALSOFT_DLOPEN=OFF -DALSOFT_RTKIT=OFF -DALSOFT_EAX=OFF -DALSOFT_INSTALL_CONFIG=OFF \
    -DALSOFT_INSTALL_HRTF_DATA=OFF -DALSOFT_INSTALL_AMBDEC_PRESETS=OFF -DALSOFT_INSTALL_EXAMPLES=OFF \
    -DALSOFT_INSTALL_UTILS=OFF -DALSOFT_BACKEND_WAVE=OFF -DALSOFT_BACKEND_SDL2=OFF -DALSOFT_BACKEND_SDL3=OFF \
    -DALSOFT_BACKEND_PORTAUDIO=OFF -DALSOFT_BACKEND_PIPEWIRE=OFF -DALSOFT_BACKEND_PULSEAUDIO=OFF \
    -DALSOFT_BACKEND_ALSA=OFF -DALSOFT_BACKEND_OSS=OFF -DALSOFT_BACKEND_JACK=OFF -DALSOFT_BACKEND_SNDIO=OFF \
    -DALSOFT_BACKEND_SOLARIS=OFF -DALSOFT_BACKEND_OPENSL=OFF -DALSOFT_BACKEND_OBOE=OFF > "$LOGS/openal$SFX.log" 2>&1 &&
  ninja -C "$OALB" >> "$LOGS/openal$SFX.log" 2>&1 && ninja -C "$OALB" install >> "$LOGS/openal$SFX.log" 2>&1 ||
    { grep -E "error|FAILED" "$LOGS/openal$SFX.log" | head -30; exit 14; }
  ls -la "$OALP/lib/libopenal.a"
fi

# ------------------------------------------------------------------ patches
step "Patching $SRC"
python3 "$HERE/patches/apply.py" "$SRC" "$PRIS" > "$LOGS/apply.log" 2>&1
grep -E "FAILED|Error|Traceback" "$LOGS/apply.log"; tail -1 "$LOGS/apply.log"
grep -q ALL_OK "$LOGS/apply.log" || exit 15
for a in "$@"; do [ "$a" = clean ] && rm -rf "$BUILD"; done

# ------------------------------------------------------------------ graphics libraries
mkdir -p "$BUILD/nx2libs"
[ -f "$BUILD/nx2libs/libdl.a" ] || aarch64-none-elf-ar rc "$BUILD/nx2libs/libdl.a"
GFX=()
if [ "$TARGET" = switch2 ]; then
  # OunceVK exports vkGetInstanceProcAddr and the whole vk* API, which would clash with volk. A copy keeps only
  # ounce_vkGetInstanceProcAddr visible; volk loads the rest through it (same as oUnZeDoom's build.sh).
  VK=$DEVKITPRO/portlibs/switch2/lib/libouncevk.a
  if [ ! -f "$BUILD/nx2libs/libvulkan_nx.a" ] || [ "$VK" -nt "$BUILD/nx2libs/libvulkan_nx.a" ]; then
    aarch64-none-elf-objcopy --redefine-sym vkGetInstanceProcAddr=ounce_vkGetInstanceProcAddr "$VK" "$BUILD/nx2libs/tmp.a" &&
    aarch64-none-elf-objcopy -w -L 'vk*' "$BUILD/nx2libs/tmp.a" "$BUILD/nx2libs/libvulkan_nx.a" &&
    rm -f "$BUILD/nx2libs/tmp.a" || exit 16
  fi
  GFX=(-DHAVE_VULKAN=ON)
else
  # Switch: OpenGL through devkitPro's switch-mesa (EGL). Vulkan through Mesa's NVK is not used in this port.
  PKGC="$DEVKITPRO/portlibs/switch/bin/aarch64-none-elf-pkg-config"
  GL_LIBS=$("$PKGC" --libs --static egl gl 2>/dev/null || "$PKGC" --libs --static egl) ||
    { echo "Mesa (EGL/OpenGL) for Switch is missing: pacman -S switch-mesa"; exit 16; }
  GFX=(-DHAVE_VULKAN=OFF -DNX_HAVE_EGL=ON "-DNX_GFX_LIBS=$(echo $GL_LIBS | tr ' ' ';')")
fi

# Windows refuses the very long link command line: link through a response file there.
LAUNCHER=()
command -v cygpath >/dev/null 2>&1 && LAUNCHER=(-DCMAKE_CXX_LINKER_LAUNCHER="$HERE/scripts/rsplink.sh")

if [ ! -f "$BUILD/build.ninja" ] || [[ " $* " == *" configure "* ]]; then
  step "Configuring ($TARGET)"
  cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
    -DCMAKE_BUILD_TYPE=Release -DFORCE_CROSSCOMPILE=ON \
    -DIMPORT_EXECUTABLES="$HOST/ImportExecutables.cmake" \
    "${GFX[@]}" -DHAVE_GLES2=OFF -DDYN_OPENAL=OFF -DNO_OPENAL=OFF -DNO_GTK=ON \
    -DOPENAL_INCLUDE_DIR="$OALP/include/AL" -DOPENAL_LIBRARY="$OALP/lib/libopenal.a" \
    -DPK3_QUIET_ZIPDIR=ON -DFORCE_INTERNAL_BZIP2=ON "${LAUNCHER[@]}" > "$LOGS/configure$SFX.log" 2>&1 ||
    { tail -60 "$LOGS/configure$SFX.log"; exit 17; }
  tail -3 "$LOGS/configure$SFX.log"
fi

step "Building (log: $LOGS/ninja$SFX.log)"
ninja -C "$BUILD" -k 0 -j"${JOBS:-$(nproc)}" raze raze_pk3 > "$LOGS/ninja$SFX.log" 2>&1; rc=$?
grep -E "^FAILED|error:|undefined reference|multiple definition" "$LOGS/ninja$SFX.log" | head -300 > "$LOGS/errors$SFX.txt"
echo "errors: $(grep -c 'error:' "$LOGS/errors$SFX.txt")  failed: $(grep -c '^FAILED' "$LOGS/ninja$SFX.log")  undefined: $(grep -c 'undefined reference' "$LOGS/ninja$SFX.log")"
tail -3 "$LOGS/ninja$SFX.log"
if [ $rc != 0 ]; then head -120 "$LOGS/errors$SFX.txt"; echo "Build failed, see $LOGS/ninja$SFX.log"; exit 18; fi
for a in "$@"; do [ "$a" = nopackage ] && exit 0; done

ELF=$(ls -t "$BUILD/raze.elf" "$BUILD/raze" 2>/dev/null | head -1)
[ -n "$ELF" ] || { echo "No executable was produced."; exit 19; }

# ------------------------------------------------------------------ package
step "Packaging $ELF"
ROMFS=$BUILD/romfs
rm -rf "$ROMFS" && mkdir -p "$ROMFS/soundfonts" "$ROMFS/launcher" "$DEST"
cp "$BUILD"/*.pk3 "$ROMFS/" || exit 19                        # raze.pk3 (engine resources built from wadsrc)
cp "$SRC"/soundfont/*.sf2 "$ROMFS/soundfonts/"              # Raze's own soundfont (raze.sf2)
cp "$HERE"/launcher/* "$ROMFS/launcher/"                    # launcher art and fonts (OFL texts included)
cp "$SRC/wadsrc/static/engine/grpinfo.txt" "$ROMFS/launcher/grpinfo.txt"   # game detection table for the launcher
cp "$HERE"/data/*.grpinfo "$ROMFS/launcher/" 2>/dev/null   # extra add-on entries (Marrow, Death Wish)
VERSION=$(cat "$HERE/VERSION" 2>/dev/null || echo 0.1.0)
"$DEVKITPRO/tools/bin/nacptool" --create "oUnZe Raze" "Raze team / Switch port" "$VERSION" "$BUILD/raze.nacp"
"$DEVKITPRO/tools/bin/elf2nro" "$ELF" "$DEST/raze.nro" --icon="$HERE/icon.jpg" --nacp="$BUILD/raze.nacp" --romfsdir="$ROMFS" || exit 20
mkdir -p "$DEST/licenses" "$DEST/games" "$DEST/mods"
cp "$HERE"/licenses/* "$DEST/licenses/"
cp "$SRC/package/common/gpl-2.0.txt" "$DEST/licenses/" 2>/dev/null
cp "$HERE/README-SD.txt" "$DEST/" 2>/dev/null
ls -la "$DEST" "$DEST/raze.nro"
