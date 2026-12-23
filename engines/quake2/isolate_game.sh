#!/bin/bash
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# isolate_game.sh NAME LIB.a OUT.o [CC] [OBJCOPY] [NM] [EXPORTS]
# Turns a Quake II game library (built as a static library) into one relocatable object in which only its entry points
# stay global, renamed q2g_NAME_GetGameAPI and q2g_NAME_GetGameAPIEx (or the names in EXPORTS, separated by spaces or
# commas, such as GetRefAPI for a renderer). Four game libraries (baseq2, xatrix, rogue and the
# re-release's) define the same names (gi, globals, G_Spawn, the monster code...); isolated, they link into one program
# as they would load side by side as shared libraries on a PC. Generalised from PokeDaisy's isolate_core.sh, which does
# the same for libretro cores.
# The module's writable data is gathered into two sections, q2g_data_NAME and q2g_bss_NAME, so that q2_sys.c can give
# the game a fresh start each time Q2PRO "loads" it again (on a PC the library is unloaded and loaded again for every
# new game). The same idea as libounze's ounze-isolate.py --resettable.
set -e
NAME=$1; LIB=$2; OUT=$3; CC=${4:-cc}; OBJCOPY=${5:-objcopy}; NM=${6:-nm}
EXPORTS=$(echo "${7:-GetGameAPI GetGameAPIEx}" | tr ',' ' ')
KEEP=""; for e in $EXPORTS; do KEEP="$KEEP --keep-global-symbol=$e"; done
RE="^($(echo $EXPORTS | tr ' ' '|'))$"
cat > "$OUT.ld" <<LDS
SECTIONS
{
  q2g_data_$NAME : { *(.data .data.* .gnu.linkonce.d.*) }
  q2g_bss_$NAME : { *(.bss .bss.* .gnu.linkonce.b.* COMMON) }
}
LDS
# C++: inline functions come in groups that the final link would take for the engine's own and throw away.
GROUPS_OPT=""; $NM "$LIB" 2>/dev/null | grep -q " _Z" && GROUPS_OPT="-Wl,--force-group-allocation"
$CC -r -nostdlib $GROUPS_OPT -o "$OUT.tmp.o" -Wl,-d -Wl,-T,"$OUT.ld" -Wl,--whole-archive "$LIB" -Wl,--no-whole-archive
$OBJCOPY $KEEP "$OUT.tmp.o" "$OUT.tmp2.o"
$NM -g --defined-only "$OUT.tmp2.o" | awk -v re="$RE" '$3 ~ re {print $3" q2g_'"$NAME"'_"$3}' > "$OUT.syms"
[ -s "$OUT.syms" ] || { echo "isolate_game.sh: $LIB defines none of: $EXPORTS"; exit 1; }
$OBJCOPY --redefine-syms="$OUT.syms" "$OUT.tmp2.o" "$OUT"
rm -f "$OUT.tmp.o" "$OUT.tmp2.o"
# What the game still needs from outside: the C library only (anything else would be an engine symbol it must not see).
echo "$OUT: $(wc -l < "$OUT.syms") entry points, $(du -h "$OUT" | cut -f1), needs: $($NM -u "$OUT" | awk '{print $2}' | tr '\n' ' ' | cut -c1-400)"
