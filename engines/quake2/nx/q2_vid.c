/*
Copyright (C) 2003-2012 Andrey Nazarov
Copyright (C) 2026 oUnZe contributors (Switch 2 port)

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

// q2_vid.c - Q2PRO's video driver for Switch 2: EGL on the default window. On Switch 2 the GL comes from OunceVK
// (Zink over NVK, static libEGL.a); on the original Switch from devkitPro's Mesa. Modelled on Q2PRO's
// src/windows/egl.c and src/unix/video/sdl.c. Controllers and the keyboard are read in q2_input.c.

#include "shared/shared.h"
#include "common/cvar.h"
#include "common/common.h"
#include "common/zone.h"
#include "client/client.h"
#include "client/input.h"
#include "client/keys.h"
#include "client/video.h"
#include "refresh/refresh.h"
#include "system/system.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "q2_nx.h"

static struct {
    EGLDisplay  dpy;
    EGLSurface  surf;
    EGLContext  ctx;
    int         width, height;
    bool        es;
} egl;

static void print_error(const char *what)
{
    Com_EPrintf("%s failed with error %#x\n", what, eglGetError());
}

static void egl_destroy(void)
{
    if (egl.dpy) {
        eglMakeCurrent(egl.dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (egl.ctx)
            eglDestroyContext(egl.dpy, egl.ctx);
        if (egl.surf)
            eglDestroySurface(egl.dpy, egl.surf);
        eglTerminate(egl.dpy);
        eglReleaseThread();
    }
    memset(&egl, 0, sizeof(egl));
}

static void shutdown(void)
{
    nxhal_trace("Exit: video: destroying the EGL context and surface");
    egl_destroy();
    nxhal_trace("Exit: video: EGL terminated");
    nxhal_video_released();
}

static void fatal_shutdown(void)
{
    egl_destroy();
}

static bool try_context(const r_opengl_config_t *cfg, bool es)
{
    if (!eglBindAPI(es ? EGL_OPENGL_ES_API : EGL_OPENGL_API)) {
        print_error("eglBindAPI");
        return false;
    }

    EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, es ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, cfg->depthbits,
        EGL_STENCIL_SIZE, cfg->stencilbits,
        EGL_SAMPLE_BUFFERS, cfg->multisamples ? 1 : 0,
        EGL_SAMPLES, cfg->multisamples,
        EGL_NONE
    };
    EGLConfig config;
    EGLint num_configs = 0;
    if (!eglChooseConfig(egl.dpy, cfg_attr, &config, 1, &num_configs) || num_configs < 1) {
        print_error("eglChooseConfig");
        return false;
    }

    egl.surf = eglCreateWindowSurface(egl.dpy, config, (EGLNativeWindowType)nxhal_window(), NULL);
    if (!egl.surf) {
        print_error("eglCreateWindowSurface");
        return false;
    }

    EGLint ctx_attr[16], n = 0;
    if (es) {
        ctx_attr[n++] = EGL_CONTEXT_MAJOR_VERSION;
        ctx_attr[n++] = 3;
        ctx_attr[n++] = EGL_CONTEXT_MINOR_VERSION;
        ctx_attr[n++] = (cfg->profile == QGL_PROFILE_ES && cfg->major_ver == 3) ? cfg->minor_ver : 0;
    } else if (cfg->profile == QGL_PROFILE_CORE) {
        ctx_attr[n++] = EGL_CONTEXT_MAJOR_VERSION;
        ctx_attr[n++] = cfg->major_ver;
        ctx_attr[n++] = EGL_CONTEXT_MINOR_VERSION;
        ctx_attr[n++] = cfg->minor_ver;
        ctx_attr[n++] = EGL_CONTEXT_OPENGL_PROFILE_MASK;
        ctx_attr[n++] = EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT;
    }
    if (cfg->debug) {
        ctx_attr[n++] = EGL_CONTEXT_OPENGL_DEBUG;
        ctx_attr[n++] = EGL_TRUE;
    }
    ctx_attr[n] = EGL_NONE;

    egl.ctx = eglCreateContext(egl.dpy, config, EGL_NO_CONTEXT, ctx_attr);
    if (!egl.ctx) {
        print_error("eglCreateContext");
        eglDestroySurface(egl.dpy, egl.surf);
        egl.surf = NULL;
        return false;
    }

    if (!eglMakeCurrent(egl.dpy, egl.surf, egl.surf, egl.ctx)) {
        print_error("eglMakeCurrent");
        eglDestroyContext(egl.dpy, egl.ctx);
        eglDestroySurface(egl.dpy, egl.surf);
        egl.ctx = NULL;
        egl.surf = NULL;
        return false;
    }
    egl.es = es;
    return true;
}

static bool init(void)
{
    nxhal_window_prepare();
    nxhal_set_video_mode(nxq2_opt.res_mode, nxq2_opt.fps_mode);

    egl.dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (egl.dpy == EGL_NO_DISPLAY) {
        Com_EPrintf("eglGetDisplay failed\n");
        return false;
    }

    EGLint major, minor;
    if (!eglInitialize(egl.dpy, &major, &minor)) {
        print_error("eglInitialize");
        egl_destroy();
        return false;
    }
    Com_Printf("EGL %d.%d: %s, APIs %s\n", major, minor, eglQueryString(egl.dpy, EGL_VENDOR),
               eglQueryString(egl.dpy, EGL_CLIENT_APIS));

    r_opengl_config_t cfg = R_GetGLConfig();
    // gl_profile "gl..." asks for desktop OpenGL, "es..." for OpenGL ES; empty follows the launcher's choice.
    bool es = cfg.profile == QGL_PROFILE_ES || (cfg.profile == QGL_PROFILE_NONE && nxq2_opt.gl_es);
    bool ok = try_context(&cfg, es);
    if (!ok) {
        Com_Printf("Falling back to %s\n", es ? "desktop OpenGL" : "OpenGL ES 3");
        cfg.multisamples = 0;
        ok = try_context(&cfg, !es);
    }
    if (!ok) {
        egl_destroy();
        return false;
    }

    eglQuerySurface(egl.dpy, egl.surf, EGL_WIDTH, &egl.width);
    eglQuerySurface(egl.dpy, egl.surf, EGL_HEIGHT, &egl.height);
    Com_Printf("Using EGL video driver: %s, %dx%d\n", egl.es ? "OpenGL ES" : "OpenGL", egl.width, egl.height);
    nxhal_log("Video: EGL %s context, %dx%d\n", egl.es ? "OpenGL ES" : "OpenGL", egl.width, egl.height);
    // Q2PRO starts "minimized" until a window system says otherwise, and a minimized client never draws
    // (sync mode SLEEP_10: only sound runs). The Switch has no window events: the program is in front.
    CL_Activate(ACT_ACTIVATED);
    return true;
}

static void mode_changed(void)
{
    eglQuerySurface(egl.dpy, egl.surf, EGL_WIDTH, &egl.width);
    eglQuerySurface(egl.dpy, egl.surf, EGL_HEIGHT, &egl.height);
    R_ModeChanged(egl.width, egl.height, QVF_FULLSCREEN);
    SCR_ModeChanged();
}

static void set_mode(void)
{
    mode_changed();
}

static char *get_mode_list(void)
{
    return Z_CopyString("desktop");
}

static int get_dpi_scale(void)
{
    return 1;
}

static void update_gamma(const byte *table)
{
    (void)table;
}

static void *get_proc_addr(const char *sym)
{
    return (void *)eglGetProcAddress(sym);
}

static void swap_buffers(void)
{
    eglSwapBuffers(egl.dpy, egl.surf);
}

static void swap_interval(int val)
{
    if (!eglSwapInterval(egl.dpy, val))
        print_error("eglSwapInterval");
}

static void pump_events(void)
{
    nxq2_pump_input();

    // Docked <-> handheld can change the window's size (the 1440p mode); follow the surface.
    EGLint w = 0, h = 0;
    eglQuerySurface(egl.dpy, egl.surf, EGL_WIDTH, &w);
    eglQuerySurface(egl.dpy, egl.surf, EGL_HEIGHT, &h);
    if (w && h && (w != egl.width || h != egl.height)) {
        nxhal_log("Video: surface is now %dx%d\n", w, h);
        mode_changed();
    }
}

// No mouse pointer: the right stick and the gyro turn the view in q2_input.c (nxq2_pad_move).
static bool init_mouse(void) { return false; }
static void shutdown_mouse(void) {}
static void grab_mouse(bool grab) { (void)grab; }
static void warp_mouse(int x, int y) { (void)x; (void)y; }
static bool get_mouse_motion(int *dx, int *dy) { (void)dx; (void)dy; return false; }

static bool probe(void)
{
    return true;
}

const vid_driver_t vid_nx = {
    .name = "nx",
    .probe = probe,
    .init = init,
    .shutdown = shutdown,
    .fatal_shutdown = fatal_shutdown,
    .pump_events = pump_events,
    .get_mode_list = get_mode_list,
    .get_dpi_scale = get_dpi_scale,
    .set_mode = set_mode,
    .update_gamma = update_gamma,
    .get_proc_addr = get_proc_addr,
    .swap_buffers = swap_buffers,
    .swap_interval = swap_interval,
    .init_mouse = init_mouse,
    .shutdown_mouse = shutdown_mouse,
    .grab_mouse = grab_mouse,
    .warp_mouse = warp_mouse,
    .get_mouse_motion = get_mouse_motion,
};
