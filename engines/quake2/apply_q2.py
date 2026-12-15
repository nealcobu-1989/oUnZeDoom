#!/usr/bin/env python3
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# apply_q2.py Q2PRO_DIR - the Switch changes to Q2PRO's sources (pinned commit, see pins.sh). Each change replaces
# one exact piece of text and is marked "NXQ2" in the result, so running it again changes nothing. Prints ALL_OK last.
# The port's own files (nx/*.c) replace src/unix/system.c, src/unix/hunk.c and the video and sound drivers.
import os
import sys

ROOT = sys.argv[1]
fails = 0


def rep(path, old, new, tag):
    global fails
    p = os.path.join(ROOT, path)
    with open(p, encoding='utf-8', newline='') as f:
        s = f.read()
    if tag in s:
        return
    if s.count(old) != 1:
        print(f'FAIL {path}: {tag} ({s.count(old)} matches)')
        fails += 1
        return
    s = s.replace(old, new)
    with open(p, 'w', encoding='utf-8', newline='') as f:
        f.write(s)
    print(f'ok   {path}: {tag}')


# The game libraries are linked in (q2_sys.c's Sys_LoadLibrary): no file to look for on the SD card.
rep('src/server/game.c',
    '    if (os_access(path, X_OK)) {\n        Com_Printf("Can\'t access %s: %s\\n", path, strerror(errno));\n        return NULL;\n    }\n',
    '#ifndef __SWITCH__ // NXQ2 static-games\n'
    '    if (os_access(path, X_OK)) {\n        Com_Printf("Can\'t access %s: %s\\n", path, strerror(errno));\n        return NULL;\n    }\n'
    '#endif\n',
    'NXQ2 static-games')

# The video driver (q2_vid.c) and the sound driver (q2_snd.c).
rep('src/client/refresh.c',
    '#if USE_SDL\nextern const vid_driver_t   vid_sdl;\n#endif\n',
    '#if USE_SDL\nextern const vid_driver_t   vid_sdl;\n#endif\n\n#ifdef __SWITCH__ // NXQ2 vid\nextern const vid_driver_t   vid_nx;\n#endif\n',
    'NXQ2 vid')
rep('src/client/refresh.c',
    'static const vid_driver_t *const vid_drivers[] = {\n',
    'static const vid_driver_t *const vid_drivers[] = {\n#ifdef __SWITCH__ // NXQ2 vid-list\n    &vid_nx,\n#endif\n',
    'NXQ2 vid-list')
rep('src/client/sound/dma.c',
    '#if USE_SDL\nextern const snddma_driver_t    snddma_sdl;\n#endif\n',
    '#if USE_SDL\nextern const snddma_driver_t    snddma_sdl;\n#endif\n#ifdef __SWITCH__ // NXQ2 snd\nextern const snddma_driver_t    snddma_nx;\n#endif\n',
    'NXQ2 snd')
rep('src/client/sound/dma.c',
    'static const snddma_driver_t *const s_drivers[] = {\n',
    'static const snddma_driver_t *const s_drivers[] = {\n#ifdef __SWITCH__ // NXQ2 snd-list\n    &snddma_nx,\n#endif\n',
    'NXQ2 snd-list')

# Controller buttons as keys, with names for binding (PAD_A ...).
rep('inc/client/keys.h',
    '#define K_MOUSELAST     213\n',
    '#define K_MOUSELAST     213\n\n'
    '// NXQ2 pad-keys: Switch controller buttons\n'
    '#define K_PAD_A         216\n#define K_PAD_B         217\n#define K_PAD_X         218\n#define K_PAD_Y         219\n'
    '#define K_PAD_L         220\n#define K_PAD_R         221\n#define K_PAD_ZL        222\n#define K_PAD_ZR        223\n'
    '#define K_PAD_LSTICK    224\n#define K_PAD_RSTICK    225\n#define K_PAD_MINUS     226\n#define K_PAD_UP        227\n'
    '#define K_PAD_DOWN      228\n#define K_PAD_LEFT      229\n#define K_PAD_RIGHT     230\n#define K_PAD_SL        231\n'
    '#define K_PAD_SR        232\n',
    'NXQ2 pad-keys')
rep('src/client/keys.c',
    '    {"SEMICOLON", \';\'}, // because a raw semicolon separates commands\n',
    '    // NXQ2 pad-names\n'
    '    K(PAD_A), K(PAD_B), K(PAD_X), K(PAD_Y), K(PAD_L), K(PAD_R), K(PAD_ZL), K(PAD_ZR),\n'
    '    K(PAD_LSTICK), K(PAD_RSTICK), K(PAD_MINUS), K(PAD_UP), K(PAD_DOWN), K(PAD_LEFT), K(PAD_RIGHT),\n'
    '    K(PAD_SL), K(PAD_SR),\n\n'
    '    {"SEMICOLON", \';\'}, // because a raw semicolon separates commands\n',
    'NXQ2 pad-names')

# Sticks and gyro: analog movement and look (q2_input.c).
rep('src/client/input.c',
    '    // allow mice to add to the move\n    CL_MouseMove();\n',
    '    // allow mice to add to the move\n    CL_MouseMove();\n\n'
    '#ifdef __SWITCH__ // NXQ2 pad-move\n    nxq2_pad_move(cl.localmove, cl.viewangles, msec);\n#endif\n',
    'NXQ2 pad-move')
rep('src/client/input.c',
    '#include "client.h"\n',
    '#include "client.h"\n#ifdef __SWITCH__ // NXQ2 pad-move-decl\nvoid nxq2_pad_move(float *localmove, float *viewangles, int msec);\n#endif\n',
    'NXQ2 pad-move-decl')

# The controller bindings go in after default.cfg (which unbinds everything) and before the player's config.cfg.
rep('src/common/files.c',
    '    Com_AddConfigFile(COM_DEFAULT_CFG, flag);\n',
    '    Com_AddConfigFile(COM_DEFAULT_CFG, flag);\n#ifdef __SWITCH__ // NXQ2 pad-defaults\n'
    '    { extern void nxq2_exec_defaults(bool); nxq2_exec_defaults(!init); }\n#endif\n',
    'NXQ2 pad-defaults')

# Absolute paths on the console start with a device ("sdmc:/..."): the folders are made from after it, or the first
# mkdir("sdmc:") fails and no config, save or screenshot could be written.
rep('src/common/files.c',
    '    // skip leading slash(es)\n    for (; *ofs == \'/\'; ofs++)\n',
    '#ifdef __SWITCH__ // NXQ2 sdmc-path\n'
    '    {\n        char *colon = strchr(path, \':\');\n        if (colon && colon[1] == \'/\')\n            ofs = colon + 1;\n    }\n'
    '#endif\n\n'
    '    // skip leading slash(es)\n    for (; *ofs == \'/\'; ofs++)\n',
    'NXQ2 sdmc-path')

print('ALL_OK' if not fails else f'{fails} FAILED')
sys.exit(1 if fails else 0)
