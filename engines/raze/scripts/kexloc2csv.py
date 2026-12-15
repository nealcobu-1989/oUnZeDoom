#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Blood: Refreshed Supply's .INI files name their episode and map titles as strings ($ble1, $e1m1, $cpe1, $dw_ep1,
# $mrwe1...) that live in the KEX engine's localization (BloodEX.kpf: localization/loc_*.txt). Raze reads LANGUAGE
# tables, so this script turns the strings those .INI files use into a language.csv in the game folder, on the PC,
# from the user's own copy of the game (nothing of the game is stored in our repository).
# Usage: kexloc2csv.py <BloodEX.kpf> <game folder with the .INI files> <output language.csv>
import csv, io, os, re, sys, zipfile

kpf, gamedir, out = sys.argv[1:4]
LANGS = [('english', 'default'), ('french', 'fr'), ('german', 'de'), ('italian', 'it'), ('spanish', 'es')]

used = set()
for root, dirs, files in os.walk(gamedir):
    for fn in files:
        if fn.lower().endswith('.ini'):
            text = open(os.path.join(root, fn), 'rb').read().decode('latin-1')
            used.update(k.lower() for k in re.findall(r'=\s*\$(\w+)', text))

tables = {}
with zipfile.ZipFile(kpf) as z:
    for lang, col in LANGS:
        name = 'localization/loc_%s.txt' % lang
        if name not in z.namelist():
            continue
        text = z.read(name).decode('utf-8-sig', 'replace')
        t = {}
        for m in re.finditer(r'^\s*\$(\w+)\s*=\s*"((?:[^"\\]|\\.)*)"', text, re.M):
            t[m.group(1).lower()] = m.group(2).replace('\\"', '"').replace('\\n', '\n')
        tables[col] = t

keys = sorted(k for k in used if k in tables.get('default', {}))
buf = io.StringIO()
w = csv.writer(buf, lineterminator='\n')
w.writerow(['identifier', 'remarks', 'filter', 'default', 'fr', 'de', 'it', 'es'])
for k in keys:
    w.writerow([k.upper(), 'Blood: Refreshed Supply titles', ''] + [tables.get(c, {}).get(k, '') for _, c in LANGS])
data = buf.getvalue().encode('utf-8')
if not os.path.exists(out) or open(out, 'rb').read() != data:
    open(out, 'wb').write(data)
    print('wrote %s: %d of %d titles used by the .INI files' % (out, len(keys), len(used)))
missing = sorted(used - set(keys))
if missing:
    print('not in the KEX localization (left as they are):', ' '.join(missing[:20]))
