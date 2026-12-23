#!/usr/bin/env python3
"""Changes to the re-release's game code (id-Software/quake2-rerelease-dll, or a mod made from it) so that GCC builds
it. usage: apply_rrgame.py <folder with g_main.cpp>"""
import os
import sys

R = sys.argv[1]
ok = True


def rep(path, old, new, tag, count=1):
    global ok
    p = os.path.join(R, path)
    s = open(p, encoding='latin-1', newline='').read().replace('\r\n', '\n')
    if tag in s:
        return
    if s.count(old) != count:
        print('FAIL', path, tag, s.count(old))
        ok = False
        return
    open(p, 'w', encoding='latin-1', newline='').write(s.replace(old, new))


rep('q_std.h', '#include <string_view>\n', '#include <string_view>\n#include <cmath> // NXRR std-math\nusing std::isnan;\nusing std::isinf;\n', 'NXRR std-math')
rep('g_local.h', 'auto format(const edict_t &p, FormatContext &ctx) -> decltype(ctx.out())',
    'auto format(const edict_t &p, FormatContext &ctx) const -> decltype(ctx.out()) /* NXRR const-edict */', 'NXRR const-edict')
rep('q_vec3.h', 'auto format(const vec3_t &p, FormatContext &ctx) -> decltype(ctx.out())',
    'auto format(const vec3_t &p, FormatContext &ctx) const -> decltype(ctx.out()) /* NXRR const-vec3 */', 'NXRR const-vec3')

# trigger_safe_fall, which community maps use: one landing without damage for who touches it in the air.
rep('g_trigger.cpp', 'void SP_trigger_gravity(edict_t *self)\n{',
    '// NXRR safe-fall\nTOUCH(trigger_safe_fall_touch) (edict_t *self, edict_t *other, const trace_t &tr, bool other_touching_self) -> void\n{\n'
    '\tif (other->client && !other->groundentity)\n\t\tother->client->landmark_free_fall = true;\n}\n\n'
    'void SP_trigger_safe_fall(edict_t *self)\n{\n\tInitTrigger(self);\n\tself->touch = trigger_safe_fall_touch;\n\tgi.linkentity(self);\n}\n\n'
    'void SP_trigger_gravity(edict_t *self)\n{', 'NXRR safe-fall')
rep('g_spawn.cpp', 'void SP_trigger_gravity(edict_t *self);\n', 'void SP_trigger_gravity(edict_t *self);\nvoid SP_trigger_safe_fall(edict_t *self); // NXRR safe-fall-decl\n', 'NXRR safe-fall-decl')
rep('g_spawn.cpp', '\t{ "trigger_gravity", SP_trigger_gravity },\n', '\t{ "trigger_gravity", SP_trigger_gravity },\n\t{ "trigger_safe_fall", SP_trigger_safe_fall }, // NXRR safe-fall-list\n', 'NXRR safe-fall-list')

print('ALL_OK' if ok else 'SOME_FAILED')
sys.exit(0 if ok else 1)
