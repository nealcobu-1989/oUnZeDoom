// SPDX-License-Identifier: GPL-3.0-or-later
// oUnZeDoom: dynamic light budget (see nx_lights.cpp).
// Adapted from UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon), patch 0010.
#pragma once

#include "a_dynlight.h"

extern int nxLightFrame;		// frame stamp of the current selection
extern bool nxLightBudget;		// the budget is active this frame

// true = the light may be used this frame
inline bool NXLightAllowed(const FDynamicLight *light)
{
	return !nxLightBudget || light->nxFrame == nxLightFrame;
}

// brightness multiplier of an allowed light (fades in and out at the budget's edges)
inline float NXLightFade(const FDynamicLight *light)
{
	return nxLightBudget ? light->nxFade : 1.f;
}

struct FLevelLocals;
void NXLights_Select(FLevelLocals *Level, const DVector3 &viewpos);
