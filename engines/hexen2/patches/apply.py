#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# apply.py - the few changes ounze-hexen2 makes to uHexen2 (Hammer of Thyrion), pinned in ../upstream.env.
# Usage: apply.py <uhexen2 source tree>. Idempotent: every change carries a "NXH2" marker and is skipped when present.
# A change whose anchor text is missing stops the script (the pinned commit moved): nothing is guessed.
#
# Most of these follow HeXen2NX (github.com/hazevauks/HeXen2NX, GPL-2.0-or-later, 2026-11): platform detection, BSD
# sockets, no user directories, the sound driver registration, the button names and the console defaults after
# default.cfg. The CD-track music change is ours.
import os
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
done = 0
skipped = 0


def rep(path, old, new, marker):
    global done, skipped
    full = os.path.join(ROOT, path)
    with open(full, encoding='latin-1', newline='') as f:
        text = f.read()
    if marker in text:
        skipped += 1
        return
    if text.count(old) != 1:
        sys.exit('apply.py: anchor for %s not found exactly once in %s (%d)' % (marker, path, text.count(old)))
    text = text.replace(old, new)
    with open(full, 'w', encoding='latin-1', newline='') as f:
        f.write(text)
    done += 1


# --- Platform detection: devkitA64 defines __SWITCH__ (and our flags __SWITCH2__ on Switch 2). Unix-like otherwise.
rep('common/arch_def.h',
    '#elif defined(__riscos__)\n',
    '#elif defined(__SWITCH__)\t\t/* Nintendo Switch / Switch 2: libnx or libounce + newlib. NXH2 arch */\n\n'
    '#   if !defined(PLATFORM_SWITCH)\n#\tdefine\tPLATFORM_SWITCH\t\t1\n#   endif\n'
    '#   if !defined(PLATFORM_UNIX)\n#\tdefine\tPLATFORM_UNIX\t\t1\n#   endif\n\n'
    '#elif defined(__riscos__)\n', 'NXH2 arch')
rep('common/arch_def.h',
    '#if defined(_WIN64)\n#\tdefine\tPLATFORM_STRING\t"Win64"\n',
    '#if defined(__SWITCH2__)\t/* NXH2 platstr */\n#\tdefine\tPLATFORM_STRING\t"Nintendo Switch 2"\n'
    '#elif defined(PLATFORM_SWITCH)\n#\tdefine\tPLATFORM_STRING\t"Nintendo Switch"\n'
    '#elif defined(_WIN64)\n#\tdefine\tPLATFORM_STRING\t"Win64"\n', 'NXH2 platstr')

# --- libnx's sockets are BSD's (struct sockaddr has sa_len).
rep('common/net_sys.h',
    '#if defined(PLATFORM_BSD) || defined(PLATFORM_OSX)\t|| \\\n',
    '#if defined(PLATFORM_BSD) || defined(PLATFORM_OSX)\t|| \\\n    defined(PLATFORM_SWITCH) /* NXH2 bsdsock */ || \\\n',
    'NXH2 bsdsock')

# --- No per-user directories: saves and settings live next to the game data on the SD card.
rep('engine/h2shared/sys.h',
    '    defined(PLATFORM_WINDOWS) || defined(PLATFORM_OS2)\n',
    '    defined(PLATFORM_WINDOWS) || defined(PLATFORM_OS2) || defined(PLATFORM_SWITCH) /* NXH2 userdirs */\n',
    'NXH2 userdirs')

# --- The audout sound driver (src/snd_nx.c).
rep('engine/h2shared/snd_sys.h', '#undef HAVE_AHI_SOUND\n', '#undef HAVE_AHI_SOUND\n#undef HAVE_NX_SOUND /* NXH2 snd-undef */\n',
    'NXH2 snd-undef')
rep('engine/h2shared/snd_sys.h',
    '#define SOUND_NUMDRIVERS\t(HAVE_SDL_SOUND',
    '#if defined(PLATFORM_SWITCH) /* NXH2 snd-have */\n#define HAVE_NX_SOUND\t\t1\n#else\n#define HAVE_NX_SOUND\t\t0\n#endif\n\n'
    '#define SOUND_NUMDRIVERS\t(HAVE_NX_SOUND + HAVE_SDL_SOUND', 'NXH2 snd-have')
rep('engine/h2shared/snd_sys.h', '\tSNDDRV_ID_AHI,\n\tSNDDRV_ID_MAX\n',
    '\tSNDDRV_ID_AHI,\n\tSNDDRV_ID_NX, /* NXH2 snd-id */\n\tSNDDRV_ID_MAX\n', 'NXH2 snd-id')
rep('engine/h2shared/snd_sys.c', '#include "snd_ahi.h"\n',
    '#include "snd_ahi.h"\n#if HAVE_NX_SOUND /* NXH2 snd-decl */\nextern snd_driver_t snddrv_nx;\n#endif\n', 'NXH2 snd-decl')
rep('engine/h2shared/snd_sys.c', '#if HAVE_AHI_SOUND\n\tS_RegisterDriver(&snddrv_ahi);\n',
    '#if HAVE_NX_SOUND /* NXH2 snd-reg */\n\tS_RegisterDriver(&snddrv_nx);\n#endif\n#if HAVE_AHI_SOUND\n\tS_RegisterDriver(&snddrv_ahi);\n',
    'NXH2 snd-reg')

# --- Names for the controller's buttons, so they can be bound in the menu and in config.cfg.
rep('engine/h2shared/keys.h', '#define\tK_AUX32\t\t\t242\n',
    '#define\tK_AUX32\t\t\t242\n\n#if defined(PLATFORM_SWITCH) /* NXH2 keys */\n'
    '/* Switch buttons. + is always K_ESCAPE: it opens the menu. */\n'
    '#define\tK_NX_A\t\t\tK_JOY1\n#define\tK_NX_B\t\t\tK_JOY2\n#define\tK_NX_X\t\t\tK_JOY3\n#define\tK_NX_Y\t\t\tK_JOY4\n'
    '#define\tK_NX_L\t\t\tK_AUX1\n#define\tK_NX_R\t\t\tK_AUX2\n#define\tK_NX_ZL\t\t\tK_AUX3\n#define\tK_NX_ZR\t\t\tK_AUX4\n'
    '#define\tK_NX_MINUS\t\tK_AUX5\n#define\tK_NX_L3\t\t\tK_AUX6\n#define\tK_NX_R3\t\t\tK_AUX7\n'
    '#define\tK_NX_DUP\t\tK_AUX8\n#define\tK_NX_DDOWN\t\tK_AUX9\n#define\tK_NX_DLEFT\t\tK_AUX10\n#define\tK_NX_DRIGHT\t\tK_AUX11\n'
    '#define\tK_NX_SL\t\t\tK_AUX12\n#define\tK_NX_SR\t\t\tK_AUX13\n\n'
    'const char *NX_GetDefaultConfig (void);\n#endif\n', 'NXH2 keys')
rep('engine/hexen2/keys.c', '\t{"MOUSE5", K_MOUSE5},\n',
    '\t{"MOUSE5", K_MOUSE5},\n\n#if defined(PLATFORM_SWITCH) /* NXH2 keynames */\n'
    '\t{"BUTTON_A", K_NX_A},\n\t{"BUTTON_B", K_NX_B},\n\t{"BUTTON_X", K_NX_X},\n\t{"BUTTON_Y", K_NX_Y},\n'
    '\t{"BUTTON_L", K_NX_L},\n\t{"BUTTON_R", K_NX_R},\n\t{"BUTTON_ZL", K_NX_ZL},\n\t{"BUTTON_ZR", K_NX_ZR},\n'
    '\t{"BUTTON_MINUS", K_NX_MINUS},\n\t{"BUTTON_L3", K_NX_L3},\n\t{"BUTTON_R3", K_NX_R3},\n'
    '\t{"BUTTON_DUP", K_NX_DUP},\n\t{"BUTTON_DDOWN", K_NX_DDOWN},\n\t{"BUTTON_DLEFT", K_NX_DLEFT},\n'
    '\t{"BUTTON_DRIGHT", K_NX_DRIGHT},\n\t{"BUTTON_SL", K_NX_SL},\n\t{"BUTTON_SR", K_NX_SR},\n#endif\n',
    'NXH2 keynames')

# --- The console's bindings and settings run right after default.cfg, before config.cfg: what the player changes in
# the menus is kept.
rep('engine/h2shared/cmd.c', '\tCon_Printf ("execing %s\\n", Cmd_Argv(1));\n\n\tCbuf_InsertText (f);\n',
    '\tCon_Printf ("execing %s\\n", Cmd_Argv(1));\n\n'
    '#if defined(PLATFORM_SWITCH) /* NXH2 defaults */\n'
    '\tif (q_strcasecmp (Cmd_Argv(1), "default.cfg") == 0)\n\t\tCbuf_InsertText (NX_GetDefaultConfig ());\n#endif\n'
    '\tCbuf_InsertText (f);\n', 'NXH2 defaults')

# --- CD music from files: src/cd_nx.c answers CDAudio_Play by streaming music/trackNN.ogg through the BGM streamer.
# BGM_PlayCDtrack asks the CD driver first, which would come straight back here.
rep('engine/h2shared/bgmusic.c', '\tif (CDAudio_Play(track, looping) == 0)\n\t\treturn;\t\t\t/* success */\n',
    '#if !defined(PLATFORM_SWITCH) /* NXH2 cdloop */\n\tif (CDAudio_Play(track, looping) == 0)\n\t\treturn;\t\t\t/* success */\n#endif\n',
    'NXH2 cdloop')

# --- h2patch on the console (src/nx_h2patch.c): the delta files are read from the NRO's romfs.
rep('h2patch/h2patch3.c', '#define DELTA_DIR\t"patchdat"\n',
    '#if defined(PLATFORM_SWITCH) /* NXH2 h2patch-dir */\n#define DELTA_DIR\t"romfs:/patchdat"\n#else\n'
    '#define DELTA_DIR\t"patchdat"\n#endif\n', 'NXH2 h2patch-dir')

# --- Start-up screen with a bar (as oUnZeDoom's start screen), instead of the console scrolling while the engine
# starts: the game's "loading" plaque on black and a bar under it in the colours of Hexen II's own loading bars
# (src/ounze_loadbar.h, zlib, the progress model every oUnZe engine shares). Every console print during start-up
# already redraws the screen, so the bar moves with it. Map loads keep Hexen II's own plaque and progress bars.
rep('engine/h2shared/screen.c', 'static void SCR_DrawConsole (void)\n{\n',
    '#if defined(__SWITCH__) /* NXH2 startbar */\n#include "ounze_loadbar.h"\n'
    'static ounze_loadbar scr_startbar;\n\n'
    'static void SCR_StartBarFill (void *ctx, int role, int x, int y, int w, int h)\n{\n'
    '\t/* the outline and fill of Hexen II\'s own loading bars (SCR_DrawLoading) */\n'
    '\tstatic const int colors[4] = { 136, 0, 138, 136 };\n'
    '\t(void) ctx;\n\tDraw_Fill (x, y, w, h, colors[role]);\n}\n\n'
    'static void SCR_DrawStartup (void)\n{\n'
    '\tqpic_t\t*pic = Draw_CachePic ("gfx/menu/loading.lmp");\n\tint\tx, y, w, h;\n\n'
    '\tDraw_Fill (0, 0, vid.width, vid.height, 0);\n'
    '\tif (pic)\n\t{\n\t\ty = (vid.height - pic->height) / 2 - pic->height / 2;\n\t\tDraw_TransPic ((vid.width - pic->width) / 2, y < 0 ? 0 : y, pic);\n\t}\n'
    '\tounze_loadbar_begin (&scr_startbar, Sys_DoubleTime ());\n'
    '\tounze_loadbar_rect (vid.width, vid.height, &x, &y, &w, &h);\n'
    '\tounze_loadbar_draw (&scr_startbar, Sys_DoubleTime (), SCR_StartBarFill, NULL, x, y, w, h);\n'
    '\tscr_copyeverything = 1;\n}\n#endif\n\n'
    'static void SCR_DrawConsole (void)\n{\n'
    '#if defined(__SWITCH__) /* NXH2 startbar: while the engine starts, this screen and not the console */\n'
    '\tif (!host_initialized)\n\t{\n\t\tSCR_DrawStartup ();\n\t\treturn;\n\t}\n#endif\n', 'NXH2 startbar')

# --- Network play: the console's own address comes from the system. gethostbyname(gethostname()) asks a name server.
rep('engine/hexen2/net_udp.c', '\tmyAddr.s_addr = htonl(INADDR_LOOPBACK);\n\tif (gethostname(buff, MAXHOSTNAMELEN) != 0)\n',
    '\tmyAddr.s_addr = htonl(INADDR_LOOPBACK);\n#if defined(__SWITCH__) /* NXH2 net-address */\n'
    '\t{\n\t\textern unsigned nxnet_ip (void);\n\t\tmyAddr.s_addr = nxnet_ip ();\n\t}\n\tif (0)\n#else\n'
    '\tif (gethostname(buff, MAXHOSTNAMELEN) != 0)\n#endif\n', 'NXH2 net-address')

print('apply.py: %d change(s) made, %d already there' % (done, skipped))
