// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <vector>
// Shows the UZDoom launcher for Switch 2. Returns false if the user exits.
// args receives the engine's arguments (without argv[0]).
bool NX_RunLauncher(std::vector<std::string> &args);
// Adds the time since launch to the profile's play time. Called when the engine exits.
void NX_LauncherEndSession();
