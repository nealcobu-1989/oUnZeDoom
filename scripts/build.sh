#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Patches, configures, builds and packages oUnZeDoom.
# Usage: [TARGET=switch1] build.sh [configure] [clean]
# Result: out/switch/uzdoom/uzdoom.nro (Switch 2) or out/switch1/switch/uzdoom/uzdoom.nro (Switch)
source "$(dirname "$0")/common.sh"
source "$TARGET_VARS"
[ -f "$OPENAL_PREFIX/lib/libopenal.a" ] || { echo "Build OpenAL first: scripts/build-openal.sh"; exit 1; }
[ -f "$HOST/ImportExecutables.cmake" ] || { echo "Build the host tools first: scripts/build-host-tools.sh"; exit 1; }

echo "== Patching $SRC"
python3 "$REPO/port/patches/apply.py" "$SRC" > "$LOGS/apply.log" || { cat "$LOGS/apply.log"; exit 1; }
tail -1 "$LOGS/apply.log"
for a in "$@"; do [ "$a" = clean ] && rm -rf "$BUILD"; done

# libdl does not exist on the console: an empty archive satisfies the link line.
mkdir -p "$BUILD/nx2libs"
[ -f "$BUILD/nx2libs/libdl.a" ] || aarch64-none-elf-ar rc "$BUILD/nx2libs/libdl.a"
# Graphics libraries.
# Switch 2: OunceVK. It exports vkGetInstanceProcAddr and the whole vk* API, which would clash with volk (UZDoom's
# Vulkan loader). A copy keeps only ounce_vkGetInstanceProcAddr visible; volk loads the rest through it.
# Switch: Mesa's EGL and OpenGL; Vulkan too when Mesa's NVK (libvulkan.a) is installed, unless NX_VULKAN=off.
vk_copy() {   # $1 = the driver's static library
  [ -f "$BUILD/nx2libs/libvulkan_nx.a" ] && [ "$BUILD/nx2libs/libvulkan_nx.a" -nt "$1" ] && return 0
  aarch64-none-elf-objcopy --redefine-sym vkGetInstanceProcAddr=ounce_vkGetInstanceProcAddr "$1" "$BUILD/nx2libs/tmp.a" &&
  aarch64-none-elf-objcopy -w -L 'vk*' "$BUILD/nx2libs/tmp.a" "$BUILD/nx2libs/libvulkan_nx.a" &&
  rm -f "$BUILD/nx2libs/tmp.a"
}
GFX=()
if [ "$TARGET" = switch2 ]; then
  vk_copy "$DEVKITPRO/portlibs/switch2/lib/libouncevk.a" || exit 3
  GFX=(-DHAVE_VULKAN=ON)
else
  # Mesa for the original Switch. With the Mesa Switch SDK (danfromtico/mesa-switch, built by the CI workflow on the
  # ci-mesa-sdk branch) unzipped into its own prefix, OpenGL and Vulkan (NVK) both come from it. Without it, OpenGL
  # comes from devkitPro's switch-mesa. NX_VULKAN=off forces the latter.
  MESA_SDK=${MESA_SDK:-$DEVKITPRO/portlibs/switch-mesa-sdk}
  PORTLIBS=$DEVKITPRO/portlibs/switch
  if [ -f "$MESA_SDK/lib/libvulkan.a" ] && [ "${NX_VULKAN:-auto}" != off ]; then
    # Linked as it comes (as RDoom NX / UZDoom NX2 patch 0015 do): no objcopy, since its libEGL calls the vk*
    # functions of libvulkan.a directly (Zink); volk's own names get a prefix instead (apply.py, s1vk-volkprefix).
    # The archives depend on each other and on libnx, hence the group. Library list from the SDK's .pc files.
    # Full paths: the toolchain's -L portlibs/switch comes first on the link line and would pick devkitPro's older
    # libEGL.a (switch-mesa 20.1, which needs libdrm_nouveau) for a plain -lEGL.
    SDKL=""
    for l in EGL GL glapi mesa_util_c11 blake3 mesa_util mesa_util_simd vulkan; do SDKL="$SDKL $MESA_SDK/lib/lib$l.a"; done
    # libEGL.a carries Zink and with it a copy of Mesa's Vulkan runtime, which libvulkan.a has too (the same code from
    # the same build): the linker keeps the first copy, as GZDoom-NX-Modern does.
    GROUP="-Wl,--allow-multiple-definition -Wl,--start-group$SDKL -lexpat -lelf -lzstd -lz -lstdc++ -lm -lnx -Wl,--end-group"
    GROUP="$GROUP -Wl,-u,vk_icdGetInstanceProcAddr -Wl,-u,vk_icdNegotiateLoaderICDInterfaceVersion"
    # The SDK's EGL/GL headers come before the older ones of devkitPro's switch-mesa in portlibs/switch.
    GFX=(-DHAVE_VULKAN=ON -DNX_HAVE_EGL=ON "-DNX_GFX_LIBS=$(echo $GROUP | tr ' ' ';')" "-DNX_EXTRA_INCLUDE=$MESA_SDK/include")
    echo "== Switch: OpenGL and Vulkan from the Mesa SDK at $MESA_SDK"
  else
    PKGC="$PORTLIBS/bin/aarch64-none-elf-pkg-config"
    GL_LIBS=$("$PKGC" --libs --static egl gl 2>/dev/null || "$PKGC" --libs --static egl) ||
      { echo "Mesa (EGL/OpenGL) for Switch is missing: install switch-mesa, see BUILDING.md"; exit 3; }
    GFX=(-DHAVE_VULKAN=OFF -DNX_HAVE_EGL=ON "-DNX_GFX_LIBS=$(echo $GL_LIBS | tr ' ' ';')")
    echo "== Switch: OpenGL from devkitPro's switch-mesa (no Mesa SDK at $MESA_SDK)"
  fi
fi

# Windows refuses the very long link command line: link through a response file there.
LAUNCHER=()
command -v cygpath >/dev/null 2>&1 && LAUNCHER=(-DCMAKE_CXX_LINKER_LAUNCHER="$REPO/scripts/rsplink.sh")

if [ ! -f "$BUILD/build.ninja" ] || [[ " $* " == *" configure "* ]]; then
  cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
    -DCMAKE_BUILD_TYPE=Release -DFORCE_CROSSCOMPILE=ON \
    -DIMPORT_EXECUTABLES="$HOST/ImportExecutables.cmake" \
    "${GFX[@]}" -DHAVE_GLES2=OFF -DDYN_OPENAL=OFF -DNO_OPENAL=OFF -DUSE_PCH=OFF \
    -DOPENAL_INCLUDE_DIR="$OPENAL_PREFIX/include/AL" -DOPENAL_LIBRARY="$OPENAL_PREFIX/lib/libopenal.a" \
    -DSEND_ANON_STATS=OFF -DPK3_QUIET_ZIPDIR=ON "${LAUNCHER[@]}" || exit 2
fi

echo "== Building (log: $LOGS/ninja.log)"
ninja -C "$BUILD" -j"${JOBS:-$(nproc)}" zdoom > "$LOGS/ninja.log" 2>&1; rc=$?
tail -2 "$LOGS/ninja.log"
if [ $rc != 0 ]; then
  grep -E "^FAILED|error:|undefined reference" "$LOGS/ninja.log" | head -60
  echo "Build failed, see $LOGS/ninja.log"; exit 4
fi
ELF=$(ls -t "$BUILD/uzdoom.elf" "$BUILD/uzdoom" 2>/dev/null | head -1)
[ -n "$ELF" ] || { echo "No executable was produced."; exit 4; }

echo "== Packaging $ELF"
ROMFS=$BUILD/romfs; DEST=$OUT_DIR/switch/uzdoom
rm -rf "$ROMFS" && mkdir -p "$ROMFS/soundfonts" "$ROMFS/launcher" "$DEST"
cp "$BUILD"/*.pk3 "$ROMFS/"                      # engine resources built from wadsrc*
cp "$SRC"/soundfont/*.sf2 "$ROMFS/soundfonts/"   # FluidSynth soundfont shipped with UZDoom
cp -r "$SRC/fm_banks" "$ROMFS/"                  # OPL/OPN banks shipped with UZDoom
cp "$REPO"/port/launcher/* "$ROMFS/launcher/"    # launcher art and fonts (OFL texts included)
"$DEVKITPRO/tools/bin/nacptool" --create "oUnZeDoom" "${NACP_AUTHOR:-UZDoom Team / ${TARGET/switch/Switch } port}" "$PORT_VERSION" "$BUILD/uzdoom.nacp"
"$DEVKITPRO/tools/bin/elf2nro" "$ELF" "$DEST/uzdoom.nro" --icon="$REPO/port/icon.jpg" --nacp="$BUILD/uzdoom.nacp" --romfsdir="$ROMFS"
ls -la "$DEST/uzdoom.nro"
