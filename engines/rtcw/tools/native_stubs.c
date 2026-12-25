// SPDX-License-Identifier: GPL-3.0-or-later
// native_stubs.c - stands in for the console layer (nx_hal.c, nx_threads.c, nx_i18n.c, the launcher) when the port's
// engine is compiled and linked on a PC (CMake -DRTCW_NATIVE_TEST=ON), to check the patched engine, the static game
// modules and nx_rtcw.c without the console's libraries. Not part of the console build.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "../overlay/code/switch/nx_hal.h"
#include "../overlay/code/switch/nx_i18n.h"
#include "../overlay/code/switch/nx_launcher.h"

void nxhal_init(int l) { (void)l; }
void nxhal_exit(void) {}
void nxhal_heartbeat(void) {}
bool nxhal_docked(void) { return false; }
void nxhal_show_error(const char *t) { fprintf(stderr, "ERROR: %s\n", t); }
void nxhal_log(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vfprintf(stdout, fmt, ap); va_end(ap); }
int nxhal_threads_report(void) { return 0; }
int nxhal_exit_report(void) { return 1; }
void nxhal_yield(void) {}
void nxhal_sleep_ms(int ms) { if (ms > 0) usleep(ms * 1000); }
uint64_t nxhal_ticks_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ull + t.tv_nsec / 1000000; }
bool nxhal_random_bytes(void *b, int n) { for (int i = 0; i < n; i++) ((unsigned char *)b)[i] = rand(); return true; }
void nxhal_leave(int c) { (void)c; }
void nxhal_trace(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vfprintf(stdout, fmt, ap); va_end(ap); puts(""); }
void nxhal_trace_heap(const char *w) { puts(w); }
bool nxhal_test_switch(const char *n) { (void)n; return false; }
void nxhal_log_setup(int l) { (void)l; }
int nxhal_log_level(void) { return 1; }
void nxhal_input_init(void) {}
void nxhal_read_pad(nx_pad *o) { memset(o, 0, sizeof *o); }
bool nxhal_read_gyro(float *y, float *p, float *r) { *y = *p = *r = 0; return false; }
void nxhal_rumble(float a, float b) { (void)a; (void)b; }
const char *nxhal_pad_name(void) { return "pad"; }
void nxhal_set_video_mode(int a, int b) { (void)a; (void)b; }

void nxi18n_set(int c) { (void)c; }
int nxi18n_choice(void) { return NXL_AUTO; }
int nxi18n_lang(void) { return NXL_EN; }
int nxi18n_console(void) { return NXL_EN; }
const char *nxi18n_name(int l) { (void)l; return "English"; }
const char *nxi18n_code(int c) { (void)c; return "auto"; }
int nxi18n_from_code(const char *c) { (void)c; return NXL_AUTO; }
const char *nxi18n_tr(const char *en) { return en; }

void nxlauncher_defaults(nx_launch_opts *o) { memset(o, 0, sizeof *o); o->gyro_sens = 10; o->log = 1; o->lang = NXL_AUTO; }
void nxlauncher_load(nx_launch_opts *o) { nxlauncher_defaults(o); }
void nxlauncher_save(const nx_launch_opts *o) { (void)o; }
int nxlauncher_run(nx_launch_opts *o) { (void)o; return 1; }
int nxlauncher_data_ok(void) { return 1; }
