// Copyright 2026 UZDoom for Switch 2 contributors
// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_hal.c - everything that talks to libounce (Switch 2) or libnx (Switch) directly.
// From oUnZeDoom's nx_hal.c (crash handler, watchdog, exit trace, test switches, log rotation, controllers),
// cut down for RTCW: no launcher relaunch, the folders and file names of this port.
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

void nxhal_yield(void) { svcSleepThread(0); }
void nxhal_sleep_ms(int ms) { if (ms > 0) svcSleepThread((s64)ms * 1000000ll); else svcSleepThread(0); }
uint64_t nxhal_ticks_ms(void) { return armTicksToNs(armGetSystemTick()) / 1000000ull; }

bool nxhal_random_bytes(void *buf, int len)
{
	// The kernel's random numbers (svcGetInfo, InfoType_RandomEntropy) give 8 bytes at a time.
	uint8_t *p = (uint8_t *)buf;
	while (len > 0)
	{
		u64 r = 0;
		if (R_FAILED(svcGetInfo(&r, InfoType_RandomEntropy, INVALID_HANDLE, (u64)(len & 3))))
			r = armGetSystemTick() * 6364136223846793005ull + 1442695040888963407ull;
		int n = len < 8 ? len : 8;
		memcpy(p, &r, (size_t)n);
		p += n; len -= n;
	}
	return true;
}

// ---------------------------------------------------------------- guard
// A CPU fault goes to the user exception handler, which writes one line to logs/crash.txt and ends the process:
// the console goes back to the homebrew menu rather than freezing. A watchdog thread does the same when the main loop
// has not come round for NX_HANG_SECONDS (time spent in the HOME menu or asleep doesn't count).
#define NX_HANG_SECONDS 180

alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
extern char __start__[] __attribute__((weak));

static int s_crash_fd = -1;
static volatile u64 s_heartbeat;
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
		if (s_heartbeat && guard_seconds(now - s_heartbeat) >= NX_HANG_SECONDS)
		{
			guard_note("hang: the main loop stopped", 0, 0, 0, 0);
			svcExitProcess();
		}
	}
}

void nxhal_heartbeat(void) { s_heartbeat = armGetSystemTick(); }

// An NRO runs inside the homebrew loader's process: a thread still running when the game returns to the loader keeps
// executing code that is no longer there, and the console crashes. The watchdog is stopped and joined on the way out.
static void guard_stop(void)
{
	if (!s_guard_running) return;
	s_guard_stop = 1;
	threadWaitForExit(&s_guard_thread);
	threadClose(&s_guard_thread);
	s_guard_running = false;
}

int nxhal_exit_report(void)
{
	nxhal_trace("Exit: shutdown steps done");
	int n = nxhal_threads_report();
	nxhal_trace("Exit: %d other thread(s) still running", n);
	fflush(stdout);
	return n + 1;
}

// ---------------------------------------------------------------- exit trace
// Every step of leaving the game goes to rtcw.log and to logs/exit-trace.txt, written and fsync'ed line by line, with
// the time since the first step, up to the SD card being unmounted. The last line tells which step a crash is in.
static int s_trace_fd = -1;
static bool s_trace_closed;
static bool s_stdio_ok = true;
static u64 s_trace_t0;
static Mutex s_trace_lock;

void nxhal_trace(const char *fmt, ...)
{
	if (s_log_level == 0) return;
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
	"no-sound.txt", "exit-skip-dtors.txt", "exit-kill.txt",
};

static void log_test_switches(void)
{
	for (size_t i = 0; i < sizeof s_test_switches / sizeof s_test_switches[0]; i++)
		if (nxhal_test_switch(s_test_switches[i])) nxhal_log("Test switch on: %s\n", s_test_switches[i]);
}

static void exit_after_static_dtors(void)
{
	nxhal_trace("Exit: atexit handlers and static destructors done; the system library's exit runs next");
	s_stdio_ok = false;
}

__attribute__((constructor(101))) static void exit_trace_register(void)
{
	atexit(exit_after_static_dtors);
}

void userAppExit(void)
{
	nxhal_trace("Exit: the system library's exit started (userAppExit)");
}

// Link-time wrappers (-Wl,--wrap) around steps of libounce's / libnx's __appExit.
extern void __real___nx_gpu_exit(void) __attribute__((weak));
void __wrap___nx_gpu_exit(void)
{
	if (!__real___nx_gpu_exit)
	{
		nxhal_trace("Exit: the graphics driver has no exit hook");
		return;
	}
	nxhal_trace("Exit: the graphics driver's exit hook...");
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
	nxhal_trace("Exit: unmounting the SD card. Last line: after it only the service shutdown and the return to the "
		"loader run");
	mutexLock(&s_trace_lock);
	s_trace_closed = true;
	if (s_trace_fd >= 0) close(s_trace_fd);
	s_trace_fd = -1;
	mutexUnlock(&s_trace_lock);
	return __real_fsdevUnmountAll();
}

// After the game. Threads that outlive it keep running inside the homebrew loader on code that is gone, and the
// console crashes: when any are left, the whole process ends here instead.
void nxhal_leave(int code)
{
	guard_stop();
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
		nxhal_trace("Exit: exit-kill.txt: ending the whole process now (svcExitProcess)");
		svcExitProcess();
	}
	if (nxhal_test_switch("exit-skip-dtors.txt"))
	{
		nxhal_trace("Exit: exit-skip-dtors.txt: _Exit, skipping the atexit handlers and static destructors");
		s_stdio_ok = false;
		_Exit(code);
	}
	nxhal_trace("Exit: leaving through exit(); our atexit handlers and the static destructors run next");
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

static void exit_last_step(void)
{
	nxhal_trace("Exit: last cleanup step of our own (atexit); the static destructors run next");
	fflush(stdout);
}

void nxhal_init(int log_level)
{
	mk("sdmc:/switch");
	mk(NX_ROOT);
	mk(NX_ROOT "main");     // the game's pk3 files, configs and saves
	mk(NX_ROOT "logs");
	// The OpenGL driver's shader cache, kept in the program's folder so it goes away with it.
	mk(NX_ROOT "cache");
	setenv("MESA_SHADER_CACHE_DIR", NX_ROOT "cache", 1);
	nxhal_log_setup(log_level);
	log_test_switches();
	atexit(exit_last_step);
	guard_init();
}

// ---------------------------------------------------------------- logging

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

// Off: nothing is written to the SD (only a crash report). Normal: engine output in rtcw.log, warnings and errors in
// rtcw-err.log. Verbose: also developer messages and unbuffered writes.
void nxhal_log_setup(int level)
{
	s_log_level = level;
	if (level == 0 || s_log_open) return;
	rotate(NX_ENGINE);
	rotate(NX_ENGINE "-err");
	freopen(NX_ROOT NX_ENGINE ".log", "w", stdout);
	freopen(NX_ROOT NX_ENGINE "-err.log", "w", stderr);
	setvbuf(stdout, NULL, level >= 2 ? _IONBF : _IOLBF, 0);
	setvbuf(stderr, NULL, _IONBF, 0);
	s_log = stdout;
	s_log_open = true;
	nxhal_log("ounze-rtcw (iortcw for " NX_SYSTEM_NAME ", " NX_PORT_LIBS "), log level %s\n",
		level >= 2 ? "verbose" : "normal");
	time_t now = time(NULL);
	struct tm *lt = localtime(&now);
	char when[64] = "unknown";
	if (lt) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", lt);
	nxhal_log("Session started %s (console time)\n", when);
}

void nxhal_exit(void)
{
	fflush(stdout);
	fflush(stderr);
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
		FILE *f = fopen(NX_ROOT NX_ENGINE "-crash.log", "w");
		if (f) { fprintf(f, "*** FATAL ERROR ***\n%s\n", text); fclose(f); }
	}
	ErrorApplicationConfig c;
	char shortmsg[256];
	snprintf(shortmsg, sizeof shortmsg, nxi18n_tr("The game stopped. Details are in %s%s"), NX_ROOT,
		s_log_open ? NX_ENGINE ".log" : NX_ENGINE "-crash.log");
	if (R_SUCCEEDED(errorApplicationCreate(&c, shortmsg, text)))
		errorApplicationShow(&c);
}

// ---------------------------------------------------------------- controllers

void nxhal_input_init(void)
{
	if (s_input_ready) return;
	padConfigureInput(1, HidNpadStyleSet_NpadStandard);
	padInitializeDefault(&s_pad);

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

// ---------------------------------------------------------------- video

// fps_mode: 0 = 60, 1 = 40 on a 120 Hz screen (30 elsewhere), 2 = 30. Switch 2 paces the window itself
// (nwindowSetFrameRates); the engine's com_maxfps is set to match by the caller. The size of the picture is the
// window's (SDL sets it from the renderer's mode) and the system scales it to the screen.
void nxhal_set_video_mode(int docked_mode, int fps_mode)
{
	(void)docked_mode;
#ifdef __SWITCH2__
	NWindow *w = nwindowGetDefault();
	Result rc;
	if (fps_mode == 1) rc = nwindowSetFrameRates(w, 40, 30, true);
	else if (fps_mode == 2) rc = nwindowSetFrameRates(w, 30, 30, true);
	else rc = nwindowSetFrameRates(w, 60, 60, true);
	nxhal_log("Video: fps mode %d (rc 0x%x), docked %d\n", fps_mode, rc, nxhal_docked());
#else
	nxhal_log("Video: fps mode %d\n", fps_mode);
#endif
}
