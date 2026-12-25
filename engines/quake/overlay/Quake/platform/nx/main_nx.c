/*
Copyright (C) 1996-2001 Id Software, Inc.
Copyright (C) 2002-2009 John Fitzgibbons and others
Copyright (C) 2007-2008 Kristian Duske
Copyright (C) 2010-2014 QuakeSpasm developers
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/
// main_nx.c -- entry point on Switch 2 and Switch (replaces platform/main.c).
//
// main: nx_hal (folders, log, crash report, watchdog), the launcher, then vkQuake's own Host_Init / Host_Frame loop.
// Leaving: Sys_Quit (sys_nx.c) shuts the host down and comes to NX_Leave, which joins every thread the program started
// (the task workers, SDL's audio thread), asks the homebrew loader to start the launcher again and returns to it.
// An error leaves through the same function; with threads still running it ends the process instead (nxhal_leave).

#include "quakedef.h"
#include <stdio.h>
#include <switch.h>
#include "platform/nx/nx_hal.h"
#include "platform/nx/nx_net.h"
#include "platform/nx/nx_i18n.h"
#include "platform/nx/nxq_launcher.h"

static quakeparms_t	 parms;
static nxq_launch_t	 launch;
static const char	*self_path;
static qboolean		 host_started;
static qboolean		 sdl_started;

__attribute__ ((noreturn)) void NX_Leave (int code)
{
	static int leaving;
	if (leaving++)
	{
		nxhal_trace ("Exit: NX_Leave again (code %d): ending the process", code);
		svcExitProcess ();
	}
	const qboolean worker = Tasks_IsWorker ();
	nxhal_trace ("Exit: NX_Leave (code %d)%s", code, worker ? " from a task worker" : "");
	if (!worker && code == 0)
	{
		if (host_started)
		{
			Tasks_Shutdown ();
			nxhal_trace ("Exit: task workers joined");
		}
		if (sdl_started)
		{
			SDL_Quit ();
			nxhal_trace ("Exit: SDL closed (audio thread joined)");
		}
		nxhal_video_released ();
	}
	// Back to the launcher after a game; the homebrew menu after an error or with no-relaunch.txt.
	if (code == 0 && nxhal_relaunch (self_path))
		nxhal_trace ("Exit: the launcher starts again after this");
	nxhal_leave (code); // ends the process here if threads are still running
	nxhal_exit ();
	exit (code);
}

static void NX_InitSDL (void)
{
	SDL_version version;
	SDL_GetVersion (&version);
	Sys_Printf ("Using SDL version %i.%i.%i (no SDL video: Vulkan on the console's own window)\n", version.major, version.minor, version.patch);
	if (SDL_Init (SDL_INIT_EVENTS) < 0)
		Sys_Error ("Couldn't init SDL: %s", SDL_GetError ());
	sdl_started = true;
}

int main (int argc, char *argv[])
{
	nxhal_init ();
	nxhal_set_args (argc, argv);
	NXQ_ApplyEarlySettings ();
	self_path = (argc > 0 && argv[0] && !strncmp (argv[0], "sdmc:/", 6)) ? argv[0] : NX_ROOT NX_NRO;
	nxhal_log ("Started as %s\n", self_path);

	if (!NXQ_RunLauncher (&launch, self_path))
	{
		nxhal_trace ("Exit: launcher closed");
		nxhal_leave (0);
		nxhal_exit ();
		return 0;
	}

	nxhal_set_video_mode (launch.tv_res, launch.fps_mode);

	host_parms = &parms;
	parms.basedir = launch.basedir;
	parms.argc = launch.argc;
	parms.argv = launch.argv;
	parms.errstate = 0;

	nxnet_start ();
	COM_InitArgv (parms.argc, parms.argv);
	isDedicated = false;

	NX_InitSDL ();
	Sys_Init ();

	Sys_Printf ("Initializing %s on %s\n", ENGINE_NAME_AND_VER, NX_SYSTEM_NAME);
	Sys_Printf ("Built with GCC %u.%u.%u\n", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);

	Sys_Printf ("Host_Init\n");
	host_started = true; // Tasks_Init runs early in Host_Init
	Host_Init ();
	nxhal_trace_heap ("Host_Init done");

	double oldtime = Sys_DoubleTime ();
	while (1)
	{
		// The system asks the program to close (HOME menu, "Close software"): leave the normal way.
		if (!nxhal_applet_loop ())
		{
			nxhal_trace ("Exit: the system asked to close");
			CL_Disconnect ();
			Sys_Quit ();
		}
		if (cl.paused)
			SDL_Delay (16);
		const double newtime = Sys_DoubleTime ();
		Host_Frame (newtime - oldtime);
		oldtime = newtime;
	}

	return 0;
}
