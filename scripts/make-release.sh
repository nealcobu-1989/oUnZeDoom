#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Makes the release zips from out/switch/uzdoom/uzdoom.nro:
#   release-assets/ounzedoom-<version>.zip            the port alone
#   release-assets/ounzedoom-<version>-freedoom.zip   the port plus Freedoom (if FREEDOOM_ZIP is given)
# Usage: [TARGET=switch1] FREEDOOM_ZIP=path/to/freedoom-0.13.0.zip scripts/make-release.sh
set -e
source "$(dirname "$0")/common.sh"
NRO=$OUT_DIR/switch/uzdoom/uzdoom.nro
[ -f "$NRO" ] || { echo "Build first: $NRO is missing"; exit 1; }
DIST=$REPO/release-assets; NAME=ounzedoom${SFX}-$PORT_VERSION   # ounzedoom-<v> (Switch 2), ounzedoom-switch1-<v>
STAGE=$WORK/release$SFX; rm -rf "$STAGE" && mkdir -p "$DIST"

pack_base() {   # $1 = staging root
  local D="$1/switch/uzdoom"
  mkdir -p "$D/licenses"
  cp "$NRO" "$D/"
  cp "$REPO/docs/SD-GUIDE.txt" "$REPO/docs/MODS.md" "$D/"
  cp "$REPO/README.md" "$REPO/docs/GAME-FILES.md" "$REPO/docs/GAME-FILES.es.md" "$REPO/CREDITS.md" "$REPO/THIRD_PARTY.md" "$D/"
  cp "$REPO/LICENSE" "$D/LICENSE.txt"
  cp -r "$REPO/licenses/." "$D/licenses/"
  cp "$REPO"/port/launcher/OFL-*.txt "$D/licenses/"
}
zipit() { (cd "$1" && rm -f "$2" && if command -v zip >/dev/null; then zip -qr9 "$2" switch; else python3 -c "import shutil,sys; shutil.make_archive(sys.argv[1][:-4],'zip','.','switch')" "$2"; fi); }

pack_base "$STAGE/base"; zipit "$STAGE/base" "$DIST/$NAME.zip"

if [ -n "$FREEDOOM_ZIP" ]; then
  pack_base "$STAGE/fd"; G=$STAGE/fd/switch/uzdoom/games; mkdir -p "$G" "$STAGE/fdx"
  python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$FREEDOOM_ZIP" "$STAGE/fdx"
  FD=$(ls -d "$STAGE"/fdx/freedoom-*/ | head -1)
  cp "$FD/freedoom1.wad" "$FD/freedoom2.wad" "$G/"
  L=$STAGE/fd/switch/uzdoom/licenses/freedoom   # beside the other licenses: games/ holds only game files
  mkdir -p "$L" && cp "$FD/COPYING.txt" "$FD/CREDITS.txt" "$FD/CREDITS-MUSIC.txt" "$L/"
  zipit "$STAGE/fd" "$DIST/$NAME-freedoom.zip"
fi
(cd "$DIST" && sha256sum *.zip | tee SHA256SUMS.txt)
