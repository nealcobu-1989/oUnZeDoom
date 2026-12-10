// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_hal.c - UZDoom for Switch 2: everything that talks to libounce directly.
#include <switch.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdalign.h>
#include <unistd.h>
#include "nx_hal.h"
#include "nx_i18n.h"

static PadState s_pad;
static bool s_input_ready;
static FILE *s_log;
static int s_log_level = 1;     // 0 off, 1 normal, 2 verbose
static bool s_log_open;

// Motion sensors and rumble devices per controller style
static HidSixAxisSensorHandle s_six_handheld, s_six_fullkey, s_six_dual[2];
static HidVibrationDeviceHandle s_vib_handheld[2], s_vib_fullkey[2], s_vib_dual[2];
static bool s_vib_ok_handheld, s_vib_ok_fullkey, s_vib_ok_dual;

void nxhal_log(const char *fmt, ...)
{
	va_list ap;
	if (!s_log) return;
	va_start(ap, fmt);
	vfprintf(s_log, fmt, ap);
	va_end(ap);
	fflush(s_log);
}

static void mk(const char *p) { mkdir(p, 0777); }

// ---------------------------------------------------------------- guard
// A CPU fault goes to libnx's user exception handler, which writes one line to logs/crash.txt and ends the process:
// the console goes back to the homebrew menu rather than freezing. A watchdog thread does the same when the main loop
// has not come round for NX_HANG_SECONDS, counting only time UZDoom was in front (the HOME menu and sleep don't count).
#define NX_HANG_SECONDS 180   // generous: the first start compiles shaders

alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
extern char __start__[] __attribute__((weak));

static int s_crash_fd = -1;
static volatile u64 s_heartbeat;
static volatile int s_in_applet_loop;
static Thread s_guard_thread;
static bool s_guard_running;
static volatile int s_guard_stop;

static void guard_note(const char *what, u64 pc, u64 lr, u64 far, u32 desc)
{
	if (s_crash_fd < 0) return;
	char line[256];
	const u64 base = (u64)(uintptr_t)__start__;
	int n = snprintf(line, sizeof line, "%s: desc 0x%x pc 0x%llx (+0x%llx) lr 0x%llx (+0x%llx) far 0x%llx\n", what, desc,
		(unsigned long long)pc, (unsigned long long)(base && pc >= base ? pc - base : 0),
		(unsigned long long)lr, (unsigned long long)(base && lr >= base ? lr - base : 0), (unsigned long long)far);
	if (n > 0) write(s_crash_fd, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
	fsync(s_crash_fd);
}

void __libnx_exception_handler(ThreadExceptionDump *ctx)
{
	guard_note("fault", ctx->pc.x, ctx->lr.x, ctx->far.x, ctx->error_desc);
	svcExitProcess();
}

static u64 guard_seconds(u64 ticks) { return armTicksToNs(ticks) / 1000000000ull; }

static void guard_thread(void *arg)
{
	(void)arg;
	u64 last = armGetSystemTick();
	while (!s_guard_stop)
	{
		for (int i = 0; i < 10 && !s_guard_stop; i++) svcSleepThread(100000000ull);
		if (s_guard_stop) break;
		const u64 now = armGetSystemTick();
		if (guard_seconds(now - last) >= 3) s_heartbeat = now;   // the whole process was asleep: not a hang
		last = now;
		if (s_heartbeat && !s_in_applet_loop && guard_seconds(now - s_heartbeat) >= NX_HANG_SECONDS)
		{
			guard_note("hang: the main loop stopped", 0, 0, 0, 0);
			svcExitProcess();
		}
	}
}

// An NRO runs inside the homebrew loader's process: a thread still running when UZDoom returns to the loader keeps
// executing code that is no longer there, and the console crashes. The watchdog is stopped and joined on the way out.
static void guard_stop(void)
{
	if (!s_guard_running) return;
	s_guard_stop = 1;
	threadWaitForExit(&s_guard_thread);
	threadClose(&s_guard_thread);
	s_guard_running = false;
}

// Runs last on the way out: how many threads are left besides the main one. Any other keeps running after UZDoom has
// gone back to the homebrew loader. svcGetThreadList is not allowed for programs started this way (calling it ended
// UZDoom on the spot), so nx_threads.c keeps its own list of every thread UZDoom started.
void nxhal_yield(void) { svcSleepThread(0); }

#ifndef __SWITCH2__
// Original Switch, Vulkan: the GPU does not snoop the CPU's data cache (see the s1vk-dcache patch).
void nxvk_DCacheClean(void *addr, size_t size) { armDCacheClean(addr, size); }
#endif

int nxhal_exit_report(void)
{
	nxhal_log("Exit: shutdown steps done\n");
	int n = nxhal_threads_report();
	fflush(stdout);
	return n + 1;
}


// Threads that outlive UZDoom keep running inside the homebrew loader on code that is gone, and the console crashes.
// When any are left, the whole process ends here instead: the console closes the software cleanly (no relaunch).
static void guard_stop(void);
void nxhal_leave(void)
{
	guard_stop();   // our own watchdog first (it is also stopped at exit)
	nxhal_log("Exit: watchdog stopped\n");
	int n = nxhal_exit_report();
	if (n > 1)
	{
		nxhal_log("Exit: closing the process because other threads are still running\n");
		fflush(stdout);
		fflush(stderr);
		svcExitProcess();
	}
}

static void guard_init(void)
{
	s_crash_fd = open(NX_ROOT "logs/crash.txt", O_WRONLY | O_CREAT | O_APPEND, 0666);
	if (R_SUCCEEDED(threadCreate(&s_guard_thread, guard_thread, NULL, NULL, 0x4000, 0x2C, -2)))
	{
		if (R_SUCCEEDED(threadStart(&s_guard_thread))) { s_guard_running = true; atexit(guard_stop); }
		else threadClose(&s_guard_thread);
	}
}

// The very last cleanup step before UZDoom goes back to the loader: a crash after this line is in the system's own
// teardown or in a thread that outlived UZDoom.
static void exit_last_step(void)
{
	nxhal_log("Exit: last cleanup step, returning to the loader\n");
	fflush(stdout);
}

void nxhal_init(void)
{
	romfsInit();
	mk("sdmc:/switch");
	mk(NX_ROOT);
	mk(NX_ROOT "games");      // base games (IWADs); iwads/ from earlier versions still works
	mk(NX_ROOT "levels");     // campaigns and megawads
	mk(NX_ROOT "mods");       // gameplay mods
	mk(NX_ROOT "profiles");
	mk(NX_ROOT "config");
	mk(NX_ROOT "saves");
	mk(NX_ROOT "screenshots");
	mk(NX_ROOT "logs");
	// Shader cache of the Vulkan/GL drivers (OunceVK on Switch 2, Mesa on Switch 1). OunceVK's default,
	// sdmc:/config/ouncevk, is outside the program's folder; keep it here, so it can be cleared with the
	// rest of the port. From UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon), patch 0070.
	mk(NX_ROOT "cache");
	setenv("MESA_SHADER_CACHE_DIR", NX_ROOT "cache", 1);
	nxhal_log_setup(nxhal_read_log_setting());
	atexit(exit_last_step);   // registered first, so it runs last of all the cleanup at exit
	guard_init();
}

// ---------------------------------------------------------------- logging

// Reads "log=" from profiles/_launcher.txt (written by the launcher's OPTIONS tab).
int nxhal_read_log_setting(void)
{
	int level = 1;
	FILE *f = fopen(NX_ROOT "profiles/_launcher.txt", "r");
	if (!f) return level;
	char line[256];
	while (fgets(line, sizeof line, f))
		if (strncmp(line, "log=", 4) == 0) level = atoi(line + 4);
	fclose(f);
	return level < 0 ? 0 : level > 2 ? 2 : level;
}

int nxhal_log_level(void) { return s_log_level; }

// Keeps the three previous sessions in logs/, so a crash is not overwritten by the next start.
static void rotate(const char *name)
{
	char a[128], b[128];
	for (int i = 3; i > 1; i--)
	{
		snprintf(a, sizeof a, NX_ROOT "logs/%s.%d.log", name, i - 1);
		snprintf(b, sizeof b, NX_ROOT "logs/%s.%d.log", name, i);
		remove(b);
		rename(a, b);
	}
	snprintf(a, sizeof a, NX_ROOT "%s.log", name);
	snprintf(b, sizeof b, NX_ROOT "logs/%s.1.log", name);
	remove(b);
	rename(a, b);
}

// Off: nothing is written to the SD (only a crash report if the game stops).
// Normal: engine output in uzdoom.log, errors and warnings in uzdoom-err.log.
// Verbose: also OpenAL traces, engine developer messages and unbuffered writes.
void nxhal_log_setup(int level)
{
	s_log_level = level;
	setenv("ALSOFT_LOGLEVEL", level >= 2 ? "3" : level == 1 ? "2" : "0", 1);
	if (level == 0 || s_log_open) return;   // turning it off takes effect on the next start
	rotate("uzdoom");
	rotate("uzdoom-err");
	freopen(NX_ROOT "uzdoom.log", "w", stdout);
	freopen(NX_ROOT "uzdoom-err.log", "w", stderr);
	// Verbose writes every byte at once, so nothing is lost if the console freezes.
	setvbuf(stdout, NULL, level >= 2 ? _IONBF : _IOLBF, 0);
	setvbuf(stderr, NULL, _IONBF, 0);
	s_log = stdout;
	s_log_open = true;
	nxhal_log("oUnZeDoom (UZDoom for " NX_SYSTEM_NAME "), log level %s\n", level >= 2 ? "verbose" : "normal");
	{
		// The console's own clock and time zone (the "Build" line below is when the NRO was compiled, on the PC).
		time_t now = time(NULL);
		struct tm *lt = localtime(&now);
		char when[64] = "unknown";
		if (lt) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", lt);
		nxhal_log("Session started %s (console time)\n", when);
	}
}

void nxhal_exit(void)
{
	romfsExit();
	fflush(stdout);
	fflush(stderr);
}

// Leaving a game goes back to the launcher: the homebrew loader is asked to start this NRO again once it closes
// (a fresh start: the engine is not made to run twice in one process). Not available when started some other way.
bool nxhal_relaunch(const char *self)
{
	if (!envHasNextLoad()) return false;
	// Test switch: with switch/uzdoom/no-relaunch.txt on the SD, quitting returns to the homebrew menu instead. It tells
	// whether a crash after quitting comes from the relaunch request or from returning to the loader at all.
	if (access(NX_ROOT "no-relaunch.txt", F_OK) == 0)
	{
		nxhal_log("Exit: no-relaunch.txt found, returning to the homebrew menu\n");
		return false;
	}
	if (!self || strncmp(self, "sdmc:/", 6) != 0) self = NX_ROOT "uzdoom.nro";
	static char path[512], args[600];
	snprintf(path, sizeof path, "%s", self);
	snprintf(args, sizeof args, "\"%s\"", self);
	return R_SUCCEEDED(envSetNextLoad(path, args));
}

bool nxhal_applet_loop(void)
{
	s_heartbeat = armGetSystemTick();
	s_in_applet_loop = 1;
	bool r = appletMainLoop();
	s_in_applet_loop = 0;
	s_heartbeat = armGetSystemTick();
	return r;
}

bool nxhal_docked(void)
{
	return appletGetOperationMode() == AppletOperationMode_Console;
}

void nxhal_show_error(const char *text)
{
	if (s_log_open) nxhal_log("\n*** FATAL ERROR ***\n%s\n", text);
	else
	{
		// Logging is off, but a fatal error is still worth keeping.
		FILE *f = fopen(NX_ROOT "uzdoom-crash.log", "w");
		if (f) { fprintf(f, "*** FATAL ERROR ***\n%s\n", text); fclose(f); }
	}
	ErrorApplicationConfig c;
	char shortmsg[256];
	snprintf(shortmsg, sizeof shortmsg, nxi18n_tr("UZDoom stopped. Details are in %s%s"), NX_ROOT, s_log_open ? "uzdoom.log" : "uzdoom-crash.log");
	if (R_SUCCEEDED(errorApplicationCreate(&c, shortmsg, text)))
		errorApplicationShow(&c);
}

// ---------------------------------------------------------------- controllers

void nxhal_input_init(void)
{
	if (s_input_ready) return;
	padConfigureInput(1, HidNpadStyleSet_NpadStandard);
	padInitializeDefault(&s_pad);
	hidInitializeKeyboard();

	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_six_handheld, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld)))
		hidStartSixAxisSensor(s_six_handheld);
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_six_fullkey, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey)))
		hidStartSixAxisSensor(s_six_fullkey);
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(s_six_dual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual)))
	{
		hidStartSixAxisSensor(s_six_dual[0]);
		hidStartSixAxisSensor(s_six_dual[1]);
	}

	s_vib_ok_handheld = R_SUCCEEDED(hidInitializeVibrationDevices(s_vib_handheld, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld));
	s_vib_ok_fullkey  = R_SUCCEEDED(hidInitializeVibrationDevices(s_vib_fullkey, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey));
	s_vib_ok_dual     = R_SUCCEEDED(hidInitializeVibrationDevices(s_vib_dual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual));
	s_input_ready = true;
	nxhal_log("Controllers ready (rumble: handheld %d, pro %d, joycon %d)\n", s_vib_ok_handheld, s_vib_ok_fullkey, s_vib_ok_dual);
}

static int current_style(void)
{
	u32 hh = hidGetNpadStyleSet(HidNpadIdType_Handheld);
	u32 p1 = hidGetNpadStyleSet(HidNpadIdType_No1);
	if (p1 & HidNpadStyleTag_NpadFullKey) return 2;
	if (p1 & HidNpadStyleTag_NpadJoyDual) return 3;
	if (hh & HidNpadStyleTag_NpadHandheld) return 1;
	if (p1) return 4;
	return 0;
}

const char *nxhal_pad_name(void)
{
	switch (current_style())
	{
	case 1: return NX_SYSTEM_NAME " (handheld)";
	case 2: return "Pro Controller";
	case 3: return "Joy-Con";
	case 4: return "Switch controller";
	default: return "Switch controller";
	}
}

static float stick(s32 v) { float f = v / 32767.f; return f > 1.f ? 1.f : (f < -1.f ? -1.f : f); }

void nxhal_read_pad(nx_pad *o)
{
	memset(o, 0, sizeof *o);
	if (!s_input_ready) return;
	padUpdate(&s_pad);
	u64 b = padGetButtons(&s_pad);
	uint32_t r = 0;
	if (b & HidNpadButton_A) r |= NXB_A;
	if (b & HidNpadButton_B) r |= NXB_B;
	if (b & HidNpadButton_X) r |= NXB_X;
	if (b & HidNpadButton_Y) r |= NXB_Y;
	if (b & HidNpadButton_StickL) r |= NXB_LSTICK;
	if (b & HidNpadButton_StickR) r |= NXB_RSTICK;
	if (b & HidNpadButton_L) r |= NXB_L;
	if (b & HidNpadButton_R) r |= NXB_R;
	if (b & HidNpadButton_ZL) r |= NXB_ZL;
	if (b & HidNpadButton_ZR) r |= NXB_ZR;
	if (b & HidNpadButton_Plus) r |= NXB_PLUS;
	if (b & HidNpadButton_Minus) r |= NXB_MINUS;
	if (b & HidNpadButton_Left) r |= NXB_LEFT;
	if (b & HidNpadButton_Up) r |= NXB_UP;
	if (b & HidNpadButton_Right) r |= NXB_RIGHT;
	if (b & HidNpadButton_Down) r |= NXB_DOWN;
	if (b & (HidNpadButton_LeftSL | HidNpadButton_RightSL)) r |= NXB_SL;
	if (b & (HidNpadButton_LeftSR | HidNpadButton_RightSR)) r |= NXB_SR;
	o->buttons = r;
	HidAnalogStickState l = padGetStickPos(&s_pad, 0);
	HidAnalogStickState rr = padGetStickPos(&s_pad, 1);
	o->lx = stick(l.x);  o->ly = -stick(l.y);
	o->rx = stick(rr.x); o->ry = -stick(rr.y);
	o->connected = padIsConnected(&s_pad);
	o->style = current_style();
}

bool nxhal_read_gyro(float *yaw, float *pitch, float *roll)
{
	HidSixAxisSensorState st;
	HidSixAxisSensorHandle h;
	switch (current_style())
	{
	case 1: h = s_six_handheld; break;
	case 2: h = s_six_fullkey; break;
	case 3: h = s_six_dual[1]; break;   // the right Joy-Con aims
	default: return false;
	}
	if (hidGetSixAxisSensorStates(h, &st, 1) == 0) return false;
	// angular_velocity is in revolutions per second: 1.0 = 360 degrees/s
	*pitch = st.angular_velocity.x * 360.f;
	*roll  = st.angular_velocity.y * 360.f;
	*yaw   = st.angular_velocity.z * 360.f;
	return true;
}

void nxhal_rumble(float low, float high)
{
	HidVibrationValue v[2];
	low = low < 0 ? 0 : (low > 1 ? 1 : low);
	high = high < 0 ? 0 : (high > 1 ? 1 : high);
	for (int i = 0; i < 2; i++)
	{
		v[i].amp_low = low;   v[i].freq_low = 160.f;
		v[i].amp_high = high; v[i].freq_high = 320.f;
	}
	switch (current_style())
	{
	case 1: if (s_vib_ok_handheld) hidSendVibrationValues(s_vib_handheld, v, 2); break;
	case 2: if (s_vib_ok_fullkey) hidSendVibrationValues(s_vib_fullkey, v, 2); break;
	case 3: if (s_vib_ok_dual) hidSendVibrationValues(s_vib_dual, v, 2); break;
	default: break;
	}
}

int nxhal_read_keyboard(uint8_t *keys, int max, uint32_t *mods)
{
	HidKeyboardState st;
	int n = 0;
	*mods = 0;
	if (hidGetKeyboardStates(&st, 1) == 0) return 0;
	*mods = (uint32_t)st.modifiers;
	for (int k = 4; k < 256 && n < max; k++)
		if (st.keys[k / 64] & (1ULL << (k % 64))) keys[n++] = (uint8_t)k;
	return n;
}

// ---------------------------------------------------------------- video

void *nxhal_window(void) { return nwindowGetDefault(); }

// docked_mode: 0 = the TV's resolution (up to 4K), 1 = 1440p, 2 = 1080p
// fps_mode: 0 = 60, 1 = 120 on the handheld screen (60 on a TV), 2 = 40/30 battery saver
// On the original Switch: 720p handheld, 1080p on a TV, and 60 or 30 fps.
void nxhal_set_video_mode(int docked_mode, int fps_mode)
{
	NWindow *w = nwindowGetDefault();
#ifndef __SWITCH2__
	// The size is set once, in nxhal_window_prepare; here only the frame rate (also changed in game).
	nwindowSetSwapInterval(w, fps_mode == 2 ? 2 : 1);
	nxhal_log("Video: fps mode %d\n", fps_mode);
	(void)docked_mode;
#else
	u32 dw = 0, dh = 0;
	if (docked_mode == 1) { dw = 2560; dh = 1440; }
	else if (docked_mode == 2) { dw = 1920; dh = 1080; }
	nwindowSetModeDimensions(w, 1920, 1080, dw, dh);
	if (fps_mode == 1) nwindowSetFrameRates(w, 120, 60, true);
	else if (fps_mode == 2) nwindowSetFrameRates(w, 40, 30, true);
	else nwindowSetFrameRates(w, 60, 60, true);
	nxhal_log("Video: TV mode %d, fps mode %d, docked %d\n", docked_mode, fps_mode, nxhal_docked());
#endif
}

// Before the game's renderer takes the window. On the original Switch the launcher's framebufferClose leaves the
// window disconnected with format 0, and the compositor would never show the Vulkan or EGL image; reset it and size it
// for handheld (720p) or TV (1080p). (Found by RDoom NX / UZDoom NX2.) Switch 2 needs nothing here.
void nxhal_window_prepare(void)
{
#ifndef __SWITCH2__
	NWindow *w = nwindowGetDefault();
	bool docked = nxhal_docked();
	nwindowReleaseBuffers(w);
	w->format = ~0u;
	w->usage = 0;
	Result rc = nwindowSetDimensions(w, docked ? 1920 : 1280, docked ? 1080 : 720);
	nxhal_log("Video: window %s (rc 0x%x)\n", docked ? "1080p (TV)" : "720p (handheld)", rc);
#endif
}

void nxhal_window_size(int *w, int *h)
{
	u32 ww = 1920, hh = 1080;
	nwindowGetDimensions(nwindowGetDefault(), &ww, &hh);
	*w = (int)ww; *h = (int)hh;
}

// ---------------------------------------------------------------- console

void nxhal_console_begin(void) { consoleInit(NULL); }
void nxhal_console_flush(void) { consoleUpdate(NULL); }
void nxhal_console_end(void) { consoleExit(NULL); }
