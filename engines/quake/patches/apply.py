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
