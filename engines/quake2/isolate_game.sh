#!/bin/bash
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# isolate_game.sh NAME LIB.a OUT.o [CC] [OBJCOPY] [NM]
# Turns a Quake II game library (built as a static library) into one relocatable object in which only its entry points
# stay global, renamed q2g_NAME_GetGameAPI and q2g_NAME_GetGameAPIEx. Four game libraries (baseq2, xatrix, rogue and the
# re-release's) define the same names (gi, globals, G_Spawn, the monster code...); isolated, they link into one program
# as they would load side by side as shared libraries on a PC. Generalised from PokeDaisy's isolate_core.sh, which does
# the same for libretro cores.
set -e
NAME=$1; LIB=$2; OUT=$3; CC=${4:-cc}; OBJCOPY=${5:-objcopy}; NM=${6:-nm}
$CC -r -nostdlib -o "$OUT.tmp.o" -Wl,--whole-archive "$LIB" -Wl,--no-whole-archive
$OBJCOPY --wildcard --keep-global-symbol=GetGameAPI --keep-global-symbol=GetGameAPIEx "$OUT.tmp.o" "$OUT.tmp2.o"
$NM -g --defined-only "$OUT.tmp2.o" | awk '$3 ~ /^GetGameAPI(Ex)?$/ {print $3" q2g_'"$NAME"'_"$3}' > "$OUT.syms"
[ -s "$OUT.syms" ] || { echo "isolate_game.sh: $LIB has no GetGameAPI"; exit 1; }
$OBJCOPY --redefine-syms="$OUT.syms" "$OUT.tmp2.o" "$OUT"
rm -f "$OUT.tmp.o" "$OUT.tmp2.o"
# What the game still needs from outside: the C library only (anything else would be an engine symbol it must not see).
echo "$OUT: $(wc -l < "$OUT.syms") entry points, $(du -h "$OUT" | cut -f1), needs: $($NM -u "$OUT" | awk '{print $2}' | tr '\n' ' ' | cut -c1-400)"
