#!/usr/bin/env python3
# xmod.py - turns one Xash3D module (a renderer, the menu, the file system, or a game's client or server library) into
# one relocatable object that can be linked into the same program as the others, and writes the table the engine's
# static loader (lib_static.c) uses in place of dlopen/dlsym.
#
# Switch 2 homebrew cannot load code at run time the way Linux does (see README.md), so every module is linked into
# the NRO. Three games' libraries define the same C++ classes (CBaseEntity...) with different layouts, and every module
# carries its own copy of helper code, so each module is isolated:
#   1. all its objects (and what it needs from the support archives) become one object: gcc -r;
#   2. every symbol it defines is renamed PREFIX__name, local ones and COMDAT group signatures included, so the final
#      link never merges one module's inline functions, vtables or type info with another's. The C++ standard
#      library's own instantiations (weak definitions of names libstdc++/libsupc++ define) keep their names: they are
#      the same code everywhere, and some of them (locale ids) must be one object for the whole program. A module's
#      own strong definition of such a name (hlsdk defines operator new/delete) is renamed like the rest;
#   3. the table lists, by original name, the module's exports (default visibility, not C++) - what dlsym finds on
#      Linux - and, for a server library, every function, which save games store by name (think/touch functions).
# Usage: xmod.py PREFIX MODE OUT_O OUT_C MAIN_ARCHIVE [SUPPORT_ARCHIVES...]
#   MODE: exports | server | keep=REGEX (a support library linked as is: global names matching REGEX keep their
#         names, everything else is renamed - used for FreeType and its zlib/libpng/bzip2 next to the engine's miniz)
# Tools from the environment: CC (gcc), READELF, OBJCOPY, NM, CXX (to find libstdc++.a).
import os, re, subprocess, sys

def tool(var, default):
    return os.environ.get(var, default)

CC = tool('CC', 'gcc'); CXX = tool('CXX', 'g++')
READELF = tool('READELF', 'readelf'); OBJCOPY = tool('OBJCOPY', 'objcopy'); NM = tool('NM', 'nm')

def run(cmd):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    if r.returncode != 0:
        sys.stderr.write('xmod: failed: %s\n%s\n' % (' '.join(cmd), r.stderr[-4000:]))
        sys.exit(1)
    return r.stdout

def stdlib_names():
    names = set()
    for lib in ('libstdc++.a', 'libsupc++.a'):
        path = run([CXX, '-print-file-name=' + lib]).strip()
        if path == lib:   # not found (gcc prints the bare name); a found path may be a Windows one (C:/...)
            continue
        out = subprocess.run([NM, '--defined-only', '-g', path], stdout=subprocess.PIPE,
                             stderr=subprocess.DEVNULL, universal_newlines=True).stdout
        for line in out.splitlines():
            p = line.split()
            if len(p) == 3:
                names.add(p[2])
    return names

def symbols(obj):
    # readelf -sW: Num: Value Size Type Bind Vis [extra] Ndx Name
    syms = []
    for line in run([READELF, '-sW', obj]).splitlines():
        p = line.split()
        if len(p) < 7 or not p[0].endswith(':') or not p[0][:-1].isdigit():
            continue
        typ, bind, vis = p[3], p[4], p[5]
        rest = p[6:]
        while rest and rest[0].startswith('['):   # [VARIANT_PCS] and the like
            rest = rest[1:]
        if len(rest) < 2:
            continue
        ndx, name = rest[0], rest[1]
        syms.append((name, typ, bind, vis, ndx))
    return syms

def main():
    if len(sys.argv) < 6:
        sys.exit(__doc__ if __doc__ else 'usage: xmod.py PREFIX MODE OUT_O OUT_C MAIN_ARCHIVE [SUPPORT...]')
    prefix, mode, out_o, out_c, main_ar = sys.argv[1:6]
    support = sys.argv[6:]
    tmp = out_o + '.tmp.o'
    cmd = [CC, '-r', '-nostdlib', '-o', tmp, '-Wl,--whole-archive', main_ar, '-Wl,--no-whole-archive']
    if support:
        cmd += ['-Wl,--start-group'] + support + ['-Wl,--end-group']
    run(cmd)
    keep = stdlib_names()
    keep_re = re.compile(mode[5:]) if mode.startswith('keep=') else None
    syms = symbols(tmp)
    rename = {}
    exports = []
    funcs = []
    for name, typ, bind, vis, ndx in syms:
        if ndx == 'UND' or typ in ('SECTION', 'FILE') or not name or name.startswith('$'):
            continue   # $x/$d: AArch64 mapping symbols
        if name in keep and bind == 'WEAK':
            continue   # a C++ library instantiation (COMDAT): the same code everywhere, kept shared
        if keep_re and bind in ('GLOBAL', 'WEAK') and keep_re.match(name):
            continue   # mode keep=REGEX: a library's API keeps its names, its internals (and its zlib...) do not
        rename[name] = prefix + '__' + name
        if bind in ('GLOBAL', 'WEAK') and typ in ('FUNC', 'OBJECT'):
            if vis == 'DEFAULT' and not name.startswith('_Z'):
                exports.append(name)
            if mode == 'server' and typ == 'FUNC':
                funcs.append(name)
    with open(out_o + '.syms', 'w') as f:
        for k in sorted(rename):
            f.write('%s %s\n' % (k, rename[k]))
    run([OBJCOPY, '--redefine-syms=' + out_o + '.syms', tmp, out_o])
    os.remove(tmp)
    exports = sorted(set(exports))
    funcs = sorted(set(funcs) - set(exports))
    with open(out_c, 'w') as f:
        f.write('/* Generated by xmod.py: the symbol table of module %s. */\n' % prefix)
        f.write('#include "nx2_modules.h"\n')
        for n in exports + funcs:
            f.write('extern char %s[];\n' % rename[n])
        f.write('const nx2_sym_t %s_exports[] = {\n' % prefix)
        for n in exports:
            f.write('\t{ "%s", %s },\n' % (n, rename[n]))
        f.write('\t{ 0, 0 }\n};\n')
        f.write('const nx2_sym_t %s_funcs[] = {\n' % prefix)
        for n in funcs:
            f.write('\t{ "%s", %s },\n' % (n, rename[n]))
        f.write('\t{ 0, 0 }\n};\n')
    print('%s: %d exports, %d other functions, %d symbols renamed (%d C++ library names kept), %d KiB' % (
        prefix, len(exports), len(funcs), len(rename), len(keep), os.path.getsize(out_o) // 1024))

main()
