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
