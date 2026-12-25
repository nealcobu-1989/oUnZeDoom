/* libounze-s1gpl: optional Switch 1 compatibility add-on for libounze. GPL-3.0-or-later, NOT part of the zlib core.
 * Only programs whose combined licence is GPL-3 may link it (see README.md, "Switch 1 GPL add-on").
 *
 * Copyright 2026 RDoom contributors (Renan, Aeon) - RDoom NX patches 0013, 0014, 0016
 * Copyright 2026 DidierSardine - UZDoom NX2, which carries those patches
 * Copyright 2026 UZDoom for Switch 2 contributors - the versions in oUnZeDoom this file is taken from
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Call first thing in main() on Switch 1 builds that use Mesa (EGL/GL or NVK). It installs:
 *  - the TPIDR_EL0 bridge: on the main thread now, and at the start of every new thread through
 *    ounze_threads_set_start_hook() (needs libounze's OUNZE_LDFLAGS thread wrappers);
 *  - the window reset after the launcher's framebuffer, through ounze_set_window_prepare_hook(): call
 *    ounze_window_prepare() before the renderer takes the window.
 * Does nothing on Switch 2 (libounce handles both). */
void ounze_s1compat_install(void);

#ifdef __cplusplus
}
#endif
