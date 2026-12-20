// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_launcher.h - the front end shown before the game: data check, game folder (original campaign or a mod), frame
// rate, resolution, gyro, language and logging. Its settings live in sdmc:/switch/rtcw/launcher.cfg.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct nx_launch_opts
{
	char game[64];      // "" = the original campaign (main/), else a mod folder next to main/
	int fps;            // 0 = 60, 1 = 40 (30 on a 60 Hz screen), 2 = 30
	int res;            // 0 = 1080p, 1 = 900p, 2 = 720p
	int gyro;           // 0 off, 1 on
	int gyro_sens;      // 1..20, tenths: 10 = 1.0
	int gyro_invert;    // 0/1, up/down
	int stick_sens;     // 1..20, tenths: 10 = 1.0 (the right stick's turn speed, j_yaw / j_pitch)
	int lang;           // NXL_AUTO or NXL_*
	int log;            // 0 off, 1 normal, 2 detailed
} nx_launch_opts;

void nxlauncher_defaults(nx_launch_opts *o);
void nxlauncher_load(nx_launch_opts *o);
void nxlauncher_save(const nx_launch_opts *o);
// Shows the launcher. Returns 1 to start the game with *o, 0 to leave.
int nxlauncher_run(nx_launch_opts *o);
// The game's data files in main/: 1 when the four needed ones are there.
int nxlauncher_data_ok(void);

#ifdef __cplusplus
}
#endif
