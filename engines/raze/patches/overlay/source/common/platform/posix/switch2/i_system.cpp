// Based on Raze's posix/sdl/i_system.cpp and oUnZeDoom's switch2/i_system.cpp.
// Copyright 1999-2016 Randy Heit (Marisa Heit)
// Copyright 2019-2020 Christoph Oelckers
// Copyright 2026 UZDoom for Switch 2 contributors (oUnZeDoom); adapted for oUnZe Raze
// SPDX-License-Identifier: GPL-3.0-or-later
// i_system.cpp - Switch 2 / Switch: system services for Raze without SDL
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "c_cvars.h"
#include "i_interface.h"
#include "i_system.h"
#include "palutil.h"
#include "printf.h"
#include "st_start.h"
#include "v_font.h"
#include "vm.h"
#include "engineerrors.h"
#include "nx_hal.h"

double PerfToSec, PerfToMillisec;
CVAR(Bool, con_printansi, false, CVAR_GLOBALCONFIG|CVAR_ARCHIVE);
CVAR(Bool, con_4bitansi, false, CVAR_GLOBALCONFIG|CVAR_ARCHIVE);

void I_SetIWADInfo()
{
}

extern "C" int I_FileAvailable(const char* filename)
{
	return 0;
}

void I_ShowFatalError(const char *message)
{
	if (CVMAbortException::stacktrace.IsNotEmpty())
		Printf("%s", CVMAbortException::stacktrace.GetChars());
	// The error applet is shown over whatever the window holds. If the Vulkan swapchain still owns the display layer
	// the applet may be hidden behind it; the text is in raze.log either way.
	nxhal_show_error(message);
}

bool PerfAvailable;

void CalculateCPUSpeed()
{
	uint64_t frq;
	asm volatile("mrs %0, cntfrq_el0":"=r"(frq));
	PerfAvailable = true;
	PerfToSec = 1./frq;
	PerfToMillisec = PerfToSec*1000.;
}

void CleanProgressBar()
{
}

void RedrawProgressBar(int CurPos, int MaxPos)
{
}

void I_PrintStr(const char *cp)
{
	// Strip the engine's color codes and write to the log (stdout is sdmc:/switch/raze/raze.log).
	FString printData;
	const char *srcp = cp;
	while (*srcp != 0)
	{
		if (*srcp == 0x1c)
		{
			srcp++;
			const uint8_t* scratch = (const uint8_t*)srcp;
			V_ParseFontColor(scratch, CR_UNTRANSLATED, CR_YELLOW);
			srcp = (const char*)scratch;
		}
		else if (*srcp != 0x1d && *srcp != 0x1e && *srcp != 0x1f)
		{
			printData += *srcp++;
		}
		else
		{
			if (srcp[1] != 0) srcp += 2;
			else break;
		}
	}
	fputs(printData.GetChars(), stdout);
}

// The Switch launcher normally decides the game (-gamegrp). If Raze still finds more than one candidate, the default
// (or the first) is taken: there is no second picker on the console.
int I_PickIWad(WadStuff *wads, int numwads, bool showwin, int defaultiwad, int& autoloadflags, FString &extraArgs)
{
	nxhal_log("I_PickIWad: %d candidates, taking %d\n", numwads, defaultiwad);
	return defaultiwad >= 0 && defaultiwad < numwads ? defaultiwad : 0;
}

static FString s_clipboard;

void I_PutInClipboard(const char *str)
{
	s_clipboard = str;
}

FString I_GetFromClipboard(bool use_primary_selection)
{
	return s_clipboard;
}

FString I_GetCWD()
{
	char buf[1024];
	if (!getcwd(buf, sizeof buf)) return NX_ROOT;
	return buf;
}

bool I_ChDir(const char* path)
{
	return chdir(path) == 0;
}

unsigned int I_MakeRNGSeed()
{
	uint64_t t;
	asm volatile("mrs %0, cntpct_el0":"=r"(t));
	return (unsigned int)(t ^ (t >> 32) ^ (uint64_t)time(NULL));
}

void I_OpenShellFolder(const char* infolder)
{
	Printf("Folder: %s\n", infolder);
}
