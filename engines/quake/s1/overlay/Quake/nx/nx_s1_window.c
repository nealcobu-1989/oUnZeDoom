// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_s1_window.c - original Switch only: after the launcher's framebufferClose the default window is left disconnected
// with format 0, and the compositor never shows the EGL image; it is reset and sized for handheld (720p) or TV (1080p).
// Found by RDoom NX (Renan, Aeon; GPLv3) and kept in oUnZeDoom's nx_hal.c; libounze has it only in its optional GPL
// Switch 1 add-on, so the QuakeSpasm build (GPL) registers it here as libounze's window-prepare hook.
#if !defined(__SWITCH2__)
#include <switch.h>
#include <ounze/ounze.h>

static void s1_window_reset(void)
{
	NWindow *w = nwindowGetDefault();
	const bool docked = ounze_docked();
	nwindowReleaseBuffers(w);
	w->format = ~0u;
	w->usage = 0;
	Result rc = nwindowSetDimensions(w, docked ? 1920 : 1280, docked ? 1080 : 720);
	ounze_log("Video: window %s (rc 0x%x)\n", docked ? "1080p (TV)" : "720p (handheld)", rc);
}

__attribute__((constructor)) static void s1_window_hook(void)
{
	ounze_set_window_prepare_hook(s1_window_reset);
}
#endif
