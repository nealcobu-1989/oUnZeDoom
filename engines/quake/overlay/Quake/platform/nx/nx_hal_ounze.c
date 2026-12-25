/*
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: Zlib
*/
// nx_hal_ounze.c - the nx_hal.h calls of the Quake port, implemented over libounze (the shared platform library of the
// oUnZe engines). It replaces the copies of oUnZeDoom's nx_hal.c and nx_threads.c: start-up, logs, crash report,
// watchdog, thread tracker, exit trace, controllers and window now come from libounze. The engine code and the
// launcher keep calling nxhal_*, so either implementation links (CMake option NXQ_LIBOUNZE).
#include <switch.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <ounze/ounze.h>
#include "nx_hal.h"
#include "nx_net.h"

static const char *const s_tests[] = { "exit-keep-vulkan.txt", NULL };

void nxhal_init(void)
{
	ounze_config cfg;
	memset(&cfg, 0, sizeof cfg);
	cfg.engine = "quake";          // sdmc:/switch/quake/, quake.log
	cfg.title = NX_APPNAME;
	cfg.log_name = NX_LOGNAME;
	cfg.test_switches = s_tests;
	ounze_init(&cfg);
	ounze_log("%s for %s, on libounze %s\n", NX_APPNAME, NX_SYSTEM_NAME, OUNZE_VERSION);
}

void nxhal_set_args(int argc, char **argv) { ounze_set_args(argc, argv); }
void nxhal_exit(void) { fflush(stdout); fflush(stderr); }
bool nxhal_applet_loop(void) { return ounze_applet_loop(); }
bool nxhal_docked(void) { return ounze_docked(); }
void nxhal_show_error(const char *text) { ounze_show_error(text); }

void nxhal_log(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	ounze_logv(fmt, ap);
	va_end(ap);
}

bool nxhal_relaunch(const char *self)
{
	(void)self;   // libounze knows the NRO from argv[0] (ounze_set_args in main)
	return ounze_relaunch(NULL);
}

int nxhal_threads_report(void) { return ounze_threads_report(); }
int nxhal_exit_report(void) { return ounze_threads_report() + 1; }
void nxhal_yield(void) { ounze_yield(); }
void nxhal_leave(int code) { nxnet_stop(); ounze_leave(code); }

void nxhal_trace(const char *fmt, ...)
{
	char line[512];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	ounze_trace("%s", line);
}

void nxhal_trace_heap(const char *what) { ounze_trace_heap(what); }
bool nxhal_test_switch(const char *name) { return ounze_test_switch(name); }
void nxhal_video_released(void) { ounze_video_released(); }
int nxhal_read_log_setting(void) { return ounze_log_read_setting(); }
void nxhal_log_setup(int level) { ounze_log_set_level(level); }
int nxhal_log_level(void) { return ounze_log_level(); }

// Controllers. The button bits of nx_pad and ounze_pad are the same.
void nxhal_input_init(void) { ounze_input_init(); }
void nxhal_gyro_init(void) { ounze_input_init(); }

void nxhal_read_pad(nx_pad *out)
{
	ounze_pad p;
	ounze_pad_read(&p);
	out->buttons = p.buttons;
	out->lx = p.lx; out->ly = p.ly; out->rx = p.rx; out->ry = p.ry;
	out->connected = p.connected;
	out->style = p.style;
}

bool nxhal_read_gyro(float *yaw, float *pitch, float *roll) { return ounze_gyro_read(yaw, pitch, roll); }
void nxhal_rumble(float low, float high) { ounze_rumble(low, high); }
const char *nxhal_pad_name(void) { return ounze_pad_name(); }
int nxhal_read_keyboard(uint8_t *keys, int max, uint32_t *modifiers) { return ounze_keyboard_read(keys, max, modifiers); }

// Video. fps_mode 3 (30 fps everywhere) is the port's own; libounze has 60, 120 and 40/30.
void *nxhal_window(void) { return ounze_window(); }
void nxhal_window_prepare(void) { ounze_window_prepare(); }
void nxhal_window_size(int *w, int *h) { ounze_window_size(w, h); }

void nxhal_set_video_mode(int docked_mode, int fps_mode)
{
	if (fps_mode != 3)
	{
		ounze_video_mode(docked_mode, fps_mode);
		return;
	}
	ounze_video_mode(docked_mode, 2);
#ifdef __SWITCH2__
	nwindowSetFrameRates(nwindowGetDefault(), 30, 30, true);
#endif
	ounze_log("Video: 30 fps on every screen\n");
}

void nxhal_console_begin(void) {}
void nxhal_console_flush(void) {}
void nxhal_console_end(void) {}
