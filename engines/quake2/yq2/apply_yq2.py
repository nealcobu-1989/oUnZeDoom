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
    '\t\t\t\tif (nxq2_blocks <= 8 || (nxq2_blocks % 8) == 0 || live > ((VkDeviceSize)1024 << 20))\n'
    '\t\t\t\t\tCom_Printf("vk: GPU memory block %d (%s, type %u, %u KB): %u MB held now, %u MB asked for so far\\n",\n'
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
# Steps of the renderer's map load, for the crash at ~80% of the load bar (the log stopped after the client's PVS).
rep('src/client/refresh/vk/vk_model.c',
    '\tr_worldmodel = Mod_ForName(fullname, NULL, true);\n',
    '#ifdef __SWITCH__ // NXQ2 vk-map-trace\n\tCom_Printf("vk: loading the map %s\\n", fullname);\n#endif\n'
    '\tr_worldmodel = Mod_ForName(fullname, NULL, true);\n'
    '#ifdef __SWITCH__\n\tCom_Printf("vk: the map is loaded\\n");\n#endif\n', 'NXQ2 vk-map-trace')
rep('src/client/refresh/vk/vk_model.c',
    'RE_EndRegistration(void)\n{\n\tint i;\n\tmodel_t *mod;\n',
    'RE_EndRegistration(void)\n{\n\tint i;\n\tmodel_t *mod;\n'
    '#ifdef __SWITCH__ // NXQ2 vk-endreg-trace\n\tCom_Printf("vk: the map\'s models and pictures are registered\\n");\n#endif\n',
    'NXQ2 vk-endreg-trace')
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

# Steps of the first frames of each map (the log of a crash stopped right after the map was registered).
rep('src/client/refresh/vk/vk_model.c',
    '\tCom_Printf("vk: the map\'s models and pictures are registered\\n");\n#endif\n',
    '\tCom_Printf("vk: the map\'s models and pictures are registered\\n");\n'
    '\t{ extern int nxq2_trace_frames; nxq2_trace_frames = 3; } // NXQ2 vk-frame-arm\n#endif\n', 'NXQ2 vk-frame-arm')
rep('src/client/refresh/vk/vk_main.c',
    '/*\n================\nRE_RenderView\n',
    '#ifdef __SWITCH__ // NXQ2 vk-frame-trace\n'
    'int nxq2_trace_frames;\n'
    '#define NXQ2_STEP(what) do { if (nxq2_trace_frames > 0) Com_Printf("vk: frame: %s\\n", what); } while (0)\n'
    '#else\n#define NXQ2_STEP(what) do { } while (0)\n#endif\n\n'
    '/*\n================\nRE_RenderView\n', 'NXQ2 vk-frame-trace')
for old, what in (('\tR_SetupFrame();\n\n\tR_SetupVulkan();\n', 'setup'),
                  ('\tR_MarkLeaves(r_worldmodel); /* done here', 'leaves'),
                  ('\tR_DrawWorld();\n\n\tR_DrawEntitiesOnList();\n', 'world'),
                  ('\tR_RenderDlights();\n\n\tR_DrawParticles();\n', 'lights and particles'),
                  ('\tR_DrawAlphaSurfaces();\n\n\tR_Flash();\n', 'see-through surfaces')):
    new = f'\tNXQ2_STEP("{what}"); // NXQ2 step-{what}\n' + old
    if what == 'world':
        new = new.replace('\n\n\tR_DrawEntitiesOnList', '\n\n\tNXQ2_STEP("entities");\n\tR_DrawEntitiesOnList')
    rep('src/client/refresh/vk/vk_main.c', old, new, f'NXQ2 step-{what}')
rep('src/client/refresh/vk/vk_main.c', '\tQVk_EndFrame(false);\n\n\t// world has not rendered yet\n',
    '\tNXQ2_STEP("sending it to the GPU"); // NXQ2 step-end\n\tQVk_EndFrame(false);\n'
    '\tNXQ2_STEP("done");\n'
    '#ifdef __SWITCH__\n\tif (nxq2_trace_frames > 0)\n\t\tnxq2_trace_frames--;\n#endif\n\n'
    '\t// world has not rendered yet\n', 'NXQ2 step-end')

print('ALL_OK' if not fails else f'{fails} FAILED')
sys.exit(1 if fails else 0)
