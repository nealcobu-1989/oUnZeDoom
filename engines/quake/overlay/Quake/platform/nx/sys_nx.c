/*
Copyright (C) 1996-2001 Id Software, Inc.
Copyright (C) 2002-2005 John Fitzgibbons and others
Copyright (C) 2007-2008 Kristian Duske
Copyright (C) 2010-2014 QuakeSpasm developers
Copyright (C) 2026 oUnZe contributors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.
*/
// sys_nx.c -- system layer for Switch 2 and Switch. Based on vkQuake's platform/sys_sdl_unix.c and linux.c:
// the same file and directory functions (newlib), no store detection (the data is on the SD card), no stack
// traces (crash.txt from nx_hal.c takes their place), and the exit path the console needs (every thread joined).

#include "core/arch_def.h"
#include "quakedef.h"
#include "platform/steam.h"

#include <sys/types.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include <switch.h>

#include "platform/nx/nx_hal.h"

qboolean isDedicated;

__attribute__ ((noreturn)) void NX_Leave (int code); // main_nx.c

qboolean Sys_SameFile (FILE *a, FILE *b)
{
	struct stat ainfo, binfo;
	if (fstat (fileno (a), &ainfo) || fstat (fileno (b), &binfo))
		return false;
	return ainfo.st_dev == binfo.st_dev && ainfo.st_ino == binfo.st_ino && ainfo.st_size == binfo.st_size;
}

static double counter_freq;

int Sys_fseek (FILE *file, qfileofs_t ofs, int origin)
{
	return fseeko (file, (off_t)ofs, origin);
}

qfileofs_t Sys_ftell (FILE *file)
{
	return (qfileofs_t)ftello (file);
}

int Sys_FileType (const char *path)
{
	struct stat st;

	if (stat (path, &st) != 0)
		return FS_ENT_NONE;
	if (S_ISDIR (st.st_mode))
		return FS_ENT_DIRECTORY;
	if (S_ISREG (st.st_mode))
		return FS_ENT_FILE;

	return FS_ENT_NONE;
}

FILE *Sys_fopen (const char *path, const char *mode)
{
	if (strchr (mode, 'w'))
	{
		// create the folders on the way ("sdmc:/" is the root and is never created)
		char dir[MAX_OSPATH];
		q_strlcpy (dir, path, sizeof (dir));
		const char *start = strstr (dir, ":/");
		for (int i = start ? (int)(start - dir) + 2 : 1; dir[i]; i++)
		{
			if (dir[i] != '/')
				continue;
			dir[i] = '\0';
			if (mkdir (dir, 0777) != 0 && errno != EEXIST)
			{
				struct stat st;
				if (stat (dir, &st) != 0 || !S_ISDIR (st.st_mode))
					return NULL;
			}
			dir[i] = '/';
		}
	}

	return fopen (path, mode);
}

int Sys_remove (const char *path)
{
	return remove (path);
}

int Sys_rename (const char *from, const char *to)
{
	return rename (from, to);
}

qboolean Sys_Explore (const char *path)
{
	(void)path;
	return false;
}

/*
==============================================================================
STORE INSTALL LOCATIONS: none on the console
==============================================================================
*/

qboolean Sys_GetSteamDir (char *path, size_t pathsize)
{
	return false;
}

qboolean Sys_GetSteamAPILibraryPath (char *path, size_t pathsize, const steamgame_t *game)
{
	return false;
}

qboolean Sys_GetNightdiveUserDir (char *path, size_t pathsize, const char *steamlibrary)
{
	return false;
}

qboolean Sys_GetGOGQuakeDir (char *path, size_t pathsize)
{
	return false;
}

qboolean Sys_GetGOGQuakeEnhancedDir (char *path, size_t pathsize)
{
	return false;
}

qboolean Sys_GetEGSManifestDir (char *path, size_t pathsize)
{
	return false;
}

const char *Sys_GetEGSLauncherData (void)
{
	return NULL;
}

/*
==============================================================================
DIRECTORY ENUMERATION (from Ironwail, via vkQuake's sys_sdl_unix.c)
==============================================================================
*/

typedef struct nxfindfile_s
{
	findfile_t	   base;
	char		   dir[MAX_OSPATH];
	DIR			  *handle;
	struct dirent *data;
	char		   filter[8];
} nxfindfile_t;

static qboolean Sys_FindDataIsDirectory (const nxfindfile_t *find)
{
	struct stat st;
	char		filepath[MAX_OSPATH];

	if (find->data->d_type == DT_DIR)
		return true;
	if (find->data->d_type != DT_UNKNOWN && find->data->d_type != DT_LNK)
		return false;
	if ((size_t)q_snprintf (filepath, sizeof (filepath), "%s/%s", find->dir, find->data->d_name) >= sizeof (filepath))
		return false;
	return stat (filepath, &st) == 0 && S_ISDIR (st.st_mode);
}

static void Sys_FillFindData (nxfindfile_t *find)
{
	q_strlcpy (find->base.name, find->data->d_name, sizeof (find->base.name));
	find->base.attribs = 0;
	if (Sys_FindDataIsDirectory (find))
		find->base.attribs |= FA_DIRECTORY;
}

static struct dirent *readdir_filtered (DIR *handle, const char *ext)
{
	while (1)
	{
		struct dirent *data = readdir (handle);
		if (!data || ext[0] == '*' || !q_strcasecmp (ext, COM_FileGetExtension (data->d_name)))
			return data;
	}
	return NULL;
}

findfile_t *Sys_FindFirst (const char *dir, const char *ext)
{
	nxfindfile_t  *ret;
	DIR			  *handle;
	struct dirent *data;

	if (!ext)
		ext = "*";
	else if (*ext == '.')
		++ext;

	if (strlen (ext) >= countof (ret->filter))
		Sys_Error ("Sys_FindFirst: extension too long '%s'", ext);

	handle = opendir (dir);
	if (!handle)
		return NULL;

	data = readdir_filtered (handle, ext);
	if (!data)
	{
		closedir (handle);
		return NULL;
	}

	ret = (nxfindfile_t *)Mem_Alloc (sizeof (nxfindfile_t));
	if (q_strlcpy (ret->dir, dir, sizeof (ret->dir)) >= sizeof (ret->dir))
		Sys_Error ("Sys_FindFirst: directory too long '%s'", dir);
	ret->handle = handle;
	ret->data = data;
	q_strlcpy (ret->filter, ext, sizeof (ret->filter));
	Sys_FillFindData (ret);

	return (findfile_t *)ret;
}

findfile_t *Sys_FindNext (findfile_t *find)
{
	nxfindfile_t *nfind = (nxfindfile_t *)find;
	nfind->data = readdir_filtered (nfind->handle, nfind->filter);
	if (!nfind->data)
	{
		Sys_FindClose (find);
		return NULL;
	}
	Sys_FillFindData (nfind);
	return find;
}

void Sys_FindClose (findfile_t *find)
{
	if (find)
	{
		nxfindfile_t *nfind = (nxfindfile_t *)find;
		closedir (nfind->handle);
		Mem_Free (nfind);
	}
}

qboolean Sys_IsStartedFromMapEditor (void)
{
	return false;
}

void Sys_Init (void)
{
	Sys_FileInit ();
	// host_parms->basedir is the data folder the launcher chose (main_nx.c); saves and configs go there too.
	host_parms->userdir = host_parms->basedir;
	counter_freq = (double)SDL_GetPerformanceFrequency ();
}

void Sys_mkdir (const char *path)
{
	int rc = mkdir (path, 0777);
	if (rc != 0 && errno == EEXIST)
	{
		struct stat st;
		if (stat (path, &st) == 0 && S_ISDIR (st.st_mode))
			rc = 0;
	}
	if (rc != 0)
	{
		rc = errno;
		Sys_Error ("Unable to create directory %s: %s", path, strerror (rc));
	}
}

static const char errortxt1[] = "\nERROR-OUT BEGIN\n\n";
static const char errortxt2[] = "\nQUAKE ERROR: ";

void Sys_Error (const char *error, ...)
{
	static int in_error;
	const qboolean worker = Tasks_IsWorker ();
	if (!worker)
		host_parms->errstate++;

	va_list argptr;
	va_start (argptr, error);
	char text[2048];
	q_vsnprintf (text, sizeof (text), error, argptr);
	va_end (argptr);

	fputs (errortxt1, stdout);
	if (!worker && !in_error++)
	{
		PR_SwitchQCVM (NULL);
		Host_Shutdown ();
	}
	fputs (errortxt2, stdout);
	Sys_Printf ("%s\n\n", text);
	fflush (stdout);

	nxhal_trace ("Exit: Sys_Error: %s", text);
	nxhal_show_error (text);
	// A worker cannot shut the others down; the main thread may be anywhere. nxhal_leave ends the whole process when
	// threads are left (here: the task workers), which is the safe way back to the homebrew menu.
	NX_Leave (1);
}

void Sys_Printf (const char *fmt, ...)
{
	va_list argptr;

	va_start (argptr, fmt);
	vprintf (fmt, argptr);
	va_end (argptr);
}

void Sys_Quit (void)
{
	nxhal_trace ("Exit: Sys_Quit");
	Host_Shutdown ();
	nxhal_trace ("Exit: Host_Shutdown done");
	NX_Leave (0);
}

double Sys_DoubleTime (void)
{
	return (double)SDL_GetPerformanceCounter () / counter_freq;
}

const char *Sys_ConsoleInput (void)
{
	return NULL;
}

void Sys_Sleep (unsigned long msecs)
{
	SDL_Delay (msecs);
}

void Sys_SendKeyEvents (void)
{
	IN_Commands (); // ericw -- allow joysticks to add keys so they can be used to confirm SCR_ModalMessage
	IN_SendKeyEvents ();
}

/*
==============================================================================
CORES

The program may run on the cores in its process's core mask (three on Switch, more on Switch 2). Task workers are
numbered from 0; worker n goes to the n-th allowed core, so the workers spread over all of them (the main thread
shares the first one with worker 0).
==============================================================================
*/

static int nx_cores[8];
static int nx_num_cores;

static void NX_ReadCores (void)
{
	if (nx_num_cores)
		return;
	u64 mask = 0;
	if (R_FAILED (svcGetInfo (&mask, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0)) || !mask)
		mask = 0x7;
	for (int c = 0; c < 8; c++)
		if (mask & (1ull << c))
			nx_cores[nx_num_cores++] = c;
	nxhal_log ("CPU: core mask 0x%llx, %d core(s) for task workers\n", (unsigned long long)mask, nx_num_cores);
}

int NX_TaskWorkers (void)
{
	NX_ReadCores ();
	return nx_num_cores;
}

bool Sys_PinCurrentThread (int core_index)
{
	NX_ReadCores ();
	const int core = nx_cores[core_index % nx_num_cores];
	return R_SUCCEEDED (svcSetThreadCoreMask (CUR_THREAD_HANDLE, core, 1u << core));
}

const char *Sys_StackTrace (void)
{
	char *out = Mem_Alloc (64);
	q_strlcpy (out, "(no stack trace on the console)\n", 64);
	return out;
}

bool Sys_IsInDebugger (void)
{
	return false;
}

void Sys_DebugBreak (void) {}

/*
==============================================================================
PL_* (platform/linux.c on the PC)
==============================================================================
*/

void PL_SetWindowIcon (void) {}

void PL_VID_Shutdown (void) {}

char *PL_GetClipboardData (void)
{
	return NULL;
}

void PL_ErrorDialog (const char *errorMsg)
{
	nxhal_show_error (errorMsg);
}

/*
==============================================================================
Gyro aiming (input/sdl2.c, "NXPORT gyro"): libnx's motion sensors in SDL's units
==============================================================================
*/

static qboolean nx_gyro_started;

qboolean NX_GyroAvailable (void)
{
	if (!nx_gyro_started)
	{
		nxhal_gyro_init ();
		nx_gyro_started = true;
	}
	return true;
}

qboolean NX_GyroRead (float sample[3])
{
	float yaw, pitch, roll;
	if (!nxhal_read_gyro (&yaw, &pitch, &roll))
		return false;
	sample[0] = DEG2RAD (pitch);
	sample[1] = DEG2RAD (yaw);
	sample[2] = DEG2RAD (roll);
	return true;
}
