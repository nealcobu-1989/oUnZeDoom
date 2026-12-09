// Based on UZDoom's posix/sdl/i_system.cpp.
// Copyright 1999-2016 Marisa Heit
// Copyright 2011-2020 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// i_system.cpp - Switch 2 (based on posix/sdl/i_system.cpp)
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
#include "palutil.h"
#include "printf.h"
#include "st_start.h"
#include "v_font.h"
#include "vm.h"
#include "engineerrors.h"
#include "nx_hal.h"

double PerfToSec, PerfToMillisec;
CVAR(String, queryiwad_key, "", CVAR_GLOBALCONFIG | CVAR_ARCHIVE);
CVAR(Bool, con_printansi, false, CVAR_GLOBALCONFIG|CVAR_ARCHIVE);
CVAR(Bool, con_4bitansi, false, CVAR_GLOBALCONFIG|CVAR_ARCHIVE);
EXTERN_CVAR(Bool, longsavemessages)

extern FStartupScreen *StartWindow;

void I_SetIWADInfo()
{
}

extern "C" int I_FileAvailable(const char* filename)
{
	return 0;
}

bool SDL_I_CheckForRestart(void)
{
	return false;
}

void I_ShutdownGraphics();

void I_ShowFatalError(const char *message)
{
	if (CVMAbortException::stacktrace.IsNotEmpty())
	{
		Printf("%s", CVMAbortException::stacktrace.GetChars());
	}
#ifdef __SWITCH2__
	// Only one producer can present to the display layer at a time, and the Vulkan swapchain still
	// holds it: the error screen stayed invisible behind a black or frozen picture. Release Vulkan
	// first (a lost or hung device is torn down without waiting for it). The engine's own shutdown
	// calls I_ShutdownGraphics again later, which then has nothing left to do.
	// From UZDoom NX2 (DidierSardine) / RDoom NX (Renan, Aeon), patch 0070.
	try
	{
		I_ShutdownGraphics();
	}
	catch (...)
	{
	}
#endif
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
	// Strip the engine's color codes and write to the log.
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

bool HoldingQueryKey(const char* key)
{
	return false;
}

bool I_PickIWad(bool showwin, FStartupSelectionInfo& info)
{
	// The Switch launcher already chose the IWAD (-iwad).
	return true;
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
