#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# UZDoom generates parsers at build time with lemon and re2c, which must run on the PC.
# Builds lemon from UZDoom's own tools/lemon and writes ImportExecutables.cmake for the cross build.
set -e
source "$(dirname "$0")/common.sh"
mkdir -p "$HOST"
CC_HOST=${CC_HOST:-$(command -v gcc || command -v cc || command -v clang)}
[ -n "$CC_HOST" ] || { echo "No native C compiler found (gcc, cc or clang)."; exit 1; }
RE2C=${RE2C:-$(command -v re2c)}
[ -n "$RE2C" ] || { echo "re2c not found."; exit 1; }
EXE=""; command -v cygpath >/dev/null 2>&1 && EXE=.exe   # Windows (MSYS2)
RE2C_EXE=$RE2C; [ -n "$EXE" ] && [[ "$RE2C" != *.exe ]] && RE2C_EXE=$RE2C.exe
"$CC_HOST" -O2 -o "$HOST/lemon$EXE" "$SRC/tools/lemon/lemon.c"
cp "$SRC/tools/lemon/lempar.c" "$HOST/"      # lemon looks for its template beside itself
cat > "$HOST/ImportExecutables.cmake" <<CMAKE
add_executable(lemon IMPORTED)
set_property(TARGET lemon PROPERTY IMPORTED_LOCATION "$(winpath "$HOST/lemon$EXE")")
add_executable(re2c IMPORTED)
set_property(TARGET re2c PROPERTY IMPORTED_LOCATION "$(winpath "$RE2C_EXE")")
CMAKE
cat "$HOST/ImportExecutables.cmake"
