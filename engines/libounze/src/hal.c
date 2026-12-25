/* libounze - start-up, folders, logging, crash report, watchdog and the exit path.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#include <switch.h>
#include <errno.h>
#include <fcntl.h>
#include <stdalign.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "ounze/ounze.h"
#include "ounze/ounze_i18n.h"
#include "internal.h"

/* ---------------------------------------------------------------- state */

static char s_engine[48] = "ounze";
static char s_title[64] = "ounze";
static char s_root[160] = "sdmc:/switch/ounze/";
static char s_logname[48] = "ounze";
static char s_self[512];
static unsigned s_flags;
static bool s_inited;
static bool s_romfs;

static FILE *s_log;
static bool s_log_open;
static int s_log_level = OUNZE_LOG_NORMAL;
static Mutex s_log_lock;

const char *ounze_engine(void) { return s_engine; }
const char *ounze_title(void) { return s_title; }
const char *ounze_root(void) { return s_root; }

const char *ounze_path(char *buf, size_t size, const char *rel)
{
	snprintf(buf, size, "%s%s", s_root, rel ? rel : "");
	return buf;
}

bool ounze_mkdirs(const char *path)
{
	char p[512];
	snprintf(p, sizeof p, "%s", path);
	size_t start = 0;
	const char *colon = strstr(p, ":/");
	if (colon) start = (size_t)(colon - p) + 2;
	bool ok = true;
	for (size_t i = start; p[i]; i++)
	{
		if (p[i] != '/') continue;
		p[i] = 0;
		if (mkdir(p, 0777) != 0 && errno != EEXIST) ok = false;
		p[i] = '/';
	}
	size_t n = strlen(p);
	if (n && p[n - 1] != '/' && mkdir(p, 0777) != 0 && errno != EEXIST) ok = false;
	return ok;
}

void ounze_set_args(int argc, char **argv)
{
	if (argc > 0 && argv && argv[0] && strncmp(argv[0], "sdmc:/", 6) == 0)
		snprintf(s_self, sizeof s_self, "%s", argv[0]);
}

const char *ounze_self_path(void)
{
	if (!s_self[0]) snprintf(s_self, sizeof s_self, "%s%s.nro", s_root, s_engine);
	return s_self;
}

/* ---------------------------------------------------------------- logging */

void ounze_logv(const char *fmt, va_list ap)
{
	if (!s_log) return;
	mutexLock(&s_log_lock);
	vfprintf(s_log, fmt, ap);
	fflush(s_log);
	mutexUnlock(&s_log_lock);
}

void ounze_log(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	ounze_logv(fmt, ap);
	va_end(ap);
}

int ounze_log_level(void) { return s_log_level; }

int ounze_log_read_setting(void)
{
	char path[256];
	int level = OUNZE_LOG_NORMAL;
	FILE *f = fopen(ounze_path(path, sizeof path, "profiles/_launcher.txt"), "r");
	if (!f) return level;
	char line[256];
	while (fgets(line, sizeof line, f))
		if (strncmp(line, "log=", 4) == 0) level = atoi(line + 4);
	fclose(f);
	return level < OUNZE_LOG_OFF ? OUNZE_LOG_OFF : level > OUNZE_LOG_VERBOSE ? OUNZE_LOG_VERBOSE : level;
}

/* The three sessions before this one stay in logs/<name>.1.log .. .3.log. */
static void rotate_log(const char *name)
{
	char from[256], to[256];
	for (int i = 3; i > 1; i--)
	{
		snprintf(from, sizeof from, "%slogs/%s.%d.log", s_root, name, i - 1);
		snprintf(to, sizeof to, "%slogs/%s.%d.log", s_root, name, i);
		remove(to);
		rename(from, to);
	}
	snprintf(from, sizeof from, "%s%s.log", s_root, name);
	snprintf(to, sizeof to, "%slogs/%s.1.log", s_root, name);
	remove(to);
	rename(from, to);
}

void ounze_log_set_level(int level)
{
	if (level < OUNZE_LOG_OFF) level = OUNZE_LOG_OFF;
	if (level > OUNZE_LOG_VERBOSE) level = OUNZE_LOG_VERBOSE;
	s_log_level = level;
	setenv("ALSOFT_LOGLEVEL", level == OUNZE_LOG_VERBOSE ? "3" : level == OUNZE_LOG_NORMAL ? "2" : "0", 1);
	if (level == OUNZE_LOG_OFF || s_log_open || !s_inited) return;
	char err_name[64], path[256];
	snprintf(err_name, sizeof err_name, "%s-err", s_logname);
	rotate_log(s_logname);
	rotate_log(err_name);
	if (s_flags & OUNZE_NO_STDIO_REDIRECT)
	{
		snprintf(path, sizeof path, "%s%s.log", s_root, s_logname);
		s_log = fopen(path, "w");
		if (!s_log) return;
	}
	else
	{
		snprintf(path, sizeof path, "%s%s.log", s_root, s_logname);
		if (!freopen(path, "w", stdout)) return;
		snprintf(path, sizeof path, "%s%s.log", s_root, err_name);
		freopen(path, "w", stderr);
		setvbuf(stderr, NULL, _IONBF, 0);
		s_log = stdout;
	}
	/* Verbose writes every byte at once, so nothing is lost if the console freezes. */
	setvbuf(s_log, NULL, level == OUNZE_LOG_VERBOSE ? _IONBF : _IOLBF, 0);
	s_log_open = true;
	time_t now = time(NULL);
	struct tm *lt = localtime(&now);
	char when[64] = "unknown";
	if (lt) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", lt);
	ounze_log("%s for " OUNZE_SYSTEM_NAME " (libounze " OUNZE_VERSION "), log level %s\n", s_title,
		level == OUNZE_LOG_VERBOSE ? "verbose" : "normal");
	ounze_log("Session started %s (console time)\n", when);
}

/* ---------------------------------------------------------------- exit trace */

static int s_trace_fd = -1;
static bool s_trace_closed;   /* the SD card is about to be unmounted */
static bool s_stdio_ok = true;/* false once newlib has closed stdout (after the last atexit handler) */
static u64 s_trace_t0;
static Mutex s_trace_lock;

void ounze_trace(const char *fmt, ...)
{
	if (s_log_level == OUNZE_LOG_OFF) return;
	char line[512];
	mutexLock(&s_trace_lock);
	u64 now = armGetSystemTick();
	if (!s_trace_t0) s_trace_t0 = now;
	unsigned long long ms = armTicksToNs(now - s_trace_t0) / 1000000ull;
	int n = snprintf(line, sizeof line, "[%3llu.%03llu s] ", ms / 1000, ms % 1000);
	va_list ap;
	va_start(ap, fmt);
	int m = vsnprintf(line + n, sizeof line - (size_t)n - 1, fmt, ap);
	va_end(ap);
	if (m > 0) n += m;
	if (n > (int)sizeof line - 2) n = (int)sizeof line - 2;
	line[n++] = '\n';
	line[n] = 0;
	if (s_trace_fd < 0 && !s_trace_closed && s_inited)
	{
		char path[256];
		s_trace_fd = open(ounze_path(path, sizeof path, "logs/exit-trace.txt"), O_WRONLY | O_CREAT | O_TRUNC, 0666);
	}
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

void ounze_trace_heap(const char *what)
{
#ifdef __SWITCH2__
	ounze_trace("%s (heap: %llu of %llu MiB free)", what, (unsigned long long)(heapGetFreeSize() >> 20),
		(unsigned long long)(heapGetTotalSize() >> 20));
#else
	ounze_trace("%s", what);
#endif
}

bool ounze_test_switch(const char *name)
{
	char path[256];
	return access(ounze_path(path, sizeof path, name), F_OK) == 0;
}

static const char *const s_common_switches[] = {
	"no-relaunch.txt", "no-chain.txt", "exit-release-layer.txt", "exit-skip-dtors.txt", "exit-kill.txt", NULL,
};

static void report_switches(const char *const *list)
{
	for (; list && *list; list++)
		if (ounze_test_switch(*list)) ounze_log("Test switch on: %s\n", *list);
}

/* Registered by a constructor of priority 101, before any other atexit handler, so it runs last of all: after every
 * static destructor. newlib closes stdout and stderr right after it. */
static void after_static_dtors(void)
{
	ounze_trace("Exit: atexit handlers and static destructors done; the system library's exit runs next");
	s_stdio_ok = false;
}

__attribute__((constructor(101))) static void register_late_exit(void)
{
	atexit(after_static_dtors);
}

static void (*s_app_exit_hook)(void);
void ounze_set_app_exit_hook(void (*hook)(void)) { s_app_exit_hook = hook; }

/* libnx and libounce call userAppExit first in __appExit, before the graphics driver's exit hook and the window. */
void userAppExit(void)
{
	ounze_trace("Exit: the system library's exit started (userAppExit)");
	if (s_app_exit_hook) s_app_exit_hook();
}

/* --wrap wrappers around steps of __appExit (OUNZE_LDFLAGS). Each real function may be absent (weak). */
extern void __real___nx_gpu_exit(void) __attribute__((weak));
void __wrap___nx_gpu_exit(void)
{
	if (!__real___nx_gpu_exit) return;
	ounze_trace("Exit: graphics driver exit hook...");
	__real___nx_gpu_exit();
	ounze_trace("Exit: graphics driver exit hook done");
}

extern void __real___nx_win_exit(void) __attribute__((weak));
void __wrap___nx_win_exit(void)
{
	if (!__real___nx_win_exit) return;
	ounze_trace("Exit: closing the default window...");
	__real___nx_win_exit();
	ounze_trace("Exit: default window closed");
}

extern Result __real_fsdevUnmountAll(void);
Result __wrap_fsdevUnmountAll(void)
{
	ounze_trace("Exit: unmounting the SD card (last line: only the service shutdown and the return to the loader "
		"come after it)");
	mutexLock(&s_trace_lock);
	s_trace_closed = true;
	if (s_trace_fd >= 0) close(s_trace_fd);
	s_trace_fd = -1;
	mutexUnlock(&s_trace_lock);
	return __real_fsdevUnmountAll();
}

/* ---------------------------------------------------------------- crash report and watchdog */

alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
extern char __start__[] __attribute__((weak));

static int s_crash_fd = -1;
static volatile u64 s_heartbeat;
static volatile int s_quiet;          /* in appletMainLoop or suspended: not a hang */
static volatile int s_suspended;
static Thread s_watch_thread;
static bool s_watch_running;
static volatile int s_watch_stop;
static int s_hang_seconds = 180;

static void crash_line(const char *what, u64 pc, u64 lr, u64 far, u32 desc)
{
	if (s_crash_fd < 0) return;
	char line[320];
	u64 base = (u64)(uintptr_t)__start__;
	int n = snprintf(line, sizeof line, "%s %s: desc 0x%x pc 0x%llx (+0x%llx) lr 0x%llx (+0x%llx) far 0x%llx\n", s_engine,
		what, desc, (unsigned long long)pc, (unsigned long long)(base && pc >= base ? pc - base : 0),
		(unsigned long long)lr, (unsigned long long)(base && lr >= base ? lr - base : 0), (unsigned long long)far);
	if (n > 0) write(s_crash_fd, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
	fsync(s_crash_fd);
}

/* A CPU fault comes here (when the loader lets the program handle it): one line in logs/crash.txt, then the process
 * ends and the console goes back to the homebrew menu instead of freezing. The +0x offsets are addresses in the ELF. */
void __libnx_exception_handler(ThreadExceptionDump *ctx)
{
	crash_line("fault", ctx->pc.x, ctx->lr.x, ctx->far.x, ctx->error_desc);
	svcExitProcess();
}

static u64 secs(u64 ticks) { return armTicksToNs(ticks) / 1000000000ull; }

static void watch_thread(void *arg)
{
	(void)arg;
	u64 last = armGetSystemTick();
	while (!s_watch_stop)
	{
		for (int i = 0; i < 10 && !s_watch_stop; i++) svcSleepThread(100000000ull);
		if (s_watch_stop) break;
		u64 now = armGetSystemTick();
		if (secs(now - last) >= 3) s_heartbeat = now;   /* the whole process slept (HOME menu, sleep mode) */
		last = now;
		if (s_suspended) s_heartbeat = now;
		if (s_heartbeat && !s_quiet && secs(now - s_heartbeat) >= (u64)s_hang_seconds)
		{
			crash_line("hang: the main loop stopped", 0, 0, 0, 0);
			ounze_trace("Watchdog: no heartbeat for %d s, ending the process", s_hang_seconds);
			svcExitProcess();
		}
	}
}

/* A thread still running when the program returns to the loader runs code that is gone: the watchdog is joined. */
static void watch_stop(void)
{
	if (!s_watch_running) return;
	s_watch_stop = 1;
	threadWaitForExit(&s_watch_thread);
	threadClose(&s_watch_thread);
	s_watch_running = false;
}

static void watch_start(void)
{
	if (R_SUCCEEDED(threadCreate(&s_watch_thread, watch_thread, NULL, NULL, 0x4000, 0x2C, -2)))
	{
		if (R_SUCCEEDED(threadStart(&s_watch_thread)))
		{
			s_watch_running = true;
			atexit(watch_stop);
		}
		else threadClose(&s_watch_thread);
	}
}

void ounze_heartbeat(void) { s_heartbeat = armGetSystemTick(); }
void ounze_watchdog_suspend(bool on) { s_suspended = on ? 1 : 0; s_heartbeat = armGetSystemTick(); }

bool ounze_applet_loop(void)
{
	s_heartbeat = armGetSystemTick();
	s_quiet = 1;
	bool r = appletMainLoop();
	s_quiet = 0;
	s_heartbeat = armGetSystemTick();
	return r;
}

/* ---------------------------------------------------------------- init */

static void exit_last_own_step(void)
{
	ounze_trace("Exit: libounze's atexit step; static destructors run next");
	fflush(stdout);
}

static void copy_name(char *dst, size_t size, const char *src, const char *fallback)
{
	snprintf(dst, size, "%s", src && *src ? src : fallback);
}

bool ounze_init(const ounze_config *cfg)
{
	if (s_inited) return true;
	ounze_config def = { 0 };
	if (!cfg) cfg = &def;
	copy_name(s_engine, sizeof s_engine, cfg->engine, "ounze");
	copy_name(s_title, sizeof s_title, cfg->title, s_engine);
	copy_name(s_logname, sizeof s_logname, cfg->log_name, s_engine);
	if (cfg->root && *cfg->root)
	{
		size_t n = strlen(cfg->root);
		snprintf(s_root, sizeof s_root, "%s%s", cfg->root, cfg->root[n - 1] == '/' ? "" : "/");
	}
	else snprintf(s_root, sizeof s_root, "sdmc:/switch/%s/", s_engine);
	s_flags = cfg->flags;
	if (cfg->watchdog_seconds > 0) s_hang_seconds = cfg->watchdog_seconds;
	s_inited = true;

	if (!(s_flags & OUNZE_NO_ROMFS)) s_romfs = R_SUCCEEDED(romfsInit());
	static const char *const base[] = { "", "logs/", "profiles/", "config/", "saves/", "cache/", NULL };
	char path[256];
	for (const char *const *d = base; *d; d++) ounze_mkdirs(ounze_path(path, sizeof path, *d));
	for (const char *const *d = cfg->folders; d && *d; d++) ounze_mkdirs(ounze_path(path, sizeof path, *d));
	/* The driver's shader cache (OunceVK, Mesa) in the engine's own folder, so it is cleared with it. The idea is
	 * from UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon), patch 0070. */
	setenv("MESA_SHADER_CACHE_DIR", ounze_path(path, sizeof path, "cache"), 1);

	ounze_log_set_level(ounze_log_read_setting());
	report_switches(s_common_switches);
	report_switches(cfg->test_switches);
	atexit(exit_last_own_step);
	if (!(s_flags & OUNZE_NO_CRASH_HANDLER))
		s_crash_fd = open(ounze_path(path, sizeof path, "logs/crash.txt"), O_WRONLY | O_CREAT | O_APPEND, 0666);
	if (!(s_flags & OUNZE_NO_WATCHDOG)) watch_start();
	return true;
}

/* ---------------------------------------------------------------- system */

bool ounze_docked(void) { return appletGetOperationMode() == AppletOperationMode_Console; }
void ounze_yield(void) { svcSleepThread(0); }
uint64_t ounze_time_ns(void) { return armTicksToNs(armGetSystemTick()); }

void ounze_show_error(const char *text)
{
	char path[256];
	if (s_log_open) ounze_log("\n*** FATAL ERROR ***\n%s\n", text);
	else
	{
		/* Logging is off, but a fatal error is still worth keeping. */
		snprintf(path, sizeof path, "%s%s-crash.log", s_root, s_logname);
		FILE *f = fopen(path, "w");
		if (f) { fprintf(f, "*** FATAL ERROR ***\n%s\n", text); fclose(f); }
	}
	snprintf(path, sizeof path, "%s%s%s", s_root, s_logname, s_log_open ? ".log" : "-crash.log");
	char shortmsg[256];
	ounze_trf(shortmsg, sizeof shortmsg, "{0} stopped. Details are in {1}", s_title, path, NULL);
	ErrorApplicationConfig c;
	if (R_SUCCEEDED(errorApplicationCreate(&c, shortmsg, text))) errorApplicationShow(&c);
}

bool ounze_can_chain(void) { return envHasNextLoad(); }

bool ounze_chain(const char *nro, const char *args)
{
	if (!nro || !envHasNextLoad()) return false;
	if (ounze_test_switch("no-chain.txt"))
	{
		ounze_trace("Exit: no-chain.txt: not starting %s", nro);
		return false;
	}
	/* The loader keeps pointers to these until it reads them after the program ends. */
	static char path[512], argv[1024];
	snprintf(path, sizeof path, "%s", nro);
	snprintf(argv, sizeof argv, "\"%s\"%s%s", nro, args && *args ? " " : "", args ? args : "");
	Result rc = envSetNextLoad(path, argv);
	ounze_trace("Exit: next NRO %s (args: %s): rc 0x%x", path, args ? args : "", rc);
	return R_SUCCEEDED(rc);
}

bool ounze_relaunch(const char *args)
{
	if (ounze_test_switch("no-relaunch.txt"))
	{
		ounze_trace("Exit: no-relaunch.txt: back to the homebrew menu");
		return false;
	}
	return ounze_chain(ounze_self_path(), args);
}

/* ---------------------------------------------------------------- exit path */

void ounze_leave(int code)
{
	watch_stop();
	ounze_trace("Exit: watchdog stopped");
	ounze_trace("Exit: shutdown steps done");
	int n = ounze_threads_report();
	ounze_trace("Exit: %d other thread(s) still running", n);
	fflush(stdout);
	fflush(stderr);
	if (n > 0)
	{
		ounze_trace("Exit: ending the process because threads are still running");
		svcExitProcess();
	}
	if (ounze_test_switch("exit-kill.txt"))
	{
		ounze_trace("Exit: exit-kill.txt: ending the whole process now (svcExitProcess)");
		svcExitProcess();
	}
	if (ounze_test_switch("exit-skip-dtors.txt"))
	{
		ounze_trace("Exit: exit-skip-dtors.txt: _Exit, skipping atexit handlers and static destructors");
		s_stdio_ok = false;
		_Exit(code);
	}
	ounze_trace("Exit: returning from main (code %d); atexit handlers and static destructors run next", code);
}

void ounze_video_released(void)
{
	ounze_trace("Exit: renderer released the GPU");
#ifdef __SWITCH2__
	if (!ounze_test_switch("exit-release-layer.txt")) return;
	NWindow *w = nwindowGetDefault();
	Result a = nwindowSetSwapInterval(w, 1);
	ounze_trace("Exit: exit-release-layer.txt: frame-rate request withdrawn (rc 0x%x)", a);
	Result b = nwindowReleaseVi2Layer(w);
	ounze_trace("Exit: exit-release-layer.txt: display layer released (rc 0x%x)", b);
#endif
}

/* ---------------------------------------------------------------- window */

void *ounze_window(void) { return nwindowGetDefault(); }

void ounze_video_mode(int docked_res, int fps)
{
	NWindow *w = nwindowGetDefault();
#ifdef __SWITCH2__
	u32 dw = 0, dh = 0;
	if (docked_res == 1) { dw = 2560; dh = 1440; }
	else if (docked_res == 2) { dw = 1920; dh = 1080; }
	nwindowSetModeDimensions(w, 1920, 1080, dw, dh);
	if (fps == 1) nwindowSetFrameRates(w, 120, 60, true);
	else if (fps == 2) nwindowSetFrameRates(w, 40, 30, true);
	else nwindowSetFrameRates(w, 60, 60, true);
	ounze_log("Video: TV mode %d, fps mode %d, docked %d\n", docked_res, fps, ounze_docked());
#else
	(void)docked_res;
	nwindowSetSwapInterval(w, fps == 2 ? 2 : 1);
	ounze_log("Video: fps mode %d\n", fps);
#endif
}

void ounze_window_size(int *w, int *h)
{
	u32 ww = 1920, hh = 1080;
	nwindowGetDimensions(nwindowGetDefault(), &ww, &hh);
	if (w) *w = (int)ww;
	if (h) *h = (int)hh;
}

static void (*s_prepare_hook)(void);
void ounze_set_window_prepare_hook(void (*hook)(void)) { s_prepare_hook = hook; }
void ounze_window_prepare(void)
{
	if (s_prepare_hook) s_prepare_hook();
}
