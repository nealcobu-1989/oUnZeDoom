#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Compiles vkQuake's GLSL shaders to SPIR-V (gen/shaders/*.spv), on a machine that has glslangValidator. The PC that
# builds the NRO has no glslang, so the results are committed; scripts/bin2c.py turns them into C at build time.
# The list and the variants are those of vkQuake's meson.build at the pinned commit (no spirv-opt pass: the local
# spirv-opt lacks --canonicalize-ids, so this is the path meson takes for debug builds, minus -g).
# The embedded pak (gen/vkquake.pak.deflate and .size) comes from vkQuake's mkpak and "bintoc -c", built natively.
# Usage: gen_shaders.py <vkQuake source> <engines/quake dir>
import os, re, subprocess, sys
V, OUT = sys.argv[1], sys.argv[2]
SH = os.path.join(OUT, 'gen', 'shaders')
os.makedirs(SH, exist_ok=True)
meson = open(os.path.join(V, 'meson.build'), encoding='utf-8').read()
base = re.search(r"^shaders = \[(.*?)^\]", meson, re.S | re.M).group(1)
jobs = []
for src in re.findall(r"'(Shaders/[^']+)'", base):
    name = os.path.basename(src)
    env = ['--target-env', 'vulkan1.1'] if ('sops' in name or 'ssao_mip' in name or '_fp16' in name) else []
    jobs.append((src, name, env))
variants = re.search(r"^shader_variants = \[(.*?)^\]", meson, re.S | re.M).group(1)
for src, name, defs in re.findall(r"\['(Shaders/[^']+)', '([^']+)', \[([^\]]*)\]\]", variants):
    jobs.append((src, name, re.findall(r"'([^']+)'", defs)))
for src, name, args in jobs:
    out = os.path.join(SH, name + '.spv')
    subprocess.check_call(['glslangValidator', '-V', '--quiet'] + args + ['-o', out, os.path.join(V, src)])
print(len(jobs), 'shaders')
