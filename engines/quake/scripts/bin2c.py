#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Writes the C files that vkQuake's bintoc would write (Shaders/bintoc.c), from the files in gen/:
#   bin2c.py shaders <gen/shaders> <outdir>   -> <name>.c with <name>_spv[] and <name>_spv_size, one per .spv
#   bin2c.py pak <gen> <outfile>             -> embedded_pak.c (vkquake_pak[], _size, _decompressed_size)
import os, sys

def write(path, sym, data, extra=''):
    lines = ['// clang-format off', 'const unsigned char %s[] = {' % sym]
    for i in range(0, len(data), 16):
        lines.append(''.join('0x%02X, ' % c for c in data[i:i + 16]))
    lines.append('};')
    lines.append('const int %s_size = %d;' % (sym, len(data)))
    if extra: lines.append(extra)
    new = '\n'.join(lines) + '\n'
    if os.path.exists(path) and open(path).read() == new: return   # keep the date: no rebuild
    open(path, 'w').write(new)

mode, src, dst = sys.argv[1:4]
if mode == 'shaders':
    os.makedirs(dst, exist_ok=True)
    for f in sorted(os.listdir(src)):
        if not f.endswith('.spv'): continue
        name = f[:-4].replace('.', '_')
        write(os.path.join(dst, name + '.c'), name + '_spv', open(os.path.join(src, f), 'rb').read())
elif mode == 'pak':
    data = open(os.path.join(src, 'vkquake.pak.deflate'), 'rb').read()
    size = int(open(os.path.join(src, 'vkquake.pak.size')).read())
    write(dst, 'vkquake_pak', data, 'const int vkquake_pak_decompressed_size = %d;' % size)
else:
    sys.exit('mode: shaders or pak')
