/* nx_h2patch.c -- updates data1's paks from the CD's version 1.03 to Raven's 1.11 on the console, with uHexen2's
 * own h2patch (h2patch/h2patch3.c and libs/xdelta3, built into the NRO with main renamed). Its delta files
 * (the .xd3 files of gamecode/patch111/patchdat/data1 in the uHexen2 sources) travel in the NRO's romfs. Steam and GOG copies are
 * 1.11 already and never get here.
 * Copyright (C) 2026  ounze-hexen2 contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 */

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "nx_hal.h"
#include "nx_h2.h"

int h2patch_main (int argc, char **argv);	/* h2patch3.c, built with -Dmain=h2patch_main */

/* h2patch3.c is built with -Daccess=nxh2_access: newlib on the console may not have access(). */
int nxh2_access (const char *path, int mode)
{
	struct stat	st;
	(void) mode;
	return stat (path, &st) == 0 ? 0 : -1;
}

int NX_RunH2Patch (const char *basedir)
{
	char	cwd[512];
	char	arg0[] = "h2patch";
	char	*argv[] = { arg0, NULL };
	int	rc, before, after;

	before = NX_PakVersion (basedir);
	nxhal_log ("h2patch: data1 is version %d before patching\n", before);
	if (!getcwd (cwd, sizeof(cwd)))
		cwd[0] = 0;
	if (chdir (basedir) != 0)
	{
		nxhal_log ("h2patch: cannot enter %s\n", basedir);
		return -1;
	}
	fflush (stdout);
	rc = h2patch_main (1, argv);
	fflush (stdout);
	fflush (stderr);
	if (cwd[0])
		chdir (cwd);
	after = NX_PakVersion (basedir);
	nxhal_log ("h2patch: returned %d, data1 is version %d now\n", rc, after);
	if (rc != 0 || after != 1)
		return -1;
	return before == 1 ? 0 : 2;
}
