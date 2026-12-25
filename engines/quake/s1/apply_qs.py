#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Switch 1: patches QuakeSpasm (pinned in pin.sh) with the Switch layer of QuakespasmNX by fgsfds (GPLv2), redone on
# the current QuakeSpasm, which plays the 2021 re-release and its 2026 update. Then copies s1/overlay (glad, main,
# net) and the port's shared files (overlay/Quake/platform/nx: launcher, nx_hal...) into Quake/nx.
# Idempotent ("NXPORT <tag>" markers). Usage: apply_qs.py <QuakeSpasm tree>. Prints ALL_OK last.
import os, shutil, sys
ROOT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
ok = True

def rep(rel, old, new, tag):
    global ok
    p = os.path.join(ROOT, rel)
    s = open(p, encoding='latin-1', newline='').read()
    if tag in s:
        return
    if s.count(old) != 1:
        print(f'FAILED {rel}: {tag} ({s.count(old)} matches)'); ok = False; return
    open(p, 'w', encoding='latin-1', newline='').write(s.replace(old, new))
    print('ok', rel, tag)

Q = 'Quake/'
# newlib + libnx: a unix for QuakeSpasm (QuakespasmNX arch_def.h); libnx's sockaddr has sa_len (net_sys.h).
rep(Q + 'arch_def.h', '    defined(__QNX__) || defined(__QNXNTO__)\n#   if !defined(PLATFORM_UNIX)',
    '    defined(__QNX__) || defined(__QNXNTO__) || defined(__SWITCH__) /* NXPORT arch */\n#   if !defined(PLATFORM_UNIX)', 'NXPORT arch')
rep(Q + 'net_sys.h', '#if defined(PLATFORM_BSD) || defined(PLATFORM_OSX)	|| \\\n',
    '#if defined(__SWITCH__) /* NXPORT sa_len */ || defined(PLATFORM_BSD) || defined(PLATFORM_OSX)	|| \\\n', 'NXPORT sa_len')

# OpenGL: devkitPro's switch-mesa has EGL and no libGL, so every GL function comes through glad (QuakespasmNX's
# glad, a GL 3.2 compatibility loader), loaded with SDL_GL_GetProcAddress once the context exists.
rep(Q + 'quakedef.h', '#if defined(SDL_FRAMEWORK) || defined(NO_SDL_CONFIG)\n#if defined(USE_SDL2)\n#ifdef __EMSCRIPTEN__\n',
    '#ifdef __SWITCH__ /* NXPORT gl-include: QuakespasmNX */\n#include <SDL2/SDL.h>\n#include <EGL/egl.h>\n#include "glad/glad.h"\n'
    '#elif defined(SDL_FRAMEWORK) || defined(NO_SDL_CONFIG)\n#if defined(USE_SDL2)\n#ifdef __EMSCRIPTEN__\n', 'NXPORT gl-include')
rep(Q + 'glquake.h', '#ifndef GLQUAKE_H\n#define GLQUAKE_H\n',
    '#ifndef GLQUAKE_H\n#define GLQUAKE_H\n\n#ifdef __SWITCH__ /* NXPORT glad-names: GL 3.2 has these in core (QuakespasmNX) */\n'
    '#define GL_TEXTURE0_ARB GL_TEXTURE0\n#define GL_TEXTURE1_ARB GL_TEXTURE1\n'
    '#define PFNGLMULTITEXCOORD2FARBPROC PFNGLMULTITEXCOORD2FPROC\n#define PFNGLACTIVETEXTUREARBPROC PFNGLACTIVETEXTUREPROC\n'
    '#define PFNGLCLIENTACTIVETEXTUREARBPROC PFNGLCLIENTACTIVETEXTUREPROC\n#define PFNGLBINDBUFFERARBPROC PFNGLBINDBUFFERPROC\n'
    '#define PFNGLBUFFERDATAARBPROC PFNGLBUFFERDATAPROC\n#define PFNGLBUFFERSUBDATAARBPROC PFNGLBUFFERSUBDATAPROC\n'
    '#define PFNGLDELETEBUFFERSARBPROC PFNGLDELETEBUFFERSPROC\n#define PFNGLGENBUFFERSARBPROC PFNGLGENBUFFERSPROC\n#endif\n',
    'NXPORT glad-names')
rep(Q + 'gl_vidsdl.c', '	q_snprintf(caption, sizeof(caption), "QuakeSpasm " QUAKESPASM_VER_STRING);\n',
    '#ifdef __SWITCH__ /* NXPORT gl32: a GL 3.2 compatibility context (QuakespasmNX) */\n'
    '	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);\n'
    '	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);\n	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);\n#endif\n'
    '	q_snprintf(caption, sizeof(caption), "QuakeSpasm " QUAKESPASM_VER_STRING);\n', 'NXPORT gl32')
rep(Q + 'gl_vidsdl.c', '		flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN;\n\n		if (vid_borderless.value)\n',
    '#ifdef __SWITCH__ /* NXPORT window: the whole screen */\n		flags = SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN;\n#else\n'
    '		flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN;\n#endif\n\n		if (vid_borderless.value)\n', 'NXPORT window')
rep(Q + 'gl_vidsdl.c', '	/* Ensure the window is not fullscreen */\n	if (VID_GetFullscreen ())\n',
    '#ifndef __SWITCH__ /* NXPORT nowinops: no window positions or fullscreen switches on the console (QuakespasmNX) */\n'
    '	/* Ensure the window is not fullscreen */\n	if (VID_GetFullscreen ())\n', 'NXPORT nowinops')
rep(Q + 'gl_vidsdl.c', '	SDL_ShowWindow (draw_context);\n	SDL_RaiseWindow (draw_context);\n\n	/* Create GL context if needed */\n',
    '	SDL_ShowWindow (draw_context);\n	SDL_RaiseWindow (draw_context);\n#endif /* NXPORT nowinops-end */\n\n	/* Create GL context if needed */\n',
    'NXPORT nowinops-end')
rep(Q + 'gl_vidsdl.c', '		if (!gl_context)\n			Sys_Error("Couldn\'t create GL context");\n',
    '		if (!gl_context)\n			Sys_Error("Couldn\'t create GL context");\n'
    '#ifdef __SWITCH__ /* NXPORT glad-load */\n		if (!gladLoadGLLoader(SDL_GL_GetProcAddress))\n'
    '			Sys_Error("Couldn\'t load GL function pointers: %s\\n", SDL_GetError());\n#endif\n', 'NXPORT glad-load')

# Controllers: keys follow the Nintendo labels (A confirms, B goes back), as in QuakespasmNX; gyro aiming with
# QuakespasmNX's cvars and math, the motion data read through nx_hal.
rep(Q + 'in_sdl.c',
    '		case SDL_CONTROLLER_BUTTON_A: return K_ABUTTON;\n		case SDL_CONTROLLER_BUTTON_B: return K_BBUTTON;\n'
    '		case SDL_CONTROLLER_BUTTON_X: return K_XBUTTON;\n		case SDL_CONTROLLER_BUTTON_Y: return K_YBUTTON;\n',
    '#ifdef __SWITCH__ /* NXPORT labels (QuakespasmNX) */\n'
    '		case SDL_CONTROLLER_BUTTON_A: return K_BBUTTON;\n		case SDL_CONTROLLER_BUTTON_B: return K_ABUTTON;\n'
    '		case SDL_CONTROLLER_BUTTON_X: return K_YBUTTON;\n		case SDL_CONTROLLER_BUTTON_Y: return K_XBUTTON;\n#else\n'
    '		case SDL_CONTROLLER_BUTTON_A: return K_ABUTTON;\n		case SDL_CONTROLLER_BUTTON_B: return K_BBUTTON;\n'
    '		case SDL_CONTROLLER_BUTTON_X: return K_XBUTTON;\n		case SDL_CONTROLLER_BUTTON_Y: return K_YBUTTON;\n#endif\n',
    'NXPORT labels')
rep(Q + 'in_sdl.c', '#include "quakedef.h"\n',
    '#include "quakedef.h"\n#ifdef __SWITCH__ /* NXPORT gyro-cvars (QuakespasmNX) */\n#include "nx/nx_hal.h"\n'
    'static cvar_t gyro_enable = { "gyro_enable", "1", CVAR_ARCHIVE };\nstatic cvar_t gyro_invert_y = { "gyro_invert_y", "0", CVAR_ARCHIVE };\n'
    'static cvar_t gyro_invert_x = { "gyro_invert_x", "0", CVAR_ARCHIVE };\nstatic cvar_t gyro_sens_x = { "gyro_sensitivity_x", "3.0", CVAR_ARCHIVE };\n'
    'static cvar_t gyro_sens_z = { "gyro_sensitivity_z", "3.0", CVAR_ARCHIVE };\nstatic cvar_t gyro_turn_axis = { "gyro_turn_axis", "0", CVAR_ARCHIVE };\n#endif\n',
    'NXPORT gyro-cvars')
rep(Q + 'in_sdl.c', '	Cvar_RegisterVariable(&joy_enable);\n',
    '	Cvar_RegisterVariable(&joy_enable);\n#ifdef __SWITCH__ /* NXPORT gyro-register */\n'
    '	Cvar_RegisterVariable(&gyro_enable);\n	Cvar_RegisterVariable(&gyro_invert_x);\n	Cvar_RegisterVariable(&gyro_invert_y);\n'
    '	Cvar_RegisterVariable(&gyro_sens_x);\n	Cvar_RegisterVariable(&gyro_sens_z);\n	Cvar_RegisterVariable(&gyro_turn_axis);\n'
    '	nxhal_gyro_init();\n#endif\n', 'NXPORT gyro-register')
rep(Q + 'in_sdl.c',
    '	cl.viewangles[PITCH] += lookEased.y * joy_sensitivity_pitch.value * (joy_invert.value ? -1.0 : 1.0) * host_frametime;\n\n'
    '	if (lookEased.x != 0 || lookEased.y != 0)\n',
    '	cl.viewangles[PITCH] += lookEased.y * joy_sensitivity_pitch.value * (joy_invert.value ? -1.0 : 1.0) * host_frametime;\n\n'
    '#ifdef __SWITCH__ /* NXPORT gyro: QuakespasmNX\'s math; nx_hal gives degrees/s, QuakespasmNX used turns/s */\n'
    '	if (gyro_enable.value)\n	{\n		float yaw, pitch, roll;\n		if (nxhal_read_gyro(&yaw, &pitch, &roll))\n		{\n'
    '			const float gyroTurn = (gyro_turn_axis.value ? roll : yaw) / 360.f;\n			const float gyroLook = pitch / 360.f;\n'
    '			if (gyroTurn || gyroLook)\n			{\n				lookEased.x = gyroTurn;\n				lookEased.y = gyroLook;\n'
    '				cl.viewangles[YAW] += gyroTurn * (gyro_invert_x.value ? -100.0 : 100.0) * gyro_sens_z.value * host_frametime;\n'
    '				cl.viewangles[PITCH] -= gyroLook * (gyro_invert_y.value ? -100.0 : 100.0) * gyro_sens_x.value * host_frametime;\n'
    '			}\n		}\n	}\n#endif\n\n	if (lookEased.x != 0 || lookEased.y != 0)\n', 'NXPORT gyro:')

# Leaving: through the port's exit path (main_qs_nx.c): SDL closed (audio thread joined), back to the launcher.
rep(Q + 'sys_sdl_unix.c', 'void Sys_Quit (void)\n{\n	Host_Shutdown();\n\n	exit (0);\n}\n',
    'void Sys_Quit (void)\n{\n	Host_Shutdown();\n\n#ifdef __SWITCH__ /* NXPORT quit */\n	NX_Leave (0);\n#endif\n	exit (0);\n}\n', 'NXPORT quit')
rep(Q + 'sys_sdl_unix.c', '#include "quakedef.h"\n',
    '#include "quakedef.h"\n#ifdef __SWITCH__ /* NXPORT leave-decl */\n__attribute__((noreturn)) void NX_Leave (int code); /* nx/main_qs_nx.c */\n#endif\n',
    'NXPORT leave-decl')
rep(Q + 'sys_sdl_unix.c', '	if (!isDedicated)\n		PL_ErrorDialog(text);\n\n	exit (1);\n',
    '	if (!isDedicated)\n		PL_ErrorDialog(text);\n\n#ifdef __SWITCH__ /* NXPORT error */\n	NX_Leave (1);\n#endif\n	exit (1);\n',
    'NXPORT error')
rep(Q + 'pl_linux.c', 'void PL_ErrorDialog (const char *errorMsg)\n{\n',
    '#ifdef __SWITCH__ /* NXPORT errdialog */\n#include "nx/nx_hal.h"\n#endif\nvoid PL_ErrorDialog (const char *errorMsg)\n{\n'
    '#ifdef __SWITCH__\n	nxhal_show_error(errorMsg);\n	return;\n#endif\n', 'NXPORT errdialog')

# Files: s1/overlay (glad, main, net, Switch 1 window reset), then the port's shared files into Quake/nx (libounze
# through nx_hal_ounze.c, the launcher).
n = 0
def copy(a, b):
    global n
    os.makedirs(os.path.dirname(b), exist_ok=True)
    if not os.path.exists(b) or open(a, 'rb').read() != open(b, 'rb').read():
        shutil.copyfile(a, b); n += 1
src = os.path.join(HERE, 'overlay')
for d, _, files in os.walk(src):
    for f in files:
        copy(os.path.join(d, f), os.path.join(ROOT, os.path.relpath(os.path.join(d, f), src)))
shared = os.path.join(HERE, '..', 'overlay', 'Quake', 'platform', 'nx')
for f in ('nx_hal_ounze.c', 'nx_net.c', 'nx_net.h', 'nx_hal.h', 'nx_i18n.cpp', 'nx_i18n.h', 'nx_i18n_strings.inc', 'nx_ui.cpp', 'nx_ui.h',
          'nxq_launcher.cpp', 'nxq_launcher.h'):
    copy(os.path.join(shared, f), os.path.join(ROOT, 'Quake', 'nx', f))
print('overlay:', n, 'file(s) updated')
print('ALL_OK' if ok else 'SOME_FAILED')
