// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_hal.h - a thin layer over libounce (libnx), for the oUnZe engines.
// The API the Quake port's code calls (from oUnZeDoom's nx_hal.h, with the folder, log and NRO names as parameters
// and fps mode 3 = 30 fps). Implemented over libounze by nx_hal_ounze.c.
// Engine files include this instead of <switch.h>, so that libnx names
// (Event, Mutex, Thread...) don't clash with engine names.
#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef NX_ROOT
#define NX_ROOT "sdmc:/switch/quake/"   // the program's folder on the SD card
#endif
#ifndef NX_LOGNAME
#define NX_LOGNAME "quake"               // quake.log, quake-err.log
#endif
#ifndef NX_NRO
#define NX_NRO "quake.nro"
#endif
#ifndef NX_APPNAME
#ifdef NXQ_QS
#define NX_APPNAME "oUnZe Quake (QuakeSpasm)"
#else
#define NX_APPNAME "oUnZe Quake (vkQuake)"
#endif
#endif

// The same code builds for Switch 2 (libounce, __SWITCH2__) and the original Switch (libnx).
#ifdef __SWITCH2__
#define NX_SYSTEM_NAME "Switch 2"
#define NX_PORT_LIBS "libounce and OunceVK"
#else
#define NX_SYSTEM_NAME "Switch"
#define NX_PORT_LIBS "libnx and Mesa"
#endif

// Buttons, with our own names so engine code doesn't depend on libnx.
enum
{
	NXB_A = 1u << 0, NXB_B = 1u << 1, NXB_X = 1u << 2, NXB_Y = 1u << 3,
	NXB_LSTICK = 1u << 4, NXB_RSTICK = 1u << 5,
	NXB_L = 1u << 6, NXB_R = 1u << 7, NXB_ZL = 1u << 8, NXB_ZR = 1u << 9,
	NXB_PLUS = 1u << 10, NXB_MINUS = 1u << 11,
	NXB_LEFT = 1u << 12, NXB_UP = 1u << 13, NXB_RIGHT = 1u << 14, NXB_DOWN = 1u << 15,
	NXB_SL = 1u << 16, NXB_SR = 1u << 17, NXB_C = 1u << 18,
};

typedef struct nx_pad
{
	uint32_t buttons;           // NXB_*
	float lx, ly, rx, ry;       // -1..1, positive y is down (as in SDL)
	int connected;
	int style;                  // 0 none, 1 handheld, 2 Pro/FullKey, 3 dual Joy-Con, 4 other
} nx_pad;

// Startup and shutdown
void nxhal_init(void);          // romfs, folders, log, services
void nxhal_set_args(int argc, char **argv);   // argv[0]: the NRO, for the relaunch
void nxhal_exit(void);
bool nxhal_applet_loop(void);   // false = the system asks the app to close
bool nxhal_docked(void);
void nxhal_show_error(const char *text);
void nxhal_log(const char *fmt, ...);
bool nxhal_relaunch(const char *self);   // start this NRO again after it closes (back to the launcher)
int nxhal_threads_report(void); // nx_threads.c: logs the threads still running, returns how many
int nxhal_exit_report(void);    // logs how many threads are left (only the main one should be) and returns it
void nxhal_yield(void);           // give the core to another thread (svcSleepThread(0))
// Last step of main() after a game: ends the process if threads are left, or for the exit test switches.
void nxhal_leave(int code);
// Exit trace: one line in NX_LOGNAME.log and in logs/exit-trace.txt (fsync'ed), with the time since the first line.
// Also used after main() returns (static destructors, libounce's exit), up to the SD card being unmounted.
void nxhal_trace(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void nxhal_trace_heap(const char *what);   // the same, with the heap's free memory (Switch 2)
// Test switches: a file of that name in NX_ROOT (see README-SD.txt, "Test switches").
bool nxhal_test_switch(const char *name);
void nxhal_video_released(void);   // after I_ShutdownGraphics: the exit-release-layer.txt test switch
// Logging: 0 off, 1 normal, 2 verbose. Read from profiles/_launcher.txt at startup.
int nxhal_read_log_setting(void);
void nxhal_log_setup(int level);
int nxhal_log_level(void);

// Controllers
void nxhal_input_init(void);
void nxhal_gyro_init(void);       // motion sensors only (when SDL reads the controllers)
void nxhal_read_pad(nx_pad *out);
bool nxhal_read_gyro(float *yaw_dps, float *pitch_dps, float *roll_dps); // degrees/s
void nxhal_rumble(float low, float high);   // 0..1
const char *nxhal_pad_name(void);

// USB/Bluetooth keyboard: returns how many keys are held (USB HID usage codes)
int nxhal_read_keyboard(uint8_t *keys, int max, uint32_t *modifiers);

// Video
void *nxhal_window(void);                        // NWindow* of the default window
void nxhal_window_prepare(void);                // before the renderer takes the window
void nxhal_set_video_mode(int docked_mode, int fps_mode);
void nxhal_window_size(int *w, int *h);

// Text console (launcher)
void nxhal_console_begin(void);
void nxhal_console_flush(void);
void nxhal_console_end(void);

#ifdef __cplusplus
}
#endif
