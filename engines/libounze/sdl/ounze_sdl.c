/* libounze - SDL2 helper. See ounze_sdl.h.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include "ounze/ounze.h"
#include "ounze/ounze_sdl.h"

static void sdl_log(void *user, int category, SDL_LogPriority priority, const char *message)
{
	(void)user;
	ounze_log("SDL[%d/%d]: %s\n", category, (int)priority, message);
}

bool ounze_sdl_init(Uint32 flags)
{
	SDL_LogSetOutputFunction(sdl_log, NULL);
	if (ounze_log_level() >= OUNZE_LOG_VERBOSE) SDL_LogSetAllPriority(SDL_LOG_PRIORITY_VERBOSE);
	SDL_version v;
	SDL_GetVersion(&v);
	if (SDL_Init(flags) != 0)
	{
		ounze_log("SDL %d.%d.%d: SDL_Init failed: %s\n", v.major, v.minor, v.patch, SDL_GetError());
		return false;
	}
	ounze_log("SDL %d.%d.%d, video driver %s\n", v.major, v.minor, v.patch,
		SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none");
	for (int i = 0; i < SDL_GetNumRenderDrivers(); i++)
	{
		SDL_RendererInfo ri;
		if (SDL_GetRenderDriverInfo(i, &ri) == 0) ounze_log("SDL: render driver %d: %s\n", i, ri.name);
	}
	if (flags & SDL_INIT_JOYSTICK)
		for (int i = 0; i < SDL_NumJoysticks(); i++) ounze_log("SDL: joystick %d: %s\n", i, SDL_JoystickNameForIndex(i));
	return true;
}

SDL_Window *ounze_sdl_window(const char *title, Uint32 flags)
{
	int w, h;
	ounze_window_size(&w, &h);
	SDL_Window *win = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h, flags | SDL_WINDOW_FULLSCREEN);
	if (!win) ounze_log("SDL: SDL_CreateWindow %dx%d failed: %s\n", w, h, SDL_GetError());
	else ounze_log("SDL: window %dx%d\n", w, h);
	return win;
}

void ounze_sdl_gl_request(bool es, int major, int minor)
{
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, es ? SDL_GL_CONTEXT_PROFILE_ES
		: major >= 3 ? SDL_GL_CONTEXT_PROFILE_CORE : SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
}

void ounze_sdl_gl_log(void)
{
	typedef const unsigned char *(*get_string_fn)(unsigned int);
	get_string_fn gs = (get_string_fn)SDL_GL_GetProcAddress("glGetString");
	if (!gs) { ounze_log("SDL: no glGetString\n"); return; }
	ounze_log("GL: %s | %s | GLSL %s\n", (const char *)gs(0x1F02 /* GL_VERSION */), (const char *)gs(0x1F01 /* GL_RENDERER */),
		(const char *)gs(0x8B8C /* GL_SHADING_LANGUAGE_VERSION */));
}

void ounze_sdl_quit(void)
{
	ounze_trace("Exit: SDL_Quit...");
	SDL_Quit();
	ounze_trace("Exit: SDL_Quit done");
}
