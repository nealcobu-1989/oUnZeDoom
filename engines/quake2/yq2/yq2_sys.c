/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2026 oUnZe contributors (Switch 2 port)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * =======================================================================
 *
 * yq2_sys.c - Yamagi Quake II Remaster's system layer for Switch 2, in place of src/backends/unix/system.c (from which
 * most of it comes), main.c, signalhandler.c and shared/hunk.c.
 * - No dlopen: the game library and the renderers (Vulkan, OpenGL ES 3) are linked into the program, each isolated
 *   (isolate_game.sh), and Sys_GetGameAPI / Sys_LoadLibrary hand them out from a table. Their writable data is put
 *   back to its initial state each time they are "loaded" again, as a reloaded library would be.
 * - Quitting and fatal errors return to our main() (longjmp) instead of exit(), so the port's exit path always runs.
 * - The console output is our log (stdout = quake2.log, errors also in quake2-err.log).
 *
 * =======================================================================
 */

#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <setjmp.h>
#include <sys/stat.h>

#include "common/header/common.h"
#include "common/header/glob.h"

#include "nx_hal.h"

// Set by yq2_main.cpp before the engine starts.
char nxyq2_homedir[MAX_OSPATH];     // ends in '/'

extern FILE *logfile;
char cfgdir[MAX_OSPATH] = CFGDIRNAME;
qboolean stdin_active = false;   // no terminal

// network.c asks for an interface index for IPv6 multicast; the console has one interface. (libnx has no such call;
// weak, in case a later one brings it. NXQuake2 by fgsfds does the same.)
__attribute__((weak)) unsigned int
if_nametoindex(const char *name)
{
	(void)name;
	return 0;
}

static jmp_buf *s_quit_jmp;
static int s_quit_code;

/* ================================================================ the static modules */

typedef struct {
	const char *name;
	void *entry;
	char *data_start, *data_end, *bss_start, *bss_end;
	char *data_copy;
	qboolean loaded;
	qboolean keep; // C++: its constructors ran before main, so its data can't be put back; it starts over by itself
} nxmodule_t;

void *q2g_yq2game_GetGameAPI(void *import);
void *q2g_refvk_GetRefAPI(void *import);
void *q2g_refgles3_GetRefAPI(void *import);

#define MODULE_SECTIONS(n) \
	extern char __start_q2g_data_##n[] __attribute__((weak)), __stop_q2g_data_##n[] __attribute__((weak)); \
	extern char __start_q2g_bss_##n[] __attribute__((weak)), __stop_q2g_bss_##n[] __attribute__((weak));
MODULE_SECTIONS(yq2game)
#ifdef NXQ2_IDGAME
void *q2g_idgame_GetGameAPI(void *import);
void *q2g_idgame_RRClientAPI(void);
MODULE_SECTIONS(idgame)
#endif
MODULE_SECTIONS(refvk)
#ifdef NXQ2_ZAERO
void *q2g_zaerogame_GetGameAPI(void *import);
MODULE_SECTIONS(zaerogame)
#endif
MODULE_SECTIONS(refgles3)
#define SECTIONS_OF(n) __start_q2g_data_##n, __stop_q2g_data_##n, __start_q2g_bss_##n, __stop_q2g_bss_##n

static nxmodule_t s_game = { "game (Yamagi Quake II Remaster)", (void *)q2g_yq2game_GetGameAPI, SECTIONS_OF(yq2game) };
#ifdef NXQ2_ZAERO
static nxmodule_t s_zaero = { "zaero (Yamagi's copy of Team Evolve's code)", (void *)q2g_zaerogame_GetGameAPI, SECTIONS_OF(zaerogame) };
#endif
#ifdef NXQ2_IDGAME
static nxmodule_t s_idgame = { "the re-release's own (id Software, 2023)", (void *)q2g_idgame_GetGameAPI, SECTIONS_OF(idgame), .keep = true };
#endif
static nxmodule_t s_refvk = { "ref_vk (Vulkan renderer)", (void *)q2g_refvk_GetRefAPI, SECTIONS_OF(refvk) };
static nxmodule_t s_refgles3 = { "ref_gles3 (OpenGL ES 3 renderer)", (void *)q2g_refgles3_GetRefAPI, SECTIONS_OF(refgles3) };
static qboolean s_game_loaded;
static const nxmodule_t *s_game_now;

// The renderer of this session ("vk" or "gles3"), from the launcher (yq2_main.cpp); vid.c offers no other.
const char *nxyq2_renderer = "vk";

// First load: keep a copy of the module's initial data. Later loads: put it back and clear its bss.
static void
fresh_start(nxmodule_t *m)
{
	if (m->keep)
	{
		return;
	}

	size_t data = m->data_end - m->data_start, bss = m->bss_end - m->bss_start;

	if (!m->data_start || !m->data_end)
	{
		Com_Printf("%s: its data sections were not found; it keeps its state between loads\n", m->name);
		return;
	}

	if (!m->loaded)
	{
		m->data_copy = malloc(data ? data : 1);
		if (m->data_copy)
		{
			memcpy(m->data_copy, m->data_start, data);
		}
		m->loaded = true;
		Com_DPrintf("%s: %zu bytes of data, %zu of bss\n", m->name, data, bss);
		return;
	}

	if (m->data_copy)
	{
		memcpy(m->data_start, m->data_copy, data);
	}
	if (m->bss_start && bss)
	{
		memset(m->bss_start, 0, bss);
	}
}

void
Sys_UnloadGame(void)
{
	s_game_loaded = false;
	s_game_now = NULL;
}

// What else a game library offers (sv_game.c).
void *
Sys_GetGameSymbol(const char *name)
{
#ifdef NXQ2_IDGAME
	if (s_game_loaded && s_game_now == &s_idgame && !strcmp(name, "RRClientAPI"))
	{
		return (void *)q2g_idgame_RRClientAPI;
	}
#endif
	return NULL;
}

void *
Sys_GetGameAPI(void *parms)
{
	typedef void *(*fnAPI)(void *);

	if (s_game_loaded)
	{
		Com_Error(ERR_FATAL, "%s without Sys_UnloadingGame", __func__);
		return NULL;
	}

	// One game library plays everything: the original game, both mission packs and the re-release's units. Zaero has
	// monsters, weapons and keys of its own, in a library of its own.
	nxmodule_t *m = &s_game;
#ifdef NXQ2_ZAERO
	if (!Q_stricmp(Cvar_VariableString("game"), "zaero"))
	{
		m = &s_zaero;
	}
#endif
#ifdef NXQ2_IDGAME
	// "nx_gamecode id": the launcher's choice, for the re-release and its mods.
	if (m == &s_game && !Q_stricmp(Cvar_VariableString("nx_gamecode"), "id"))
	{
		m = &s_idgame;
	}
#endif
	Com_Printf("Game code: %s\n", m->name);
	fresh_start(m);
	s_game_loaded = true;
	s_game_now = m;
	return ((fnAPI)m->entry)(parms);
}

void *
Sys_GetProcAddress(void *handle, const char *sym)
{
	nxmodule_t *m = handle;

	if (m && !strcmp(sym, "GetRefAPI"))
	{
		return m->entry;
	}

	return NULL;
}

void
Sys_FreeLibrary(void *handle)
{
	(void)handle;
}

void *
Sys_LoadLibrary(const char *path, const char *sym, void **handle)
{
	nxmodule_t *m = strstr(path, "ref_vk") ? &s_refvk : strstr(path, "ref_gles3") ? &s_refgles3 : NULL;

	*handle = NULL;

	// Only renderers are loaded this way; these two are linked in.
	if (!m || (sym && strcmp(sym, "GetRefAPI")))
	{
		Com_Printf("%s: %s is not linked in\n", __func__, path);
		return NULL;
	}

	Com_Printf("Renderer: %s\n", m->name);
	fresh_start(m);
	*handle = m;
	return sym ? m->entry : NULL;
}

// The Switch's C library declares basename() (libgen.h) but has no code for it; filesystem.c uses it on pak names.
// The last part of the path, trailing slashes removed (as POSIX's).
char *
basename(char *path)
{
	static char dot[] = ".";
	size_t l;
	char *r;

	if (!path || !*path)
	{
		return dot;
	}

	l = strlen(path);
	while (l > 1 && path[l - 1] == '/')
	{
		path[--l] = '\0';
	}

	r = strrchr(path, '/');
	return r && r[1] ? r + 1 : path;
}

/* ================================================================ general routines */

void
Sys_Error(const char *error, ...)
{
	va_list argptr;
	char string[1024];
	static qboolean in_error;

	va_start(argptr, error);
	vsnprintf(string, sizeof(string), error, argptr);
	va_end(argptr);

	fprintf(stderr, "Error: %s\n", string);
	nxhal_trace("Exit: fatal error: %s", string);

	if (!in_error)
	{
		in_error = true;
#ifndef DEDICATED_ONLY
		CL_Shutdown();
#endif
		Qcommon_Shutdown();
	}

	nxhal_show_error(string);
	s_quit_code = 1;

	if (s_quit_jmp)
	{
		longjmp(*s_quit_jmp, 1);
	}

	exit(1);
}

void
Sys_Quit(void)
{
	nxhal_trace("Exit: Yamagi Quake II is shutting down (Sys_Quit)");
#ifndef DEDICATED_ONLY
	CL_Shutdown();
#endif

	if (logfile)
	{
		fclose(logfile);
		logfile = NULL;
	}

	Qcommon_Shutdown();
	nxhal_trace("Exit: Yamagi Quake II has shut down");
	s_quit_code = 0;

	if (s_quit_jmp)
	{
		longjmp(*s_quit_jmp, 1);
	}

	exit(0);
}

void
Sys_Init(void)
{
}

char *
Sys_ConsoleInput(void)
{
	return NULL;
}

void
Sys_ConsoleOutput(const char *string)
{
	if (nxhal_log_level() == 0)
	{
		return;
	}

	// 0x01 marks an error (red) line, 0x02 a highlighted one
	if (string[0] == 0x01 || string[0] == 0x02)
	{
		if (string[0] == 0x01)
		{
			fputs(string + 1, stderr);
		}
		string++;
	}

	fputs(string, stdout);
}

long long
Sys_Microseconds(void)
{
	struct timespec now;
	static struct timespec first;

	clock_gettime(CLOCK_MONOTONIC, &now);

	if (first.tv_sec == 0)
	{
		long long nsec = now.tv_nsec;
		long long sec = now.tv_sec;
		// one millisecond back, so neither this nor Sys_Milliseconds() returns 0
		nsec -= 1000000;
		if (nsec < 0)
		{
			nsec += 1000000000ll;
			--sec;
		}
		first.tv_sec = sec;
		first.tv_nsec = nsec;
	}

	long long sec = now.tv_sec - first.tv_sec;
	long long nsec = now.tv_nsec - first.tv_nsec;

	if (nsec < 0)
	{
		nsec += 1000000000ll;
		--sec;
	}

	return sec * 1000000ll + nsec / 1000ll;
}

int
Sys_Milliseconds(void)
{
	return (int)(Sys_Microseconds() / 1000ll);
}

void
Sys_Nanosleep(int nanosec)
{
	struct timespec t = {0, nanosec};
	nanosleep(&t, NULL);
}

/* ================================================================ files */

static char findbase[MAX_OSPATH];
static char findpath[MAX_OSPATH];
static char findpattern[MAX_OSPATH];
static DIR *fdir;

char *
Sys_FindFirst(const char *path, unsigned musthave, unsigned canhave)
{
	struct dirent *d;
	char *p;

	if (fdir)
	{
		Sys_Error("Sys_BeginFind without close");
	}

	Q_strlcpy(findbase, path, sizeof(findbase));

	if ((p = strrchr(findbase, '/')) != NULL)
	{
		*p = 0;
		Q_strlcpy(findpattern, p + 1, sizeof(findpattern));
	}
	else
	{
		strcpy(findpattern, "*");
	}

	if (strcmp(findpattern, "*.*") == 0)
	{
		strcpy(findpattern, "*");
	}

	if ((fdir = opendir(findbase)) == NULL)
	{
		return NULL;
	}

	while ((d = readdir(fdir)) != NULL)
	{
		if (!*findpattern || glob_match(findpattern, d->d_name))
		{
			if ((strcmp(d->d_name, ".") != 0) && (strcmp(d->d_name, "..") != 0))
			{
				Com_sprintf(findpath, sizeof(findpath), "%s/%s", findbase, d->d_name);
				return findpath;
			}
		}
	}

	return NULL;
}

char *
Sys_FindNext(unsigned musthave, unsigned canhave)
{
	struct dirent *d;

	if (fdir == NULL)
	{
		return NULL;
	}

	while ((d = readdir(fdir)) != NULL)
	{
		if (!*findpattern || glob_match(findpattern, d->d_name))
		{
			if ((strcmp(d->d_name, ".") != 0) && (strcmp(d->d_name, "..") != 0))
			{
				Com_sprintf(findpath, sizeof(findpath), "%s/%s", findbase, d->d_name);
				return findpath;
			}
		}
	}

	return NULL;
}

void
Sys_FindClose(void)
{
	if (fdir != NULL)
	{
		closedir(fdir);
	}

	fdir = NULL;
}

void
Sys_Mkdir(const char *path)
{
	if (!Sys_IsDir(path))
	{
		if (mkdir(path, 0755) != 0)
		{
			Com_Error(ERR_FATAL, "Couldn't create dir %s\n", path);
		}
	}
}

qboolean
Sys_IsDir(const char *path)
{
	struct stat sb;
	char p[MAX_OSPATH];
	size_t n;

	// "sdmc:/a/b/" -> "sdmc:/a/b": the SD card's stat() wants no trailing slash
	Q_strlcpy(p, path, sizeof(p));
	n = strlen(p);
	while (n > 1 && p[n - 1] == '/' && p[n - 2] != ':')
	{
		p[--n] = 0;
	}

	return stat(p, &sb) != -1 && S_ISDIR(sb.st_mode);
}

qboolean
Sys_IsFile(const char *path)
{
	struct stat sb;

	return stat(path, &sb) != -1 && S_ISREG(sb.st_mode);
}

// configs, saves and screenshots: sdmc:/switch/quake2/home/<engine>-<edition>/
char *
Sys_GetHomeDir(void)
{
	return nxyq2_homedir[0] ? nxyq2_homedir : NULL;
}

void
Sys_Remove(const char *path)
{
	if (remove(path) == -1 && errno != ENOENT)
	{
		Com_Printf("%s: remove %s: %s\n", __func__, path, strerror(errno));
	}
}

int
Sys_Rename(const char *from, const char *to)
{
	return rename(from, to);
}

void
Sys_RemoveDir(const char *path)
{
	if (Sys_IsDir(path))
	{
		DIR *directory = opendir(path);

		if (directory)
		{
			const struct dirent *file;

			while ((file = readdir(directory)) != NULL)
			{
				char filepath[MAX_OSPATH];

				snprintf(filepath, MAX_OSPATH, "%s/%s", path, file->d_name);
				Sys_Remove(filepath);
			}

			closedir(directory);
			Sys_Remove(path);
		}
	}
}

// The SD card has no links: a path is its own real path.
qboolean
Sys_Realpath(const char *in, char *out, size_t size)
{
	Q_strlcpy(out, in, size);
	return true;
}

void
Sys_GetWorkDir(char *buffer, size_t len)
{
	if (getcwd(buffer, len) != 0)
	{
		return;
	}

	buffer[0] = '\0';
}

qboolean
Sys_SetWorkDir(const char *path)
{
	return chdir(path) == 0;
}

/* ================================================================ the engine's main loop */

// Qcommon_Mainloop asks this every frame (apply_yq2.py "applet-loop").
qboolean
NXYQ2_AppletLoop(void)
{
	return nxhal_applet_loop();
}

// Runs the engine until the player quits, the system asks the program to close, or a fatal error.
int
nxyq2_run(int argc, char **argv)
{
	jmp_buf quit;

	s_quit_jmp = &quit;

	if (setjmp(quit))
	{
		s_quit_jmp = NULL;
		return s_quit_code;
	}

	Sys_SetupFPU();
	is_portable = false;
	nxhal_trace_heap("Yamagi Quake II: starting");
	Qcommon_Init(argc, argv);     // the main loop runs inside; it ends in Sys_Quit or Sys_Error
	return 0;
}
