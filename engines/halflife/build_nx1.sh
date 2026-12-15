#!/bin/bash
# build_nx1.sh - Half-Life for the original Switch: upstream Xash3D FWGS's own Switch port (fgsfds, built on its CI),
# code unchanged, at the commit in pins.sh, with hlsdk-portable's game libraries for Half-Life, Opposing Force and Blue
# Shift. Same steps as upstream's scripts/gha/build_nswitch_docker.sh, with two differences so nothing on the PC
# outside this folder changes: libsolder is installed into build/s1/solder (not devkitPro's portlibs), and devkitPro's
# switch-mbedtls package is left installed (upstream's CI removes it; the engine builds its own mbedTLS).
# The engine loads the renderers and the game code at run time (libsolder): engine and game code stay separate files,
# as upstream distributes them.
source /opt/devkitpro/switchvars.sh   # its CFLAGS/CPPFLAGS/LDFLAGS are what upstream's CI exports too (libnx includes come from CPPFLAGS)
export PATH=$DEVKITPRO/tools/bin:$DEVKITPRO/devkitA64/bin:$PATH
H=/e/UZDoom/ounze/halflife
R=$H/src/repo/engines/halflife
. $R/pins.sh
SRC=$H/src; B=$H/build/s1; L=$H/logs; X=$SRC/xash3d-s1
OUT=$H/sd1/switch/halflife
mkdir -p $SRC $B $L
step() { echo "== $1 $(date +%T)"; }
fail() { echo "FAILED: $1"; [ -f "$2" ] && grep -E "error|Error|FAILED|undefined" "$2" | head -60; [ -f "$2" ] && tail -20 "$2"; exit 2; }
fetch() {
  local url=$1 commit=$2 dir=$3
  if [ ! -d $dir/.git ]; then mkdir -p $dir && git -C $dir init -q && git -C $dir remote add origin $url || return 1; fi
  if [ "$(git -C $dir rev-parse -q --verify HEAD 2>/dev/null)" != "$commit" ]; then git -C $dir fetch -q --depth 1 origin $commit || return 1; fi
  git -C $dir checkout -q -f $commit
}

step "sources (upstream, unpatched)"
fetch $XASH_URL $XASH_COMMIT $X > $L/s1-fetch.log 2>&1 || fail "xash3d" $L/s1-fetch.log
for s in $XASH_SUBMODULES; do
  [ -n "$(ls -A $X/$s 2>/dev/null)" ] || git -C $X submodule update --init --depth 1 -- $s >> $L/s1-fetch.log 2>&1 || \
    git -C $X submodule update --init -- $s >> $L/s1-fetch.log 2>&1 || fail "submodule $s" $L/s1-fetch.log
done
[ -n "$(ls -A $X/3rdparty/mainui/miniutl 2>/dev/null)" ] || git -C $X/3rdparty/mainui submodule update --init -- miniutl >> $L/s1-fetch.log 2>&1 || fail "miniutl" $L/s1-fetch.log
for g in valve gearbox bshift; do
  case $g in valve) c=$HLSDK_VALVE ;; gearbox) c=$HLSDK_GEARBOX ;; bshift) c=$HLSDK_BSHIFT ;; esac
  fetch $HLSDK_URL $c $SRC/hlsdk1-$g >> $L/s1-fetch.log 2>&1 || fail "hlsdk $g" $L/s1-fetch.log
  [ -n "$(ls -A $SRC/hlsdk1-$g/freevgui 2>/dev/null)" ] || git -C $SRC/hlsdk1-$g submodule update --init -- freevgui >> $L/s1-fetch.log 2>&1 || fail "hlsdk $g freevgui" $L/s1-fetch.log
done
# The PC builds in MSYS2: the native compiler writes Windows paths into its .d files, which waf's gccdeps cannot map
# back to the tree (a build-system change only, in the engine's and each hlsdk's wscript).
nogccdeps() {
  python3 - "$1" <<'EOF2'
import sys
p = sys.argv[1]; s = open(p).read()
s = s.replace("\t\tconf.load('gccdeps')\n", "\t\tpass # gccdeps off: Windows paths in .d files (MSYS2)\n")
open(p, 'w').write(s)
EOF2
}
nogccdeps $X/wscript
for g in valve gearbox bshift; do nogccdeps $SRC/hlsdk1-$g/wscript; done
[ -d $SRC/libsolder/.git ] || git clone -q --depth 1 $LIBSOLDER_URL $SRC/libsolder >> $L/s1-fetch.log 2>&1 || fail "libsolder" $L/s1-fetch.log

step "libsolder (local prefix)"
if [ ! -f $B/solder/lib/pkgconfig/solder.pc ] || [ ! -f $B/solder/include/solder.h ]; then
  mkdir -p $B/solder/include && make -C $SRC/libsolder DESTDIR=$B/solder install > $L/s1-solder.log 2>&1 || fail "libsolder" $L/s1-solder.log
  sed -i "s|^prefix=.*|prefix=$B/solder|" $B/solder/lib/pkgconfig/solder.pc
fi
# devkitPro's pkg-config wrapper only looks in portlibs: a wrapper of ours adds the local libsolder, and the engine's
# xcompile.py is pointed at it (XASH_PKGCONFIG, a two-line change applied to the S1 tree below).
mkdir -p $B/bin
cat > $B/bin/aarch64-none-elf-pkg-config <<EOF2
#!/usr/bin/env bash
export PKG_CONFIG_DIR= PKG_CONFIG_PATH= PKG_CONFIG_SYSROOT_DIR=
export PKG_CONFIG_LIBDIR=$B/solder/lib/pkgconfig:\${DEVKITPRO}/portlibs/switch/lib/pkgconfig
[[ "\$1" == '--version' ]] && exec pkg-config --version
exec pkg-config --static "\$@"
EOF2
chmod +x $B/bin/aarch64-none-elf-pkg-config
export XASH_PKGCONFIG=$B/bin/aarch64-none-elf-pkg-config
git -C $X checkout -q -- scripts/waifulib/xcompile.py
python3 - $X/scripts/waifulib/xcompile.py <<'EOF2'
import sys
p = sys.argv[1]; s = open(p).read()
old = "\t\treturn os.path.join(self.portlibs_dir, 'bin', self.gen_toolchain_prefix() + 'pkg-config')\n"
assert s.count(old) == 1
s = s.replace(old, "\t\treturn os.getenv('XASH_PKGCONFIG') or os.path.join(self.portlibs_dir, 'bin', self.gen_toolchain_prefix() + 'pkg-config')\n")
open(p, 'w').write(s)
EOF2

step "engine"
( cd $X &&
  python3 waf configure -T release --nswitch -o $B/xash > $L/s1-waf.cfg 2>&1 &&
  python3 waf build install -o $B/xash --destdir=$B/pkg > $L/s1-waf.log 2>&1 ) || { echo "FAILED: engine"; tail -40 $L/s1-waf.cfg; grep -E "error" $L/s1-waf.log | head -40; exit 3; }

step "game code"
for g in valve gearbox bshift; do
  ( cd $SRC/hlsdk1-$g &&
    python3 waf configure -T release --nswitch --disable-werror -o $B/hl-$g > $L/s1-hl-$g.cfg 2>&1 &&
    python3 waf build install -o $B/hl-$g --destdir=$B/pkg > $L/s1-hl-$g.log 2>&1 ) || { echo "FAILED: hlsdk $g"; tail -30 $L/s1-hl-$g.cfg; grep -E "error" $L/s1-hl-$g.log | head -30; exit 4; }
done

step "SD folder"
rm -rf $OUT && mkdir -p $OUT/licenses
cp -r $B/pkg/. $OUT/
cp $R/licenses/GPL-3.0.txt $OUT/licenses/Xash3D-FWGS-GPL-3.0.txt
cp $R/README-SD1.txt $OUT/README.txt
cp $SRC/hlsdk1-valve/LICENSE $OUT/licenses/HLSDK-LICENSE.txt
find $OUT -maxdepth 3 | sort
echo "BUILD_OK $(date +%T)"
