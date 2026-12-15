#!/bin/bash
# build_nx2.sh [clean] [sdl] [hlsdk] - oUnZe Half-Life for Switch 2: Xash3D FWGS + hlsdk-portable (Half-Life,
# Opposing Force, Blue Shift) in one statically linked NRO. Runs in devkitPro's MSYS2 on the PC (the build queue).
# Works in /e/UZDoom/ounze/halflife (E:\UZDoom\ounze\halflife):
#   src/repo      this port (the job clones branch engine/halflife there)
#   src/xash3d    Xash3D FWGS at pins.sh's commit, patched (patches/patch_xash.py)
#   src/hlsdk-*   hlsdk-portable, one tree per game
#   src/sdl2      SDL 2.28 for Switch (devkitPro's switch-sdl), from the PokeDaisy port, patched for Switch 2
#   build/        build trees (kept between jobs), logs/  logs
#   sd/switch/halflife/   the folder that goes to the SD card
# Steps: SDL2 -> engine and its modules as static archives (waf) -> game code (CMake, static) -> tools/xmod.py
# isolates every module -> one link with the front end (nx/) -> NRO.
source /opt/devkitpro/switch2vars.sh
export PATH=$DEVKITPRO/tools/bin:$DEVKITPRO/devkitA64/bin:$PATH
H=/e/UZDoom/ounze/halflife
R=$H/src/repo/engines/halflife
. $R/pins.sh
SRC=$H/src; B=$H/build; L=$H/logs; X=$SRC/xash3d; M=$B/modules
SD=$H/sd/switch/halflife
mkdir -p $SRC $B $L $M
P=aarch64-none-elf-
export READELF=${P}readelf OBJCOPY=${P}objcopy NM=${P}nm
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1"; [ -f "$2" ] && grep -E "error|Error|FAILED|undefined|cannot find|not found|multiple definition" "$2" | grep -v "Werror\|error_\|errors\.c\|-Wno-error" | head -80; [ -f "$2" ] && tail -25 "$2"; exit 2; }
for a in "$@"; do [ "$a" = clean ] && rm -rf $B/*; done
mkdir -p $M
TC=/opt/devkitpro/libounce/cmake/Switch2.cmake
CM="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5"

# A git tree at an exact commit: fetched shallow, reset hard (so our patches always start from upstream).
fetch() {   # fetch URL COMMIT DIR
  local url=$1 commit=$2 dir=$3
  if [ ! -d $dir/.git ]; then
    mkdir -p $dir && git -C $dir init -q && git -C $dir remote add origin $url || return 1
  fi
  if [ "$(git -C $dir rev-parse -q --verify HEAD 2>/dev/null)" != "$commit" ]; then
    git -C $dir fetch -q --depth 1 origin $commit || return 1
  fi
  git -C $dir checkout -q -f $commit || return 1
}

step "sources"
fetch $XASH_URL $XASH_COMMIT $X > $L/fetch.log 2>&1 || fail "xash3d fetch" $L/fetch.log
for s in $XASH_SUBMODULES; do
  if [ -z "$(ls -A $X/$s 2>/dev/null)" ]; then
    git -C $X submodule update --init --depth 1 -- $s >> $L/fetch.log 2>&1 || git -C $X submodule update --init -- $s >> $L/fetch.log 2>&1 || fail "submodule $s" $L/fetch.log
  fi
done
# mainui's own submodule (miniutl).
if [ -z "$(ls -A $X/3rdparty/mainui/miniutl 2>/dev/null)" ]; then
  git -C $X/3rdparty/mainui submodule update --init --depth 1 -- miniutl >> $L/fetch.log 2>&1 || \
    git -C $X/3rdparty/mainui submodule update --init -- miniutl >> $L/fetch.log 2>&1 || fail "submodule miniutl" $L/fetch.log
fi
# Upstream state for every tracked file (submodules included), then our patches.
git -C $X submodule foreach -q 'git checkout -q -f . 2>/dev/null; true' >> $L/fetch.log 2>&1
python3 $R/patches/patch_xash.py $X > $L/patch.log 2>&1
tail -1 $L/patch.log | grep -q ALL_OK || { cat $L/patch.log; exit 3; }
for g in valve gearbox bshift; do
  case $g in valve) c=$HLSDK_VALVE ;; gearbox) c=$HLSDK_GEARBOX ;; bshift) c=$HLSDK_BSHIFT ;; esac
  fetch $HLSDK_URL $c $SRC/hlsdk-$g >> $L/fetch.log 2>&1 || fail "hlsdk $g fetch" $L/fetch.log
  if [ -z "$(ls -A $SRC/hlsdk-$g/freevgui 2>/dev/null)" ]; then
    git -C $SRC/hlsdk-$g submodule update --init --depth 1 -- freevgui >> $L/fetch.log 2>&1 || \
      git -C $SRC/hlsdk-$g submodule update --init -- freevgui >> $L/fetch.log 2>&1 || fail "hlsdk $g freevgui" $L/fetch.log
  fi
  python3 $R/patches/patch_hlsdk.py $SRC/hlsdk-$g > $L/patch-$g.log 2>&1
  tail -1 $L/patch-$g.log | grep -q ALL_OK || { cat $L/patch-$g.log; exit 3; }
done
echo "xash3d $(git -C $X rev-parse --short HEAD), hlsdk valve $(git -C $SRC/hlsdk-valve rev-parse --short HEAD) gearbox $(git -C $SRC/hlsdk-gearbox rev-parse --short HEAD) bshift $(git -C $SRC/hlsdk-bshift rev-parse --short HEAD)"

step "SDL2"
# SDL 2.28 for Switch (devkitPro's switch-sdl source), as the PokeDaisy port uses it on Switch 2: its archive there,
# unpacked here once, patched with our copy of its apply_sdl.py (audio through audout, 1080p handheld, input).
SDLS=$SRC/sdl2
if [ ! -f $SDLS/CMakeLists.txt ]; then
  tar -xzf "/e/PokeDaisy NX2/port/pd-sdl.tgz" -C $SRC || { echo "FAILED: SDL source (E:\\PokeDaisy NX2\\port\\pd-sdl.tgz)"; exit 4; }
fi
python3 $R/sdl/apply_sdl.py $SDLS | tail -1 | grep -q ALL_OK || { python3 $R/sdl/apply_sdl.py $SDLS; exit 4; }
if [ ! -f $B/sdl-install/lib/libSDL2.a ] || [[ " $* " == *" sdl "* ]]; then
  cmake -S $SDLS -B $B/sdl $CM -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_PTHREADS=ON -DSDL_PTHREADS_SEM=ON \
    -DSDL_OFFSCREEN=OFF -DSDL_DUMMYVIDEO=OFF -DCMAKE_INSTALL_PREFIX=$B/sdl-install > $L/sdl.cfg 2>&1 || fail "SDL configure" $L/sdl.cfg
  ninja -C $B/sdl install > $L/sdl.log 2>&1 || fail "SDL build" $L/sdl.log
fi

step "engine (waf)"
# Switch 2 flags come from the patched xcompile.py (XASH_NX2=1), not from switch2vars.sh's exports.
(
  unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS
  export XASH_NX2=1
  cd $X || exit 1
  CONF_V="nx2-4 $XASH_COMMIT"   # bump when a patch changes the waf configuration
  if [ "$(cat $B/xash/.nx2conf 2>/dev/null)" != "$CONF_V" ] || [ ! -f $B/xash/c4che/_cache.py ]; then
    python3 waf configure -T release --nswitch --enable-soft --enable-gles3compat --disable-werror --sdl2=$B/sdl-install \
      --skip-sdl2-sanity-check -o $B/xash > $L/waf.cfg 2>&1 || { echo "FAILED: waf configure"; tail -40 $L/waf.cfg; tail -60 $B/xash/config.log 2>/dev/null; exit 5; }
    echo "$CONF_V" > $B/xash/.nx2conf
  fi
  python3 waf build -k -o $B/xash > $L/waf.log 2>&1 || { echo "FAILED: waf build"; grep -E "error|Error" -A3 $L/waf.log | head -120; tail -30 $L/waf.log; exit 6; }
) || exit $?
XO=$B/xash
ar_of() { find $XO -name "$1" | head -1; }
ENG=$(ar_of libxash.a); FS=$(ar_of libfilesystem_stdio.a); RGL=$(ar_of libref_gl.a); RSOFT=$(ar_of libref_soft.a); MENU=$(ar_of libmenu.a)
RG3=$(ar_of libref_gles3compat.a)
for v in ENG FS RGL RG3 RSOFT MENU; do [ -f "${!v}" ] || { echo "FAILED: $v archive not built"; ls -R $XO | grep "\.a$"; exit 6; }; done
SUPPORT=$(find $XO -name 'lib*.a' ! -path "$ENG" ! -path "$FS" ! -path "$RGL" ! -path "$RG3" ! -path "$RSOFT" ! -path "$MENU" | sort)
echo "engine archives: $(echo $ENG $FS $RGL $RG3 $RSOFT $MENU | wc -w), support: $(echo $SUPPORT | wc -w)"

step "game code (hlsdk)"
for g in valve gearbox bshift; do
  # Exports keep default visibility (EXPORT), everything else is hidden: what xmod.py puts in the module's table.
  if [ ! -f $B/hl-$g/build.ninja ]; then
    CFLAGS="-fvisibility=hidden" CXXFLAGS="-fvisibility=hidden" cmake -S $SRC/hlsdk-$g -B $B/hl-$g $CM -D64BIT=ON \
      > $L/hl-$g.cfg 2>&1 || fail "hlsdk $g configure" $L/hl-$g.cfg
  fi
  ninja -C $B/hl-$g > $L/hl-$g.log 2>&1 || fail "hlsdk $g build" $L/hl-$g.log
done

step "isolate modules"
export CC=${P}gcc CXX=${P}g++
xm() { python3 $R/tools/xmod.py "$@" >> $L/xmod.log 2>&1 || fail "xmod $1" $L/xmod.log; }
: > $L/xmod.log
xm nx2fs exports $M/fs.o $M/fs_tab.c $FS $SUPPORT
xm nx2gl exports $M/gl.o $M/gl_tab.c $RGL $SUPPORT
xm nx2gles3 exports $M/gles3.o $M/gles3_tab.c $RG3 $SUPPORT
xm nx2soft exports $M/soft.o $M/soft_tab.c $RSOFT $SUPPORT
xm nx2menu exports $M/menu.o $M/menu_tab.c $MENU $SUPPORT
TABLE="{ \"filesystem\", 0, nx2fs_exports, nx2fs_funcs },
	{ \"ref_gl\", 0, nx2gl_exports, nx2gl_funcs },
	{ \"ref_gles3compat\", 0, nx2gles3_exports, nx2gles3_funcs },
	{ \"ref_soft\", 0, nx2soft_exports, nx2soft_funcs },
	{ \"menu\", 0, nx2menu_exports, nx2menu_funcs },"
DECL="extern const nx2_sym_t nx2fs_exports[], nx2fs_funcs[], nx2gl_exports[], nx2gl_funcs[], nx2gles3_exports[], nx2gles3_funcs[], nx2soft_exports[], nx2soft_funcs[], nx2menu_exports[], nx2menu_funcs[];"
for g in valve gearbox bshift; do
  # hlsdk names its archives like its libraries (hl_<platform>.a, client_<platform>.a); the rest are support (vgui...).
  SV=$(find $B/hl-$g/dlls -maxdepth 1 -name '*.a' | head -1); CL=$(find $B/hl-$g/cl_dll -maxdepth 1 -name '*.a' | head -1)
  [ -f "$SV" ] && [ -f "$CL" ] || { echo "FAILED: $g archives"; find $B/hl-$g -name '*.a'; exit 7; }
  HSUP=$(find $B/hl-$g -name '*.a' ! -path "$SV" ! -path "$CL" | sort)
  xm nx2sv_$g server $M/sv_$g.o $M/sv_${g}_tab.c $SV $HSUP
  xm nx2cl_$g exports $M/cl_$g.o $M/cl_${g}_tab.c $CL $HSUP
  TABLE="$TABLE
	{ \"server\", \"$g\", nx2sv_${g}_exports, nx2sv_${g}_funcs },
	{ \"client\", \"$g\", nx2cl_${g}_exports, nx2cl_${g}_funcs },"
  DECL="$DECL
extern const nx2_sym_t nx2sv_${g}_exports[], nx2sv_${g}_funcs[], nx2cl_${g}_exports[], nx2cl_${g}_funcs[];"
done
cat $L/xmod.log
cat > $M/nx2_modules.c <<EOF
/* Generated by build_nx2.sh: the modules linked into this program (see lib_static.c). */
#include "nx2_modules.h"
$DECL
const nx2_module_t nx2_modules[] = {
	$TABLE
	{ 0 }
};
EOF

step "link"
ARCH="-mcpu=cortex-a78c+crypto -mtp=soft -fPIC -ftls-model=local-exec"
INC="-D__SWITCH__ -D__SWITCH2__ -isystem $DEVKITPRO/libounce/include -I$DEVKITPRO/portlibs/switch2/include -I$DEVKITPRO/portlibs/switch/include -I$DEVKITPRO/portlibs/switch/include/freetype2 -I$X/engine/platform/misc -I$R/nx"
CF="$ARCH -O2 -ffunction-sections -fdata-sections $INC"
OBJ=$B/front; mkdir -p $OBJ
: > $L/link.log
for f in $R/nx/*.c $R/nx/*.cpp $M/*_tab.c $M/nx2_modules.c; do
  o=$OBJ/$(basename $f).o
  case $f in
    *.cpp) ${P}g++ $CF -std=gnu++17 -c $f -o $o >> $L/link.log 2>&1 || fail "compile $(basename $f)" $L/link.log ;;
    *.c) ${P}gcc $CF -std=gnu11 -c $f -o $o >> $L/link.log 2>&1 || fail "compile $(basename $f)" $L/link.log ;;
  esac
done
# FreeType (the launcher's text) from devkitPro's Switch portlibs, with its zlib, libpng and bzip2, as one isolated
# object: only FT_* keeps its name, so its real zlib cannot collide with the engine's bundled miniz.
FTL=$(${P}pkg-config --static --libs-only-l freetype2 2>/dev/null); [ -n "$FTL" ] || FTL="-lfreetype -lpng16 -lbz2 -lz"
FTA=""
for l in $FTL; do
  a=$DEVKITPRO/portlibs/switch/lib/lib${l#-l}.a
  [ "$l" = "-lm" ] && continue
  [ -f $a ] && FTA="$FTA $a" || echo "note: no $a"
done
echo "FreeType archives:$FTA"
set -- $FTA
xm nx2ft 'keep=^FT_' $M/freetype.o $M/freetype_tab.c "$@"
rm -f $M/freetype_tab.c
LIBDIRS="-L$DEVKITPRO/portlibs/switch2/lib -L$DEVKITPRO/portlibs/switch/lib -L$DEVKITPRO/libounce/lib"
WRAP="-Wl,--wrap=threadCreate -Wl,--wrap=threadExit -Wl,--wrap=threadClose -Wl,--wrap=pthread_create -Wl,--wrap=__nx_gpu_exit -Wl,--wrap=__nx_win_exit -Wl,--wrap=fsdevUnmountAll"
${P}g++ -specs=$DEVKITPRO/libounce/switch.specs $ARCH -o $B/halflife.elf $OBJ/*.o $M/fs.o $M/gl.o $M/gles3.o $M/soft.o $M/menu.o \
  $M/sv_valve.o $M/cl_valve.o $M/sv_gearbox.o $M/cl_gearbox.o $M/sv_bshift.o $M/cl_bshift.o \
  -Wl,--whole-archive $ENG -Wl,--no-whole-archive -Wl,--start-group $SUPPORT $B/sdl-install/lib/libSDL2.a -Wl,--end-group \
  $M/freetype.o $LIBDIRS -lEGL -lvulkan -lstdc++ -lm -lnx $WRAP -Wl,-Map,$B/halflife.map >> $L/link.log 2>&1 || fail "link" $L/link.log
ls -la $B/halflife.elf

step "NRO and SD folder"
mkdir -p $B/romfs && cp -r $R/romfs/* $B/romfs/
nacptool --create "oUnZe Half-Life" "oUnZe port of Xash3D FWGS" "0.1.0" $B/halflife.nacp > /dev/null
mkdir -p $SD/valve $SD/licenses
elf2nro $B/halflife.elf $SD/halflife.nro --icon=$X/engine/platform/nswitch/icon.jpg --nacp=$B/halflife.nacp --romfsdir=$B/romfs || exit 8
cp $(find $XO -name extras.pk3 | head -1) $SD/valve/extras.pk3 || echo "WARNING: extras.pk3 not built"
cp $R/README-SD.txt $SD/README.txt
LIC=$SD/licenses
rm -f $LIC/*
cp $R/LICENSE-NOTICE.txt $LIC/README-LICENSES.txt
cp $R/licenses/* $LIC/                                     # GPL-3.0 (Xash3D FWGS, mainui, ours), FreeType, HarfBuzz, libpng, zlib, bzip2, OunceVK/Mesa
cp $SRC/hlsdk-valve/LICENSE $LIC/HLSDK-LICENSE.txt         # Valve's Half Life 1 SDK licence (game code)
lic() { for f in "$2"/COPYING* "$2"/LICENSE* "$2"/LICENCE*; do [ -f "$f" ] && { b=$(basename "$f"); cp "$f" "$LIC/$1-${b%.*}.txt"; return; }; done; echo "note: no licence file in $2"; }
lic FreeVGUI $SRC/hlsdk-valve/freevgui
lic SDL2 $SDLS
lic opus $X/3rdparty/opus/opus; lic ogg $X/3rdparty/libogg/libogg; lic vorbis $X/3rdparty/vorbis/vorbis-src
lic opusfile $X/3rdparty/opusfile/opusfile; lic mpg123 $X/3rdparty/mpg123/mpg123; lic bzip2-bundled $X/3rdparty/bzip2/bzip2
lic libbacktrace $X/3rdparty/libbacktrace/libbacktrace; lic mbedtls $X/3rdparty/mbedtls/mbedtls
lic MultiEmulator $X/3rdparty/MultiEmulator; lic miniutl $X/3rdparty/mainui/miniutl
cp $R/romfs/launcher/OFL-*.txt $LIC/
cp $DEVKITPRO/libounce/licenses/*.txt $LIC/ 2>/dev/null
ls $LIC
ls -la $SD $SD/valve
echo "BUILD_OK $(date +%T)"
