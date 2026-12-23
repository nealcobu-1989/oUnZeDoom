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
# A config.cfg saved with an older controller scheme gets the current bindings once (q2_input.c, nx_pad_layout).
rep('src/common/files.c',
    '    Com_AddConfigFile(COM_CONFIG_CFG, FS_TYPE_REAL | flag);\n',
    '    Com_AddConfigFile(COM_CONFIG_CFG, FS_TYPE_REAL | flag);\n#ifdef __SWITCH__ // NXQ2 layout-after-config\n'
    '    { extern void nxq2_after_config(void); nxq2_after_config(); }\n#endif\n',
    'NXQ2 layout-after-config')
# The left stick's walk goes into the command sent to the server too: CL_FinalizeCmd rebuilds the move from the keys
# alone, so the player aimed and fired but never walked (console test).
rep('src/client/input.c',
    '    // add mouse forward/side movement\n    move[0] += cl.mousemove[0];\n    move[1] += cl.mousemove[1];\n',
    '    // add mouse forward/side movement\n    move[0] += cl.mousemove[0];\n    move[1] += cl.mousemove[1];\n'
    '#ifdef __SWITCH__ // NXQ2 pad-finalize\n    { extern void nxq2_pad_finalize(float *); nxq2_pad_finalize(move); }\n#endif\n',
    'NXQ2 pad-finalize')

# Absolute paths on the console start with a device ("sdmc:/..."): the folders are made from after it, or the first
# mkdir("sdmc:") fails and no config, save or screenshot could be written.
rep('src/common/files.c',
    '    // skip leading slash(es)\n    for (; *ofs == \'/\'; ofs++)\n',
    '#ifdef __SWITCH__ // NXQ2 sdmc-path\n'
    '    {\n        char *colon = strchr(path, \':\');\n        if (colon && colon[1] == \'/\')\n            ofs = colon + 1;\n    }\n'
    '#endif\n\n'
    '    // skip leading slash(es)\n    for (; *ofs == \'/\'; ofs++)\n',
    'NXQ2 sdmc-path')

# Loading screen with a bar (as oUnZeDoom's start screen) instead of the half-screen console that scrolls while a
# map loads: from connecting to the first frame, the game's "loading" plaque on black with a bar under it
# (ounze_loadbar.h, zlib, the progress model every oUnZe engine shares). CL_PrepRefresh reports its real counts
# (models, images, client skins) and redraws that frame at most 15 times a second, through the plaque of a level
# change too. developer 1 keeps the console, as upstream does for the plaque.
import shutil
shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'nx', 'ounze_loadbar.h'),
                os.path.join(ROOT, 'src/client/ounze_loadbar.h'))
rep('src/client/client.h', 'void    SCR_EndLoadingPlaque(void);\n',
    'void    SCR_EndLoadingPlaque(void);\nvoid    SCR_LoadingProgress(int units_add, int units_done); // NXQ2 loadbar-h\n', 'NXQ2 loadbar-h')
rep('src/client/screen.c', 'static void SCR_DrawLoading(void)\n{\n',
    '// NXQ2 loadbar: loading screen and bar (ounze_loadbar.h)\n'
    '#include "ounze_loadbar.h"\n'
    'static ounze_loadbar scr_loadbar;\n\n'
    'static double SCR_LoadBarNow(void)\n{\n    return Sys_Milliseconds() / 1000.0;\n}\n\n'
    'static void SCR_LoadBarFill(void *ctx, int role, int x, int y, int w, int h)\n{\n'
    '    // Quake II\'s HUD amber on dark steel\n'
    '    static const uint32_t colors[4] = {\n'
    '        MakeColor(123, 107, 79, 255), MakeColor(19, 19, 19, 255),\n'
    '        MakeColor(231, 151, 31, 255), MakeColor(255, 219, 115, 255)\n    };\n'
    '    (void)ctx;\n    R_DrawFill32(x, y, w, h, colors[role]);\n}\n\n'
    'static void SCR_DrawLoadBar(void)\n{\n    int x, y, w, h;\n\n'
    '    R_SetScale(1.0f);\n'
    '    ounze_loadbar_begin(&scr_loadbar, SCR_LoadBarNow());\n'
    '    ounze_loadbar_rect(r_config.width, r_config.height, &x, &y, &w, &h);\n'
    '    ounze_loadbar_draw(&scr_loadbar, SCR_LoadBarNow(), SCR_LoadBarFill, NULL, x, y, w, h);\n}\n\n'
    '// From connecting to the first frame of the map: the loading screen, not the console.\n'
    'static bool SCR_LoadingScreenWanted(void)\n{\n'
    '#if USE_DEBUG\n    if (developer->integer)\n        return false;\n#endif\n'
    '    return cls.state >= ca_challenging && cls.state < ca_active;\n}\n\n'
    'static void SCR_DrawLoadingScreen(void)\n{\n    int x, y, w, h;\n\n'
    '    R_DrawFill8(0, 0, r_config.width, r_config.height, 0);\n'
    '    R_SetScale(scr.hud_scale);\n'
    '    R_GetPicSize(&w, &h, scr.loading_pic);\n'
    '    x = (r_config.width * scr.hud_scale - w) / 2;\n'
    '    y = (r_config.height * scr.hud_scale - h) / 2;\n'
    '    R_DrawPic(x, y, scr.loading_pic);\n'
    '    R_SetScale(1.0f);\n'
    '    SCR_DrawLoadBar();\n}\n\n'
    'void SCR_LoadingProgress(int units_add, int units_done)\n{\n'
    '    unsigned saved;\n\n'
    '    ounze_loadbar_begin(&scr_loadbar, SCR_LoadBarNow());\n'
    '    ounze_loadbar_add(&scr_loadbar, units_add);\n    ounze_loadbar_step(&scr_loadbar, units_done);\n'
    '    if (!scr.initialized || !ounze_loadbar_due(&scr_loadbar, SCR_LoadBarNow()))\n        return;\n'
    '    if (!SCR_LoadingScreenWanted()) // never a world view from here: it may be half loaded\n        return;\n'
    '    // one loading frame, through the plaque too (the screen stays frozen for everything else)\n'
    '    saved = cls.disable_screen;\n    cls.disable_screen = 0;\n'
    '    if (saved)\n        scr.draw_loading = true;\n'
    '    SCR_UpdateScreen();\n'
    '    scr.draw_loading = false;\n    cls.disable_screen = saved;\n}\n\n'
    'static void SCR_DrawLoading(void)\n{\n', 'NXQ2 loadbar')
rep('src/client/screen.c', '    R_DrawPic(x, y, scr.loading_pic);\n\n    R_SetScale(1.0f);\n}\n',
    '    R_DrawPic(x, y, scr.loading_pic);\n\n    R_SetScale(1.0f);\n    SCR_DrawLoadBar(); // NXQ2 loadbar-plaque\n}\n',
    'NXQ2 loadbar-plaque')
rep('src/client/screen.c', '    R_BeginFrame();\n\n    // do 3D refresh drawing\n    SCR_DrawActive();\n',
    '    R_BeginFrame();\n\n'
    '    if (SCR_LoadingScreenWanted()) { // NXQ2 loadbar-screen\n'
    '        SCR_DrawLoadingScreen();\n        UI_Draw(cls.realtime);\n        R_EndFrame();\n        recursive--;\n        return;\n    }\n'
    '    if ((cls.state == ca_active && !scr.draw_loading) || cls.state <= ca_disconnected)\n'
    '        ounze_loadbar_end(&scr_loadbar);\n\n'
    '    // do 3D refresh drawing\n    SCR_DrawActive();\n', 'NXQ2 loadbar-screen')
# CL_PrepRefresh: the map, then each model, image and client skin.
rep('src/client/precache.c', '    // register models, pics, and skins\n    R_BeginRegistration(cl.mapname);\n',
    '    // register models, pics, and skins\n    SCR_LoadingProgress(0, 0); // NXQ2 loadbar-map\n'
    '    R_BeginRegistration(cl.mapname);\n'
    '    {\n        int n = 0;\n'
    '        for (i = 2; i < cl.csr.max_models && cl.configstrings[cl.csr.models + i][0]; i++)\n            n++;\n'
    '        for (i = 1; i < cl.csr.max_images && cl.configstrings[cl.csr.images + i][0]; i++)\n            n++;\n'
    '        for (i = 0; i < MAX_CLIENTS; i++)\n            if (cl.configstrings[cl.csr.playerskins + i][0])\n                n++;\n'
    '        SCR_LoadingProgress(n, 0);\n    }\n', 'NXQ2 loadbar-map')
rep('src/client/precache.c', '        cl.model_draw[i] = R_RegisterModel(name);\n',
    '        cl.model_draw[i] = R_RegisterModel(name);\n        SCR_LoadingProgress(0, 1); // NXQ2 loadbar-models\n',
    'NXQ2 loadbar-models')
rep('src/client/precache.c', '        cl.image_precache[i] = CL_RegisterImage(name);\n',
    '        cl.image_precache[i] = CL_RegisterImage(name);\n        SCR_LoadingProgress(0, 1); // NXQ2 loadbar-images\n',
    'NXQ2 loadbar-images')
rep('src/client/precache.c', '        CL_LoadClientinfo(&cl.clientinfo[i], name);\n',
    '        CL_LoadClientinfo(&cl.clientinfo[i], name);\n        SCR_LoadingProgress(0, 1); // NXQ2 loadbar-clients\n',
    'NXQ2 loadbar-clients')

# FFmpeg reads "sdmc:/switch/..." as a URL of an unknown "sdmc" protocol ("Protocol not found"), so the re-release's
# cinematics (video/*.ogv) and music (music/*.ogg) never opened. "file:" in front makes it a plain file again.
rep('src/client/cin.c',
    '            ret = avformat_open_input(&cin.fmt_ctx, fullname, fmt_cache[i], NULL);\n',
    '            {   // NXQ2 file-url\n'
    '                char url[MAX_OSPATH + 8];\n'
    '                Q_snprintf(url, sizeof(url), "file:%s", fullname);\n'
    '                ret = avformat_open_input(&cin.fmt_ctx, url, fmt_cache[i], NULL);\n'
    '            }\n',
    'NXQ2 file-url')
rep('src/client/sound/ogg.c',
    '    ret = avformat_open_input(&ogg.fmt_ctx, path, fmt, NULL);\n',
    '    {   // NXQ2 file-url-ogg\n'
    '        char url[MAX_OSPATH + 8];\n'
    '        Q_snprintf(url, sizeof(url), "file:%s", path);\n'
    '        ret = avformat_open_input(&ogg.fmt_ctx, url, fmt, NULL);\n'
    '    }\n',
    'NXQ2 file-url-ogg')
# Console test: after the first map of a new game the game played (sounds, music, the mission text) behind a screen
# that stayed on the loading frame; the first trace showed no screen update after the load at all. Now one log line
# each time what decides the screen changes (connection state, the frozen-screen plaque, a full-screen menu, where
# the keys go), taken before the frozen check, and one when the plaque goes up or down or the game becomes active.
# Safety net: while playing (ca_active) the plaque has no reason to stay up: after 1.5 s it is lifted, and logged.
rep('src/client/screen.c',
    '    SCR_UpdateScreen();\n    scr.draw_loading = false;\n    cls.disable_screen = saved;\n}\n',
    '    scr_in_progress = true; // NXQ2 screen-trace-flag\n    SCR_UpdateScreen();\n    scr_in_progress = false;\n'
    '    scr.draw_loading = false;\n    cls.disable_screen = saved;\n}\n',
    'NXQ2 screen-trace-flag')
rep('src/client/screen.c', 'static ounze_loadbar scr_loadbar;\n',
    'static ounze_loadbar scr_loadbar;\nstatic bool scr_in_progress; // NXQ2 screen-trace-var\n', 'NXQ2 screen-trace-var')
rep('src/client/screen.c',
    '    // if the screen is disabled (loading plaque is up), do nothing at all\n    if (cls.disable_screen) {\n',
    '    if (!scr_in_progress) { // NXQ2 screentrace-main\n'
    '        static int last_state = -1, last_frozen = -1, last_menu = -1, last_keys = -1;\n'
    '        int frozen = cls.disable_screen != 0, menu = !UI_IsTransparent(), keys = cls.key_dest;\n'
    '        if (frozen && cls.state == ca_active && Sys_Milliseconds() - cls.disable_screen > 1500) {\n'
    '            Com_Printf("[screen] the loading plaque was still up while playing: lifted\\n");\n'
    '            cls.disable_screen = 0;\n            frozen = 0;\n        }\n'
    '        if (cls.state != last_state || frozen != last_frozen || menu != last_menu || keys != last_keys) {\n'
    '            Com_Printf("[screen] state %d, frozen %d, full-screen menu %d, keys 0x%x, loading screen %d\\n",\n'
    '                       cls.state, frozen, menu, keys, SCR_LoadingScreenWanted());\n'
    '            last_state = cls.state; last_frozen = frozen; last_menu = menu; last_keys = keys;\n'
    '        }\n'
    '    }\n'
    '    // if the screen is disabled (loading plaque is up), do nothing at all\n    if (cls.disable_screen) {\n',
    'NXQ2 screentrace-main')
rep('src/client/screen.c', '    scr.draw_loading = true;\n    SCR_UpdateScreen();\n\n    cls.disable_screen = Sys_Milliseconds();\n',
    '    scr.draw_loading = true;\n    SCR_UpdateScreen();\n\n    cls.disable_screen = Sys_Milliseconds();\n'
    '    Com_Printf("[screen] loading plaque up (state %d)\\n", cls.state); // NXQ2 plaque-trace\n', 'NXQ2 plaque-trace')
rep('src/client/screen.c', '    cls.disable_screen = 0;\n    Con_ClearNotify_f();\n}\n',
    '    if (cls.disable_screen) // NXQ2 plaque-trace-end\n        Com_Printf("[screen] loading plaque down (state %d)\\n", cls.state);\n'
    '    cls.disable_screen = 0;\n    Con_ClearNotify_f();\n}\n', 'NXQ2 plaque-trace-end')
rep('src/client/entities.c', 'static void set_active_state(void)\n{\n    cls.state = ca_active;\n',
    'static void set_active_state(void)\n{\n    Com_Printf("[screen] first frame of the map: playing\\n"); // NXQ2 active-trace\n    cls.state = ca_active;\n',
    'NXQ2 active-trace')

# The ReRelease's MD5 models are animated on the GPU (shader storage), and on the console the arm of the view weapon
# came out as flat triangles with bright jagged streaks (photo, the blaster in base1) while the gun itself was fine.
# The models' MD2 frames are drawn instead until GPU skinning works here; gl_md5_use 1 in the console turns MD5 back on.
rep('src/refresh/main.c',
    '    gl_md5_use = Cvar_Get("gl_md5_use", "1", 0);\n',
    '#ifdef __SWITCH__ // NXQ2 md5-off\n    gl_md5_use = Cvar_Get("gl_md5_use", "0", 0);\n#else\n'
    '    gl_md5_use = Cvar_Get("gl_md5_use", "1", 0);\n#endif\n',
    'NXQ2 md5-off')

# On OpenGL ES the shaders asked for "mediump" floats and ints in every stage. PC drivers ignore it; the Switch 2's GPU
# has real 16-bit floats, and vertex positions, depth and fog distances lose their precision in them: objects and doors
# flickered against the floor when the view moved, and the fog had a visible shell around the player (console test).
rep('src/refresh/shader.c',
    '        GLSL(precision mediump float;)\n        if (bits & GLS_MESH_ANY)\n            GLSL(precision mediump int;)\n',
    '        GLSL(precision highp float;) // NXQ2 highp\n        GLSL(precision highp int;)\n',
    'NXQ2 highp')

# The server list (menu "browse q2servers.com") without libcurl: q2_http.c.
rep('src/client/ui/servers.c',
    '            Com_Printf("Can\'t fetch \'%s\', no HTTP support compiled in.\\n", s);\n',
    '            { // NXQ2 http-list\n'
    '                extern int nxq2_http_get(const char *url, char **out);\n                char *list;\n'
    '                len = nxq2_http_get(s, &list);\n'
    '                if (len < 0) {\n                    Com_Printf("Couldn\'t get the server list from %s\\n", s);\n                    continue;\n                }\n'
    '                (*parse)(list, len, chunk);\n                free(list);\n            }\n', 'NXQ2 http-list')

print('ALL_OK' if not fails else f'{fails} FAILED')
sys.exit(1 if fails else 0)
