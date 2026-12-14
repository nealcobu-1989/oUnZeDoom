// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// hl_launcher.h - the Half-Life launcher for Switch 2 (games on the SD card, options, eleven languages).
#pragma once
#include <string>
#include <vector>
// Reads profiles/_launcher.txt and sets the language. Called once at startup.
void HL_LoadSettings();
// Shows the launcher. Returns false when the player quits; args receives the engine's arguments (-game ...).
bool HL_RunLauncher(std::vector<std::string> &args);
// Adds the options (renderer, frame limit, gyro, game text language) to the engine's arguments.
void HL_ApplySettings(std::vector<std::string> &args);
// Play time around Host_Main, kept per game in profiles/_playtime.txt.
void HL_SessionStart();
void HL_SessionEnd();
