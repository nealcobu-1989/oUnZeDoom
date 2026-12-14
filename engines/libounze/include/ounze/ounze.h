/* libounze: the shared platform layer of the oUnZe engines for Nintendo Switch 2 (libounce) and Switch (libnx).
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * ounze.h - start-up, folders, logging, crash report, watchdog, exit path, threads, controllers and window.
 * Engine code includes this instead of <switch.h>, so libnx names (Thread, Mutex, Event...) do not reach it.
 * See README.md for the whole API and the link flags (OUNZE_LDFLAGS).
 */
#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OUNZE_VERSION "0.1.0"

#if defined(__GNUC__)
#define OUNZE_PRINTF(a, b) __attribute__((format(printf, a, b)))
#else
#define OUNZE_PRINTF(a, b)
#endif

#ifdef __SWITCH2__
#define OUNZE_SYSTEM_NAME "Switch 2"
#define OUNZE_SYSTEM_LIBS "libounce and OunceVK"
#else
#define OUNZE_SYSTEM_NAME "Switch"
#define OUNZE_SYSTEM_LIBS "libnx and Mesa"
#endif

/* ------------------------------------------------------------------ start-up */

enum
{
	OUNZE_NO_WATCHDOG = 1u << 0,        /* no hang watchdog thread */
	OUNZE_NO_ROMFS = 1u << 1,           /* do not mount romfs: */
	OUNZE_NO_STDIO_REDIRECT = 1u << 2,  /* stdout/stderr are not sent to <log>.log / <log>-err.log */
	OUNZE_NO_CRASH_HANDLER = 1u << 3,   /* keep libnx's default exception handling */
};

typedef struct ounze_config
{
	const char *engine;          /* short name: the folder is sdmc:/switch/<engine>/, the log <engine>.log */
	const char *title;           /* shown on the error screen ("vkQuake"); default: engine */
	const char *root;            /* optional: another folder, ending in '/' ("sdmc:/switch/ounze-test/") */
	const char *log_name;        /* optional: base name of the log files (default: engine) */
	const char *const *folders;  /* optional: subfolders to create in the root, NULL-terminated ("id1", ...) */
	const char *const *test_switches; /* optional: engine test switch files to report at start, NULL-terminated */
	int watchdog_seconds;        /* the main loop may stall this long before the process is ended (0 = 180) */
	unsigned flags;              /* OUNZE_NO_* */
} ounze_config;

/* Call first in main(). Creates the folders (root, logs/, profiles/, config/, saves/, cache/ and cfg->folders),
 * opens the logs (rotating the last three sessions into logs/), installs the crash handler and starts the watchdog.
 * MESA_SHADER_CACHE_DIR is pointed at <root>cache so the driver's shader cache stays in the engine's folder. */
bool ounze_init(const ounze_config *cfg);
/* Optional: lets ounze_self_path() and ounze_relaunch() know the NRO (argv[0] from the homebrew loader). */
void ounze_set_args(int argc, char **argv);
const char *ounze_engine(void);
const char *ounze_title(void);
const char *ounze_root(void);        /* "sdmc:/switch/<engine>/" */
const char *ounze_self_path(void);   /* argv[0] when it is an sdmc: path, else <root><engine>.nro */
/* root + rel into buf; returns buf. */
const char *ounze_path(char *buf, size_t size, const char *rel);
bool ounze_mkdirs(const char *path); /* creates every missing folder of path (a trailing '/' means a folder) */

/* ------------------------------------------------------------------ logging */

enum { OUNZE_LOG_OFF = 0, OUNZE_LOG_NORMAL = 1, OUNZE_LOG_VERBOSE = 2 };

void ounze_log(const char *fmt, ...) OUNZE_PRINTF(1, 2);
void ounze_logv(const char *fmt, va_list ap);
int ounze_log_level(void);
/* Normal: stdout in <log>.log, stderr in <log>-err.log. Verbose: unbuffered, ALSOFT_LOGLEVEL 3.
 * Off: nothing written (a fatal error still goes to <log>-crash.log). Turning it on takes effect at the next start. */
void ounze_log_set_level(int level);
/* "log=" in <root>profiles/_launcher.txt (written by the launcher's OPTIONS tab); 1 when absent. */
int ounze_log_read_setting(void);

/* Exit trace: a line in the log and in <root>logs/exit-trace.txt, written and fsync'ed at once, with the time since
 * the first line. Usable up to the moment the SD card is unmounted after main() returns. */
void ounze_trace(const char *fmt, ...) OUNZE_PRINTF(1, 2);
void ounze_trace_heap(const char *what);   /* the same, with the free heap (Switch 2) */
/* A test switch is a file of that name in the root ("exit-kill.txt"). See README.md, "Test switches". */
bool ounze_test_switch(const char *name);

/* ------------------------------------------------------------------ main loop and system */

bool ounze_applet_loop(void);   /* appletMainLoop + watchdog heartbeat; false = the system asks the program to close */
void ounze_heartbeat(void);     /* for loops that do not call ounze_applet_loop every frame */
void ounze_watchdog_suspend(bool on); /* long loads: the watchdog does not count while suspended */
bool ounze_docked(void);
void ounze_yield(void);         /* give the core to another thread */
uint64_t ounze_time_ns(void);   /* monotonic */
/* The system's error screen with a short line ("<title> stopped. Details are in ...") and text as details. The text
 * also goes to the log. */
void ounze_show_error(const char *text);

/* ------------------------------------------------------------------ starting another NRO */

/* True when the homebrew loader offers to start another NRO after this one ends (envHasNextLoad). */
bool ounze_can_chain(void);
/* Asks the loader to start nro (an sdmc: path) with args after this program returns from main. args is the command
 * line after argv[0] (may be NULL). The no-chain.txt test switch refuses. */
bool ounze_chain(const char *nro, const char *args);
/* The same NRO again (back to the engine's launcher after a game). The no-relaunch.txt test switch refuses. */
bool ounze_relaunch(const char *args);

/* ------------------------------------------------------------------ exit path */

/* Last call of main() after a game, before returning: stops the watchdog, reports the threads still running (the
 * thread tracker), and ends the whole process when any are left (a thread running inside the homebrew loader after
 * main returns crashes the console). Honours the exit-kill.txt and exit-skip-dtors.txt test switches. */
void ounze_leave(int code);
/* Call after the renderer released the GPU (Vulkan device/instance or EGL destroyed). With the
 * exit-release-layer.txt test switch (Switch 2) it withdraws the frame-rate request and releases the display layer. */
void ounze_video_released(void);
/* Optional user hook run from libnx's userAppExit (libounze defines userAppExit itself: do not define it). */
void ounze_set_app_exit_hook(void (*hook)(void));

/* Thread tracker. Linking with OUNZE_LDFLAGS wraps threadCreate/threadClose/threadExit/pthread_create, so every
 * thread (pthreads and std::thread included) is listed with its entry point and creator. */
int ounze_threads_running(void);   /* threads started and not finished (the main thread not counted) */
int ounze_threads_report(void);    /* logs them, returns how many */
/* Runs at the start of every thread created after the call, before its entry point (and nowhere else: call it on
 * the main thread yourself if needed). One hook; NULL removes it. */
void ounze_threads_set_start_hook(void (*hook)(void));

/* ------------------------------------------------------------------ controllers */

enum
{
	OUNZE_B_A = 1u << 0, OUNZE_B_B = 1u << 1, OUNZE_B_X = 1u << 2, OUNZE_B_Y = 1u << 3,
	OUNZE_B_LSTICK = 1u << 4, OUNZE_B_RSTICK = 1u << 5,
	OUNZE_B_L = 1u << 6, OUNZE_B_R = 1u << 7, OUNZE_B_ZL = 1u << 8, OUNZE_B_ZR = 1u << 9,
	OUNZE_B_PLUS = 1u << 10, OUNZE_B_MINUS = 1u << 11,
	OUNZE_B_LEFT = 1u << 12, OUNZE_B_UP = 1u << 13, OUNZE_B_RIGHT = 1u << 14, OUNZE_B_DOWN = 1u << 15,
	OUNZE_B_SL = 1u << 16, OUNZE_B_SR = 1u << 17,
};

enum { OUNZE_PAD_NONE, OUNZE_PAD_HANDHELD, OUNZE_PAD_PRO, OUNZE_PAD_JOYCON_PAIR, OUNZE_PAD_OTHER };

typedef struct ounze_pad
{
	uint32_t buttons;         /* OUNZE_B_* held */
	float lx, ly, rx, ry;     /* -1..1; y is positive downwards, as in SDL */
	bool connected;
	int style;                /* OUNZE_PAD_* */
} ounze_pad;

void ounze_input_init(void);                    /* pads (player 1 + handheld), motion sensors, rumble, keyboard */
void ounze_pad_read(ounze_pad *out);
/* Menu helper: buttons pressed this frame, the left stick as a D-pad, with key repeat on the directions. */
uint32_t ounze_pad_menu(void);
bool ounze_gyro_read(float *yaw_dps, float *pitch_dps, float *roll_dps);   /* degrees per second */
void ounze_rumble(float low, float high);       /* 0..1 each */
const char *ounze_pad_name(void);
/* USB/Bluetooth keyboard: fills keys with the HID usage codes held (up to max), returns how many. */
int ounze_keyboard_read(uint8_t *keys, int max, uint32_t *modifiers);

/* ------------------------------------------------------------------ window */

void *ounze_window(void);                   /* NWindow* of the default window */
/* docked: 0 = the TV's resolution (up to 4K), 1 = 1440p, 2 = 1080p (Switch 2; Switch uses 1080p).
 * fps: 0 = 60, 1 = 120 on the console screen (Switch 2), 2 = 40/30 battery saver (30 on Switch). */
void ounze_video_mode(int docked_res, int fps);
void ounze_window_size(int *w, int *h);
/* Before a renderer takes the window after the launcher's framebuffer: runs the hook set here (an engine may need
 * to reset the window on Switch 1; libounze itself does nothing). */
void ounze_set_window_prepare_hook(void (*hook)(void));
void ounze_window_prepare(void);

#ifdef __cplusplus
}
#endif
