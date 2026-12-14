#!/usr/bin/env python3
# Copyright (c) 2026 oUnZe contributors
# SPDX-License-Identifier: Zlib (this script; nxaudio.cpp and nxaudio.h are LGPL-2.0-or-later, part of OpenAL Soft)
# Adds the Switch audout backend ("nx") to OpenAL-soft. Idempotent.
import os, shutil, sys
ROOT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
ok = True
def rep(f, old, new, tag):
    global ok
    p = os.path.join(ROOT, f)
    s = open(p, encoding='utf-8', newline='').read()
    if tag in s: return
    if '\r\n' in s: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
    if s.count(old) != 1:
        print(f'FAILED {f}: {tag} ({s.count(old)} matches)'); ok = False; return
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new)); print('ok', f, tag)
for fn in ('nxaudio.cpp', 'nxaudio.h'):
    shutil.copyfile(os.path.join(HERE, fn), os.path.join(ROOT, 'alc/backends', fn))
rep('CMakeLists.txt', '# Optionally enable the Wave Writer backend\n',
    '# NX2PORT: Nintendo Switch / Switch 2 audout backend\n'
    'if(NINTENDO_SWITCH)\n'
    '    set(HAVE_NXAUDIO 1)\n'
    '    set(ALC_OBJS  ${ALC_OBJS} alc/backends/nxaudio.cpp alc/backends/nxaudio.h)\n'
    '    set(BACKENDS  "${BACKENDS} NxAudio,")\n'
    'endif()\n\n'
    '# Optionally enable the Wave Writer backend\n', 'NX2PORT: Nintendo')
rep('config_backends.h.in', '#cmakedefine01 HAVE_SDL2\n', '#cmakedefine01 HAVE_SDL2\n#cmakedefine01 HAVE_NXAUDIO /* NX2PORT */\n', 'HAVE_NXAUDIO')
rep('alc/alc.cpp', '#if HAVE_WAVE\n#include "backends/wave.h"\n#endif\n',
    '#if HAVE_WAVE\n#include "backends/wave.h"\n#endif\n#if HAVE_NXAUDIO\n#include "backends/nxaudio.h" // NX2PORT\n#endif\n', 'backends/nxaudio.h')
rep('alc/alc.cpp', '\n    BackendInfo{"null", NullBackendFactory::getFactory},\n',
    '\n#if HAVE_NXAUDIO\n    BackendInfo{"nx", NxAudioBackendFactory::getFactory}, // NX2PORT\n#endif\n    BackendInfo{"null", NullBackendFactory::getFactory},\n', 'BackendInfo{"nx"')
print('ALL_OK' if ok else 'SOME_FAILED')
