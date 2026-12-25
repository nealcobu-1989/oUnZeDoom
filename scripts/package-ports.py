#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Packs the release zips: package-ports.py <folder with the .nro files> <version> <output folder> [freedoom zip]
# Each port gets <output>/<port>/ with its zip(s), notes.md and SHA256SUMS.txt. The version shown in the homebrew menu
# is written into each NRO's NACP; the program itself is not touched.
import hashlib, os, struct, sys, zipfile
REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
SRC, VER, OUT = sys.argv[1:4]
FREEDOOM = sys.argv[4] if len(sys.argv) > 4 else None
P = lambda *a: os.path.join(REPO, *a)
rd = lambda p: open(p, 'rb').read()

def with_version(nro):
    size, = struct.unpack_from('<I', nro, 0x18)
    assert nro[0x10:0x14] == b'NRO0' and nro[size:size + 4] == b'ASET'
    off, length = struct.unpack_from('<QQ', nro, size + 24)
    v = VER.encode()
    assert length == 0x4000 and len(v) < 16
    at = size + off + 0x3060
    return nro[:at] + v.ljust(16, b'\0') + nro[at + 16:]

def tree(root, dest):
    out = {}
    for d, _, fs in os.walk(root):
        for f in fs:
            p = os.path.join(d, f)
            out[dest + os.path.relpath(p, root).replace(os.sep, '/')] = rd(p)
    return out

LIC = {n: rd(P('licenses', n)) for n in ('FreeType-FTL.txt', 'libounce-ISC.txt', 'libounce-toolchain-MIT.txt', 'ouncevk-MIT.txt',
    'ouncevk-mesa-license.rst', 'zlib.txt', 'bzip2.txt', 'libpng-LICENSE.txt', 'HarfBuzz-COPYING.txt', 'mimalloc-MIT.txt')}
OFL = {f: rd(P('port/launcher', f)) for f in os.listdir(P('port/launcher')) if f.startswith('OFL-')}
GPL3 = {'GPL-3.0.txt': rd(P('LICENSE'))}

def port(name, guide, extra, dirs=(), guide_name='README-SD.txt', gpl3=True):
    base = 'switch/%s/' % name
    files = {base + name + '.nro': with_version(rd(os.path.join(SRC, name + '.nro'))), base + guide_name: rd(P(guide))}
    files[base + 'GAME-FILES.md'] = rd(P('docs/GAME-FILES.md')); files[base + 'GAME-FILES.es.md'] = rd(P('docs/GAME-FILES.es.md'))
    lic = dict(LIC); lic.update(OFL)
    if gpl3: lic.update(GPL3)
    for f in os.listdir(os.path.join(SRC, 'licenses', name)): lic[f] = rd(os.path.join(SRC, 'licenses', name, f))
    lic.update(extra)
    for n, b in lic.items(): files[base + 'licenses/' + n] = b
    for d, (n, b) in dirs: files[base + d + '/' + n] = b
    return files

def write(folder, name, files):
    os.makedirs(folder, exist_ok=True)
    with zipfile.ZipFile(os.path.join(folder, name), 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for n in sorted(files):
            i = zipfile.ZipInfo(n, (2026, 12, 25, 12, 0, 0)); i.external_attr = 0o644 << 16; i.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(i, files[n])

put = lambda t: ('PUT-FILES-HERE.txt', t.encode())
credits = lambda p: {os.path.basename(p): rd(P(p))}
lgpl = {'LGPL-2.1.txt': rd(P('licenses/LGPL-2.1.txt'))}
oal = {**lgpl, 'openal-soft-COPYING.txt': rd(P('licenses/openal-soft-COPYING.txt'))}
packs = {
    'raze': (['ounze-raze'], port('raze', 'engines/raze/README-SD.txt', {**oal, 'THIRD-PARTY.txt': rd(P('engines/raze/licenses/THIRD-PARTY.txt')), 'BUILDLIC.TXT': rd(P('engines/raze/licenses/BUILDLIC.TXT')), 'CREDITS.md': rd(P('engines/raze/README.md'))},
        [('games', put('One folder per game here. See GAME-FILES.md.\n')), ('mods', put('Maps, episodes and sprite packs here.\n'))])),
    'quake': (['ounze-quake'], port('quake', 'engines/quake/sd/README-SD.txt', credits('engines/quake/CREDITS.txt'))),
    'quake2': (['ounze-quake2'], port('quake2', 'engines/quake2/README-SD.txt', {**lgpl, **credits('engines/quake2/CREDITS.txt'), 'THIRD-PARTY.txt': rd(P('engines/quake2/sd/THIRD-PARTY.txt'))},
        [('rerelease', ('PUT-FILES-HERE.txt', rd(P('engines/quake2/sd/rerelease-PUT-FILES-HERE.txt')))), ('classic', ('PUT-FILES-HERE.txt', rd(P('engines/quake2/sd/classic-PUT-FILES-HERE.txt'))))], gpl3=False)),
    'hexen2': (['ounze-hexen2'], port('hexen2', 'engines/hexen2/README-SD.txt', credits('engines/hexen2/CREDITS.md'), [('data1', put('pak0.pak, pak1.pak, progs.dat, progs2.dat, hexen.rc and strings.txt here. See GAME-FILES.md.\n'))])),
    'rtcw': (['ounze-rtcw'], port('rtcw', 'engines/rtcw/sd/README-SD.txt', credits('engines/rtcw/CREDITS.txt'),
        [('main', ('PUT-GAME-FILES-HERE.txt', rd(P('engines/rtcw/sd/PUT-GAME-FILES-HERE.txt'))))], guide_name='README.txt')),
}
base = 'switch/uzdoom/'
uz = {base + 'uzdoom.nro': with_version(rd(os.path.join(SRC, 'uzdoom.nro'))), base + 'README.md': rd(P('docs/UZDOOM.md')), base + 'LICENSE.txt': rd(P('LICENSE'))}
for f in ('docs/SD-GUIDE.txt', 'docs/MODS.md', 'docs/GAME-FILES.md', 'docs/GAME-FILES.es.md', 'CREDITS.md', 'THIRD_PARTY.md'): uz[base + os.path.basename(f)] = rd(P(f))
uz.update(tree(P('licenses'), base + 'licenses/')); uz.update({base + 'licenses/' + n: b for n, b in OFL.items()})
packs['uzdoom'] = (['ounzedoom'], uz)
if FREEDOOM:
    fd = dict(uz)
    with zipfile.ZipFile(FREEDOOM) as z:
        for n in z.namelist():
            b = os.path.basename(n)
            if b in ('freedoom1.wad', 'freedoom2.wad'): fd[base + 'games/' + b] = z.read(n)
            elif b in ('COPYING.txt', 'CREDITS.txt', 'CREDITS-MUSIC.txt'): fd[base + 'licenses/freedoom/' + b] = z.read(n)
    assert base + 'games/freedoom1.wad' in fd
    packs['uzdoom-freedoom'] = (['ounzedoom'], fd)
for key, ((stem,), files) in packs.items():
    folder = os.path.join(OUT, key.split('-')[0]); name = '%s-%s%s.zip' % (stem, VER, '-freedoom' if key.endswith('freedoom') else '')
    write(folder, name, files); print(name, len(files), 'files')
for key in {k.split('-')[0] for k in packs}:
    folder = os.path.join(OUT, key)
    open(os.path.join(folder, 'notes.md'), 'wb').write(rd(P('docs/releases', key + '.md')))
    with open(os.path.join(folder, 'SHA256SUMS.txt'), 'w', newline='\n') as h:
        for z in sorted(f for f in os.listdir(folder) if f.endswith('-%s.zip' % VER) or f.endswith('-%s-freedoom.zip' % VER)):
            h.write('%s  %s\n' % (hashlib.sha256(rd(os.path.join(folder, z))).hexdigest(), z))
