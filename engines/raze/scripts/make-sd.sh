#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Fills E:\UZDoom\ounze\SD-LISTO\switch\raze\ with the Raze port and the game data Alejandro owns, in the layout the
# launcher expects (one folder per game in games/). Data files only: no .exe/.dll, no saves or PC configs. The
# Blood .INI files are copied because they are game data (episode definitions), not settings.
# Usage: make-sd.sh [<SD root>]   Re-running copies only what changed.
ENG=/e/UZDoom/ounze/raze/sd/switch/raze
SDR=${1:-/e/UZDoom/ounze/SD-LISTO}
DST=$SDR/switch/raze
J=/e/UZDoom/JUEGOS
RP="$J/Raze Package"
BR="$J/Blood/Blood Refreshed Supply v3.1"
[ -f "$ENG/raze.nro" ] || { echo "No raze.nro yet in $ENG"; exit 1; }
mkdir -p "$DST/games" "$DST/mods"
cp -ru "$ENG"/. "$DST"/
put() {   # put <game folder> <source file> [<name>]
  local d="$DST/games/$1" s="$2" n="${3:-$(basename "$2")}"
  [ -f "$s" ] || { echo "MISSING $s"; return; }
  mkdir -p "$d"
  [ -f "$d/$n" ] && [ "$(stat -c %s "$s")" = "$(stat -c %s "$d/$n")" ] && return
  cp -f "$s" "$d/$n" && echo "copied games/$1/$n"
}

# Blood: Refreshed Supply (GOG). Classic v1.21 files (BLOOD.RFF is Raze's "One Unit Whole Blood"), CD music, and
# addons/ with Cryptic Passage, Death Wish and MARROW (classic maps). KEX files, videos and subtitles are left out.
for f in BLOOD.RFF GUI.RFF sounds.rff surface.dat tables.dat voxel.dat blood.ini; do put Blood "$BR/$f"; done
for f in "$BR"/tiles0*.art "$BR"/blood0?.ogg; do put Blood "$f"; done
( cd "$BR" && find addons -type f ! -iname '*.kpf' ! -iname '*.ogv' ! -iname '*.srt' ! -path '*/original/*' ! -path '*/SC-55/*' ) |
while IFS= read -r f; do
  mkdir -p "$DST/games/Blood/$(dirname "$f")"
  [ -f "$DST/games/Blood/$f" ] && [ "$(stat -c %s "$BR/$f")" = "$(stat -c %s "$DST/games/Blood/$f")" ] && continue
  cp -f "$BR/$f" "$DST/games/Blood/$f" && echo "copied games/Blood/$f"
done

# Duke Nukem 3D: Atomic Edition 1.5 (the version the Plutonium-Pak add-ons need) with Duke it out in D.C.,
# Caribbean (Life's a Beach) and Nuclear Winter in their 1.5 versions.
for f in DUKE3DA.GRP DUKEDCPP.SSI VACAPP.SSI NWINTER.GRP; do put Duke3D "$RP/$f"; done
put Duke3D "$RP/Duke3dA/duke.rts" DUKE.RTS

# Shadow Warrior (GOG Classic Complete) with Wanton Destruction (WT.GRP) and Twin Dragon (TwinDrag.grp);
# CD music as track02.ogg ... at the top of the folder, where Raze looks for it.
for f in Sw.grp WT.GRP Sw.rts; do put ShadowWarrior "$RP/Shadow Warrior Complete/$f"; done
put ShadowWarrior "$RP/TwinDrag.grp"
for f in "$RP/Shadow Warrior Complete/MUSIC"/Track*.ogg; do n=$(basename "$f"); put ShadowWarrior "$f" "track${n#Track}"; done

# Exhumed (European release; same game as PowerSlave) with its intro movie.
put Exhumed "$RP/Exhumed (Europe) (Track 01)/STUFF.DAT"
put Exhumed "$RP/Exhumed (Europe) (Track 01)/BOOK.MOV"

# Redneck Rampage and Rides Again (separate folders: each is its own base game).
put Redneck "$RP/REDNECK.GRP"
for f in REDNECKRR.GRP REDNECKRR.RTS REDINT.MVE; do put RedneckRides "$RP/RIDES/$f"; done

# NAM (its GAME.CON is not inside NAM.GRP) and World War II GI.
for f in NAM.GRP NAM.RTS GAME.CON; do put NAM "$RP/NAM/$f"; done
for f in WW2GI.GRP WW2GI.RTS; do put WW2GI "$RP/WW2GI/$f"; done

# A small Blood sprite pack for Raze that was in the package: offered as an add-on in mods/.
if [ -d "$RP/BLOOD New Sprites" ]; then
  mkdir -p "$DST/mods/Blood New Sprites"; cp -ru "$RP/BLOOD New Sprites"/. "$DST/mods/Blood New Sprites"/
fi
echo "== SD folder:"; du -sh "$DST" "$DST"/games/* 2>/dev/null
ls -la "$DST"
