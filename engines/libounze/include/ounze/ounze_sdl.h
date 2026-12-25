/* libounze - SDL2 on the console with libounze's logging and exit path. Needs our Switch 2 SDL2 build (sdl2/, with
 * SDL_Vulkan_* on the console's window) or devkitPro's switch-sdl2 on Switch.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#pragma once
#include <stdbool.h>
#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SDL_Init(flags) with SDL's log sent to ounze_log, and the video driver, renderer drivers and joysticks logged. */
bool ounze_sdl_init(Uint32 flags);
/* A full-screen window the size of the console's window (1920x1080 on Switch 2, 1280x720 or 1920x1080 on Switch).
 * flags: SDL_WINDOW_VULKAN or SDL_WINDOW_OPENGL as needed. */
SDL_Window *ounze_sdl_window(const char *title, Uint32 flags);
/* OpenGL through EGL: es true = OpenGL ES major.minor, false = desktop OpenGL (core profile when major >= 3).
 * Call before creating the window. On Switch 2 the GL comes from OunceVK (Zink on top of its Vulkan driver). */
void ounze_sdl_gl_request(bool es, int major, int minor);
/* Logs GL_VERSION, GL_RENDERER and GL_SHADING_LANGUAGE_VERSION of the current context. */
void ounze_sdl_gl_log(void);
/* SDL_Quit with exit trace lines around it. */
void ounze_sdl_quit(void);

#ifdef __cplusplus
}
#endif
