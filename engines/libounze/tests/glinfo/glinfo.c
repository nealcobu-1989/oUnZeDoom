/* libounze glinfo: which OpenGL and OpenGL ES versions the console's EGL gives (Switch 2: OunceVK's Zink on top of its
 * Vulkan driver, the same libEGL that SDL2's "opengles2" renderer uses). Tries each version from the newest down,
 * draws a few frames with each context that works, and writes the answers to sdmc:/switch/ounze-test/glinfo.txt.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <stdio.h>
#include <string.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include "ounze/ounze.h"

typedef const unsigned char *(*get_string_t)(unsigned int);
typedef void (*get_integer_t)(unsigned int, int *);
typedef void (*clear_color_t)(float, float, float, float);
typedef void (*clear_t)(unsigned int);

static FILE *out;

static void say(const char *fmt, const char *a, const char *b, const char *c)
{
	char line[1024];
	snprintf(line, sizeof line, fmt, a ? a : "", b ? b : "", c ? c : "");
	ounze_log("%s\n", line);
	if (out) { fprintf(out, "%s\n", line); fflush(out); }
}

struct attempt { const char *name; EGLenum api; int major, minor, core; };

int main(int argc, char **argv)
{
	ounze_config cfg = { 0 };
	cfg.engine = "ounze-test";
	cfg.title = "GL info";
	cfg.log_name = "glinfo";
	ounze_init(&cfg);
	ounze_set_args(argc, argv);
	out = fopen("sdmc:/switch/ounze-test/glinfo.txt", "w");
	ounze_window_prepare();

	EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	EGLint maj = 0, min = 0;
	if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, &maj, &min))
	{
		char e[32];
		snprintf(e, sizeof e, "0x%x", eglGetError());
		say("eglInitialize failed: %s%s%s", e, NULL, NULL);
		goto end;
	}
	char v[32];
	snprintf(v, sizeof v, "%d.%d", maj, min);
	say("EGL %s, vendor %s, version string %s", v, eglQueryString(dpy, EGL_VENDOR), eglQueryString(dpy, EGL_VERSION));
	say("EGL client APIs: %s%s%s", eglQueryString(dpy, EGL_CLIENT_APIS), NULL, NULL);
	say("EGL extensions: %s%s%s", eglQueryString(dpy, EGL_EXTENSIONS), NULL, NULL);

	static const struct attempt tries[] = {
		{ "OpenGL ES 3.2", EGL_OPENGL_ES_API, 3, 2, 0 }, { "OpenGL ES 3.1", EGL_OPENGL_ES_API, 3, 1, 0 },
		{ "OpenGL ES 3.0", EGL_OPENGL_ES_API, 3, 0, 0 }, { "OpenGL ES 2.0", EGL_OPENGL_ES_API, 2, 0, 0 },
		{ "OpenGL 4.6 core", EGL_OPENGL_API, 4, 6, 1 }, { "OpenGL 4.5 core", EGL_OPENGL_API, 4, 5, 1 },
		{ "OpenGL 4.3 core", EGL_OPENGL_API, 4, 3, 1 }, { "OpenGL 4.1 core", EGL_OPENGL_API, 4, 1, 1 },
		{ "OpenGL 3.3 core", EGL_OPENGL_API, 3, 3, 1 }, { "OpenGL 4.6 compatibility", EGL_OPENGL_API, 4, 6, 0 },
		{ "OpenGL 4.3 compatibility", EGL_OPENGL_API, 4, 3, 0 }, { "OpenGL 3.3 compatibility", EGL_OPENGL_API, 3, 3, 0 },
		{ "OpenGL 3.0 compatibility", EGL_OPENGL_API, 3, 0, 0 }, { "OpenGL 2.1", EGL_OPENGL_API, 2, 1, 0 },
		{ "OpenGL 1.x (legacy, as old engines ask)", EGL_OPENGL_API, 1, 0, 0 },
	};
	get_string_t gs = (get_string_t)eglGetProcAddress("glGetString");
	get_integer_t gi = (get_integer_t)eglGetProcAddress("glGetIntegerv");
	clear_color_t cc = (clear_color_t)eglGetProcAddress("glClearColor");
	clear_t cl = (clear_t)eglGetProcAddress("glClear");
	for (size_t i = 0; i < sizeof tries / sizeof tries[0] && ounze_applet_loop(); i++)
	{
		const struct attempt *t = &tries[i];
		if (!eglBindAPI(t->api)) { say("%s: eglBindAPI failed%s%s", t->name, NULL, NULL); continue; }
		EGLint cattr[] = { EGL_RENDERABLE_TYPE, t->api == EGL_OPENGL_API ? EGL_OPENGL_BIT : (t->major >= 3 ? EGL_OPENGL_ES3_BIT_KHR : EGL_OPENGL_ES2_BIT),
			EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
			EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE };
		EGLConfig conf;
		EGLint n = 0;
		if (!eglChooseConfig(dpy, cattr, &conf, 1, &n) || n == 0) { say("%s: no EGL config%s%s", t->name, NULL, NULL); continue; }
		EGLint xattr[16], k = 0;
		xattr[k++] = EGL_CONTEXT_MAJOR_VERSION_KHR; xattr[k++] = t->major;
		xattr[k++] = EGL_CONTEXT_MINOR_VERSION_KHR; xattr[k++] = t->minor;
		if (t->api == EGL_OPENGL_API && (t->major > 3 || (t->major == 3 && t->minor >= 2)))
		{
			xattr[k++] = EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR;
			xattr[k++] = t->core ? EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR : EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT_KHR;
		}
		xattr[k++] = EGL_NONE;
		EGLContext ctx = eglCreateContext(dpy, conf, EGL_NO_CONTEXT, xattr);
		if (ctx == EGL_NO_CONTEXT)
		{
			char e[32];
			snprintf(e, sizeof e, "0x%x", eglGetError());
			say("%s: no context (EGL error %s)%s", t->name, e, NULL);
			continue;
		}
		EGLSurface surf = eglCreateWindowSurface(dpy, conf, (EGLNativeWindowType)ounze_window(), NULL);
		if (surf == EGL_NO_SURFACE || !eglMakeCurrent(dpy, surf, surf, ctx))
		{
			say("%s: context made, but no window surface%s%s", t->name, NULL, NULL);
			if (surf != EGL_NO_SURFACE) eglDestroySurface(dpy, surf);
			eglDestroyContext(dpy, ctx);
			continue;
		}
		int next = 0;
		if (gi) gi(0x821D /* GL_NUM_EXTENSIONS */, &next);
		char ext[32];
		snprintf(ext, sizeof ext, "%d extensions", next);
		say("%s: OK -> %s | %s", t->name, gs ? (const char *)gs(0x1F02) : "?", gs ? (const char *)gs(0x1F01) : "?");
		say("   GLSL %s, %s%s", gs ? (const char *)gs(0x8B8C) : "?", ext, NULL);
		for (int f = 0; f < 20 && cc && cl; f++)
		{
			cc((float)i / 15.f, 0.3f, 0.6f, 1.f);
			cl(0x4000);
			eglSwapBuffers(dpy, surf);
		}
		eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		eglDestroySurface(dpy, surf);
		eglDestroyContext(dpy, ctx);
	}
	ounze_trace("glinfo: eglTerminate...");
	eglTerminate(dpy);
	eglReleaseThread();
	ounze_trace("glinfo: EGL closed");
	ounze_video_released();
end:
	if (out) fclose(out);
	ounze_leave(0);
	return 0;
}
