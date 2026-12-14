// Copyright 2026 UZDoom for Switch 2 contributors
// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_hal.h - a thin layer over libounce (Switch 2) or libnx (Switch). Engine files include this instead of
// <switch.h>, so that libnx names (Event, Mutex, Thread...) don't clash with engine names.
// From oUnZeDoom's nx_hal.h (port/patches/overlay/src/common/platform/posix/switch2/), cut down for RTCW. Same file
// name and the same functions, so moving to the shared libounze later is mechanical.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NX_ENGINE "rtcw"
#define NX_ROOT "sdmc:/switch/rtcw/"
#define NX_ROOT_NOSLASH "sdmc:/switch/rtcw"

#ifdef __SWITCH2__
#define NX_SYSTEM_NAME "Switch 2"
#define NX_PORT_LIBS "libounce and OunceVK (OpenGL through Zink)"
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
void nxhal_init(int log_level); // folders, log (0 off, 1 normal, 2 verbose), crash handler, watchdog
void nxhal_exit(void);
void nxhal_heartbeat(void);     // once per frame: the watchdog sees the main loop is alive
bool nxhal_docked(void);
void nxhal_show_error(const char *text);
void nxhal_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int nxhal_threads_report(void); // nx_threads.c: logs the threads still running, returns how many
int nxhal_exit_report(void);    // logs how many threads are left (only the main one should be) and returns it
void nxhal_yield(void);         // give the core to another thread (svcSleepThread(0))
void nxhal_sleep_ms(int ms);
uint64_t nxhal_ticks_ms(void);  // milliseconds from the system tick
bool nxhal_random_bytes(void *buf, int len);
// Last step after the game: ends the process if threads are left, or for the exit test switches.
void nxhal_leave(int code);
// Exit trace: one line in rtcw.log and in logs/exit-trace.txt (fsync'ed), with the time since the first line.
void nxhal_trace(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void nxhal_trace_heap(const char *what);
// Test switches: a file of that name in sdmc:/switch/rtcw/ (see README-SD.txt, "Test switches").
bool nxhal_test_switch(const char *name);
// Logging: 0 off, 1 normal, 2 verbose. Read from launcher.cfg at startup.
void nxhal_log_setup(int level);
int nxhal_log_level(void);

// Controllers
void nxhal_input_init(void);
void nxhal_read_pad(nx_pad *out);
bool nxhal_read_gyro(float *yaw_dps, float *pitch_dps, float *roll_dps); // degrees/s
void nxhal_rumble(float low, float high);   // 0..1
const char *nxhal_pad_name(void);

// Video
void nxhal_set_video_mode(int docked_mode, int fps_mode);

// The engine side (nx_rtcw.c): the way out of the game, called from Sys_PlatformExit.
void nxsys_leave(void);

#ifdef __cplusplus
}
#endif
