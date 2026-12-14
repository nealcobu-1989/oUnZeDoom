// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// hl_main.cpp - oUnZe Half-Life for Switch 2: what runs around the engine (Xash3D FWGS).
//
// main() (engine/common/launcher.c, patched) calls NX2_Main. It sets up the SD card folder, the logs, the watchdog and
// the crash report (nx_hal.c), shows the launcher (hl_launcher.cpp), runs the engine (Host_Main), and takes the exit
// path the oUnZeDoom port taught us: every thread the program started must be gone before main returns, and leaving a
// game goes back to the launcher by asking the homebrew loader to start this NRO again.
//
// Changing game inside the engine (its menu's "Custom game") ends Host_Main with the new arguments
// (NX2_RequestRestart, from Sys_NewInstance); they are kept in next-start.txt and the next start runs them directly.
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <string>
#include <vector>
#include "nx_hal.h"
#include "nx_i18n.h"
#include "hl_launcher.h"

static std::vector<std::string> s_restart;   // arguments for the next start, from the engine's "change game"
static bool s_restart_requested;

#define NEXT_START NX_ROOT "next-start.txt"

extern "C" void NX2_RequestRestart(int argc, char **argv)
{
	s_restart.clear();
	for (int i = 1; i < argc && argv[i]; i++) s_restart.push_back(argv[i]);   // argv[0] is the NRO's path
	s_restart_requested = true;
	nxhal_log("Change game requested (%d arguments)\n", (int)s_restart.size());
}

// next-start.txt: one argument per line, written when the engine asked to start again with other arguments.
static bool take_next_start(std::vector<std::string> &args)
{
	FILE *f = fopen(NEXT_START, "r");
	if (!f) return false;
	char line[1024];
	while (fgets(line, sizeof line, f))
	{
		size_t n = strlen(line);
		while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
		if (n) args.push_back(line);
	}
	fclose(f);
	remove(NEXT_START);
	return !args.empty();
}

static void save_next_start(const std::vector<std::string> &args)
{
	FILE *f = fopen(NEXT_START, "w");
	if (!f) return;
	for (const std::string &a : args) fprintf(f, "%s\n", a.c_str());
	fclose(f);
}

extern "C" int NX2_Main(int argc, char **argv, int (*host_main)(int, char **))
{
	const bool sockets = R_SUCCEEDED(socketInitializeDefault());   // LAN games
	nxhal_init();
	chdir(NX_ROOT);   // the engine's base directory: valve/, gearbox/, bshift/ live here
	nxhal_input_init();
	HL_LoadSettings();

	const char *self = argc > 0 && argv[0] && !strncmp(argv[0], "sdmc:/", 6) ? argv[0] : NX_ROOT NX_APP ".nro";
	nxhal_log("Started as %s\n", self);

	std::vector<std::string> args;
	bool direct = take_next_start(args);
	if (direct) nxhal_log("Starting directly (next-start.txt): %d arguments\n", (int)args.size());
	if (!direct && !HL_RunLauncher(args))
	{
		nxhal_trace("Exit: the launcher was closed");
		if (sockets) socketExit();
		nxhal_leave(0);
		nxhal_exit();
		return 0;
	}
	HL_ApplySettings(args);   // renderer, frame limit, gyro, language: the engine's command line

	std::vector<char *> av;
	av.push_back((char *)self);
	for (std::string &a : args) av.push_back(&a[0]);
	av.push_back(nullptr);
	{
		std::string line;
		for (size_t i = 1; i + 1 < av.size(); i++) { line += ' '; line += av[i]; }
		nxhal_log("Engine command line:%s\n", line.c_str());
	}

	HL_SessionStart();
	int rc = host_main((int)av.size() - 1, av.data());
	nxhal_trace("Exit: Host_Main returned %d", rc);
	HL_SessionEnd();

	if (s_restart_requested) save_next_start(s_restart);
	if (sockets) socketExit();
	nxhal_trace_heap("Exit: engine done");
	nxhal_leave(rc);
	nxhal_exit();
	// Back to the launcher (or straight into the game the engine asked for), unless a test switch says otherwise.
	if (nxhal_relaunch(self)) nxhal_trace("Exit: the homebrew loader will start %s again", self);
	else nxhal_trace("Exit: returning to the homebrew menu");
	return rc;
}
