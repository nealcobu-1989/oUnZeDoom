#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Patches vkQuake (pinned commit, see pin.sh) for Switch 2 and Switch, and copies the port's own files (overlay/) into
# it. Idempotent: every change carries an "NXPORT <tag>" marker and is skipped when the marker is already there.
# Usage: apply.py <vkQuake source tree>     Prints ALL_OK last when every patch applied or was already in.
import os, shutil, sys
ROOT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
ok = True

def rep(rel, old, new, tag, count=1):
    global ok
    p = os.path.join(ROOT, rel)
    s = open(p, encoding='utf-8', newline='').read()
    if tag in s:
        return
    if s.count(old) != count:
        print(f'FAILED {rel}: {tag} ({s.count(old)} matches, want {count})'); ok = False; return
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('ok', rel, tag)

# ---------------------------------------------------------------- 1. platform detection
# newlib + libnx look like a unix to vkQuake (BSD sockets, dirent, stat); the name shown in the console is the console's.
rep('Quake/core/arch_def.h', '#else /* here goes the unix platforms */\n',
    '#elif defined(__SWITCH__) /* NXPORT arch: newlib and libnx behave like a unix here */\n\n'
    '#if !defined(PLATFORM_UNIX)\n#define PLATFORM_UNIX 1\n#endif\n#define PLATFORM_NX 1\n\n'
    '#else /* here goes the unix platforms */\n', 'NXPORT arch:')
rep('Quake/core/arch_def.h', '#if defined(_WIN64)\n#define PLATFORM_STRING "Win64"\n',
    '#if defined(__SWITCH2__) /* NXPORT arch-name */\n#define PLATFORM_STRING "Switch 2"\n#elif defined(__SWITCH__)\n'
    '#define PLATFORM_STRING "Switch"\n#elif defined(_WIN64)\n#define PLATFORM_STRING "Win64"\n', 'NXPORT arch-name')
# libnx's struct sockaddr starts with sa_len, as on the BSDs.
rep('Quake/net/sys.h',
    '#if defined(PLATFORM_BSD) || defined(PLATFORM_OSX) || defined(PLATFORM_AMIGA)',
    '#if defined(__SWITCH__) /* NXPORT sa_len */ || defined(PLATFORM_BSD) || defined(PLATFORM_OSX) || defined(PLATFORM_AMIGA)',
    'NXPORT sa_len')

# Network play (IPv4): the console's own address from the system, not from a name server; libnx has no IPv6 multicast names.
rep('Quake/net/udp.c', '	myAddr4 = htonl (INADDR_LOOPBACK);\n#ifdef __linux__\n',
    '	myAddr4 = htonl (INADDR_LOOPBACK);\n#if defined(__SWITCH__) // NXPORT net-address\n'
    '	{\n		extern unsigned nxnet_ip (void);\n		myAddr4 = nxnet_ip ();\n	}\n#elif defined(__linux__)\n', 'NXPORT net-address')
rep('Quake/net/udp.c', '#include "udp.h"\n',
    '#include "udp.h"\n#if defined(__SWITCH__) // NXPORT net-ipv6\n#ifndef IPV6_JOIN_GROUP\n#define IPV6_JOIN_GROUP 12\n#endif\n'
    '#ifndef IN6ADDR_ANY_INIT\n#define IN6ADDR_ANY_INIT {0}\n#endif\n'
    'struct ipv6_mreq\n{\n	struct in6_addr ipv6mr_multiaddr;\n	unsigned		ipv6mr_interface;\n};\n#endif\n', 'NXPORT net-ipv6')

# ---------------------------------------------------------------- 2. no downloads (no libcurl on Switch 2)
rep('Quake/content/addons.c', '#include <curl/curl.h>\n',
    '#ifdef __SWITCH__ // NXPORT nocurl\n#include "platform/nx/nxq_nocurl.h"\n#else\n#include <curl/curl.h>\n#endif\n',
    'NXPORT nocurl')

# ---------------------------------------------------------------- 3. video: VI surface, no SDL video, no ray tracing
rep('Quake/renderer/video_sdl.c',
    '#ifdef USE_SDL3\n#include <SDL3/SDL_vulkan.h>\n#else\n',
    '#if defined(__SWITCH__) // NXPORT video-shim\n#include "platform/nx/nxq_video.h"\n#elif defined(USE_SDL3)\n'
    '#include <SDL3/SDL_vulkan.h>\n#else\n', 'NXPORT video-shim')
# Other files hand the window to real SDL calls (input/sdl.c): they get none, which SDL ignores.
rep('Quake/renderer/video_sdl.c', 'void *VID_GetWindow (void)\n{\n	return draw_context;\n}\n',
    'void *VID_GetWindow (void)\n{\n#ifdef __SWITCH__ // NXPORT no-window: a stand-in, not an SDL window\n	return NULL;\n#else\n'
    '	return draw_context;\n#endif\n}\n', 'NXPORT no-window')
# Ray-traced shadows and dynamic lights: off on the consoles, whatever the driver says.
rep('Quake/renderer/video_sdl.c',
    '	vulkan_globals.ray_query = vulkan_globals.ray_query && push_descriptor && acceleration_structure_features.accelerationStructure &&\n',
    '#ifdef __SWITCH__ // NXPORT no-rt\n	vulkan_globals.ray_query = false;\n#endif\n'
    '	vulkan_globals.ray_query = vulkan_globals.ray_query && push_descriptor && acceleration_structure_features.accelerationStructure &&\n',
    'NXPORT no-rt')
# The mode list has one entry (the screen); any size asked for is accepted and the swapchain takes the screen's.
rep('Quake/renderer/video_sdl.c',
    'static qboolean VID_ValidMode (int width, int height, float refreshrate, qboolean fullscreen)\n{\n',
    'static qboolean VID_ValidMode (int width, int height, float refreshrate, qboolean fullscreen)\n{\n'
    '#ifdef __SWITCH__ // NXPORT anymode\n	return width >= 320 && height >= 200;\n#endif\n', 'NXPORT anymode')

# Quitting: on the PC the process ends and the driver goes with it; on the console the program returns into the
# homebrew loader, which opens the GPU again for the next program. So the GPU is made idle and the swapchain (the
# window's images), the device, the surface and the instance are destroyed, each step in the exit trace, as oUnZeDoom
# does for UZDoom (its "Vulkan teardown order"). Objects still alive go with the device. Test switch
# exit-keep-vulkan.txt skips this, to compare.
rep('Quake/renderer/video_sdl.c',
    'void VID_Shutdown (void)\n{\n	if (vid_initialized)\n	{\n',
    'void VID_Shutdown (void)\n{\n'
    '#ifdef __SWITCH__ // NXPORT vk-teardown\n'
    '	if (vid_initialized && vulkan_globals.device != VK_NULL_HANDLE && !nxhal_test_switch ("exit-keep-vulkan.txt"))\n	{\n'
    '		nxhal_trace ("Vulkan exit: waiting for the GPU, then render targets, pipelines and swapchain");\n'
    '		if (render_resources_created)\n			GL_DestroyRenderResources ();\n		else\n			GL_WaitForDeviceIdle ();\n'
    '		nxhal_trace ("Vulkan exit: vkDestroyDevice...");\n		vkDestroyDevice (vulkan_globals.device, NULL);\n'
    '		vulkan_globals.device = VK_NULL_HANDLE;\n'
    '		nxhal_trace ("Vulkan exit: vkDestroySurfaceKHR...");\n'
    '		if (vulkan_surface != VK_NULL_HANDLE && fpDestroySurfaceKHR)\n			fpDestroySurfaceKHR (vulkan_instance, vulkan_surface, NULL);\n'
    '		vulkan_surface = VK_NULL_HANDLE;\n'
    '		nxhal_trace ("Vulkan exit: vkDestroyInstance...");\n		vkDestroyInstance (vulkan_instance, NULL);\n'
    '		vulkan_instance = VK_NULL_HANDLE;\n		nxhal_trace ("Vulkan exit: done");\n	}\n#endif\n'
    '	if (vid_initialized)\n	{\n', 'NXPORT vk-teardown')

# ---------------------------------------------------------------- 4. task workers: pinned to the cores, joined at exit
# libnx starts every pthread on the process's default core; Sys_PinCurrentThread (sys_nx.c) moves each worker to its
# own core. Tasks_Shutdown stops and joins them, so that no thread outlives the program inside the homebrew loader.
rep('Quake/core/tasks.c', 'static int pinned_workers_core_ids[TASKS_MAX_WORKERS];\n',
    'static int pinned_workers_core_ids[TASKS_MAX_WORKERS];\n'
    '#ifdef __SWITCH__ // NXPORT tasks-join\n#define TASK_QUIT_INDEX ((uint32_t)MAX_PENDING_TASKS)\n'
    'static SDL_Thread *worker_threads[TASKS_MAX_WORKERS];\nint NX_TaskWorkers (void); // sys_nx.c\n#endif\n',
    'NXPORT tasks-join')
rep('Quake/core/tasks.c',
    '		uint32_t task_index = TaskQueuePop (executable_task_queue);\n',
    '		uint32_t task_index = TaskQueuePop (executable_task_queue);\n'
    '#ifdef __SWITCH__ // NXPORT tasks-quit\n		if (task_index == TASK_QUIT_INDEX)\n			break;\n#endif\n',
    'NXPORT tasks-quit')
rep('Quake/core/tasks.c',
    '	num_workers = CLAMP (1, SDL_GetNumLogicalCPUCores (), TASKS_MAX_WORKERS);\n',
    '#ifdef __SWITCH__ // NXPORT tasks-count: one worker per core the program may use, each pinned to its core\n'
    '	num_workers = CLAMP (1, NX_TaskWorkers (), TASKS_MAX_WORKERS);\n'
    '	{\n		const int p = COM_CheckParm ("-tasks");\n		if (p && p < com_argc - 1)\n'
    '			num_workers = CLAMP (1, atoi (com_argv[p + 1]), TASKS_MAX_WORKERS);\n	}\n'
    '	for (num_pinned_workers = 0; num_pinned_workers < num_workers; ++num_pinned_workers)\n'
    '		pinned_workers_core_ids[num_pinned_workers] = num_pinned_workers;\n#else\n'
    '	num_workers = CLAMP (1, SDL_GetNumLogicalCPUCores (), TASKS_MAX_WORKERS);\n#endif\n',
    'NXPORT tasks-count')
rep('Quake/core/tasks.c',
    '	// num_workers is overriden by -pinnedworkers number of fields\n	parse_pinned_workers ();\n',
    '#ifndef __SWITCH__ // NXPORT tasks-nopin-arg\n	// num_workers is overriden by -pinnedworkers number of fields\n	parse_pinned_workers ();\n#endif\n',
    'NXPORT tasks-nopin-arg')
rep('Quake/core/tasks.c',
    '		SDL_DetachThread (SDL_CreateThread (Task_Worker, va ("Task_Worker_%d", i), (void *)(intptr_t)i));\n	}\n}\n',
    '#ifdef __SWITCH__ // NXPORT tasks-threads\n'
    '		worker_threads[i] = SDL_CreateThreadWithStackSize (Task_Worker, va ("Task_Worker_%d", i), 1024 * 1024, (void *)(intptr_t)i);\n'
    '#else\n		SDL_DetachThread (SDL_CreateThread (Task_Worker, va ("Task_Worker_%d", i), (void *)(intptr_t)i));\n#endif\n'
    '	}\n}\n\n'
    '#ifdef __SWITCH__ // NXPORT tasks-shutdown\n'
    '/*\n====================\nTasks_Shutdown\n\nOne quit entry per worker: each one takes one and returns, then all are joined.\n'
    'Called after Host_Shutdown, when no task is running or pending any more.\n====================\n*/\n'
    'void Tasks_Shutdown (void)\n{\n	const int n = num_workers;\n	for (int i = 0; i < n; ++i)\n'
    '		if (worker_threads[i])\n			TaskQueuePush (executable_task_queue, TASK_QUIT_INDEX);\n'
    '	for (int i = 0; i < n; ++i)\n	{\n		if (worker_threads[i])\n			SDL_WaitThread (worker_threads[i], NULL);\n'
    '		worker_threads[i] = NULL;\n	}\n}\n#endif\n',
    'NXPORT tasks-threads')
rep('Quake/core/tasks.h', 'void		  Tasks_Init (void);\n',
    'void		  Tasks_Init (void);\n#ifdef __SWITCH__ // NXPORT tasks-shutdown-decl\nvoid Tasks_Shutdown (void);\n#endif\n',
    'NXPORT tasks-shutdown-decl')

# ---------------------------------------------------------------- 5. controllers
# SDL's Switch mapping is positional (SDL "A" is the button at the bottom: B on a Nintendo pad). Quake's menus confirm
# with K_ABUTTON, so on the consoles the keys follow the labels instead: A confirms, B goes back. Same choice as
# QuakespasmNX by fgsfds (in_sdl.c, "reversed for some reason"; GPLv2).
rep('Quake/input/sdl.c',
    '#define SDL_GAMEPAD_BUTTON_SOUTH		  SDL_CONTROLLER_BUTTON_A\n#define SDL_GAMEPAD_BUTTON_EAST			  SDL_CONTROLLER_BUTTON_B\n'
    '#define SDL_GAMEPAD_BUTTON_WEST			  SDL_CONTROLLER_BUTTON_X\n#define SDL_GAMEPAD_BUTTON_NORTH		  SDL_CONTROLLER_BUTTON_Y\n',
    '#ifdef __SWITCH__ // NXPORT labels: keys follow the Nintendo labels (A confirms, B goes back), as in QuakespasmNX\n'
    '#define SDL_GAMEPAD_BUTTON_SOUTH		  SDL_CONTROLLER_BUTTON_B\n#define SDL_GAMEPAD_BUTTON_EAST			  SDL_CONTROLLER_BUTTON_A\n'
    '#define SDL_GAMEPAD_BUTTON_WEST			  SDL_CONTROLLER_BUTTON_Y\n#define SDL_GAMEPAD_BUTTON_NORTH		  SDL_CONTROLLER_BUTTON_X\n#else\n'
    '#define SDL_GAMEPAD_BUTTON_SOUTH		  SDL_CONTROLLER_BUTTON_A\n#define SDL_GAMEPAD_BUTTON_EAST			  SDL_CONTROLLER_BUTTON_B\n'
    '#define SDL_GAMEPAD_BUTTON_WEST			  SDL_CONTROLLER_BUTTON_X\n#define SDL_GAMEPAD_BUTTON_NORTH		  SDL_CONTROLLER_BUTTON_Y\n#endif\n',
    'NXPORT labels')
# Gyro aiming: SDL 2.28's Switch joystick driver has no motion sensors, so the samples come from libnx (nx_hal.c),
# in the units SDL would give (radians per second; x pitch, y yaw, z roll), into vkQuake's own gyro code.
rep('Quake/input/sdl2.c', '#include "sdl.h"\n',
    '#include "sdl.h"\n#ifdef __SWITCH__ // NXPORT gyro\nqboolean NX_GyroAvailable (void);\nqboolean NX_GyroRead (float sample[3]);\n#endif\n',
    'NXPORT gyro\n')
rep('Quake/input/sdl2.c',
    '	IN_SetGyroAvailable (has_gyro && SDL_GameControllerSetSensorEnabled (joy_active_controller, SDL_SENSOR_GYRO, SDL_TRUE) == 0);\n',
    '#ifdef __SWITCH__ // NXPORT gyro-avail\n	IN_SetGyroAvailable (joy_active_controller && NX_GyroAvailable ());\n	(void)has_gyro;\n#else\n'
    '	IN_SetGyroAvailable (has_gyro && SDL_GameControllerSetSensorEnabled (joy_active_controller, SDL_SENSOR_GYRO, SDL_TRUE) == 0);\n#endif\n',
    'NXPORT gyro-avail')
rep('Quake/input/sdl2.c',
    '		default:\n			break;\n		}\n	}\n}\n\nstatic int SDLCALL IN_FilterMouseEvents',
    '		default:\n			break;\n		}\n	}\n'
    '#ifdef __SWITCH__ // NXPORT gyro-poll\n	if (joy_active_controller && IN_HasGyro ())\n	{\n		float sample[3];\n'
    '		if (NX_GyroRead (sample))\n			IN_GyroSample (sample);\n	}\n#endif\n}\n\nstatic int SDLCALL IN_FilterMouseEvents',
    'NXPORT gyro-poll')

# ---------------------------------------------------------------- 5b. loading bar (as oUnZeDoom's start screen)
# A bar under the start-up splash and under the "loading" plaque, drawn with Draw_Fill (platform/nx/ounze_loadbar.h,
# zlib, the progress model every oUnZe engine shares). During a map load vkQuake freezes the screen on the plaque;
# SCR_LoadingProgress() redraws that loading frame at most 15 times a second from the loading steps (each model
# loaded, the BSP's lumps, each client model and sound precache), so the bar moves while the map loads. Nothing else
# changes: the frame is the same plaque frame SCR_BeginLoadingPlaque draws. Not tied to the console: could go upstream.
rep('Quake/renderer/screen.h', 'void SCR_EndLoadingPlaque (void);\n',
    'void SCR_EndLoadingPlaque (void);\n'
    'void SCR_LoadingProgress (int units_add, int units_done); // NXPORT loadbar-h: more work known / work done; redraws the plaque\n',
    'NXPORT loadbar-h')
rep('Quake/renderer/screen.c', '/*\n=============\nSCR_DrawLoadingPic\n=============\n*/\n',
    '/* NXPORT loadbar: the loading bar (see platform/nx/ounze_loadbar.h) */\n'
    '#include "platform/nx/ounze_loadbar.h"\n'
    'static ounze_loadbar scr_loadbar;\n'
    'static qboolean	  scr_loadbar_redraw;\n'
    'static int			 scr_loadbar_colors[4] = {-1, -1, -1, -1};\n\n'
    'static int SCR_NearestPaletteColor (int r, int g, int b)\n{\n'
    '	int best = 0, bestd = 1 << 30;\n	for (int i = 0; i < 256; i++)\n	{\n'
    '		const byte *p = (const byte *)&d_8to24table[i];\n'
    '		const int	dr = p[0] - r, dg = p[1] - g, db = p[2] - b, d = dr * dr * 3 + dg * dg * 4 + db * db * 2;\n'
    '		if (d < bestd)\n		{\n			bestd = d;\n			best = i;\n		}\n	}\n	return best;\n}\n\n'
    'static void SCR_LoadBarFill (void *ctx, int role, int x, int y, int w, int h)\n{\n'
    '	Draw_Fill ((cb_context_t *)ctx, x, y, w, h, scr_loadbar_colors[role], 1.0f);\n}\n\n'
    'static void SCR_DrawLoadBar (cb_context_t *cbx)\n{\n'
    '	int x, y, w, h;\n'
    '	if (scr_loadbar_colors[0] < 0)\n	{\n'
    '		// Quake\'s browns and golds, as near as the palette has them\n'
    '		scr_loadbar_colors[OUNZE_LOADBAR_FRAME] = SCR_NearestPaletteColor (139, 107, 63);\n'
    '		scr_loadbar_colors[OUNZE_LOADBAR_TROUGH] = SCR_NearestPaletteColor (19, 15, 11);\n'
    '		scr_loadbar_colors[OUNZE_LOADBAR_FILL] = SCR_NearestPaletteColor (227, 139, 43);\n'
    '		scr_loadbar_colors[OUNZE_LOADBAR_SHINE] = SCR_NearestPaletteColor (255, 211, 123);\n	}\n'
    '	ounze_loadbar_begin (&scr_loadbar, Sys_DoubleTime ()); // a start-up splash begins it here\n'
    '	GL_SetCanvas (cbx, CANVAS_DEFAULT);\n'
    '	ounze_loadbar_rect (glwidth, glheight, &x, &y, &w, &h);\n'
    '	ounze_loadbar_draw (&scr_loadbar, Sys_DoubleTime (), SCR_LoadBarFill, cbx, x, y, w, h);\n}\n\n'
    'void SCR_LoadingProgress (int units_add, int units_done)\n{\n'
    '	double t;\n'
    '	if (Tasks_IsWorker () || !scr_loadbar.active)\n		return;\n'
    '	ounze_loadbar_add (&scr_loadbar, units_add);\n	ounze_loadbar_step (&scr_loadbar, units_done);\n'
    '	if (!scr_disabled_for_loading || in_update_screen || !ounze_loadbar_due (&scr_loadbar, Sys_DoubleTime ()))\n		return;\n'
    '	// the plaque frame again, with the bar further on; the screen stays frozen for everything else. No world\n'
    '	// view in it: the old map may already be freed (scr_loadbar_redraw forces con_forcedup)\n'
    '	t = scr_disabled_time;\n	scr_disabled_for_loading = false;\n	scr_drawloading = true;\n'
    '	scr_loadbar_redraw = true;\n'
    '	SCR_UpdateScreen (false);\n'
    '	scr_loadbar_redraw = false;\n'
    '	scr_drawloading = false;\n	scr_disabled_for_loading = true;\n	scr_disabled_time = t;\n}\n\n'
    '/*\n=============\nSCR_DrawLoadingPic\n=============\n*/\n', 'NXPORT loadbar')
rep('Quake/renderer/screen.c',
    '	if (startup && COM_GetGameNames (false)[0] == 0)\n		SCR_DrawStartupSplashPic (cbx);\n	else\n		SCR_DrawLoadingPic (cbx);\n',
    '	if (startup && COM_GetGameNames (false)[0] == 0)\n		SCR_DrawStartupSplashPic (cbx);\n	else\n		SCR_DrawLoadingPic (cbx);\n'
    '	SCR_DrawLoadBar (cbx); // NXPORT loadbar-draw\n', 'NXPORT loadbar-draw')
rep('Quake/renderer/screen.c',
    '	scr_drawloading = true;\n	SCR_UpdateScreen (false);\n	scr_drawloading = false;\n	scr_con_current = 0;\n',
    '	ounze_loadbar_end (&scr_loadbar); // NXPORT loadbar-begin: each load starts its own bar\n'
    '	ounze_loadbar_begin (&scr_loadbar, Sys_DoubleTime ());\n'
    '	scr_drawloading = true;\n	SCR_UpdateScreen (false);\n	scr_drawloading = false;\n	scr_con_current = 0;\n',
    'NXPORT loadbar-begin')
rep('Quake/renderer/screen.c', 'void SCR_EndLoadingPlaque (void)\n{\n	scr_disabled_for_loading = false;\n',
    'void SCR_EndLoadingPlaque (void)\n{\n	ounze_loadbar_end (&scr_loadbar); // NXPORT loadbar-end\n	scr_disabled_for_loading = false;\n',
    'NXPORT loadbar-end')
rep('Quake/renderer/screen.c', 'void SCR_EndStartupLoadingPlaque (void)\n{\n	scr_drawstartuploading = false;\n',
    'void SCR_EndStartupLoadingPlaque (void)\n{\n	if (!scr_disabled_for_loading) // NXPORT loadbar-endstartup\n		ounze_loadbar_end (&scr_loadbar);\n'
    '	scr_drawstartuploading = false;\n', 'NXPORT loadbar-endstartup')
rep('Quake/renderer/screen.c', '	con_forcedup = !cl.worldmodel || cls.signon != SIGNONS;\n',
    '	con_forcedup = !cl.worldmodel || cls.signon != SIGNONS || scr_loadbar_redraw; // NXPORT loadbar-noworld\n',
    'NXPORT loadbar-noworld')
# Steps: every model loaded from disk (the server loads the map and its precaches), the BSP's lumps, then the client's
# precache lists (known in advance: real progress) and the new map's set-up.
rep('Quake/model/model.c', '	Mem_Free (buf);\n	return mod;\n}\n',
    '	Mem_Free (buf);\n	SCR_LoadingProgress (0, 0); // NXPORT loadbar-model\n	return mod;\n}\n', 'NXPORT loadbar-model')
rep('Quake/model/bsp.c', '	Mod_LoadTextures (mod, mod_base, &header->lumps[LUMP_TEXTURES]);\n',
    '	Mod_LoadTextures (mod, mod_base, &header->lumps[LUMP_TEXTURES]);\n	SCR_LoadingProgress (0, 0); // NXPORT loadbar-bsp\n',
    'NXPORT loadbar-bsp')
rep('Quake/client/parse.c',
    '	for (i = 1; i < nummodels; i++)\n	{\n		cl.model_precache[i] = Mod_ForName (model_precache[i], false);\n',
    '	SCR_LoadingProgress ((nummodels - 1) + (numsounds - 1), 0); // NXPORT loadbar-precache\n'
    '	for (i = 1; i < nummodels; i++)\n	{\n		cl.model_precache[i] = Mod_ForName (model_precache[i], false);\n'
    '		SCR_LoadingProgress (0, 1);\n', 'NXPORT loadbar-precache')
rep('Quake/client/parse.c',
    '		cl.sound_precache[i] = S_PrecacheSound (sound_precache[i]);\n	}\n	S_EndPrecaching ();\n',
    '		cl.sound_precache[i] = S_PrecacheSound (sound_precache[i]);\n		SCR_LoadingProgress (0, 1); // NXPORT loadbar-sounds\n'
    '	}\n	S_EndPrecaching ();\n', 'NXPORT loadbar-sounds')

# ---------------------------------------------------------------- 6. the port's own files
src = os.path.join(HERE, '..', 'overlay')
n = 0
for d, _, files in os.walk(src):
    for f in files:
        a = os.path.join(d, f)
        b = os.path.join(ROOT, os.path.relpath(a, src))
        os.makedirs(os.path.dirname(b), exist_ok=True)
        if not os.path.exists(b) or open(a, 'rb').read() != open(b, 'rb').read():
            shutil.copyfile(a, b); n += 1
print('overlay:', n, 'file(s) updated')
print('ALL_OK' if ok else 'SOME_FAILED')
