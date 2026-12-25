// SPDX-License-Identifier: GPL-3.0-or-later
// oUnZeDoom: frame rate stabilizer (see nx_governor.cpp).
// Adapted from UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon), patch 0010.
#pragma once

#include <stdint.h>

// 0 = full detail. Each level trims a little more of the purely visual load (dynamic lights,
// sprite shadows, dynamic light on sprites) while the frame rate is below its target.
extern int nxGovLevel;
constexpr int NXGOV_MAXLEVEL = 6;

// Called once per rendered 3D frame (main view), before the scene is set up.
void NXGovernor_Frame();

// Effective limits for the current level combined with the user's settings (0 = no limit).
int NXGov_LightMax(int preset);
double NXGov_LightDist(double preset);
double NXGov_ShadowDist(double preset);
// false at the higher levels: sprites are not lit by dynamic lights
bool NXGov_SpriteLights();

// Time spent waiting for the GPU, the display or the frame limiter counts as idle time, so the
// stabilizer can tell a frame that was late from one that only waited for vsync.
void NXGov_AddWait(uint64_t ns);
struct NXGovWaitScope
{
	uint64_t t0;
	NXGovWaitScope();
	~NXGovWaitScope();
};
