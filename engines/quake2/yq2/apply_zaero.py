#!/usr/bin/env python3
"""Fixes for Zaero's game code. usage: apply_zaero.py <tree>"""
import sys, os
R = sys.argv[1]; ok = True

def rep(path, old, new, tag):
    global ok
    p = os.path.join(R, path); s = open(p, encoding='latin-1').read()
    if tag in s: print('ok  ', tag, '(already)'); return
    if s.count(old) != 1: print('FAIL', tag, s.count(old)); ok = False; return
    open(p, 'w', encoding='latin-1').write(s.replace(old, new)); print('ok  ', tag)

# Autocannon styles run 1..4 and this table stopped at 3: style 4 (the slow laser) read past its end while the map
# loaded (zdef2, ztomb3). It is the same turret as style 3, which folds away when idle.
rep('src/zaero/acannon.c', 'const qboolean turretIdle[] = { false, false, true, true };',
    'const qboolean turretIdle[] = { false, false, true, true, true }; /* NXZAERO turret-idle */', 'NXZAERO turret-idle')

# The weapon and item wheels (yq2/wheel).
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'wheel'))
import wheel
wheel.game(R, rep, 'src', 'src/g_cmds.c', '(int)itemlist_len')

print('ALL_OK' if ok else 'SOME_FAILED'); sys.exit(0 if ok else 1)
