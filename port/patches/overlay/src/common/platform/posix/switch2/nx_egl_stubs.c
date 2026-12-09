// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_egl_stubs.c - Switch and Switch 2 have no dynamic library loading and no POSIX users.
// ZMusic, ZWidget and cmdlib ask for them; here they always fail gracefully.
#include <stddef.h>
struct passwd;
void *dlopen(const char *f, int m) { return NULL; }
void *dlsym(void *h, const char *s) { return NULL; }
int dlclose(void *h) { return -1; }
char *dlerror(void) { return (char *)"no dynamic loading on Switch"; }
struct passwd *getpwnam(const char *n) { return NULL; }
struct passwd *getpwuid(unsigned int u) { return NULL; }

#ifndef __SWITCH2__
// libnx's newlib, on the original Switch, lacks these two (libounce has them).
#include <errno.h>
#include <malloc.h>
unsigned int getuid(void) { return 0; }
int posix_memalign(void **memptr, size_t alignment, size_t size)
{
	void *p = memalign(alignment, size);
	if (!p) return ENOMEM;
	*memptr = p;
	return 0;
}
#endif
