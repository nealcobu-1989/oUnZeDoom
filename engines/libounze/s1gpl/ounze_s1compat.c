/* libounze-s1gpl: optional Switch 1 compatibility add-on. See ounze_s1compat.h.
 *
 * Copyright 2026 RDoom contributors (Renan, Aeon) - RDoom NX patches 0013, 0014, 0016
 * Copyright 2026 DidierSardine - UZDoom NX2, which carries those patches
 * Copyright 2026 UZDoom for Switch 2 contributors - the versions in oUnZeDoom this file is taken from
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
 * later version. It is distributed WITHOUT ANY WARRANTY; see the GNU General Public License (LICENSE-GPL-3.0 in this
 * folder) for details.
 *
 * Kept apart from libounze's zlib core until RDoom NX's and UZDoom NX2's authors agree in writing to a relicence.
 */
#include <switch.h>
#include "ounze/ounze.h"
#include "ounze_s1compat.h"

#if defined(__SWITCH__) && !defined(__SWITCH2__)

/* TPIDR_EL0 bridge (RDoom NX patch 0014, via UZDoom NX2). libnx is built with -mtp=soft: thread-local data is found
 * through __aarch64_read_tp() and TPIDR_EL0 stays 0. Mesa's NVK for Switch links Rust code (NAK, its shader
 * compiler) built for aarch64-linux, which reads TPIDR_EL0 directly, so its first thread-local access would fault.
 * Both agree on the TLS layout once TPIDR_EL0 holds the value __aarch64_read_tp() returns; the kernel keeps the
 * register per thread, so it is set once on each thread. */
extern void *__aarch64_read_tp(void);
static void tls_bridge(void)
{
	void *tp = __aarch64_read_tp();
	__asm__ volatile("msr tpidr_el0, %0" : : "r"(tp) : "memory");
}
/* The main thread, before any other constructor (also runs when only ounze_s1compat_install pulls this file in). */
__attribute__((constructor(101))) static void tls_bridge_main(void) { tls_bridge(); }

/* Window reset (RDoom NX patches 0013/0016, via UZDoom NX2). The launcher's framebufferClose leaves the default window
 * disconnected with format 0, and the compositor would never show the Vulkan or EGL image: reset it and size it for
 * handheld (720p) or TV (1080p) before the renderer takes it. */
static void window_reset(void)
{
	NWindow *w = nwindowGetDefault();
	bool docked = ounze_docked();
	nwindowReleaseBuffers(w);
	w->format = ~0u;
	w->usage = 0;
	Result rc = nwindowSetDimensions(w, docked ? 1920 : 1280, docked ? 1080 : 720);
	ounze_log("s1compat: window %s (rc 0x%x)\n", docked ? "1080p (TV)" : "720p (handheld)", rc);
}

void ounze_s1compat_install(void)
{
	tls_bridge();
	ounze_threads_set_start_hook(tls_bridge);
	ounze_set_window_prepare_hook(window_reset);
	ounze_log("s1compat: TPIDR_EL0 bridge and window reset installed (GPL-3.0 add-on, RDoom NX / UZDoom NX2)\n");
}

#else

void ounze_s1compat_install(void) {}

#endif
