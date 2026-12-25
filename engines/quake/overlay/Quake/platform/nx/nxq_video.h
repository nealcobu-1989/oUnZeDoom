/*
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later

nxq_video.h - the SDL window and SDL_Vulkan_* calls of renderer/video_sdl.c, for Switch 2 and Switch.

Included by video_sdl.c (apply.py, "NXPORT video-shim") after the SDL headers, in place of SDL_vulkan.h. The port's
SDL2 is built without its video subsystem: SDL's Switch video driver always puts an EGL surface on the default window,
which the Vulkan surface needs for itself. So the window is a stand-in that covers the whole screen, and the Vulkan
surface is created directly on libnx's default NWindow with VK_NN_vi_surface (OunceVK on Switch 2, Mesa's NVK on
Switch). Input, audio, threads and timers still come from SDL. When our SDL2 gains SDL_Vulkan_* on the VI surface
(libounze), this file can go.
*/
#ifndef NXQ_VIDEO_H
#define NXQ_VIDEO_H

#include <vulkan/vulkan.h>
#include <vulkan/vulkan_vi.h> // VK_NN_vi_surface (vulkan.h was included before without VK_USE_PLATFORM_VI_NN)
#include "platform/nx/nx_hal.h"

typedef struct nxq_window_s
{
	int dummy;
} nxq_window_t;
static nxq_window_t nxq_the_window;

static inline int nxq_InitSubSystem (Uint32 flags)
{
	(void)flags;   // SDL's own video subsystem stays off: only the stand-in window exists
	return 0;
}
static inline void nxq_QuitSubSystem (Uint32 flags)
{
	(void)flags;
}

static inline void nxq_size (int *w, int *h)
{
	int ww = 1920, hh = 1080;
	nxhal_window_size (&ww, &hh);
	if (w)
		*w = ww;
	if (h)
		*h = hh;
}

static inline SDL_Window *nxq_CreateWindow (const char *title, int x, int y, int w, int h, Uint32 flags)
{
	(void)title;
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)flags;
	nxhal_window_prepare ();
	return (SDL_Window *)&nxq_the_window;
}
static inline void nxq_DestroyWindow (SDL_Window *window)
{
	(void)window;
}
static inline void nxq_GetWindowSize (SDL_Window *window, int *w, int *h)
{
	(void)window;
	nxq_size (w, h);
}
static inline Uint32 nxq_GetWindowFlags (SDL_Window *window)
{
	(void)window;
	return SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_MOUSE_FOCUS | SDL_WINDOW_VULKAN;
}
static inline int nxq_GetDisplayMode (int display, SDL_DisplayMode *mode)
{
	(void)display;
	SDL_zerop (mode);
	mode->format = SDL_PIXELFORMAT_ABGR8888;
	nxq_size (&mode->w, &mode->h);
	mode->refresh_rate = 60;
	return 0;
}

static inline SDL_bool nxq_Vulkan_GetInstanceExtensions (SDL_Window *window, unsigned int *count, const char **names)
{
	(void)window;
	if (!names)
	{
		*count = 2;
		return SDL_TRUE;
	}
	if (*count < 2)
		return SDL_FALSE;
	names[0] = VK_KHR_SURFACE_EXTENSION_NAME;
	names[1] = VK_NN_VI_SURFACE_EXTENSION_NAME;
	*count = 2;
	return SDL_TRUE;
}

static inline SDL_bool nxq_Vulkan_CreateSurface (SDL_Window *window, VkInstance instance, VkSurfaceKHR *surface)
{
	(void)window;
	PFN_vkCreateViSurfaceNN create = (PFN_vkCreateViSurfaceNN)vkGetInstanceProcAddr (instance, "vkCreateViSurfaceNN");
	if (!create)
		return SDL_SetError ("the Vulkan driver has no vkCreateViSurfaceNN"), SDL_FALSE;
	VkViSurfaceCreateInfoNN info;
	memset (&info, 0, sizeof (info));
	info.sType = VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN;
	info.window = nxhal_window ();
	VkResult r = create (instance, &info, NULL, surface);
	if (r != VK_SUCCESS)
		return SDL_SetError ("vkCreateViSurfaceNN failed (%d)", (int)r), SDL_FALSE;
	return SDL_TRUE;
}

#define SDL_InitSubSystem(f)				 nxq_InitSubSystem (f)
#define SDL_QuitSubSystem(f)				 nxq_QuitSubSystem (f)
#define SDL_GetCurrentVideoDriver()			 "vi (" NX_SYSTEM_NAME ")"
#define SDL_CreateWindow					 nxq_CreateWindow
#define SDL_DestroyWindow					 nxq_DestroyWindow
#define SDL_GetWindowSize					 nxq_GetWindowSize
#define SDL_Vulkan_GetDrawableSize			 nxq_GetWindowSize
#define SDL_GetWindowFlags					 nxq_GetWindowFlags
#define SDL_GetWindowDisplayIndex(w)		 0
#define SDL_GetDesktopDisplayMode			 nxq_GetDisplayMode
#define SDL_GetCurrentDisplayMode			 nxq_GetDisplayMode
#define SDL_GetNumDisplayModes(d)			 1
#define SDL_GetDisplayMode(d, i, m)			 nxq_GetDisplayMode (d, m)
#define SDL_GetWindowPixelFormat(w)			 SDL_PIXELFORMAT_ABGR8888
#define SDL_SetWindowFullscreen(w, f)		 0
#define SDL_SetWindowSize(w, x, y)			 ((void)0)
#define SDL_SetWindowPosition(w, x, y)		 ((void)0)
#define SDL_SetWindowDisplayMode(w, m)		 0
#define SDL_SetWindowBordered(w, b)			 ((void)0)
#define SDL_ShowWindow(w)					 ((void)0)
#define SDL_RaiseWindow(w)					 ((void)0)
#define SDL_Vulkan_LoadLibrary(p)			 0
#define SDL_Vulkan_GetVkGetInstanceProcAddr() ((void *)vkGetInstanceProcAddr)
#define SDL_Vulkan_GetInstanceExtensions	 nxq_Vulkan_GetInstanceExtensions
#define SDL_Vulkan_CreateSurface			 nxq_Vulkan_CreateSurface
#define SDL_CreateSystemCursor(c)			 ((SDL_Cursor *)NULL)
#define SDL_SetCursor(c)					 ((void)0)
#define SDL_FreeCursor(c)					 ((void)0)

#endif
