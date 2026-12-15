// Copyright 2026 the program for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_hal.c - everything that talks to libounce directly, for the oUnZe engines.
// Copied from oUnZeDoom (port/patches/overlay/src/common/platform/posix/switch2/) for the vkQuake port, until
// the shared library (libounze) lands. Changes: the folder, log and NRO names are parameters (NX_ROOT, NX_LOGNAME,
// NX_NRO, NX_APPNAME); fps mode 3; no Mesa shader-cache variable.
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
// has not come round for NX_HANG_SECONDS, counting only time the program was in front (the HOME menu and sleep don't count).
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

// An NRO runs inside the homebrew loader's process: a thread still running when the program returns to the loader keeps
// executing code that is no longer there, and the console crashes. The watchdog is stopped and joined on the way out.
static void guard_stop(void)
{
	if (!s_guard_running) return;
	s_guard_stop = 1;
	threadWaitForExit(&s_guard_thread);
	threadClose(&s_guard_thread);
	s_guard_running = false;
}

// Runs last on the way out: how many threads are left besides the main one. Any other keeps running after the program has
// gone back to the homebrew loader. svcGetThreadList is not allowed for programs started this way (calling it ended
// the program on the spot), so nx_threads.c keeps its own list of every thread the program started.
void nxhal_yield(void) { svcSleepThread(0); }

#ifndef __SWITCH2__
// Original Switch, Vulkan: the GPU does not snoop the CPU's data cache (see the s1vk-dcache patch).
void nxvk_DCacheClean(void *addr, size_t size) { armDCacheClean(addr, size); }
#endif

int nxhal_exit_report(void)
{
	nxhal_trace("Exit: shutdown steps done");
	int n = nxhal_threads_report();
	nxhal_trace("Exit: %d other thread(s) still running", n);
	fflush(stdout);
	return n + 1;
}

// ---------------------------------------------------------------- exit trace
// Every step of leaving the program goes to the log and to logs/exit-trace.txt, written and fsync'ed line by line, with
// the time since the first step. It goes on after main() returns: our atexit handlers, the static destructors, then
// libounce's own exit (userAppExit, the graphics driver's exit hook, the default window), up to the SD card being
// unmounted. The last line of the file tells which step a crash or a hang is in. A fault that late (or anywhere, for a
// program started from the homebrew menu) is handled by the loader, not by our exception handler: crash.txt stays
// empty. The file is rewritten at every exit, so read it before quitting the program again.
static int s_trace_fd = -1;
static bool s_trace_closed;     // the SD card is about to be unmounted: nothing more can be written
static bool s_stdio_ok = true;  // false once newlib closes stdout (right after the last atexit handler)
static u64 s_trace_t0;
static Mutex s_trace_lock;

void nxhal_trace(const char *fmt, ...)
{
	if (s_log_level == 0) return;   // logging off: nothing is written to the SD card
	char line[512];
	mutexLock(&s_trace_lock);
	const u64 now = armGetSystemTick();
	if (!s_trace_t0) s_trace_t0 = now;
	const unsigned long long ms = armTicksToNs(now - s_trace_t0) / 1000000ull;
	int n = snprintf(line, sizeof line, "[%3llu.%03llu s] ", ms / 1000, ms % 1000);
	va_list ap;
	va_start(ap, fmt);
	int m = vsnprintf(line + n, sizeof line - n - 1, fmt, ap);
	va_end(ap);
	if (m > 0) n += m;
	if (n > (int)sizeof line - 2) n = (int)sizeof line - 2;
	line[n++] = '\n';
	line[n] = 0;
	if (s_trace_fd < 0 && !s_trace_closed)
		s_trace_fd = open(NX_ROOT "logs/exit-trace.txt", O_WRONLY | O_CREAT | O_TRUNC, 0666);
	if (s_trace_fd >= 0)
	{
		write(s_trace_fd, line, (size_t)n);
		fsync(s_trace_fd);
	}
	if (s_log && s_stdio_ok)
	{
		fputs(line, s_log);
		fflush(s_log);
	}
	mutexUnlock(&s_trace_lock);
}

void nxhal_trace_heap(const char *what)
{
#ifdef __SWITCH2__
	nxhal_trace("%s (heap: %llu of %llu MiB free)", what, (unsigned long long)(heapGetFreeSize() >> 20),
		(unsigned long long)(heapGetTotalSize() >> 20));
#else
	nxhal_trace("%s", what);
#endif
}

bool nxhal_test_switch(const char *name)
{
	char path[160];
	snprintf(path, sizeof path, NX_ROOT "%s", name);
	return access(path, F_OK) == 0;
}

static const char *const s_test_switches[] = {
	"no-relaunch.txt", "exit-release-layer.txt", "exit-skip-dtors.txt", "exit-kill.txt", "exit-keep-vulkan.txt",
};

static void log_test_switches(void)
{
	for (size_t i = 0; i < sizeof s_test_switches / sizeof s_test_switches[0]; i++)
		if (nxhal_test_switch(s_test_switches[i])) nxhal_log("Test switch on: %s\n", s_test_switches[i]);
}

// Registered from a constructor that runs before all the others (priority 101), so it is the first atexit handler
// and runs last of all: after every static destructor. Newlib closes stdout and stderr right after it.
static void exit_after_static_dtors(void)
{
	nxhal_trace("Exit: atexit handlers and static destructors done; libounce's exit runs next");
	s_stdio_ok = false;
}

__attribute__((constructor(101))) static void exit_trace_register(void)
{
	atexit(exit_after_static_dtors);
}

// libounce (and libnx) call userAppExit first in __appExit, before the graphics driver's exit hook and the window.
void userAppExit(void)
{
	nxhal_trace("Exit: libounce's exit started (userAppExit)");
}

// Link-time wrappers (-Wl,--wrap, apply.py "exittrace-wrap") around three steps of libounce's __appExit, so the trace
// shows which one a crash or a hang is in. The graphics driver's hook is weak: without one in the build, it is skipped
// exactly as before.
extern void __real___nx_gpu_exit(void) __attribute__((weak));
void __wrap___nx_gpu_exit(void)
{
	if (!__real___nx_gpu_exit)
	{
		nxhal_trace("Exit: the graphics driver has no exit hook");
		return;
	}
	nxhal_trace("Exit: the graphics driver's exit hook (OunceVK)...");
	__real___nx_gpu_exit();
	nxhal_trace("Exit: the graphics driver's exit hook is done");
}

extern void __real___nx_win_exit(void);
void __wrap___nx_win_exit(void)
{
	nxhal_trace("Exit: closing the default window and its display layer...");
	__real___nx_win_exit();
	nxhal_trace("Exit: window closed");
}

extern Result __real_fsdevUnmountAll(void);
Result __wrap_fsdevUnmountAll(void)
{
	nxhal_trace("Exit: unmounting the SD card. Last line: after it only libounce's service shutdown "
		"(fs, time, hid, applet, sm, any service left open) and the return to the loader run");
	mutexLock(&s_trace_lock);
	s_trace_closed = true;
	if (s_trace_fd >= 0) close(s_trace_fd);
	s_trace_fd = -1;
	mutexUnlock(&s_trace_lock);
	return __real_fsdevUnmountAll();
}

// After a game. Threads that outlive the program keep running inside the homebrew loader on code that is gone, and the
// console crashes: when any are left, the whole process ends here instead (no relaunch). The exit-kill.txt and
// exit-skip-dtors.txt test switches end here too (docs/SD-GUIDE.txt).
static void guard_stop(void);
void nxhal_leave(int code)
{
	guard_stop();   // our own watchdog first (it is also stopped at exit)
	nxhal_trace("Exit: watchdog stopped");
	int n = nxhal_exit_report();
	fflush(stdout);
	fflush(stderr);
	if (n > 1)
	{
		nxhal_trace("Exit: closing the process because other threads are still running");
		svcExitProcess();
	}
	if (nxhal_test_switch("exit-kill.txt"))
	{
		nxhal_trace("Exit: exit-kill.txt: ending the whole process now (svcExitProcess), not returning to the loader");
		svcExitProcess();
	}
	if (nxhal_test_switch("exit-skip-dtors.txt"))
	{
		nxhal_trace("Exit: exit-skip-dtors.txt: _Exit, skipping the atexit handlers and static destructors; "
			"libounce's exit still runs");
		s_stdio_ok = false;
		_Exit(code);
	}
	nxhal_trace("Exit: returning from main; our atexit handlers and the static destructors run next");
}

// After I_ShutdownGraphics (Vulkan device, swapchain, surface and instance destroyed). Test switch
// exit-release-layer.txt: withdraw the 120 Hz / frame-rate request the game made (nwindowSetFrameRates) and release
// the default window's display layer now, as libounce's native_window.h asks after a Vulkan driver's shutdown when the
// GPU will be opened again (the next program in the loader opens it again).
void nxhal_video_released(void)
{
#ifdef __SWITCH2__
	if (!nxhal_test_switch("exit-release-layer.txt")) return;
	NWindow *w = nwindowGetDefault();
	Result a = nwindowSetSwapInterval(w, 1);
	nxhal_trace("Exit: exit-release-layer.txt: frame-rate request withdrawn (rc 0x%x)", a);
	Result b = nwindowReleaseVi2Layer(w);
	nxhal_trace("Exit: exit-release-layer.txt: display layer released (rc 0x%x)", b);
#endif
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

// The very last cleanup step before the program goes back to the loader: a crash after this line is in the system's own
// teardown or in a thread that outlived the program.
static void exit_last_step(void)
{
	nxhal_trace("Exit: last cleanup step of our own (atexit); the static destructors run next");
	fflush(stdout);
}

void nxhal_init(void)
{
	romfsInit();
	mk("sdmc:/switch");
	mk(NX_ROOT);
	mk(NX_ROOT "profiles");
	mk(NX_ROOT "config");
	mk(NX_ROOT "logs");
	nxhal_log_setup(nxhal_read_log_setting());
	log_test_switches();
	// Registered before anything main() registers, so it runs after all of that; the static destructors still run
	// after it (they were registered before main), and exit_after_static_dtors last of all.
	atexit(exit_last_step);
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
// Normal: engine output in NX_LOGNAME.log, errors and warnings in NX_LOGNAME-err.log.
// Verbose: also OpenAL traces, engine developer messages and unbuffered writes.
void nxhal_log_setup(int level)
{
	s_log_level = level;
	setenv("ALSOFT_LOGLEVEL", level >= 2 ? "3" : level == 1 ? "2" : "0", 1);
	if (level == 0 || s_log_open) return;   // turning it off takes effect on the next start
	rotate(NX_LOGNAME);
	rotate(NX_LOGNAME "-err");
	freopen(NX_ROOT NX_LOGNAME ".log", "w", stdout);
	freopen(NX_ROOT NX_LOGNAME "-err.log", "w", stderr);
	// Verbose writes every byte at once, so nothing is lost if the console freezes.
	setvbuf(stdout, NULL, level >= 2 ? _IONBF : _IOLBF, 0);
	setvbuf(stderr, NULL, _IONBF, 0);
	s_log = stdout;
	s_log_open = true;
	nxhal_log(NX_APPNAME " for " NX_SYSTEM_NAME ", log level %s\n", level >= 2 ? "verbose" : "normal");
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
	// Test switch: with NX_ROOT no-relaunch.txt on the SD, quitting returns to the homebrew menu instead. It tells
	// whether a crash after quitting comes from the relaunch request or from returning to the loader at all.
	if (nxhal_test_switch("no-relaunch.txt"))
	{
		nxhal_trace("Exit: no-relaunch.txt found, returning to the homebrew menu");
		return false;
	}
	if (!self || strncmp(self, "sdmc:/", 6) != 0) self = NX_ROOT NX_NRO;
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
		FILE *f = fopen(NX_ROOT NX_LOGNAME "-crash.log", "w");
		if (f) { fprintf(f, "*** FATAL ERROR ***\n%s\n", text); fclose(f); }
	}
	ErrorApplicationConfig c;
	char shortmsg[256];
	snprintf(shortmsg, sizeof shortmsg, nxi18n_tr("The game stopped. Details are in %s%s"), NX_ROOT, s_log_open ? NX_LOGNAME ".log" : NX_LOGNAME "-crash.log");
	if (R_SUCCEEDED(errorApplicationCreate(&c, shortmsg, text)))
		errorApplicationShow(&c);
}

// ---------------------------------------------------------------- controllers

static bool s_gyro_ready;

// Only the motion sensors, for a program whose controllers are read by SDL (which configures the pads itself).
void nxhal_gyro_init(void)
{
	if (s_gyro_ready) return;
	s_gyro_ready = true;
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_six_handheld, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld)))
		hidStartSixAxisSensor(s_six_handheld);
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&s_six_fullkey, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey)))
		hidStartSixAxisSensor(s_six_fullkey);
	if (R_SUCCEEDED(hidGetSixAxisSensorHandles(s_six_dual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual)))
	{
		hidStartSixAxisSensor(s_six_dual[0]);
		hidStartSixAxisSensor(s_six_dual[1]);
	}
	nxhal_log("Gyro: motion sensors started\n");
}

void nxhal_input_init(void)
{
	if (s_input_ready) return;
	padConfigureInput(1, HidNpadStyleSet_NpadStandard);
	padInitializeDefault(&s_pad);
	hidInitializeKeyboard();
	s_gyro_ready = true;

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
	nwindowSetSwapInterval(w, fps_mode >= 2 ? 2 : 1);
	nxhal_log("Video: fps mode %d\n", fps_mode);
	(void)docked_mode;
#else
	u32 dw = 0, dh = 0;
	if (docked_mode == 1) { dw = 2560; dh = 1440; }
	else if (docked_mode == 2) { dw = 1920; dh = 1080; }
	nwindowSetModeDimensions(w, 1920, 1080, dw, dh);
	if (fps_mode == 1) nwindowSetFrameRates(w, 120, 60, true);
	else if (fps_mode == 2) nwindowSetFrameRates(w, 40, 30, true);
	else if (fps_mode == 3) nwindowSetFrameRates(w, 30, 30, true);   // vkQuake port: 30 fps everywhere
	else nwindowSetFrameRates(w, 60, 60, true);
	nxhal_log("Video: TV mode %d, fps mode %d, docked %d\n", docked_mode, fps_mode, nxhal_docked());
#endif
}

// Before the game's renderer takes the window. On the original Switch the launcher's framebufferClose leaves the
// window disconnected with format 0, and the compositor would never show the Vulkan or EGL image; reset it and size it
// for handheld (720p) or TV (1080p). (Found by RDoom NX / the program NX2.) Switch 2 needs nothing here.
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
