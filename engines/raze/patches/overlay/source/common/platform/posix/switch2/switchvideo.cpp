// Based on UZDoom's posix/sdl/sdlglvideo.cpp.
// Copyright 2005-2016 Marisa Heit
// Copyright 2005-2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors (oUnZeDoom); adapted for oUnZe Raze
// SPDX-License-Identifier: GPL-3.0-or-later
// switchvideo.cpp - video for Switch 2 and Switch (replaces sdlglvideo.cpp)
//
// Switch 2: Vulkan through OunceVK, always.
// Switch:   OpenGL through Mesa's EGL (NX_HAVE_EGL), and Vulkan through Mesa's NVK when the build has it
//           (HAVE_VULKAN). vid_preferbackend chooses; if Vulkan does not start, OpenGL takes over.
#ifdef HAVE_VULKAN
#include <zvulkan/vulkanbuilders.h>
#include <zvulkan/vulkandevice.h>
#include <zvulkan/vulkaninstance.h>
#include <zvulkan/vulkansurface.h>
#endif
#ifdef NX_HAVE_EGL
#include <EGL/egl.h>
#include <EGL/eglext.h>
#endif

#include "basics.h"
#include "c_dispatch.h"
#include "gl_framebuffer.h"
#include "gl_sysfb.h"
#include "i_soundinternal.h"
#include "i_video.h"
#include "m_argv.h"
#include "printf.h"
#include "v_text.h"
#include "v_video.h"
#include "version.h"
#ifdef HAVE_VULKAN
#include "vulkan/system/vk_renderdevice.h"
#endif
#include "nx_hal.h"

extern IVideo *Video;

EXTERN_CVAR(Int, vid_defwidth)
EXTERN_CVAR(Int, vid_defheight)
EXTERN_CVAR(Int, vid_preferbackend)
EXTERN_CVAR(Bool, vk_debug)

CUSTOM_CVAR(Bool, gl_debug, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL) {}
CUSTOM_CVAR(Bool, gl_es, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL) {}
CUSTOM_CVAR(Int, vid_adapter, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL) {}

// TV resolution: 0 = the TV's own (up to 4K), 1 = 1440p, 2 = 1080p. Switch 2 only; Switch uses 1080p.
CUSTOM_CVAR(Int, nx_tv_res, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	if (self < 0 || self > 2) self = 0;
	Printf("Takes effect after restarting.\n");
}

// Frame rate: 0 = 60, 1 = 120 on the console's screen (Switch 2), 2 = 40/30 (battery saver; 30 on Switch)
CUSTOM_CVAR(Int, nx_fps, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
{
	if (self < 0 || self > 2) self = 0;
	nxhal_set_video_mode(nx_tv_res, self);
}

// ------------------------------------------------------------------ Vulkan

#ifdef HAVE_VULKAN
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
#endif

// ------------------------------------------------------------------ OpenGL through EGL (Switch)

#ifdef NX_HAVE_EGL
static EGLDisplay s_egl_display = EGL_NO_DISPLAY;
static EGLContext s_egl_context = EGL_NO_CONTEXT;
static EGLSurface s_egl_surface = EGL_NO_SURFACE;

extern "C" void *nxgl_GetProcAddress(const char *name)
{
	return (void *)eglGetProcAddress(name);
}

static void egl_close()
{
	if (s_egl_display == EGL_NO_DISPLAY) return;
	eglMakeCurrent(s_egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	if (s_egl_context != EGL_NO_CONTEXT) eglDestroyContext(s_egl_display, s_egl_context);
	if (s_egl_surface != EGL_NO_SURFACE) eglDestroySurface(s_egl_display, s_egl_surface);
	eglTerminate(s_egl_display);
	s_egl_display = EGL_NO_DISPLAY; s_egl_context = EGL_NO_CONTEXT; s_egl_surface = EGL_NO_SURFACE;
	nxhal_log("Video: EGL closed\n");
}

// A desktop OpenGL core context: 4.5 if the driver offers it, else 3.3 (what UZDoom's OpenGL renderer needs).
static bool egl_open()
{
	s_egl_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (s_egl_display == EGL_NO_DISPLAY || !eglInitialize(s_egl_display, nullptr, nullptr))
	{
		nxhal_log("Video: eglInitialize failed (0x%x)\n", eglGetError());
		return false;
	}
	if (!eglBindAPI(EGL_OPENGL_API))
	{
		nxhal_log("Video: eglBindAPI(OpenGL) failed (0x%x)\n", eglGetError());
		egl_close();
		return false;
	}
	static const EGLint config_attr[] = {
		EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
		EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8,
		EGL_NONE };
	EGLConfig config;
	EGLint n = 0;
	if (!eglChooseConfig(s_egl_display, config_attr, &config, 1, &n) || n == 0)
	{
		nxhal_log("Video: no EGL config (0x%x)\n", eglGetError());
		egl_close();
		return false;
	}
	s_egl_surface = eglCreateWindowSurface(s_egl_display, config, (EGLNativeWindowType)nxhal_window(), nullptr);
	if (s_egl_surface == EGL_NO_SURFACE)
	{
		nxhal_log("Video: eglCreateWindowSurface failed (0x%x)\n", eglGetError());
		egl_close();
		return false;
	}
	static const int versions[][2] = { { 4, 5 }, { 4, 3 }, { 3, 3 } };
	for (auto &v : versions)
	{
		const EGLint ctx_attr[] = {
			EGL_CONTEXT_MAJOR_VERSION_KHR, v[0],
			EGL_CONTEXT_MINOR_VERSION_KHR, v[1],
			EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR,
			EGL_NONE };
		s_egl_context = eglCreateContext(s_egl_display, config, EGL_NO_CONTEXT, ctx_attr);
		if (s_egl_context != EGL_NO_CONTEXT)
		{
			nxhal_log("Video: OpenGL %d.%d core context\n", v[0], v[1]);
			break;
		}
	}
	if (s_egl_context == EGL_NO_CONTEXT || !eglMakeCurrent(s_egl_display, s_egl_surface, s_egl_surface, s_egl_context))
	{
		nxhal_log("Video: no OpenGL context (0x%x)\n", eglGetError());
		egl_close();
		return false;
	}
	return true;
}
#endif

// ------------------------------------------------------------------ the video object

class NXVideo : public IVideo
{
public:
	NXVideo() {}
	~NXVideo()
	{
#ifdef HAVE_VULKAN
		// The surface is the last owner of the Vulkan instance once the renderer (and with it the device) is gone.
		if (surface)
		{
			std::weak_ptr<VulkanInstance> instance = surface->Instance;
			nxhal_trace("Vulkan exit: surface (%ld owner(s)), instance (%ld owner(s))", (long)surface.use_count(),
				(long)instance.use_count());
			surface.reset();
			if (instance.expired())
				nxhal_trace("Vulkan exit: surface and instance destroyed");
			else
				nxhal_trace("Vulkan exit: the instance is STILL ALIVE (%ld owner(s))", (long)instance.use_count());
		}
#endif
	}

	DFrameBuffer *CreateFrameBuffer() override;

private:
#ifdef HAVE_VULKAN
	std::shared_ptr<VulkanSurface> surface;
#endif
};

DFrameBuffer *NXVideo::CreateFrameBuffer()
{
	SystemBaseFrameBuffer *fb = nullptr;
	nxhal_window_prepare();
	nxhal_set_video_mode(nx_tv_res, nx_fps);

#ifdef HAVE_VULKAN
#ifdef NX_HAVE_EGL
	bool want_vulkan = vid_preferbackend == 1;
#else
	bool want_vulkan = true;    // Switch 2: Vulkan is the only renderer
#endif
	if (want_vulkan)
	{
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
			nxhal_log("Video: Vulkan\n");
		}
		catch (CVulkanError const &error)
		{
#ifdef NX_HAVE_EGL
			nxhal_log("Video: Vulkan did not start (%s), using OpenGL\n", error.what());
			Printf(TEXTCOLOR_RED "Vulkan did not start: %s. Using OpenGL.\n", error.what());
			surface.reset();
			fb = nullptr;
#else
			I_FatalError("Could not start Vulkan (OunceVK): %s", error.what());
#endif
		}
	}
#endif

#ifdef NX_HAVE_EGL
	if (fb == nullptr)
	{
		fb = new OpenGLRenderer::OpenGLFrameBuffer(0, true);
		nxhal_log("Video: OpenGL\n");
	}
#endif
	if (fb == nullptr)
		I_FatalError("No renderer is available in this build.");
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

#ifdef NX_HAVE_EGL
SystemGLFrameBuffer::SystemGLFrameBuffer(void *hMonitor, bool fullscreen)
	: SystemBaseFrameBuffer(hMonitor, fullscreen)
{
	if (!egl_open())
		I_FatalError("Could not start OpenGL (Mesa EGL). See " NX_APP ".log.");
	GLContext = (void *)s_egl_context;
}

SystemGLFrameBuffer::~SystemGLFrameBuffer()
{
	egl_close();
}

void SystemGLFrameBuffer::SetVSync(bool vsync)
{
	if (s_egl_display != EGL_NO_DISPLAY) eglSwapInterval(s_egl_display, vsync ? 1 : 0);
}

void SystemGLFrameBuffer::SwapBuffers()
{
	if (s_egl_display != EGL_NO_DISPLAY) eglSwapBuffers(s_egl_display, s_egl_surface);
}
#else
// Switch 2 has no OpenGL renderer here: Vulkan only.
SystemGLFrameBuffer::SystemGLFrameBuffer(void *hMonitor, bool fullscreen)
	: SystemBaseFrameBuffer(hMonitor, fullscreen)
{
	I_FatalError("The OpenGL renderer is not available on Switch 2. Use Vulkan (vid_preferbackend 1).");
}

SystemGLFrameBuffer::~SystemGLFrameBuffer() {}
void SystemGLFrameBuffer::SetVSync(bool vsync) {}
void SystemGLFrameBuffer::SwapBuffers() {}
#endif

int SystemGLFrameBuffer::GetClientWidth() { return SystemBaseFrameBuffer::GetClientWidth(); }
int SystemGLFrameBuffer::GetClientHeight() { return SystemBaseFrameBuffer::GetClientHeight(); }

void I_SetWindowTitle(const char *caption) {}
