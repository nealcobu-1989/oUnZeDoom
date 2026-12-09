// Based on UZDoom's posix/sdl/i_main.cpp.
// Copyright 1998-2016 Marisa Heit
// Copyright 2007-2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// i_main.cpp - Switch 2: UZDoom startup (launcher, paths, engine)
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <string>
#include <vector>

#include "c_console.h"
#include "cmdlib.h"
#include "engineerrors.h"
#include "i_interface.h"
#include "i_system.h"
#include "m_argv.h"
#include "printf.h"
#include "version.h"
#include "zstring.h"
#include "ctpl.h"
#include "nx_hal.h"
#include "nx_launcher.h"

extern const char * const BACKEND = "Switch2";

int GameMain();
// hw_bsp.cpp: UZDoom's render worker pool. Its thread starts before main and would otherwise live on until the
// static destructors, after the program has handed control back to the homebrew loader.
extern ctpl::thread_pool renderPool;
void I_StartupJoysticks();
void I_ShutdownInput();

FString sys_ostype;
FArgs *Args;

FString I_DetectOS()
{
	sys_ostype = "Nintendo " NX_SYSTEM_NAME " (" NX_PORT_LIBS ")";
	return sys_ostype;
}

int main(int argc, char **argv)
{
	nxhal_init();
	setlocale(LC_ALL, "C");
	setenv("LC_NUMERIC", "C", 1);
	chdir(NX_ROOT);

	std::vector<std::string> launch;
	if (!NX_RunLauncher(launch))
	{
		nxhal_exit();
		return 0;
	}
	// Play time per profile, also when the engine leaves through exit().
	atexit(NX_LauncherEndSession);

	std::vector<char *> av;
	av.push_back(argc > 0 ? argv[0] : (char *)NX_ROOT "uzdoom.nro");
	for (auto &s : launch) av.push_back(const_cast<char *>(s.c_str()));
	av.push_back(nullptr);

	nxhal_log("Arguments:");
	for (size_t i = 1; i + 1 < av.size(); i++) nxhal_log(" \"%s\"", av[i]);
	nxhal_log("\n");

	Args = new FArgs(int(av.size()) - 1, av.data());
	// The engine's data (uzdoom.pk3 and friends) lives inside the NRO's romfs.
	progdir = "romfs:/";

	I_StartupJoysticks();
	int result = 0;
	try
	{
		result = GameMain();
	}
	catch (...)
	{
	}
	nxhal_log("Exit: GameMain returned %d\n", result);
	NX_LauncherEndSession();
	I_ShutdownInput();
	renderPool.stop(true);   // finish queued work and join the worker thread
	nxhal_log("Exit: render worker stopped\n");
	// Quitting a game (not an error) goes back to the launcher; Minus in the launcher closes UZDoom.
	if (result == 0 && nxhal_relaunch(argc > 0 ? argv[0] : nullptr))
		nxhal_log("Exit: back to the launcher\n");
	nxhal_exit();
	nxhal_log("Exit: files closed\n");
	nxhal_leave();
	return result;
}
