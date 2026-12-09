// Based on UZDoom's posix/unix/i_specialpaths.cpp.
// Copyright 2013-2016 Marisa Heit
// Copyright 2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// i_specialpaths.cpp - Switch 2: everything lives in sdmc:/switch/uzdoom/
#include <sys/stat.h>
#include <sys/types.h>
#include <stdlib.h>

#include "cmdlib.h"
#include "engineerrors.h"
#include "printf.h"
#include "version.h"
#include "zstring.h"
#include "i_specialpaths.h"
#include "nx_hal.h"

extern bool netgame;

const char *GetConfigPath() { return NX_ROOT "config"; }
const char *GetCachePath() { return NX_ROOT "cache"; }
const char *GetDataPath() { return NX_ROOT; }

FString GetUserFile(const char *file)
{
	FString path = NX_ROOT "config/";
	CreatePath(path.GetChars());
	path += file;
	return path;
}

FString M_GetAppDataPath(bool create)
{
	FString path = NX_ROOT "data";
	if (create) CreatePath(path.GetChars());
	return path;
}

FString M_GetCachePath(bool create, FString ns)
{
	FString path = NX_ROOT "cache/" + ns;
	if (create) CreatePath(path.GetChars());
	return path;
}

FString M_GetAutoexecPath()
{
	return GetUserFile("autoexec.cfg");
}

FString M_GetConfigPath(bool for_reading)
{
	return GetUserFile(GAMENAMELOWERCASE ".ini");
}

FString M_GetDocumentsPath()
{
	return NX_ROOT;
}

FString M_GetScreenshotsPath()
{
	return NX_ROOT "screenshots";
}

FString M_GetSavegamesPath()
{
	if (netgame)
		return NX_ROOT "saves/netgame/";
	return NX_ROOT "saves/";
}

FString M_GetDemoPath()
{
	return NX_ROOT "demos/";
}

FString M_GetNormalizedPath(const char *path)
{
	return path;
}
