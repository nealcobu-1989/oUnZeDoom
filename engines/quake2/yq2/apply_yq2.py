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
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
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

# The renderers are linked in (yq2_sys.c's Sys_LoadLibrary): "vk" and "gles3". The launcher picks one for the session and
# the game's own video menu offers only that one: both draw to the same window of the console.
rep('src/client/vid/vid.c',
    '\tchar reflib_path[MAX_OSPATH] = {0};\n\tVID_GetRendererLibPath(renderer, reflib_path, sizeof(reflib_path));\n\n\tif (Sys_IsFile(reflib_path))',
    '#ifdef __SWITCH__ // NXQ2 static-ref\n\textern const char *nxyq2_renderer;\n\treturn strcmp(renderer, nxyq2_renderer) == 0;\n#endif\n'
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

# Loading screen with a bar (as oUnZeDoom's start screen) instead of the console that scrolls while a map loads:
# from connecting to the first frame the screen shows the game's "loading" plaque on black and a bar under it
# (ounze_loadbar.h, zlib, the progress model every oUnZe engine shares; Draw_Fill with the palette's nearest
# colours). CL_PrepRefresh reports its real counts (models, images, clients) and redraws that frame at most 15 times
# a second, the loading plaque of a level change included. developer 1 keeps the console, as upstream does.
import shutil
shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'nx', 'ounze_loadbar.h'),
                os.path.join(ROOT, 'src/client/ounze_loadbar.h'))
rep('src/client/header/screen.h', 'void\tSCR_EndLoadingPlaque(void);\n',
    'void\tSCR_EndLoadingPlaque(void);\nvoid\tSCR_LoadingProgress(int units_add, int units_done); /* NXQ2 loadbar-h */\n', 'NXQ2 loadbar-h')
rep('src/client/cl_screen.c', 'static int scr_draw_loading;\n',
    'static int scr_draw_loading;\n\n'
    '/* NXQ2 loadbar: loading screen and bar (ounze_loadbar.h) */\n'
    '#include "ounze_loadbar.h"\n'
    'static ounze_loadbar scr_loadbar;\n'
    'static int scr_loadbar_colors[4] = {-1, -1, -1, -1};\n\n'
    'static double\nSCR_LoadBarNow(void)\n{\n\treturn Sys_Milliseconds() / 1000.0;\n}\n\n'
    'static void\nSCR_LoadBarFill(void *ctx, int role, int x, int y, int w, int h)\n{\n'
    '\t(void)ctx;\n\tDraw_Fill(x, y, w, h, scr_loadbar_colors[role]);\n}\n\n'
    'static int\nSCR_LoadBarNearest(const unsigned *pal, int r, int g, int b)\n{\n'
    '\tint i, best = 0, bestd = 1 << 30;\n\n\tfor (i = 0; i < 255; i++) /* 255 is transparent */\n\t{\n'
    '\t\tconst byte *p = (const byte *)&pal[i];\n'
    '\t\tint dr = p[0] - r, dg = p[1] - g, db = p[2] - b, d = dr * dr * 3 + dg * dg * 4 + db * db * 2;\n\n'
    '\t\tif (d < bestd)\n\t\t{\n\t\t\tbestd = d;\n\t\t\tbest = i;\n\t\t}\n\t}\n\treturn best;\n}\n\n'
    'static void\nSCR_DrawLoadBar(void)\n{\n\tint x, y, w, h;\n\n'
    '\tif (scr_loadbar_colors[0] < 0)\n\t{\n\t\tunsigned pal[256];\n\n'
    '\t\tmemset(pal, 0, sizeof(pal));\n\t\tVID_GetPalette(NULL, pal);\n'
    '\t\t/* Quake II\'s HUD amber on dark steel */\n'
    '\t\tscr_loadbar_colors[OUNZE_LOADBAR_FRAME] = SCR_LoadBarNearest(pal, 123, 107, 79);\n'
    '\t\tscr_loadbar_colors[OUNZE_LOADBAR_TROUGH] = SCR_LoadBarNearest(pal, 19, 19, 19);\n'
    '\t\tscr_loadbar_colors[OUNZE_LOADBAR_FILL] = SCR_LoadBarNearest(pal, 231, 151, 31);\n'
    '\t\tscr_loadbar_colors[OUNZE_LOADBAR_SHINE] = SCR_LoadBarNearest(pal, 255, 219, 115);\n\t}\n'
    '\tounze_loadbar_begin(&scr_loadbar, SCR_LoadBarNow());\n'
    '\tounze_loadbar_rect(viddef.width, viddef.height, &x, &y, &w, &h);\n'
    '\tounze_loadbar_draw(&scr_loadbar, SCR_LoadBarNow(), SCR_LoadBarFill, NULL, x, y, w, h);\n}\n\n'
    '/* From connecting to the first frame of the map: the loading screen, not the console. */\n'
    'static qboolean\nSCR_LoadingScreenWanted(void)\n{\n'
    '\tif (developer->value || cl.cinematictime > 0)\n\t{\n\t\treturn false;\n\t}\n'
    '\treturn cls.state == ca_connecting || cls.state == ca_connected;\n}\n\n'
    'void\nSCR_LoadingProgress(int units_add, int units_done)\n{\n'
    '\tfloat saved;\n\n'
    '\tounze_loadbar_begin(&scr_loadbar, SCR_LoadBarNow());\n'
    '\tounze_loadbar_add(&scr_loadbar, units_add);\n\tounze_loadbar_step(&scr_loadbar, units_done);\n'
    '\tif (!scr_initialized || !ounze_loadbar_due(&scr_loadbar, SCR_LoadBarNow()))\n\t{\n\t\treturn;\n\t}\n'
    '\tif (!SCR_LoadingScreenWanted()) /* never a world view from here: it may be half loaded */\n\t{\n\t\treturn;\n\t}\n'
    '\t/* one loading frame, through the plaque too (the screen stays frozen for everything else) */\n'
    '\tsaved = cls.disable_screen;\n\tcls.disable_screen = 0;\n'
    '\tif (saved)\n\t{\n\t\tscr_draw_loading = 1;\n\t}\n'
    '\tSCR_UpdateScreen();\n'
    '\tscr_draw_loading = false;\n\tcls.disable_screen = saved;\n}\n', 'NXQ2 loadbar')
rep('src/client/cl_screen.c',
    '\tDraw_GetPicSize(&w, &h, "loading");\n\tDraw_PicScaledAltText((viddef.width - w * scale) / 2, (viddef.height - h * scale) / 2,\n'
    '\t\t"loading", scale, "loading");\n}\n',
    '\tDraw_GetPicSize(&w, &h, "loading");\n\tDraw_PicScaledAltText((viddef.width - w * scale) / 2, (viddef.height - h * scale) / 2,\n'
    '\t\t"loading", scale, "loading");\n\tSCR_DrawLoadBar(); /* NXQ2 loadbar-plaque */\n}\n', 'NXQ2 loadbar-plaque')
rep('src/client/cl_screen.c',
    '\t\t\tDraw_GetPicSize(&w, &h, "loading");\n\t\t\tDraw_PicScaledAltText((viddef.width - w * scale) / 2, (viddef.height - h * scale) / 2,\n'
    '\t\t\t\t"loading", scale, "loading");\n\t\t}\n\n'
    '\t\t/* if a cinematic is supposed to be running,\n',
    '\t\t\tDraw_GetPicSize(&w, &h, "loading");\n\t\t\tDraw_PicScaledAltText((viddef.width - w * scale) / 2, (viddef.height - h * scale) / 2,\n'
    '\t\t\t\t"loading", scale, "loading");\n\t\t\tSCR_DrawLoadBar(); /* NXQ2 loadbar-screen */\n\t\t}\n\n'
    '\t\telse if (SCR_LoadingScreenWanted())\n\t\t{\n'
    '\t\t\tint w, h;\n\n'
    '\t\t\tR_EndWorldRenderpass();\n'
    '\t\t\tif (cl.cinematicpalette_active)\n\t\t\t{\n\t\t\t\tR_SetPalette(NULL);\n\t\t\t\tcl.cinematicpalette_active = false;\n\t\t\t}\n'
    '\t\t\tDraw_Fill(0, 0, viddef.width, viddef.height, 0);\n'
    '\t\t\tDraw_GetPicSize(&w, &h, "loading");\n'
    '\t\t\tDraw_PicScaledAltText((viddef.width - w * scale) / 2, (viddef.height - h * scale) / 2,\n'
    '\t\t\t\t"loading", scale, "loading");\n'
    '\t\t\tSCR_DrawLoadBar();\n'
    '\t\t\tM_Draw();\n\t\t}\n\n'
    '\t\t/* if a cinematic is supposed to be running,\n', 'NXQ2 loadbar-screen')
rep('src/client/cl_screen.c',
    '\t\t\t/* do 3D refresh drawing, and then update the screen */\n\t\t\tSCR_CalcVrect();\n',
    '\t\t\tounze_loadbar_end(&scr_loadbar); /* NXQ2 loadbar-end: in the game (or its menus) */\n'
    '\t\t\t/* do 3D refresh drawing, and then update the screen */\n\t\t\tSCR_CalcVrect();\n', 'NXQ2 loadbar-end')
# CL_PrepRefresh: the map, then each model, image and client skin.
rep('src/client/cl_view.c', '\tCL_PrintInSameLine("\\nMap is loading...");\n\tR_BeginRegistration(mapname);\n',
    '\tCL_PrintInSameLine("\\nMap is loading...");\n\tSCR_LoadingProgress(0, 0); /* NXQ2 loadbar-map */\n'
    '\tR_BeginRegistration(mapname);\n\tSCR_LoadingProgress(0, 0);\n', 'NXQ2 loadbar-map')
rep('src/client/cl_view.c', '\tCL_PrintInSameLine("Models");\n\tSCR_UpdateScreen();\n',
    '\tCL_PrintInSameLine("Models");\n\tSCR_UpdateScreen();\n'
    '\t{ /* NXQ2 loadbar-count: the work ahead */\n\t\tint n = 0;\n\n'
    '\t\tfor (i = 1; i < MAX_MODELS && cl.configstrings[CS_MODELS + i][0]; i++)\n\t\t{\n\t\t\tn++;\n\t\t}\n'
    '\t\tfor (i = 1; i < MAX_IMAGES && cl.configstrings[CS_IMAGES + i][0]; i++)\n\t\t{\n\t\t\tn++;\n\t\t}\n'
    '\t\tfor (i = 0; i < MAX_CLIENTS; i++)\n\t\t{\n\t\t\tif (cl.configstrings[CS_PLAYERSKINS + i][0])\n\t\t\t{\n\t\t\t\tn++;\n\t\t\t}\n\t\t}\n'
    '\t\tSCR_LoadingProgress(n, 0);\n\t}\n', 'NXQ2 loadbar-count')
rep('src/client/cl_view.c',
    '\t\t\tcl.model_clip[i] = (*name == \'*\') ?\n\t\t\t\tCM_InlineModel(name) :\n\t\t\t\tNULL;\n\t\t}\n',
    '\t\t\tcl.model_clip[i] = (*name == \'*\') ?\n\t\t\t\tCM_InlineModel(name) :\n\t\t\t\tNULL;\n\t\t}\n'
    '\t\tSCR_LoadingProgress(0, 1); /* NXQ2 loadbar-models */\n', 'NXQ2 loadbar-models')
rep('src/client/cl_view.c', '\t\tcl.image_precache[i] = Draw_FindPic(cl.configstrings[CS_IMAGES + i]);\n',
    '\t\tcl.image_precache[i] = Draw_FindPic(cl.configstrings[CS_IMAGES + i]);\n\t\tSCR_LoadingProgress(0, 1); /* NXQ2 loadbar-images */\n',
    'NXQ2 loadbar-images')
rep('src/client/cl_view.c', '\t\t\tCL_ParseClientinfo(i);\n\t\t}\n',
    '\t\t\tCL_ParseClientinfo(i);\n\t\t\tSCR_LoadingProgress(0, 1); /* NXQ2 loadbar-clients */\n\t\t}\n', 'NXQ2 loadbar-clients')

# Yamagi turns text input on when input starts, so typed letters reach its console and menus on a PC. On the Switch
# that opens the on-screen keyboard at every start, for nothing (console test): no text input at start.
rep('src/client/input/sdl2.c', '\tSDL_StartTextInput();\n\n\tIN_Controller_Init(false);\n',
    '#ifndef __SWITCH__ // NXQ2 no-textinput\n\tSDL_StartTextInput();\n#endif\n\n\tIN_Controller_Init(false);\n',
    'NXQ2 no-textinput')

# ref_vk gives every texture its own block of GPU memory when the memory type can also be read by the CPU, which on
# the Switch 2 (one memory for CPU and GPU) is every type. A block is at least 1 MB and the driver maps each in 4 MB
# steps, so a ReRelease map's textures made hundreds of blocks and the program died at ~80% of the load bar
# (console test, the -err log full of "GPU span ... is not recorded"). Images are never mapped by the CPU, so they can
# share big blocks like device-only memory does; buffers keep their own blocks (each is mapped on its own).
rep('src/client/refresh/vk/vk_util.c', '#define MEMORY_THRESHOLD (512 * 512 * 4)\n',
    '#define MEMORY_THRESHOLD (512 * 512 * 4)\n'
    '#ifdef __SWITCH__ // NXQ2 vk-image-pool\n'
    '#define NXQ2_IMAGE_POOL (32 * 1024 * 1024)\n'
    'static VkBool32 nxq2_image_alloc;\n'
    'static int nxq2_blocks;\n'
    'static VkDeviceSize nxq2_block_bytes;\n'
    '#include <stdio.h>\n'
    '/* to quake2.log only: Com_Printf would also show the line on the screen */\n'
    'extern int nxhal_log_level(void);\n'
    '#define NXQ2_Log(...) do { if (nxhal_log_level() > 0) printf(__VA_ARGS__); } while (0)\n'
    '#endif\n', 'NXQ2 vk-image-pool')
rep('src/client/refresh/vk/vk_util.c',
    '\t\tif (size < MEMORY_THRESHOLD)\n\t\t\tsize = MEMORY_THRESHOLD;\n',
    '\t\tif (size < MEMORY_THRESHOLD)\n\t\t\tsize = MEMORY_THRESHOLD;\n'
    '#ifdef __SWITCH__ // NXQ2 vk-image-pool-size\n'
    '\t\tif (suballocate && size < NXQ2_IMAGE_POOL)\n\t\t\tsize = NXQ2_IMAGE_POOL;\n'
    '#endif\n', 'NXQ2 vk-image-pool-size')
rep('src/client/refresh/vk/vk_util.c',
    '\t\t\tused_memory[pos].used = VK_FALSE;\n\t\t\t*block_pos = pos;\n',
    '\t\t\tused_memory[pos].used = VK_FALSE;\n\t\t\t*block_pos = pos;\n'
    '#ifdef __SWITCH__ // NXQ2 vk-block-count\n'
    '\t\t\tnxq2_blocks++;\n\t\t\tnxq2_block_bytes += size;\n'
    '\t\t\t{\n\t\t\t\tVkDeviceSize live = 0;\n'
    '\t\t\t\tfor (VkDeviceSize i = 0; i < used_memory_size; i++)\n'
    '\t\t\t\t\tif (used_memory[i].memory != VK_NULL_HANDLE) live += used_memory[i].size;\n'
    '\t\t\t\tif (nxq2_blocks <= 8 || (nxq2_blocks % 8) == 0 || live > ((VkDeviceSize)2048 << 20))\n'
    '\t\t\t\t\tNXQ2_Log("vk: GPU memory block %d (%s, type %u, %u KB): %u MB held now, %u MB asked for so far\\n",\n'
    '\t\t\t\t\t\tnxq2_blocks, suballocate ? "shared" : "own", memory_type, (unsigned)(size >> 10),\n'
    '\t\t\t\t\t\t(unsigned)(live >> 20), (unsigned)(nxq2_block_bytes >> 20));\n'
    '\t\t\t}\n'
    '#endif\n', 'NXQ2 vk-block-count')
# The memory heaps the driver reports, once (the crash at ~80% of the map's load bar: is it their size?).
rep('src/client/refresh/vk/vk_device.c',
    '\tvkGetPhysicalDeviceMemoryProperties(vk_device.physical, &vk_device.mem_properties);\n',
    '\tvkGetPhysicalDeviceMemoryProperties(vk_device.physical, &vk_device.mem_properties);\n'
    '#ifdef __SWITCH__ // NXQ2 vk-heaps\n'
    '\tfor (uint32_t h = 0; h < vk_device.mem_properties.memoryHeapCount; h++)\n'
    '\t\tCom_Printf("vk: memory heap %u: %u MB, flags 0x%x\\n", h,\n'
    '\t\t\t(unsigned)(vk_device.mem_properties.memoryHeaps[h].size >> 20), vk_device.mem_properties.memoryHeaps[h].flags);\n'
    '\tfor (uint32_t t = 0; t < vk_device.mem_properties.memoryTypeCount; t++)\n'
    '\t\tCom_Printf("vk: memory type %u: heap %u, flags 0x%x\\n", t,\n'
    '\t\t\tvk_device.mem_properties.memoryTypes[t].heapIndex, vk_device.mem_properties.memoryTypes[t].propertyFlags);\n'
    '#endif\n', 'NXQ2 vk-heaps')
rep('src/client/refresh/vk/vk_util.c',
    '\t\t// suballocate allowed\n\t\thost_visible != VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,\n',
    '\t\t// suballocate allowed\n'
    '#ifdef __SWITCH__ // NXQ2 vk-image-suballoc\n'
    '\t\thost_visible != VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT || nxq2_image_alloc,\n'
    '#else\n'
    '\t\thost_visible != VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,\n'
    '#endif\n', 'NXQ2 vk-image-suballoc')
rep('src/client/refresh/vk/vk_util.c',
    '\timg->size = mem_reqs.size;\n\n\tresult = memory_create_by_property(&mem_reqs, mem_properties, mem_preferences,\n\t\tmem_skip, &img->memory, &img->offset, NULL);\n',
    '\timg->size = mem_reqs.size;\n\n'
    '#ifdef __SWITCH__ // NXQ2 vk-image-flag\n\tnxq2_image_alloc = VK_TRUE;\n#endif\n'
    '\tresult = memory_create_by_property(&mem_reqs, mem_properties, mem_preferences,\n\t\tmem_skip, &img->memory, &img->offset, NULL);\n'
    '#ifdef __SWITCH__\n\tnxq2_image_alloc = VK_FALSE;\n#endif\n', 'NXQ2 vk-image-flag')

# Buffer growth goes to the log only: it is normal, and Com_Printf also shows it on the screen during play.
for what in ('"Resizing dynamic vertex', '"Resizing dynamic index', '"Resizing dynamic uniform', '"%s: %d: Resize stanging'):
    rep('src/client/refresh/vk/vk_common.c', 'Com_Printf(' + what,
        '/* NXQ2 quiet ' + what.split()[-1] + ' */ NXQ2_Log(' + what, 'NXQ2 quiet ' + what.split()[-1])
rep('src/client/refresh/vk/vk_common.c', '#include "header/local.h"\n',
    '#include "header/local.h"\n'
    '#ifdef __SWITCH__ // NXQ2 log-only\n#include <stdio.h>\nextern int nxhal_log_level(void);\n'
    '#define NXQ2_Log(...) do { if (nxhal_log_level() > 0) printf(__VA_ARGS__); } while (0)\n'
    '#else\n#define NXQ2_Log Com_Printf\n#endif\n', 'NXQ2 log-only')

# ref_vk made all 256 textures for dynamic lights (1024x1024 each, 1 GB in total: cleared, copied and uploaded) before the
# first map. Only those the map has lightmaps for are ever drawn: make them once the map's lightmaps are counted.
rep('src/client/refresh/vk/vk_lightmap.c',
    '\t/*\n\t** initialize the dynamic lightmap textures\n\t*/\n'
    '\tif (vk_state.lightmap_textures[DYNLIGHTMAP_OFFSET].resource.image == VK_NULL_HANDLE)\n\t{\n'
    '\t\tfor (i = DYNLIGHTMAP_OFFSET; i < MAX_LIGHTMAPS * 2; i++)\n\t\t{\n',
    '}\n\n/* NXQ2 lazy-dynlights: textures for the dynamic lights, one for each lightmap the map uses */\n'
    'static void\nLM_CreateDynamicTextures(int count)\n{\n\tint i;\n\n\t{\n'
    '\t\tfor (i = DYNLIGHTMAP_OFFSET; i < DYNLIGHTMAP_OFFSET + count && i < MAX_LIGHTMAPS * 2; i++)\n\t\t{\n'
    '\t\t\tif (vk_state.lightmap_textures[i].resource.image != VK_NULL_HANDLE)\n\t\t\t{\n\t\t\t\tcontinue;\n\t\t\t}\n\n',
    'NXQ2 lazy-dynlights')
rep('src/client/refresh/vk/vk_lightmap.c',
    'LM_EndBuildingLightmaps(void)\n{\n\tLM_UploadBlock();\n',
    'LM_EndBuildingLightmaps(void)\n{\n\tLM_UploadBlock();\n'
    '\tLM_CreateDynamicTextures(r_lms.current_lightmap_texture); /* NXQ2 lazy-dynlights-end */\n',
    'NXQ2 lazy-dynlights-end')

# Files: every file of a map was opened with its own fopen of the pak (an open on the SD card and a seek), read 1 KB at
# a time (the C library's buffer), and each name the paks do not have was looked for on the card twice per folder, for
# every extension the renderer tries. Now a closed pak file is kept and used again, with a 64 KB buffer, and a folder
# such as "textures" is asked for once: when the game folder has none, its names are not looked for there.
rep('src/common/filesystem.c', 'fsHandle_t *FS_GetFileByHandle(fileHandle_t f);\n',
    'fsHandle_t *FS_GetFileByHandle(fileHandle_t f);\n\n'
    '#ifdef __SWITCH__ // NXQ2 fs-pool\n'
    '#define NXFS_POOL 6\n#define NXFS_DIRS 128\n'
    'static struct { char name[MAX_OSPATH]; FILE *file; } nxfs_pool[NXFS_POOL];\n'
    'static struct { char path[MAX_OSPATH]; qboolean there; } nxfs_dirs[NXFS_DIRS];\n'
    'static int nxfs_numdirs, nxfs_next;\n'
    'int nxfs_opens, nxfs_reused, nxfs_probes, nxfs_skipped; /* for the load times in the log */\n'
    'long long nxfs_bytes, nxfs_us;\n\n'
    'static FILE *\nNXFS_OpenPack(const char *name)\n{\n\tFILE *f;\n\tint i;\n\n'
    '\tfor (i = 0; i < NXFS_POOL; i++)\n\t{\n'
    '\t\tif (nxfs_pool[i].file && !strcmp(nxfs_pool[i].name, name))\n\t\t{\n'
    '\t\t\tf = nxfs_pool[i].file;\n\t\t\tnxfs_pool[i].file = NULL;\n\t\t\tnxfs_reused++;\n\t\t\treturn f;\n\t\t}\n\t}\n\n'
    '\tf = Q_fopen(name, "rb");\n\tif (f)\n\t{\n\t\tsetvbuf(f, NULL, _IOFBF, 65536);\n\t\tnxfs_opens++;\n\t}\n\treturn f;\n}\n\n'
    'static void\nNXFS_ClosePack(const char *name, FILE *f)\n{\n\tint i;\n\n'
    '\tif (!ferror(f))\n\t{\n\t\tfor (i = 0; i < NXFS_POOL; i++)\n\t\t{\n'
    '\t\t\tif (!nxfs_pool[i].file)\n\t\t\t{\n'
    '\t\t\t\tQ_strlcpy(nxfs_pool[i].name, name, sizeof(nxfs_pool[i].name));\n'
    '\t\t\t\tnxfs_pool[i].file = f;\n\t\t\t\treturn;\n\t\t\t}\n\t\t}\n'
    '\t\t/* full of other paks (a mod change): this one takes a place in turn */\n'
    '\t\ti = nxfs_next++ % NXFS_POOL;\n\t\tfclose(nxfs_pool[i].file);\n'
    '\t\tQ_strlcpy(nxfs_pool[i].name, name, sizeof(nxfs_pool[i].name));\n'
    '\t\tnxfs_pool[i].file = f;\n\t\treturn;\n\t}\n\tfclose(f);\n}\n\n'
    'static void\nNXFS_CloseAll(void)\n{\n\tint i;\n\n'
    '\tfor (i = 0; i < NXFS_POOL; i++)\n\t{\n\t\tif (nxfs_pool[i].file)\n\t\t{\n'
    '\t\t\tfclose(nxfs_pool[i].file);\n\t\t\tnxfs_pool[i].file = NULL;\n\t\t}\n\t}\n\tnxfs_numdirs = 0;\n}\n\n'
    '/* May this game folder have the file? Only folders the game never writes to are remembered. */\n'
    'static qboolean\nNXFS_MayHave(const char *root, const char *name)\n{\n'
    '\tstatic const char *const fixed[] = {"textures/", "models/", "pics/", "sound/", "env/", "sprites/", "graphics/", "gfx/", "materials/"};\n'
    '\tchar path[MAX_OSPATH];\n\tsize_t i, len;\n\n'
    '\tfor (i = 0; i < ARRLEN(fixed); i++)\n\t{\n'
    '\t\tlen = strlen(fixed[i]);\n\t\tif (!Q_strncasecmp(name, fixed[i], len))\n\t\t{\n\t\t\tbreak;\n\t\t}\n\t}\n'
    '\tif (i == ARRLEN(fixed))\n\t{\n'
    '\t\t/* pictures are also tried with no folder at all, where no game keeps them */\n'
    '\t\tconst char *ext = COM_FileExtension(name);\n\n'
    '\t\treturn strchr(name, \'/\') || (strcmp(ext, "tga") && strcmp(ext, "png") && strcmp(ext, "jpg") &&\n'
    '\t\t\tstrcmp(ext, "pcx") && strcmp(ext, "wal") && strcmp(ext, "m8") && strcmp(ext, "m32") && strcmp(ext, "swl"));\n\t}\n\n'
    '\tCom_sprintf(path, sizeof(path), "%s/%.*s", root, (int)(len - 1), fixed[i]);\n'
    '\tfor (i = 0; i < nxfs_numdirs; i++)\n\t{\n\t\tif (!strcmp(nxfs_dirs[i].path, path))\n\t\t{\n'
    '\t\t\treturn nxfs_dirs[i].there;\n\t\t}\n\t}\n'
    '\tif (nxfs_numdirs == NXFS_DIRS)\n\t{\n\t\treturn true;\n\t}\n'
    '\tQ_strlcpy(nxfs_dirs[nxfs_numdirs].path, path, sizeof(nxfs_dirs[nxfs_numdirs].path));\n'
    '\tnxfs_dirs[nxfs_numdirs].there = Sys_IsDir(path);\n'
    '\treturn nxfs_dirs[nxfs_numdirs++].there;\n}\n'
    '#endif\n', 'NXQ2 fs-pool')
rep('src/common/filesystem.c', '\tfsPackCompress_t format;\n} fsHandle_t;\n',
    '\tfsPackCompress_t format;\n\tchar pooled[MAX_OSPATH]; /* NXQ2 fs-pooled: the pak it goes back to, or empty */\n} fsHandle_t;\n', 'NXQ2 fs-pooled')
rep('src/common/filesystem.c', '\tif (handle->file)\n\t{\n\t\tfclose(handle->file);\n\t}\n\telse if (handle->zip)\n',
    '#ifdef __SWITCH__ // NXQ2 fs-pool-close\n\tif (handle->file && handle->pooled[0])\n\t{\n\t\tNXFS_ClosePack(handle->pooled, handle->file);\n\t}\n\telse\n#endif\n'
    '\tif (handle->file)\n\t{\n\t\tfclose(handle->file);\n\t}\n\telse if (handle->zip)\n', 'NXQ2 fs-pool-close')
rep('src/common/filesystem.c', '\t\t\t\t\thandle->file = Q_fopen(pack->name, "rb");\n',
    '#ifdef __SWITCH__ // NXQ2 fs-pool-open\n\t\t\t\t\thandle->file = NXFS_OpenPack(pack->name);\n'
    '\t\t\t\t\tQ_strlcpy(handle->pooled, pack->name, sizeof(handle->pooled));\n#else\n'
    '\t\t\t\t\thandle->file = Q_fopen(pack->name, "rb");\n#endif\n', 'NXQ2 fs-pool-open')
rep('src/common/filesystem.c', '\t\t\t/* Search in a directory tree. */\n',
    '#ifdef __SWITCH__ // NXQ2 fs-dirs\n\t\t\tif (!NXFS_MayHave(search->path, handle->name))\n\t\t\t{\n\t\t\t\tnxfs_skipped++;\n\t\t\t\tcontinue;\n\t\t\t}\n\t\t\tnxfs_probes++;\n#endif\n'
    '\t\t\t/* Search in a directory tree. */\n', 'NXQ2 fs-dirs')
rep('src/common/filesystem.c', '\tfsSearchPath_t *cur = start;\n\tfsSearchPath_t *next;\n',
    '\tfsSearchPath_t *cur = start;\n\tfsSearchPath_t *next;\n\n#ifdef __SWITCH__ // NXQ2 fs-pool-free\n\tNXFS_CloseAll();\n#endif\n', 'NXQ2 fs-pool-free')
rep('src/common/filesystem.c', '\t\t*buffer = Z_Malloc(size + (pad < 0 ? 0 : pad));\n\t\tFS_Read(*buffer, size, f);\n',
    '\t\t*buffer = Z_Malloc(size + (pad < 0 ? 0 : pad));\n#ifdef __SWITCH__ // NXQ2 fs-time\n\t\t{\n\t\t\tlong long t0 = Sys_Microseconds();\n\n'
    '\t\t\tFS_Read(*buffer, size, f);\n\t\t\tnxfs_us += Sys_Microseconds() - t0;\n\t\t\tnxfs_bytes += size;\n\t\t}\n#else\n'
    '\t\tFS_Read(*buffer, size, f);\n#endif\n', 'NXQ2 fs-time')

# How long each part of a load took, in the log only.
rep('src/client/cl_view.c', 'void\nCL_PrepRefresh(void)\n{\n',
    '#ifdef __SWITCH__ // NXQ2 load-times\n#include <stdio.h>\n'
    'extern int nxhal_log_level(void);\nextern int nxfs_opens, nxfs_reused, nxfs_probes, nxfs_skipped;\nextern long long nxfs_bytes, nxfs_us;\n\n'
    'static void\nNXQ2_LoadTime(const char *what)\n{\n\tstatic long long last, us;\n\tstatic long long bytes;\n\tlong long now = Sys_Microseconds();\n\n'
    '\tif (what && nxhal_log_level() > 0)\n\t{\n'
    '\t\tprintf("load: %-22s %6lld ms, %5lld ms of it reading %lld KB (files so far: %d opened, %d reused, %d looked for on the card, %d not)\\n",\n'
    '\t\t\twhat, (now - last) / 1000, (nxfs_us - us) / 1000, (nxfs_bytes - bytes) / 1024, nxfs_opens, nxfs_reused, nxfs_probes, nxfs_skipped);\n\t}\n'
    '\tlast = now;\n\tus = nxfs_us;\n\tbytes = nxfs_bytes;\n}\n#else\n#define NXQ2_LoadTime(what)\n#endif\n\n'
    'void\nCL_PrepRefresh(void)\n{\n', 'NXQ2 load-times')
rep('src/client/cl_view.c', '\tSCR_LoadingProgress(0, 0); /* NXQ2 loadbar-map */\n\tR_BeginRegistration(mapname);\n',
    '\tSCR_LoadingProgress(0, 0); /* NXQ2 loadbar-map */\n\tNXQ2_LoadTime(NULL); /* NXQ2 time-map */\n\tR_BeginRegistration(mapname);\n\tNXQ2_LoadTime("the map");\n', 'NXQ2 time-map')
rep('src/client/cl_view.c', '\tCL_PrintInSameLine("Models");\n', '\tNXQ2_LoadTime("status bar, effects"); /* NXQ2 time-tent */\n\tCL_PrintInSameLine("Models");\n', 'NXQ2 time-tent')
rep('src/client/cl_view.c', '\tCL_PrintInSameLine("Images");\n', '\tNXQ2_LoadTime("models"); /* NXQ2 time-models */\n\tCL_PrintInSameLine("Images");\n', 'NXQ2 time-models')
rep('src/client/cl_view.c', '\tCL_PrintInSameLine("Sky");\n', '\tNXQ2_LoadTime("pictures, players"); /* NXQ2 time-pics */\n\tCL_PrintInSameLine("Sky");\n', 'NXQ2 time-pics')
rep('src/client/cl_view.c', '\tR_EndRegistration();\n', '\tR_EndRegistration();\n\tNXQ2_LoadTime("sky, clean-up"); /* NXQ2 time-end */\n', 'NXQ2 time-end')
rep('src/client/cl_parse.c', '\tS_BeginRegistration();\n',
    '#ifdef __SWITCH__ // NXQ2 time-sounds\n\tint nxq2_t0 = Sys_Milliseconds();\n#endif\n\tS_BeginRegistration();\n', 'NXQ2 time-sounds')
rep('src/client/cl_parse.c', '\tS_EndRegistration();\n',
    '\tS_EndRegistration();\n#ifdef __SWITCH__ // NXQ2 time-sounds-end\n\textern int nxhal_log_level(void);\n\tif (nxhal_log_level() > 0) printf("load: sounds                 %6d ms\\n", Sys_Milliseconds() - nxq2_t0);\n#endif\n', 'NXQ2 time-sounds-end')
rep('src/common/frame.c', '\tCom_Printf("==== Yamagi Quake II Initialized ====\\n\\n");\n',
    '\tCom_Printf("==== Yamagi Quake II Initialized ====\\n\\n");\n#ifdef __SWITCH__ // NXQ2 time-start\n'
    '\tprintf("load: the engine started in %d ms\\n", Sys_Milliseconds());\n#endif\n', 'NXQ2 time-start')

# Lines for the log, not for the player: what the game code prints for developers, and all that is printed while a level
# loads (they showed over the first seconds of the next level).
rep('src/server/sv_game.c', '\tvsnprintf(msg, sizeof(msg), fmt, argptr);\n\tva_end(argptr);\n\n\tCom_Printf("%s", msg);\n}\n',
    '\tvsnprintf(msg, sizeof(msg), fmt, argptr);\n\tva_end(argptr);\n\n'
    '#ifdef __SWITCH__ // NXQ2 dprintf-log\n\tif (!Cvar_VariableValue("developer"))\n\t{\n\t\tSys_ConsoleOutput(msg);\n\t\treturn;\n\t}\n#endif\n'
    '\tCom_Printf("%s", msg);\n}\n', 'NXQ2 dprintf-log')
rep('src/client/cl_console.c', '\t\t\tif (con.current >= 0)\n\t\t\t{\n\t\t\t\tcon.times[con.current % NUM_CON_TIMES] = cls.realtime;\n',
    '\t\t\tif (con.current >= 0)\n\t\t\t{\n\t\t\t\tcon.times[con.current % NUM_CON_TIMES] = cls.realtime;\n'
    '#ifdef __SWITCH__ // NXQ2 quiet-load\n\t\t\t\tif (cls.disable_screen || cls.state != ca_active || !cl.refresh_prepped)\n'
    '\t\t\t\t{\n\t\t\t\t\tcon.times[con.current % NUM_CON_TIMES] = 0;\n\t\t\t\t}\n#endif\n', 'NXQ2 quiet-load')

# Sound: the audio thread plays a ring that the main thread fills a little ahead. While the main thread saves and loads a
# level the ring went round and round (the last half second of music, again and again). Count what is really there;
# past it, silence, after a short fade.
rep('src/client/sound/sdl.c', 'static int playpos = 0;\n',
    'static int playpos = 0;\nstatic int nxq2_ahead; /* NXQ2 snd-ahead: samples mixed and not played yet (under SDL_LockAudio) */\n', 'NXQ2 snd-ahead')
rep('src/client/sound/sdl.c', '\tSDL_PaintChannels(endtime);\n#ifndef USE_SDL3\n\tSDL_UnlockAudio();\n',
    '\tSDL_PaintChannels(endtime);\n\tnxq2_ahead = (paintedtime - soundtime) * sound.channels; /* NXQ2 snd-count */\n#ifndef USE_SDL3\n\tSDL_UnlockAudio();\n', 'NXQ2 snd-count')
rep('src/client/sound/sdl.c', '\tif (playpos >= samplesize)\n\t{\n\t\tplaypos = 0;\n\t}\n}\n',
    '\tif (playpos >= samplesize)\n\t{\n\t\tplaypos = 0;\n\t}\n\n'
    '\t{ /* NXQ2 snd-silence */\n\t\tint want = length / (backend->samplebits / 8);\n\n'
    '\t\tif (nxq2_ahead < want)\n\t\t{\n\t\t\tint have = nxq2_ahead > 0 ? nxq2_ahead : 0, i;\n\n'
    '\t\t\tif (backend->samplebits == 16)\n\t\t\t{\n\t\t\t\tshort *out = (short *)stream;\n\n'
    '\t\t\t\tfor (i = 0; i < have; i++)\n\t\t\t\t{\n\t\t\t\t\tout[i] = out[i] * (long long)(have - i) / have;\n\t\t\t\t}\n\t\t\t}\n'
    '\t\t\tmemset(stream + have * (backend->samplebits / 8), 0, length - have * (backend->samplebits / 8));\n'
    '\t\t\tnxq2_ahead = 0;\n\t\t}\n\t\telse\n\t\t{\n\t\t\tnxq2_ahead -= want;\n\t\t}\n\t}\n}\n', 'NXQ2 snd-silence')

# "B / Jump": the on-screen hints name the console's buttons, not the keyboard's keys.
rep('src/client/cl_inventory.c', 'CL_GetBindByAction(const char *binding)\n{\n\tsize_t j;\n\n',
    'CL_GetBindByAction(const char *binding)\n{\n\tsize_t j;\n\n'
    '#ifdef __SWITCH__ // NXQ2 pad-names\n'
    '\tstatic const struct { const char *key, *name; } pad[] = {\n'
    '\t\t{"BTN_EAST", "A"}, {"BTN_SOUTH", "B"}, {"BTN_NORTH", "X"}, {"BTN_WEST", "Y"},\n'
    '\t\t{"SHOULDR_LEFT", "L"}, {"SHOULDR_RIGHT", "R"}, {"TRIG_LEFT", "ZL"}, {"TRIG_RIGHT", "ZR"},\n'
    '\t\t{"BTN_BACK", "Minus"}, {"STICK_LEFT", "Left stick click"}, {"STICK_RIGHT", "Right stick click"},\n'
    '\t\t{"DP_UP", "D-pad up"}, {"DP_DOWN", "D-pad down"}, {"DP_LEFT", "D-pad left"}, {"DP_RIGHT", "D-pad right"}};\n\n'
    '\tfor (j = K_JOY_FIRST_BTN; j < K_JOY_FIRST_BTN_ALT; j++)\n\t{\n'
    '\t\tif (keybindings[j] && !Q_stricmp(keybindings[j], binding))\n\t\t{\n'
    '\t\t\tconst char *key = Key_KeynumToString(j);\n\t\t\tsize_t i;\n\n'
    '\t\t\tfor (i = 0; i < ARRLEN(pad); i++)\n\t\t\t{\n\t\t\t\tif (!strcmp(pad[i].key, key))\n\t\t\t\t{\n\t\t\t\t\treturn pad[i].name;\n\t\t\t\t}\n\t\t\t}\n\n'
    '\t\t\treturn key;\n\t\t}\n\t}\n#endif\n\n', 'NXQ2 pad-names')

# Cinematics: decoded ahead by a thread of their own (see cinema/avdecode.h), and a frame is uploaded once, when it
# changes: Draw_StretchRaw with no data draws the last one again.
import cinema
cinema.apply(ROOT, rep, HERE)

# The interface that rrgame/rr_bridge.cpp was written for: the build stops if upstream's changes.
os.makedirs(os.path.join(ROOT, 'src/game/rrgame'), exist_ok=True)
for name in ('yq_abi.h', 'yq_abi_check.c'):
    shutil.copyfile(os.path.join(HERE, 'rrgame', name), os.path.join(ROOT, 'src/game/rrgame', name))
rep('CMakeLists.txt', '\t${GAME_SRC_DIR}/g_target.c\n',
    '\t${GAME_SRC_DIR}/g_target.c\n\t${GAME_SRC_DIR}/rrgame/yq_abi_check.c # NXQ2 abi-check\n', 'NXQ2 abi-check')

# A light whose entity has not been sent yet can be past the end of the list, which grows as they arrive.
rep('src/client/cl_effects.c', '\t\tshadow = cl.shadowdefs + i;\n',
    '\t\tshadow = cl.shadowdefs + i;\n\n\t\tif (shadow->number < 0 || shadow->number >= cl_numentities) /* NXQ2 shadow-entity */\n'
    '\t\t{\n\t\t\tcontinue;\n\t\t}\n\n', 'NXQ2 shadow-entity')

# The light grid of community maps: a point before the start of its leaf read memory outside the samples (a crash).
rep('src/client/refresh/files/light.c', '\t\tif (x >= leaf->size[0] ||\n',
    '\t\tif (x < 0 || y < 0 || z < 0 || /* NXQ2 grid-bounds */\n\t\t\tx >= leaf->size[0] ||\n', 'NXQ2 grid-bounds')

# A monster with a light's colour in its skin number (fact1 has one, with id's game code): no such skin, not a crash.
rep('src/client/refresh/vk/vk_mesh.c', 'if (currententity->skinnum < currentmodel->numskins)',
    'if (currententity->skinnum >= 0 && currententity->skinnum < currentmodel->numskins) /* NXQ2 skin-number */', 'NXQ2 skin-number')
rep('src/client/refresh/gl3/gl3_mesh.c', 'if (currententity->skinnum < model->numskins)',
    'if (currententity->skinnum >= 0 && currententity->skinnum < model->numskins) /* NXQ2 skin-number */', 'NXQ2 skin-number')

# The re-release's weapon and item wheels.
sys.path.insert(0, os.path.join(HERE, 'wheel'))
import wheel
wheel.client(ROOT, rep)
wheel.game(ROOT, rep, 'src/game', 'src/game/g_cmds.c', '(int)itemlist_len')

# The compass, the player's moves and the bots of the re-release's own game code.
import importlib.util
spec = importlib.util.spec_from_file_location('rrclient', os.path.join(HERE, 'rrgame/client.py'))
rrclient = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rrclient)
rrclient.patch(ROOT, rep)

print('ALL_OK' if not fails else f'{fails} FAILED')
sys.exit(1 if fails else 0)
