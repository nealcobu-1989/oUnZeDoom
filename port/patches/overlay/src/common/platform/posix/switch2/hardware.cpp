// Based on UZDoom's posix/sdl/hardware.cpp.
// Copyright 1998-2016 Marisa Heit
// Copyright 2008-2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// hardware.cpp - Switch 2: video startup without SDL.
#include "c_console.h"
#include "c_dispatch.h"
#include "hardware.h"
#include "i_system.h"
#include "m_argv.h"
#include "printf.h"
#include "v_text.h"
#include "v_video.h"
#include "nx_hal.h"

IVideo *Video;

void I_ShutdownGraphics()
{
	if (screen)
	{
		DFrameBuffer *s = screen;
		screen = NULL;
		// Vulkan: the steps inside (GPU idle, delete lists, swapchain, device) are in the exit trace too.
		nxhal_trace_heap("Exit: deleting the renderer");
		delete s;
		nxhal_trace("Exit: renderer deleted");
	}
	if (Video)
	{
		nxhal_trace("Exit: closing the video object (Vulkan surface and instance)");
		delete Video, Video = NULL;
		nxhal_trace_heap("Exit: video object closed");
		nxhal_video_released();
	}
}

void I_InitGraphics()
{
	extern IVideo *gl_CreateVideo();
	Printf("Video: " NX_SYSTEM_NAME " (" NX_PORT_LIBS ")\n");
	Video = gl_CreateVideo();
	if (Video == NULL)
		I_FatalError("Could not start video");
}
