#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# isolate_module.sh PREFIX MODULE_LIB OUT.o LDSCRIPT [CC] [OBJCOPY] [NM]
#
# Turns one RTCW game module (qagame, cgame or ui, built as a static library) into one relocatable object that can be
# linked into the program beside the engine and the two other modules. Switch 2 homebrew cannot load code at run time,
# so the modules that iortcw loads with dlopen on a PC are linked in.
#
# - Only dllEntry and vmMain stay global, renamed PREFIX_dllEntry and PREFIX_vmMain. Every other symbol the module
#   defines becomes local: the three modules and the engine each have their own q_shared.c, q_math.c, bg_*.c...
# - The module's writable data (.data, .data.rel*) and its .bss are each gathered into one input section between
#   marker symbols (module_sections.ld), kept global as PREFIX_data_start/_end and PREFIX_bss_start/_end. The engine
#   restores the data from a copy and clears the bss every time it "loads" the module (sys_static_vm.c), so a module
#   starts each map with the same state a fresh dlopen would give it.
# - What the module still needs from outside is printed: it must be the C library and nothing else.
#
# Generalised from isolate_core.sh of our PokeDaisy port (same idea, libretro cores there).
set -e
PREFIX=$1; LIB=$2; OUT=$3; LDS=$4; CC=${5:-cc}; OBJCOPY=${6:-objcopy}; NM=${7:-nm}
$CC -r -nostdlib -Wl,-T,"$LDS" -o "$OUT.tmp.o" -Wl,--whole-archive "$LIB" -Wl,--no-whole-archive
KEEP=""
for s in dllEntry vmMain __ounze_mod_data_start __ounze_mod_data_end __ounze_mod_bss_start __ounze_mod_bss_end; do
  KEEP="$KEEP --keep-global-symbol=$s"
done
$OBJCOPY $KEEP "$OUT.tmp.o" "$OUT.tmp2.o"
cat > "$OUT.syms" <<EOF
dllEntry ${PREFIX}_dllEntry
vmMain ${PREFIX}_vmMain
__ounze_mod_data_start ${PREFIX}_data_start
__ounze_mod_data_end ${PREFIX}_data_end
__ounze_mod_bss_start ${PREFIX}_bss_start
__ounze_mod_bss_end ${PREFIX}_bss_end
EOF
$OBJCOPY --redefine-syms="$OUT.syms" "$OUT.tmp2.o" "$OUT"
rm -f "$OUT.tmp.o" "$OUT.tmp2.o"
$NM -u "$OUT" | awk '{print $2}' | sort -u > "$OUT.undef"
echo "$OUT: $(grep -c . "$OUT.undef") outside symbols (C library), $(du -h "$OUT" | cut -f1)"
$NM -g --defined-only "$OUT" | awk '{print "  "$3}'
