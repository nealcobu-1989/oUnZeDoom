// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
struct NXQ2_Launch
{
	int edition = 0;        // NXQ2_RERELEASE or NXQ2_CLASSIC
	std::string game;       // the "game" cvar: a mission pack or a mod; empty for baseq2
	std::string command;    // run once the engine is up ("map base1"); empty opens the game's menu
	int skill = 1;
	bool relaunch = false;  // come back to the launcher after quitting (envSetNextLoad, unproven on Switch 2)
};
// Shows the launcher. Returns false when the player leaves with Minus (or the system closes the program).
bool NXQ2_RunLauncher(NXQ2_Launch &out);
