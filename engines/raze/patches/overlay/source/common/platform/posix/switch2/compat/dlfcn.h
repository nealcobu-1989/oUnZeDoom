// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// dlfcn.h for the original Switch: libnx has no dynamic loading (libounce, on Switch 2, has this header).
// The functions are in nx_egl_stubs.c and always fail, so ZMusic falls back to what is linked in.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define RTLD_LAZY   0x0001
#define RTLD_NOW    0x0002
#define RTLD_GLOBAL 0x0100
#define RTLD_LOCAL  0
#define RTLD_DEFAULT ((void *)0)
void *dlopen(const char *file, int mode);
void *dlsym(void *handle, const char *name);
int dlclose(void *handle);
char *dlerror(void);
#ifdef __cplusplus
}
#endif
