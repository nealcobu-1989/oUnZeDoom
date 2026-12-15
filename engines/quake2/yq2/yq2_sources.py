#!/usr/bin/env python3
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# yq2_sources.py YQ2_DIR OUT.cmake - copies the source lists (set(<Name>-Source ...) and set(<Name>-Header ...)) out of
# Yamagi Quake II Remaster's CMakeLists.txt, so our CMakeLists builds exactly the files upstream lists, without its
# library searches and targets. Where a list is set twice (SDL3 / SDL2, Windows / Unix), the last one wins: SDL2, Unix.
import re, sys
src = open(sys.argv[1] + '/CMakeLists.txt', encoding='utf-8').read()
out = ['# Made by yq2_sources.py from Yamagi Quake II Remaster\'s CMakeLists.txt. Do not edit.']
n = 0
for m in re.finditer(r'^\s*set\(([A-Za-z0-9]+(?:-[A-Za-z0-9]+)*-(?:Source|Header))\s*\n(.*?)^\s*\)', src, re.S | re.M):
    body = '\n'.join('\t' + l.strip() for l in m.group(2).splitlines() if l.strip() and not l.strip().startswith('#'))
    out.append(f'set({m.group(1)}\n{body}\n)')
    n += 1
open(sys.argv[2], 'w', encoding='utf-8').write('\n'.join(out) + '\n')
print(f'{n} source lists')
