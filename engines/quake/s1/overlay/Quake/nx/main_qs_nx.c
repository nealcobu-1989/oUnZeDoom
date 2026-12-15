/*
Copyright (C) 1996-2001 Id Software, Inc.
Copyright (C) 2002-2005 John Fitzgibbons and others
Copyright (C) 2007-2008 Kristian Duske
Copyright (C) 2010-2014 QuakeSpasm developers
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/
// main_qs_nx.c -- QuakeSpasm on the original Switch (replaces main_sdl.c). Based on QuakeSpasm's main_sdl.c and
// QuakespasmNX's main_sdl_nx.c (fgsfds): the memory size by what the system gives the program, the loop under
// appletMainLoop. Added: libounze through nx_hal.h (logs, crash report, watchdog, exit trace), the port's launcher, and the exit path
// shared with the Switch 2 build (SDL closed so its audio thread is joined, then back to the launcher).

#include "quakedef.h"
#include <switch.h>
#include <stdlib.h>
#include <stdio.h>
#include "nx/nx_hal.h"
#include "nx/nxq_launcher.h"

static quakeparms_t parms;
static nxq_launch_t launch;
static const char  *self_path;

__attribute__ ((noreturn)) void NX_Leave (int code)
{
	static int leaving;
	if (leaving++)
		svcExitProcess ();
	nxhal_trace ("Exit: NX_Leave (code %d)", code);
	if (code == 0)
	{
		SDL_Quit ();
		nxhal_trace ("Exit: SDL closed (audio thread joined, GL context and window gone)");
	}
	if (code == 0 && nxhal_relaunch (self_path))
		nxhal_trace ("Exit: the launcher starts again after this");
	nxhal_leave (code);
	nxhal_exit ();
	exit (code);
}

// In megabytes, what the system lets this program allocate (QuakespasmNX's MemAvailable).
static int MemAvailable (void)
{
	u64	   avail = 0;
	Result rc = svcGetInfo (&avail, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
	if (R_FAILED (rc))
		avail = 304 * 1024 * 1024; // the homebrew menu as an applet gets at least about this much
	return (int)(avail / (1024 * 1024));
}

int main (int argc, char *argv[])
{
	nxhal_init ();
	nxhal_set_args (argc, argv);
	NXQ_ApplyEarlySettings ();
	self_path = (argc > 0 && argv[0] && !strncmp (argv[0], "sdmc:/", 6)) ? argv[0] : NX_ROOT NX_NRO;

	if (!NXQ_RunLauncher (&launch, self_path))
	{
		nxhal_trace ("Exit: launcher closed");
		nxhal_leave (0);
		nxhal_exit ();
		return 0;
	}
	nxhal_set_video_mode (launch.tv_res, launch.fps_mode);
	nxhal_window_prepare (); // the launcher's framebuffer left the window disconnected: reset it for EGL

	host_parms = &parms;
	parms.basedir = launch.basedir;
	parms.argc = launch.argc;
	parms.argv = launch.argv;
	parms.errstate = 0;

	COM_InitArgv (parms.argc, parms.argv);
	isDedicated = false;

	if (SDL_Init (0) < 0)
		Sys_Error ("Couldn't init SDL: %s", SDL_GetError ());
	Sys_Init ();
	Sys_Printf ("Initializing QuakeSpasm v%s on Switch\n", QUAKESPASM_VER_STRING);

	// The 2021 re-release's maps need a large hunk; leave room for the GPU driver and SDL (QuakespasmNX kept 256 MB free).
	const int mem_mb = MemAvailable ();
	parms.memsize = (mem_mb >= 1024 ? 384 : mem_mb > 512 ? 256 : 160) * 1024 * 1024;
	if (COM_CheckParm ("-heapsize"))
	{
		const int t = COM_CheckParm ("-heapsize") + 1;
		if (t < com_argc)
			parms.memsize = Q_atoi (com_argv[t]) * 1024;
	}
	parms.membase = malloc (parms.memsize);
	if (!parms.membase)
		Sys_Error ("Not enough memory free (%d MB asked, %d MB available to the program)", parms.memsize >> 20, mem_mb);
	Sys_Printf ("Available memory: %d MB, %d MB for the hunk\n", mem_mb, parms.memsize >> 20);

	Sys_Printf ("Host_Init\n");
	Host_Init ();
	nxhal_trace_heap ("Host_Init done");

	double oldtime = Sys_DoubleTime ();
	while (1)
	{
		if (!nxhal_applet_loop ())
		{
			nxhal_trace ("Exit: the system asked to close");
			CL_Disconnect ();
			Sys_Quit ();
		}
		if (cl.paused)
			SDL_Delay (16);
		scr_skipupdate = 0;
		const double newtime = Sys_DoubleTime ();
		const double time = newtime - oldtime;
		Host_Frame (time);
		if (time < sys_throttle.value && !cls.timedemo)
			SDL_Delay (1);
		oldtime = newtime;
	}
	return 0;
}
