#!/usr/bin/env python3
# ounze-isolate.py - links a game library (Quake II game, RTCW qagame/cgame/ui, Half-Life's server library...) into one
# relocatable object whose symbols cannot clash with the program's or with another module's, and writes a C table of
# its exports for libounze's dlopen shim (ounze_dl.h). Generalised from PokeDaisy's isolate_core.sh.
# Copyright (c) 2026 oUnZe contributors
# SPDX-License-Identifier: Zlib
#
#   ounze-isolate.py --name game --out build/game.o --table build/game_table.c \
#       --export GetGameAPI [--export-re 'REGEX'] [--export-unmangled] [--mode rename|localize] [--resettable] \
#       [--cc aarch64-none-elf-gcc] [--objcopy aarch64-none-elf-objcopy] [--nm aarch64-none-elf-nm] \
#       libgame.a [more objects or archives the module needs...]
#
# The first input is linked whole (every object in it); the others only for what the module uses.
# --mode rename (default): every global symbol the module defines gets the prefix <name>__ (exports too; the table
#   maps the original names). The module's C++ inline functions and templates get distinct names too, so two modules
#   built from the same headers (hlsdk's mods) keep their own copies. Symbols of the C++ standard library stay as
#   they are (identical code, kept once by the final link).
# --mode localize: only the exports (and the standard library's) stay global, the rest becomes local (what
#   isolate_core.sh does). Not safe for two C++ modules that share class names; fine for C.
# --resettable: the module's writable data goes into its own sections, and dlopen after dlclose restores it, so the
#   module starts as if loaded again (Quake II reloads its game library when a new game starts).
import argparse, os, re, shutil, subprocess, sys

STD_KEEP = [r'_ZNSt', r'_ZNKSt', r'_ZSt', r'_ZTVNSt', r'_ZTINSt', r'_ZTSNSt', r'_ZTVSt', r'_ZTISt', r'_ZTSSt',
            r'_ZGVZNSt', r'_ZN9__gnu_cxx', r'_ZNK9__gnu_cxx', r'_ZTIN10__cxxabiv', r'_ZNSa', r'_ZNKSa', r'_ZdlPv',
            r'_Znwm', r'_Znam', r'_ZdaPv', r'_ZTS', r'DW\.ref\.']

def run(cmd):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode != 0:
        sys.stderr.write(' '.join(cmd) + '\n' + r.stdout + r.stderr)
        sys.exit(2)
    return r.stdout

def ident(s):
    return re.sub(r'[^A-Za-z0-9_]', '_', s)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--name', required=True, help='module name dlopen is asked for (game, qagame, cgame, ui, hl)')
    ap.add_argument('--prefix', help='symbol prefix (default: <name>__)')
    ap.add_argument('--out', required=True)
    ap.add_argument('--table', required=True)
    ap.add_argument('--export', action='append', default=[], help='exported symbol (repeat)')
    ap.add_argument('--export-re', action='append', default=[], help='regular expression of exported symbols')
    ap.add_argument('--export-unmangled', action='store_true', help='every global C (not C++-mangled) symbol is exported')
    ap.add_argument('--mode', choices=['rename', 'localize'], default='rename')
    ap.add_argument('--resettable', action='store_true')
    ap.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    ap.add_argument('--objcopy', default='objcopy')
    ap.add_argument('--nm', default='nm')
    ap.add_argument('inputs', nargs='+')
    a = ap.parse_args()
    prefix = a.prefix or ident(a.name) + '__'
    sec = ident(a.name)
    # Work files beside the output (native Windows compilers called from MSYS2 do not see its /tmp).
    tmp = a.out + '.work'
    os.makedirs(tmp, exist_ok=True)
    t1, t2 = os.path.join(tmp, 'linked.o'), os.path.join(tmp, 'kept.o')

    # 1. One relocatable object: the whole first input, and what it needs from the rest.
    cmd = [a.cc, '-r', '-nostdlib', '-o', t1]
    if a.resettable:
        script = os.path.join(tmp, 'sections.ld')
        with open(script, 'w') as f:
            f.write('SECTIONS\n{\n'
                    f'  ounze_data_{sec} : {{ *(.data .data.* .gnu.linkonce.d.*) }}\n'
                    f'  ounze_bss_{sec} : {{ *(.bss .bss.* .gnu.linkonce.b.* COMMON) }}\n'
                    '}\n')
        cmd += ['-Wl,-d', '-Wl,-T,' + script]
    first, rest = a.inputs[0], a.inputs[1:]
    if first.endswith('.a'):
        cmd += ['-Wl,--whole-archive', first, '-Wl,--no-whole-archive']
    else:
        cmd += [first]
    if rest:
        cmd += ['-Wl,--start-group'] + rest + ['-Wl,--end-group']
    run(cmd)

    # 2. The symbols it defines.
    defined = []
    for line in run([a.nm, '-g', '--defined-only', t1]).splitlines():
        p = line.split()
        if len(p) >= 3:
            defined.append(p[2])
    std = re.compile('^(' + '|'.join(STD_KEEP) + ')')
    exports = set(s for s in defined if s in a.export)
    for rx in a.export_re:
        r = re.compile(rx)
        exports |= set(s for s in defined if r.search(s))
    if a.export_unmangled:
        exports |= set(s for s in defined if not s.startswith('_Z') and not s.startswith('__') and re.match(r'^[A-Za-z_]\w*$', s))
    missing = [s for s in a.export if s not in defined]
    if missing:
        sys.stderr.write(f'{a.name}: not defined by the module: {", ".join(missing)}\n')
        sys.exit(3)

    # 3. Rename or localize.
    if a.mode == 'localize':
        keep = ['--wildcard'] + [f'--keep-global-symbol={s}' for s in sorted(exports)] + \
               [f'--keep-global-symbol={p.replace(chr(92), "")}*' for p in STD_KEEP]
        run([a.objcopy] + keep + [t1, t2])
        renamed = sorted(exports)
    else:
        os.replace(t1, t2)
        renamed = sorted(s for s in defined if not std.match(s))
    mapfile = os.path.join(tmp, 'syms.txt')
    with open(mapfile, 'w') as f:
        for s in renamed:
            f.write(f'{s} {prefix}{s}\n')
    run([a.objcopy, f'--redefine-syms={mapfile}', t2, a.out])

    # 4. The table for ounze_dlopen/ounze_dlsym, sorted by name for its binary search.
    names = sorted(exports)
    with open(a.table, 'w') as f:
        f.write(f'/* Generated by ounze-isolate.py for module "{a.name}". Do not edit. */\n')
        f.write('#include "ounze/ounze_dl.h"\n\n')
        for s in names:
            f.write(f'extern char {prefix}{s}[];\n')
        f.write(f'\nstatic const ounze_dl_symbol {sec}_symbols[] = {{\n')
        for s in names:
            f.write(f'\t{{ "{s}", (void *){prefix}{s} }},\n')
        f.write(f'\t{{ 0, 0 }}\n}};\n\n')
        if a.resettable:
            for k in ('data', 'bss'):
                f.write(f'extern char __start_ounze_{k}_{sec}[] __attribute__((weak));\n')
                f.write(f'extern char __stop_ounze_{k}_{sec}[] __attribute__((weak));\n')
        f.write(f'\nstatic ounze_dl_module {sec}_module = {{\n\t"{a.name}", {sec}_symbols, {len(names)},\n')
        if a.resettable:
            f.write(f'\t__start_ounze_data_{sec}, __stop_ounze_data_{sec}, 0,\n'
                    f'\t__start_ounze_bss_{sec}, __stop_ounze_bss_{sec},\n')
        else:
            f.write('\t0, 0, 0, 0, 0,\n')
        f.write('\t0, 0, 0\n};\n\n')
        f.write(f'__attribute__((constructor)) static void {sec}_register(void) {{ ounze_dl_register(&{sec}_module); }}\n')
    shutil.rmtree(tmp, ignore_errors=True)
    print(f'{a.out}: module {a.name}, {len(renamed)} symbols renamed ({a.mode}), {len(names)} exported, '
          f'{os.path.getsize(a.out) // 1024} KiB{", resettable" if a.resettable else ""}')

if __name__ == '__main__':
    main()
