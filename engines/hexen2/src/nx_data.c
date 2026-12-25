/* nx_data.c -- puts the player's game files in the layout the engine expects, and tells which version they are.
 *
 * - File names in data1/ and portals/ (and their music/) become lower case: copies from a CD or Windows may have
 *   PAK0.PAK, the engine asks for pak0.pak, and the SD card's file system tells them apart.
 * - The GOG edition keeps its CD tracks in a "music" folder next to data1: it is moved into data1/music once, where
 *   the engine looks for music/trackNN.ogg.
 * - A config.cfg from a PC binds nothing a controller has: it is put aside as config_pc.cfg, once.
 * LowercaseNames and the config check come from nx_data.c of HeXen2NX (github.com/hazevauks/HeXen2NX).
 * Copyright (C) 2026  HeXen2NX contributors
 * Copyright (C) 2026  ounze-hexen2 contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 */

#include <ctype.h>
#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "nx_hal.h"
#include "nx_h2.h"

#define PATH_SIZE	512
#define NAME_SIZE	64
#define MAX_RENAMES	64

static bool IsDirectory (const char *path)
{
	struct stat	st;
	return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static long FileSize (const char *path)
{
	struct stat	st;
	return (stat(path, &st) == 0 && S_ISREG(st.st_mode)) ? (long) st.st_size : -1;
}

/* Lowercases the names of the files in a directory, not of what is below it. */
static void LowercaseNames (const char *dirpath)
{
	/* Renaming as the directory is read may skip entries: names first. */
	static char	names[MAX_RENAMES][NAME_SIZE];
	char		from[PATH_SIZE], to[PATH_SIZE];
	DIR		*dir = opendir(dirpath);
	struct dirent	*ent;
	int		count = 0, i;

	if (!dir)
		return;

	while (count < MAX_RENAMES && (ent = readdir(dir)) != NULL)
	{
		const char	*c;

		for (c = ent->d_name; *c; c++)
		{
			if (isupper((unsigned char) *c))
				break;
		}
		if (*c && strlen(ent->d_name) < NAME_SIZE)
			strcpy(names[count++], ent->d_name);
	}

	closedir(dir);

	for (i = 0; i < count; i++)
	{
		char	*c;

		snprintf(from, sizeof(from), "%s/%s", dirpath, names[i]);
		for (c = names[i]; *c; c++)
			*c = (char) tolower((unsigned char) *c);
		snprintf(to, sizeof(to), "%s/%s", dirpath, names[i]);
		if (rename(from, to) == 0)
			nxhal_log("Data: %s -> lower case\n", from);
	}
}

static bool ConfigIsOurs (const char *path)
{
	char	line[128];
	bool	ours = false;
	FILE	*f = fopen(path, "r");

	if (!f)
		return true;	/* nothing to move out of the way */

	/* Only what this port's bindings write has these. */
	while (!ours && fgets(line, sizeof(line), f))
		ours = (strstr(line, "BUTTON_") != NULL);

	fclose(f);
	return ours;
}

void NX_PrepareGameData (const char *basedir)
{
	static const char *const dirs[] = { "data1", "portals" };
	char	path[PATH_SIZE], to[PATH_SIZE];
	size_t	i;

	for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++)
	{
		snprintf(path, sizeof(path), "%s/%s", basedir, dirs[i]);
		if (!IsDirectory(path))
			continue;
		LowercaseNames(path);
		snprintf(path, sizeof(path), "%s/%s/music", basedir, dirs[i]);
		LowercaseNames(path);

		snprintf(path, sizeof(path), "%s/%s/config.cfg", basedir, dirs[i]);
		if (!ConfigIsOurs(path))
		{
			snprintf(to, sizeof(to), "%s/%s/config_pc.cfg", basedir, dirs[i]);
			if (rename(path, to) == 0)
				nxhal_log("Data: a PC config.cfg was put aside as %s\n", to);
		}
	}

	/* GOG: <game>/music/trackNN.ogg -> data1/music/ */
	snprintf(path, sizeof(path), "%s/music", basedir);
	snprintf(to, sizeof(to), "%s/data1/music", basedir);
	if (IsDirectory(path) && !IsDirectory(to) && IsDirectory(basedir) && rename(path, to) == 0)
		nxhal_log("Data: moved %s to %s\n", path, to);
	LowercaseNames(to);

	nxhal_log("Data: data1 paks: %s\n", NX_PakVersion(basedir) == 1 ? "version 1.11" :
		NX_PakVersion(basedir) == 2 ? "version 1.03 (needs the 1.11 patch)" :
		NX_PakVersion(basedir) == 0 ? "missing" : "unknown version");
}

/* Sizes from uHexen2's h2patch (h2patch3.c) and docs/README. */
int NX_PakVersion (const char *basedir)
{
	char	path[PATH_SIZE];
	long	s0, s1;

	snprintf(path, sizeof(path), "%s/data1/pak0.pak", basedir);
	s0 = FileSize(path);
	snprintf(path, sizeof(path), "%s/data1/pak1.pak", basedir);
	s1 = FileSize(path);
	if (s0 < 0 || s1 < 0)
		return 0;
	if (s0 == 22704056 && s1 == 75601170)
		return 1;	/* retail 1.11 (Steam, GOG, patched CD) */
	if ((s0 == 21714275 && (s1 == 76958474 || s1 == 75601170)) || (s0 == 22704056 && s1 == 76958474))
		return 2;	/* CD 1.03, or half-patched */
	return 3;
}
