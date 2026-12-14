#!/usr/bin/env python3
# patch_hlsdk.py HLSDK_SRC - hlsdk-portable (any of the valve / opfor / bshift branches) as static archives for the
# Switch 2 build: build_nx2.sh isolates them with tools/xmod.py and links them into the NRO. Idempotent; prints ALL_OK.
#   - add_library(... SHARED ...) -> STATIC for the server (dlls/) and client (cl_dll/) libraries;
#   - install() gets an ARCHIVE destination (CMake refuses a static library without one);
#   - no post-build strip (it would strip the archive's symbols, which xmod.py needs).
import os, re, sys
ROOT = sys.argv[1]
ok = True
TAG = '# NX2PORT static'

for rel in ('dlls/CMakeLists.txt', 'cl_dll/CMakeLists.txt'):
    p = os.path.join(ROOT, rel)
    s = open(p, encoding='utf-8', newline='').read()
    if TAG in s:
        continue
    s2, n1 = re.subn(r'add_library\s*\(\s*(\$\{(?:SVDLL|CLDLL)_LIBRARY\})\s+SHARED', r'add_library (\1 STATIC', s)
    s2, n2 = re.subn(r'(\n[ \t]*)(LIBRARY DESTINATION )', r'\1ARCHIVE DESTINATION "nx2-static/"\1\2', s2, count=1)
    s2, n3 = re.subn(r'if\(CMAKE_BUILD_TYPE MATCHES "Release" AND NOT WIN32([^)\n]*)\)',
                     r'if(CMAKE_BUILD_TYPE MATCHES "Release" AND NOT WIN32\1 AND FALSE)', s2, count=1)
    if n1 != 1 or n2 != 1 or n3 != 1:
        print(f'FAILED {rel}: add_library {n1}, install {n2}, strip {n3}')
        ok = False
        continue
    s2 = s2.rstrip('\n') + '\n' + TAG + ' (patch_hlsdk.py: static library, no strip)\n'
    open(p, 'w', encoding='utf-8', newline='').write(s2)
    print('ok', rel)

print('ALL_OK' if ok else 'SOME_FAILED')
