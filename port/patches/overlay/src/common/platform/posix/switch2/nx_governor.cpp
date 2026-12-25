// SPDX-License-Identifier: GPL-3.0-or-later
//==========================================================================
//
// Frame rate stabilizer (oUnZeDoom)
//
// Adapted from UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon), patch 0010
// ("Switch: steadier frame rate in scenes with lots of fire, torches and effects").
//
// Scenes with lots of fire, torches and effects cost CPU time on every wall,
// flat and sprite the lights touch. Instead of letting the frame rate drop,
// this watches the frame times and, while frames miss the target
// (nx_stabilizer = target FPS, 0 = off), trims purely visual load step by step:
//   - fewer dynamic lights (the nearest ones stay, the others fade out),
//   - sprite shadows reach less far,
//   - at the higher levels, sprites are no longer lit by dynamic lights.
// Nothing that affects the game (actors, collisions, damage, scripts) changes.
// When there is time to spare again, detail comes back slowly.
//
// Defaults: Switch 1 aims for 30 FPS (it only trims when frames drop below
// that); Switch 2 is off. nx_stabilizer_debug 1 prints every level change.
//
//==========================================================================

#include "nx_governor.h"
#include "c_cvars.h"
#include "printf.h"
#include "i_time.h"
#include <algorithm>

#if defined(__SWITCH__) && !defined(__SWITCH2__)
CVAR(Int, nx_stabilizer, 30, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)	// target FPS, 0 = off
#else
CVAR(Int, nx_stabilizer, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)	// target FPS, 0 = off
#endif
CVAR(Bool, nx_stabilizer_debug, false, 0)

int nxGovLevel = 0;

static uint64_t waitNs = 0;		// waits since the previous frame
static uint64_t lastFrame = 0;

static double hist[8];
static int nhist = 0, histpos = 0;
static int hold = 0;			// frames before the next change
static int good = 0;			// frames in a row with plenty of time to spare
static int lowerDelay = 105;	// good frames needed before detail comes back (grows when it had to go down again right away)
static int sinceRaise = 0;
static int sinceLower = 1000;

static const int	lightMaxT[NXGOV_MAXLEVEL + 1] = { 0, 24, 16, 10, 6, 4, 2 };
static const double	lightDistT[NXGOV_MAXLEVEL + 1] = { 0, 3000, 2400, 1800, 1400, 1000, 700 };
static const double	shadowT[NXGOV_MAXLEVEL + 1] = { 1, 1, 0.75, 0.5, 0.35, 0.2, 0 };

// "0 = no limit" values: the stricter of both
template<class T> static T Tighter(T preset, T table)
{
	if (preset <= 0) return table;
	if (table <= 0) return preset;
	return std::min(preset, table);
}

int NXGov_LightMax(int preset) { return Tighter(preset, lightMaxT[nxGovLevel]); }
double NXGov_LightDist(double preset) { return Tighter(preset, lightDistT[nxGovLevel]); }
double NXGov_ShadowDist(double preset) { return preset * shadowT[nxGovLevel]; }
bool NXGov_SpriteLights() { return nxGovLevel < 4; }

void NXGov_AddWait(uint64_t ns) { waitNs += ns; }
NXGovWaitScope::NXGovWaitScope() : t0(I_nsTime()) {}
NXGovWaitScope::~NXGovWaitScope() { waitNs += I_nsTime() - t0; }

static void SetLevel(int level, const char *why, double value)
{
	if (level == nxGovLevel) return;
	if (nx_stabilizer_debug) Printf("stabilizer: level %d -> %d (%s %.1f ms)\n", nxGovLevel, level, why, value);
	nxGovLevel = level;
}

static void Decide(double frame_ms, double waits_ms)
{
	const int fps = nx_stabilizer;
	if (fps <= 0)
	{
		nxGovLevel = 0;
		nhist = 0;
		return;
	}
	if (frame_ms <= 0 || frame_ms > 1000)
	{
		// first frame, loading, a pause or a menu without the 3D view: no decisions, start over
		nhist = 0;
		good = 0;
		hold = std::max(hold, 10);
		return;
	}
	const double target = 1000.0 / std::clamp(fps, 10, 240);

	hist[histpos] = frame_ms;
	histpos = (histpos + 1) & 7;
	if (nhist < 8) nhist++;
	if (hold > 0) hold--;
	sinceRaise++;
	sinceLower++;
	if (sinceRaise > 900) lowerDelay = 105;	// calm for a while: back to the normal pace

	if (nhist >= 6 && hold == 0 && nxGovLevel < NXGOV_MAXLEVEL)
	{
		// sustained: the median of the last 6 frames misses the target
		double last6[6];
		for (int i = 0; i < 6; i++) last6[i] = hist[(histpos + 7 - i) & 7];
		std::nth_element(last6, last6 + 3, last6 + 6);
		const double median = last6[3];
		// or at least 2 of the last 4 frames were clearly late
		int late = 0;
		for (int i = 0; i < 4; i++) if (hist[(histpos + 7 - i) & 7] > target * 1.35) late++;

		if (median > target * 1.10 || late >= 2)
		{
			// detail came back only a moment ago and it's too much again: wait longer next time
			if (sinceLower < 60) lowerDelay = std::min(lowerDelay * 2, 600);
			SetLevel(nxGovLevel + 1, late >= 2 ? "late frames" : "median", median);
			hold = 6;	// give the change a few frames to show
			good = 0;
			sinceRaise = 0;
			return;
		}
	}

	// plenty of time to spare (the frame was on time and less than ~2/3 of it was actual work)
	const double work = frame_ms - waits_ms;
	if (frame_ms <= target * 1.03 && work <= target * 0.62) good++;
	else good = 0;

	if (good >= lowerDelay && nxGovLevel > 0 && hold == 0)
	{
		SetLevel(nxGovLevel - 1, "spare time", work);
		good = 0;
		sinceLower = 0;
		hold = 30;
	}
}

void NXGovernor_Frame()
{
	const uint64_t now = I_nsTime();
	const double frame_ms = lastFrame ? double(now - lastFrame) / 1e6 : 0.0;
	const double waits_ms = double(waitNs) / 1e6;
	lastFrame = now;
	waitNs = 0;
	Decide(frame_ms, std::min(waits_ms, frame_ms));
}
