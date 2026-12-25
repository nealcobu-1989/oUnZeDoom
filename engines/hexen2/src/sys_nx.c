/* sys_nx.c -- system interface and main() for Switch 2 (libounce) and Switch (libnx).
 *
 * main() shows the launcher, runs the engine on a thread of its own (with a big stack), waits for it, and goes back
 * to the launcher by starting the NRO again, or to the homebrew menu. Every thread the program starts is counted
 * (nx_threads.c) and must be gone before main returns: a thread left running inside the homebrew loader crashes the
 * console.
 *
 * Based on sys_nx.c of HeXen2NX (github.com/hazevauks/HeXen2NX), itself from uHexen2's sys_unix.c.
 * Copyright (C) 1996-1997  Id Software, Inc.
 * Copyright (C) 2001 contributors of the Anvil of Thyrion project
 * Copyright (C) 2004-2005  Steven Atkinson <stevenaaus@yahoo.com>
 * Copyright (C) 2005-2012  O.Sezer <sezero@users.sourceforge.net>
 * Copyright (C) 2026  HeXen2NX contributors
 * Copyright (C) 2026  ounze-hexen2 contributors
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
 */

#include "quakedef.h"
#include "debuglog.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <setjmp.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <switch.h>

#include "nx_hal.h"
#include "nx_net.h"
#include "nx_h2.h"

#define ENGINE_STACK_SIZE	0x800000	/* 8 MB: the main thread's stack is the loader's choice */
#define ENGINE_THREAD_PRIO	0x2C
#ifdef __SWITCH2__
#define ENGINE_MEM_ALLOC	0x8000000	/* 128 MB of hunk */
#else
#define ENGINE_MEM_ALLOC	0x6000000	/* 96 MB: the original Switch has less to give a homebrew program */
#endif
#define MAX_ARGS		64
#define PERF_LOG_SECONDS	10.0

cvar_t		sys_nostdout = {"sys_nostdout", "0", CVAR_NONE};
cvar_t		sys_throttle = {"sys_throttle", "0.005", CVAR_NONE};

qboolean	isDedicated;

static u64	start_tick;
static jmp_buf	exit_jump;
static int	exit_code;
static qboolean	exit_error;
static qboolean	exit_system;	/* the system asked us to close (HOME menu) */


/*
===============================================================================

FILE IO

===============================================================================
*/

int Sys_mkdir (const char *path, qboolean crash)
{
	int rc = mkdir (path, 0777);
	if (rc != 0 && errno == EEXIST)
	{
		struct stat st;
		if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
			rc = 0;
	}
	if (rc != 0 && crash)
	{
		rc = errno;
		Sys_Error("Unable to create directory %s: %s", path, strerror(rc));
	}
	return rc;
}

int Sys_rmdir (const char *path)
{
	return rmdir(path);
}

int Sys_unlink (const char *path)
{
	return unlink(path);
}

int Sys_rename (const char *oldp, const char *newp)
{
	return rename(oldp, newp);
}

long Sys_filesize (const char *path)
{
	struct stat	st;

	if (stat(path, &st) != 0)
		return -1;
	if (! S_ISREG(st.st_mode))
		return -1;

	return (long) st.st_size;
}

int Sys_FileType (const char *path)
{
	struct stat	st;

	if (stat(path, &st) != 0)
		return FS_ENT_NONE;
	if (S_ISDIR(st.st_mode))
		return FS_ENT_DIRECTORY;
	if (S_ISREG(st.st_mode))
		return FS_ENT_FILE;

	return FS_ENT_NONE;
}

#define	COPY_READ_BUFSIZE		0x10000	/* game saves copy a lot of small files */
int Sys_CopyFile (const char *frompath, const char *topath)
{
	static char	buf[COPY_READ_BUFSIZE];
	FILE	*in, *out;
	size_t	count;
	int	failed = 0;

	in = fopen (frompath, "rb");
	if (!in)
	{
		Con_Printf ("%s: unable to open %s\n", __thisfunc__, frompath);
		return 1;
	}
	out = fopen (topath, "wb");
	if (!out)
	{
		Con_Printf ("%s: unable to create %s\n", __thisfunc__, topath);
		fclose (in);
		return 1;
	}

	while ((count = fread(buf, 1, sizeof(buf), in)) > 0)
	{
		if (fwrite(buf, 1, count, out) != count)
		{
			failed = 1;
			break;
		}
	}
	if (ferror(in))
		failed = 1;

	fclose (in);
	fclose (out);

	return failed;
}

/*
=================================================
simplified findfirst/findnext implementation:
Sys_FindFirstFile and Sys_FindNextFile return
filenames only, not a dirent struct. this is
what we presently need in this engine.
=================================================
*/
static DIR		*finddir;
static struct dirent	*finddata;
static char		*findpath, *findpattern;

/* Newlib declares fnmatch() without having it. Names on the SD card keep
 * whatever case they came with, so matching here does not care for case. */
static qboolean NameMatches (const char *pattern, const char *name)
{
	for (; *pattern; pattern++, name++)
	{
		if (*pattern == '*')
		{
			while (*pattern == '*')
				pattern++;
			if (!*pattern)
				return true;
			for (; *name; name++)
			{
				if (NameMatches(pattern, name))
					return true;
			}
			return false;
		}
		if (!*name)
			return false;
		if (*pattern != '?' &&
		    tolower((unsigned char) *pattern) != tolower((unsigned char) *name))
			return false;
	}
	return (*name == 0);
}

const char *Sys_FindFirstFile (const char *path, const char *pattern)
{
	if (finddir)
		Sys_Error ("Sys_FindFirst without FindClose");

	finddir = opendir (path);
	if (!finddir)
		return NULL;

	findpattern = Z_Strdup (pattern);
	findpath = Z_Strdup (path);

	return Sys_FindNextFile();
}

const char *Sys_FindNextFile (void)
{
	struct stat	test;

	if (!finddir)
		return NULL;

	while ((finddata = readdir(finddir)) != NULL)
	{
		if (NameMatches(findpattern, finddata->d_name))
		{
			if ( (stat(va("%s/%s", findpath, finddata->d_name), &test) == 0)
						&& S_ISREG(test.st_mode))
				return finddata->d_name;
		}
	}

	return NULL;
}

void Sys_FindClose (void)
{
	if (finddir != NULL)
	{
		closedir(finddir);
		finddir = NULL;
	}
	if (findpath != NULL)
	{
		Z_Free (findpath);
		findpath = NULL;
	}
	if (findpattern != NULL)
	{
		Z_Free (findpattern);
		findpattern = NULL;
	}
}

void Sys_MakeCodeWriteable (unsigned long startaddr, unsigned long length)
{
	(void) startaddr; (void) length;	/* no self-modifying code on the console */
}


/*
===============================================================================

SYSTEM IO

===============================================================================
*/

static FUNC_NORETURN void EngineExit (int code)
{
	exit_code = code;
	longjmp (exit_jump, 1);
}

#define ERROR_PREFIX	"\nFATAL ERROR: "
void Sys_Error (const char *error, ...)
{
	va_list		argptr;
	char		text[MAX_PRINTMSG];

	host_parms->errstate++;

	va_start (argptr, error);
	q_vsnprintf (text, sizeof(text), error, argptr);
	va_end (argptr);

	if (con_debuglog)
	{
		LOG_Print (ERROR_PREFIX);
		LOG_Print (text);
		LOG_Print ("\n\n");
	}
	fprintf (stderr, "%s%s\n", ERROR_PREFIX, text);
	nxhal_trace ("Exit: fatal error: %s", text);

	if (host_parms->errstate == 1)	/* not again from inside the shutdown */
		Host_Shutdown ();

	nxhal_show_error (text);
	exit_error = true;
	EngineExit (1);
}

void Sys_PrintTerm (const char *msgtxt)
{
	if (sys_nostdout.integer)
		return;
	fputs (msgtxt, stdout);
}

void Sys_Quit (void)
{
	nxhal_trace ("Exit: the game asked to quit; shutting the engine down");
	Host_Shutdown();
	nxhal_trace ("Exit: engine shut down (sound thread joined, framebuffer closed, config.cfg written)");
	EngineExit (0);
}

double Sys_DoubleTime (void)
{
	return (double) armTicksToNs(armGetSystemTick() - start_tick) / 1e9;
}

char *Sys_DateTimeString (char *buf)
{
	static char strbuf[24];
	time_t t;
	struct tm *l;

	if (!buf) buf = strbuf;

	t = time(NULL);
	l = localtime(&t);
	strftime (buf, 20, "%m/%d/%Y %H:%M:%S", l);

	return buf;
}

const char *Sys_ConsoleInput (void)
{
	return NULL;
}

void Sys_Sleep (unsigned long msecs)
{
	svcSleepThread ((s64) msecs * 1000000);
}

void Sys_SendKeyEvents (void)
{
	IN_SendKeyEvents();
}

char *Sys_GetClipboardData (void)
{
	return NULL;
}


/*
===============================================================================

MAIN

===============================================================================
*/

typedef struct
{
	int	argc;
	char	*argv[MAX_ARGS];
	char	text[1024];		/* the arguments, one after another */
	int	used;
} nx_args_t;

static quakeparms_t	parms;
static nx_args_t	engine_args;
static char		basedir[MAX_OSPATH];
static nx_launch_t	launch;

static void AddArg (const char *s)
{
	nx_args_t	*a = &engine_args;
	size_t		len = strlen (s) + 1;

	if (a->argc >= MAX_ARGS || a->used + len > sizeof(a->text))
		return;
	memcpy (a->text + a->used, s, len);
	a->argv[a->argc++] = a->text + a->used;
	a->used += (int) len;
}

/* The engine's command line: what the launcher chose, then the player's own arguments (args.txt, kept by the
 * launcher in launch.extra). */
static void BuildArguments (const char *self)
{
	char	num[16], extra[sizeof(launch.extra)], *tok;

	AddArg (self ? self : "hexen2");
	if (!nxnet_start ())		/* no connection: no network driver */
		AddArg ("-noudp");
	if (launch.portals)
		AddArg ("-portals");
	else
		AddArg ("-noportals");
	if (launch.game[0])
	{
		AddArg ("-game");
		AddArg (launch.game);
	}
	AddArg ("-nxmode");
	q_snprintf (num, sizeof(num), "%d", launch.mode);
	AddArg (num);
	AddArg ("-nxscale");
	q_snprintf (num, sizeof(num), "%d", launch.scale);
	AddArg (num);

	/* Settings the launcher owns: "+cvar value" runs after config.cfg, so these win. */
	AddArg ("+bgmtype");
	AddArg (launch.music == 2 ? "midi" : launch.music == 1 ? "cd" : "none");
	AddArg ("+joy_gyro");
	AddArg (launch.gyro ? "1" : "0");

	q_strlcpy (extra, launch.extra, sizeof(extra));
	for (tok = strtok(extra, " \t\r\n"); tok; tok = strtok(NULL, " \t\r\n"))
		AddArg (tok);

	if (launch.action == NXL_BENCH)
	{
		/* The first map of the game (or of the mission pack), then the benchmark once the player is in. */
		AddArg ("+map");
		AddArg (launch.portals ? "keep1" : "demo1");
		AddArg ("+nx_bench");
	}
}

/* The game's folder is the NRO's, as long as the game's files are next to it, else sdmc:/switch/hexen2. */
static void FindBaseDirectory (int argc, char **argv)
{
	char	path[MAX_OSPATH];
	char	*slash;

	q_strlcpy (basedir, "sdmc:/switch/hexen2", sizeof(basedir));

	if (argc < 1 || !argv[0] || strncmp(argv[0], "sdmc:/", 6) != 0)
		return;
	q_strlcpy (path, argv[0], sizeof(path));
	slash = strrchr (path, '/');
	if (!slash)
		return;
	*slash = 0;
	if (Sys_FileType(va("%s/data1", path)) == FS_ENT_DIRECTORY)
		q_strlcpy (basedir, path, sizeof(basedir));
}

static void LogMemory (const char *when)
{
	u64	total = 0, used = 0;

	svcGetInfo (&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
	svcGetInfo (&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
	nxhal_log ("Memory (%s): %lu MB total, %lu MB used\n", when, (unsigned long)(total >> 20), (unsigned long)(used >> 20));
}

/* How it runs goes to the log every ten seconds, so a report can say more than "it felt slow". */
static void LogPerformance (double now, double frame_time, double host_ms)
{
	static double	window_start, slowest, host_sum;
	static int	frames_at_start;
	static nx_vidstats_t	at_start;

	if (frame_time > slowest)
		slowest = frame_time;
	host_sum += host_ms;

	if (now - window_start >= PERF_LOG_SECONDS)
	{
		const int	frames = host_framecount - frames_at_start;
		const double	vf = (double)(nx_vidstats.frames - at_start.frames);

		if (frames > 0 && vf > 0)
		{
			nxhal_log ("Perf: %.1f fps, slowest frame %.1f ms; per frame: game+render %.2f ms, "
				"write %.2f ms, end %.2f ms, vsync wait %.2f ms; %dx%d; map %s\n",
				frames / (now - window_start), slowest * 1000.0,
				host_sum / frames - (nx_vidstats.write_ms - at_start.write_ms + nx_vidstats.end_ms - at_start.end_ms
							+ nx_vidstats.wait_ms - at_start.wait_ms) / vf,
				(nx_vidstats.write_ms - at_start.write_ms) / vf, (nx_vidstats.end_ms - at_start.end_ms) / vf,
				(nx_vidstats.wait_ms - at_start.wait_ms) / vf, vid.width, vid.height,
				sv.active ? sv.name : "-");
		}
		window_start = now;
		frames_at_start = host_framecount;
		at_start = nx_vidstats;
		slowest = 0;
		host_sum = 0;
	}
}

static void EngineMain (void)
{
	double	time, oldtime, newtime;

	memset (&parms, 0, sizeof(parms));
	parms.basedir = basedir;
	parms.userdir = basedir;
	parms.argc = engine_args.argc;
	parms.argv = engine_args.argv;
	parms.errstate = 0;
	host_parms = &parms;

	Sys_Printf ("Hammer of Thyrion, release %s (%s)\n", HOT_VERSION_STR, HOT_VERSION_REL_DATE);
	Sys_Printf ("running on %s engine %4.2f (%s)\n", ENGINE_NAME, ENGINE_VERSION, PLATFORM_STRING);

	LOG_Init (&parms);

	COM_ValidateByteorder ();

	isDedicated = false;

	if (Sys_FileType(va("%s/data1/pak0.pak", basedir)) != FS_ENT_FILE)
		Sys_Error ("Game files not found.\nCopy pak0.pak and pak1.pak from the data1 folder of your copy of Hexen II to %s/data1/", basedir);

	parms.memsize = ENGINE_MEM_ALLOC;
	{
		int	i;
		for (i = 1; i < engine_args.argc - 1; i++)	/* -heapsize <KB>, as on the PC */
		{
			if (!strcmp (engine_args.argv[i], "-heapsize") && atoi (engine_args.argv[i + 1]) >= 16384)
				parms.memsize = atoi (engine_args.argv[i + 1]) * 1024;
		}
	}
	nxhal_log ("Hunk: %d MB\n", parms.memsize >> 20);
	parms.membase = malloc (parms.memsize);
	if (!parms.membase)
		Sys_Error ("Insufficient memory.");

	nxhal_heartbeat ();
	Host_Init();

	nxhal_log ("Engine ready\n");
	LogMemory ("engine ready");

	oldtime = Sys_DoubleTime ();

	while (nxhal_applet_loop())
	{
		double	h0;

		newtime = Sys_DoubleTime ();
		time = newtime - oldtime;

		h0 = newtime;
		Host_Frame (time);
		LogPerformance (newtime, time, (Sys_DoubleTime () - h0) * 1000.0);

		if (time < sys_throttle.value)
			svcSleepThread (1000000);

		oldtime = newtime;
	}

	exit_system = true;
	nxhal_trace ("Exit: the system asked the program to close (HOME menu)");
	Sys_Quit ();
}

static void EngineThread (void *unused)
{
	(void) unused;

	/* Sys_Quit and Sys_Error land here: the thread ends by returning. */
	if (setjmp(exit_jump) == 0)
		EngineMain ();
	nxhal_trace ("Exit: engine thread ending (code %d)", exit_code);
}

int main (int argc, char **argv)
{
	Thread	thread;
	Result	rc;
	bool	relaunch = false;

	start_tick = armGetSystemTick();

	nxhal_init();
	nxhal_input_init();
	LogMemory ("start");
	nxhal_log ("Applet type %d, %s\n", (int) appletGetAppletType(), nxhal_docked() ? "docked" : "handheld");

	/* Closing from the HOME menu comes through the main loop, so that the settings are saved. */
	appletLockExit();

	FindBaseDirectory (argc, argv);
	NX_PrepareGameData (basedir);

	if (nxhal_test_switch ("no-launcher.txt"))
	{
		nxlauncher_defaults (&launch);
		nxhal_log ("Launcher skipped (no-launcher.txt)\n");
	}
	else if (!nxlauncher_run (&launch))
	{
		launch.action = NXL_QUIT;
	}

	if (launch.action == NXL_QUIT)
	{
		nxhal_log ("Launcher: quit\n");
		exit_code = 0;
	}
	else
	{
		BuildArguments (argc > 0 ? argv[0] : NULL);
		nxhal_log ("Starting: basedir %s, %s%s%s, mode %d scale %d, %d fps, %d argument(s)\n", basedir,
			launch.portals ? "Portal of Praevus" : "Hexen II", launch.game[0] ? ", mod " : "", launch.game,
			launch.mode, launch.scale, launch.fps, engine_args.argc - 1);
		nxhal_set_fps (launch.fps);

		rc = threadCreate(&thread, EngineThread, NULL, NULL, ENGINE_STACK_SIZE, ENGINE_THREAD_PRIO, -2);
		if (R_SUCCEEDED(rc))
			rc = threadStart(&thread);
		if (R_FAILED(rc))
		{
			nxhal_log ("Failed starting the engine thread: 0x%x\n", rc);
			exit_code = 1;
		}
		else
		{
			threadWaitForExit(&thread);
			threadClose(&thread);
			nxhal_trace ("Exit: engine thread joined");
			nxnet_stop ();
		}
		/* Back to the launcher after a normal quit; after an error, or when the system closes us, to the
		 * homebrew menu. */
		relaunch = (exit_code == 0 && !exit_error && !exit_system);
	}

	nxhal_log ("Exit code %d\n", exit_code);
	appletUnlockExit();
	if (relaunch && nxhal_relaunch (argc > 0 ? argv[0] : NULL))
		nxhal_trace ("Exit: the launcher starts again once this program has closed");
	nxhal_leave (exit_code);
	nxhal_exit ();
	return exit_code;
}
