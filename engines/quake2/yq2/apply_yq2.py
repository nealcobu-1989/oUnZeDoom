#!/usr/bin/env python3
# Copyright 2026 oUnZe contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# apply_yq2.py YQ2_DIR - the Switch changes to Yamagi Quake II Remaster (pinned commit, see ../pins.sh). Each change
# replaces one exact piece of text and is marked "NXQ2", so running it again changes nothing. Prints ALL_OK last.
# The port's own files (yq2_sys.c, yq2_hunk.c) take the place of src/backends/unix/{main,system,signalhandler}.c and
# shared/hunk.c, which the build leaves out.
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


# The main loop asks the system every frame whether the program should close (HOME menu > close), and quits cleanly
# when it should, so the port's exit path runs.
rep('src/common/frame.c',
    '\t/* The mainloop. The legend. */\n\twhile (1)\n\t{\n',
    '\t/* The mainloop. The legend. */\n#ifdef __SWITCH__ // NXQ2 applet-loop\n'
    '\textern qboolean NXYQ2_AppletLoop(void);\n\twhile (NXYQ2_AppletLoop())\n#else\n\twhile (1)\n#endif\n\t{\n',
    'NXQ2 applet-loop')
rep('src/common/frame.c',
    '\t\tQcommon_Frame(newtime - oldtime);\n\t\toldtime = newtime;\n\t}\n}\n',
    '\t\tQcommon_Frame(newtime - oldtime);\n\t\toldtime = newtime;\n\t}\n'
    '#ifdef __SWITCH__ // NXQ2 applet-quit\n\tCom_Quit();\n#endif\n}\n',
    'NXQ2 applet-quit')

# The renderer is linked in (yq2_sys.c's Sys_LoadLibrary): only "vk" exists, and it is the default.
rep('src/client/vid/vid.c',
    '\tchar reflib_path[MAX_OSPATH] = {0};\n\tVID_GetRendererLibPath(renderer, reflib_path, sizeof(reflib_path));\n\n\tif (Sys_IsFile(reflib_path))',
    '#ifdef __SWITCH__ // NXQ2 static-ref\n\treturn strcmp(renderer, "vk") == 0;\n#endif\n'
    '\tchar reflib_path[MAX_OSPATH] = {0};\n\tVID_GetRendererLibPath(renderer, reflib_path, sizeof(reflib_path));\n\n\tif (Sys_IsFile(reflib_path))',
    'NXQ2 static-ref')
rep('src/client/vid/vid.c',
    'vid_renderer = Cvar_Get("vid_renderer", "gl3", CVAR_ARCHIVE);',
    '#ifdef __SWITCH__ // NXQ2 default-vk\n\tvid_renderer = Cvar_Get("vid_renderer", "vk", CVAR_ARCHIVE);\n#else\n'
    '\tvid_renderer = Cvar_Get("vid_renderer", "gl3", CVAR_ARCHIVE);\n#endif',
    'NXQ2 default-vk')

# Single player: the console may have slept (HOME menu, sleep mode); the local client must not time out then.
# (The same change as NXQuake2's, by fgsfds.)
rep('src/server/sv_main.c',
    '\tdroppoint = svs.realtime - 1000 * timeout->value;\n',
    '#ifdef __SWITCH__ // NXQ2 sp-timeout\n\tif (maxclients->value == 1)\n\t{\n\t\treturn;\n\t}\n#endif\n'
    '\tdroppoint = svs.realtime - 1000 * timeout->value;\n',
    'NXQ2 sp-timeout')

# misc.c uses getcwd(), whose header it includes only for the systems it names.
rep('src/backends/generic/misc.c',
    '#if defined(__linux) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__sun) || defined(__APPLE__)\n#include <unistd.h>',
    '#if defined(__linux) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__sun) || defined(__APPLE__) || defined(__SWITCH__) /* NXQ2 unistd */\n#include <unistd.h>',
    'NXQ2 unistd')

print('ALL_OK' if not fails else f'{fails} FAILED')
sys.exit(1 if fails else 0)
