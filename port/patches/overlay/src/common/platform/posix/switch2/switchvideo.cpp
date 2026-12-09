// Based on UZDoom's posix/sdl/sdlglvideo.cpp.
// Copyright 2005-2016 Marisa Heit
// Copyright 2005-2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// switchvideo.cpp - Switch 2: native Vulkan video through OunceVK (replaces sdlglvideo.cpp)
#include <zvulkan/vulkanbuilders.h>
#include <zvulkan/vulkandevice.h>
#include <zvulkan/vulkaninstance.h>
#include <zvulkan/vulkansurface.h>

#include "basics.h"
#include "c_dispatch.h"
#include "gl_framebuffer.h"
#include "gl_sysfb.h"
#include "i_soundinternal.h"
#include "i_video.h"
#include "m_argv.h"
#include "printf.h"
#include "v_video.h"
#include "version.h"
#include "vulkan/system/vk_renderdevice.h"
#include "nx_hal.h"

extern IVideo *Video;

EXTERN_CVAR(Int, vid_defwidth)
EXTERN_CVAR(Int, vid_defheight)
EXTERN_CVAR(Bool, vk_debug)

CUSTOM_CVAR(Bool, gl_debug, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL) {}
CUSTOM_CVAR(Bool, gl_es, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL) {}

// TV resolution: 0 = the TV's own (up to 4K), 1 = 1440p, 2 = 1080p
CUSTOM_CVAR(Int, nx_tv_res, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	if (self < 0 || self > 2) self = 0;
	Printf("Takes effect after restarting UZDoom.\n");
}
// Frame rate: 0 = 60, 1 = 120 on the console's screen, 2 = 40/30 (battery saver)
CUSTOM_CVAR(Int, nx_fps, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	if (self < 0 || self > 2) self = 0;
	nxhal_set_video_mode(nx_tv_res, self);
}

void I_GetVulkanDrawableSize(int *width, int *height)
{
	nxhal_window_size(width, height);
}

bool I_GetVulkanPlatformExtensions(unsigned int *count, const char **names)
{
	if (*count < 2) return false;
	names[0] = VK_KHR_SURFACE_EXTENSION_NAME;
	names[1] = VK_NN_VI_SURFACE_EXTENSION_NAME;
	*count = 2;
	return true;
}

bool I_CreateVulkanSurface(VkInstance instance, VkSurfaceKHR *surface)
{
	VkViSurfaceCreateInfoNN info = {};
	info.sType = VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN;
	info.window = nxhal_window();
	return vkCreateViSurfaceNN(instance, &info, nullptr, surface) == VK_SUCCESS;
}

class NXVideo : public IVideo
{
public:
	NXVideo() {}
	~NXVideo() { surface.reset(); }
	DFrameBuffer *CreateFrameBuffer() override;
private:
	std::shared_ptr<VulkanSurface> surface;
};

DFrameBuffer *NXVideo::CreateFrameBuffer()
{
	SystemBaseFrameBuffer *fb = nullptr;
	nxhal_set_video_mode(nx_tv_res, nx_fps);
	try
	{
		unsigned int count = 64;
		const char *names[64];
		if (!I_GetVulkanPlatformExtensions(&count, names))
			VulkanError("I_GetVulkanPlatformExtensions failed");

		VulkanInstanceBuilder builder;
		builder.DebugLayer(false);
		for (unsigned int i = 0; i < count; i++)
			builder.RequireExtension(names[i]);
		auto instance = builder.Create();

		VkSurfaceKHR surfacehandle = nullptr;
		if (!I_CreateVulkanSurface(instance->Instance, &surfacehandle))
			VulkanError("I_CreateVulkanSurface failed");

		surface = std::make_shared<VulkanSurface>(instance, surfacehandle);
		fb = new VulkanRenderDevice(nullptr, true, surface);
	}
	catch (CVulkanError const &error)
	{
		I_FatalError("Could not start Vulkan (OunceVK): %s", error.what());
	}
	return fb;
}

IVideo *gl_CreateVideo()
{
	return new NXVideo();
}

// ------------------------------------------------------------------ framebuffers

SystemBaseFrameBuffer::SystemBaseFrameBuffer(void *, bool fullscreen)
	: DFrameBuffer(vid_defwidth, vid_defheight)
{
}

int SystemBaseFrameBuffer::GetClientWidth()
{
	int w, h;
	nxhal_window_size(&w, &h);
	return w;
}

int SystemBaseFrameBuffer::GetClientHeight()
{
	int w, h;
	nxhal_window_size(&w, &h);
	return h;
}

bool SystemBaseFrameBuffer::IsFullscreen() { return true; }
void SystemBaseFrameBuffer::ToggleFullscreen(bool yes) {}
void SystemBaseFrameBuffer::SetWindowSize(int w, int h) {}

// There is no OpenGL renderer in this port: Vulkan only.
SystemGLFrameBuffer::SystemGLFrameBuffer(void *hMonitor, bool fullscreen)
	: SystemBaseFrameBuffer(hMonitor, fullscreen)
{
	I_FatalError("The OpenGL renderer is not available on Switch 2. Use Vulkan (vid_preferbackend 1).");
}
SystemGLFrameBuffer::~SystemGLFrameBuffer() {}
int SystemGLFrameBuffer::GetClientWidth() { return SystemBaseFrameBuffer::GetClientWidth(); }
int SystemGLFrameBuffer::GetClientHeight() { return SystemBaseFrameBuffer::GetClientHeight(); }
void SystemGLFrameBuffer::SetVSync(bool vsync) {}
void SystemGLFrameBuffer::SwapBuffers() {}

void I_SetWindowTitle(const char *caption) {}
