/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.
Copyright (C) 2026 oUnZe contributors (Switch and Switch 2 port)

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
// sys_switch.c - iortcw's sys_unix.c for the Nintendo Switch 2 (libounce) and Switch (libnx).
// Based on iortcw's code/sys/sys_unix.c: the same functions, without the parts a console has no use for (processes,
// FIFOs, terminal, dialogs through zenity). Errors go to the system's error screen and to the log on the SD card.

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "sys_local.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <errno.h>
#include <stdio.h>
#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
#include <fenv.h>
#include <time.h>

#include "../switch/nx_hal.h"

qboolean stdinIsATTY = qfalse;

// The program's folder on the SD card: game data in main/ (and mod folders), configs and saves there too.
static char homePath[ MAX_OSPATH ] = NX_ROOT_NOSLASH;

#ifndef STANDALONE
static char steamPath[ MAX_OSPATH ] = { 0 };
static char gogPath[ MAX_OSPATH ] = { 0 };
char *Sys_SteamPath( void ) { return steamPath; }
char *Sys_GogPath( void ) { return gogPath; }
#endif

char *Sys_DefaultHomePath( void )
{
	return homePath;
}

// Milliseconds since the first call, from the system tick (gettimeofday follows the console's clock, which the
// player can change while the game runs).
int Sys_Milliseconds( void )
{
	static uint64_t base;
	uint64_t now = nxhal_ticks_ms();
	if ( !base )
		base = now ? now : 1;
	return (int)( now - base );
}

qboolean Sys_RandomBytes( byte *string, int len )
{
	return nxhal_random_bytes( string, len ) ? qtrue : qfalse;
}

char *Sys_GetCurrentUser( void )
{
	return "player";
}

qboolean Sys_LowPhysicalMemory( void )
{
	return qfalse;
}

const char *Sys_Basename( char *path )
{
	char *p = strrchr( path, '/' );
	return p ? p + 1 : path;
}

const char *Sys_Dirname( char *path )
{
	static char dir[ MAX_OSPATH ];
	char *p;
	Q_strncpyz( dir, path, sizeof( dir ) );
	p = strrchr( dir, '/' );
	if ( !p )
		return ".";
	if ( p == dir || p[-1] == ':' )   // "sdmc:/x" -> "sdmc:/"
		p[1] = 0;
	else
		*p = 0;
	return dir;
}

FILE *Sys_FOpen( const char *ospath, const char *mode )
{
	struct stat buf;
	if ( !stat( ospath, &buf ) && S_ISDIR( buf.st_mode ) )
		return NULL;
	return fopen( ospath, mode );
}

qboolean Sys_Mkdir( const char *path )
{
	int result = mkdir( path, 0777 );
	if ( result != 0 )
		return errno == EEXIST;
	return qtrue;
}

FILE *Sys_Mkfifo( const char *ospath )
{
	(void)ospath;
	return NULL;
}

char *Sys_Cwd( void )
{
	static char cwd[ MAX_OSPATH ];
	char *result = getcwd( cwd, sizeof( cwd ) - 1 );
	if ( result != cwd )
		Q_strncpyz( cwd, homePath, sizeof( cwd ) );
	cwd[ MAX_OSPATH - 1 ] = 0;
	return cwd;
}

/*
==============================================================

DIRECTORY SCANNING (as in sys_unix.c)

==============================================================
*/

#define MAX_FOUND_FILES 0x1000

void Sys_ListFilteredFiles( const char *basedir, char *subdirs, char *filter, char **list, int *numfiles )
{
	char          search[MAX_OSPATH], newsubdirs[MAX_OSPATH];
	char          filename[MAX_OSPATH];
	DIR           *fdir;
	struct dirent *d;
	struct stat   st;

	if ( *numfiles >= MAX_FOUND_FILES - 1 )
		return;
	if ( basedir[0] == '\0' )
		return;

	if ( strlen( subdirs ) )
		Com_sprintf( search, sizeof( search ), "%s/%s", basedir, subdirs );
	else
		Com_sprintf( search, sizeof( search ), "%s", basedir );

	if ( ( fdir = opendir( search ) ) == NULL )
		return;

	while ( ( d = readdir( fdir ) ) != NULL ) {
		Com_sprintf( filename, sizeof( filename ), "%s/%s", search, d->d_name );
		if ( stat( filename, &st ) == -1 )
			continue;

		if ( S_ISDIR( st.st_mode ) ) {
			if ( Q_stricmp( d->d_name, "." ) && Q_stricmp( d->d_name, ".." ) ) {
				if ( strlen( subdirs ) )
					Com_sprintf( newsubdirs, sizeof( newsubdirs ), "%s/%s", subdirs, d->d_name );
				else
					Com_sprintf( newsubdirs, sizeof( newsubdirs ), "%s", d->d_name );
				Sys_ListFilteredFiles( basedir, newsubdirs, filter, list, numfiles );
			}
		}
		if ( *numfiles >= MAX_FOUND_FILES - 1 )
			break;
		Com_sprintf( filename, sizeof( filename ), "%s/%s", subdirs, d->d_name );
		if ( !Com_FilterPath( filter, filename, qfalse ) )
			continue;
		list[ *numfiles ] = CopyString( filename );
		( *numfiles )++;
	}

	closedir( fdir );
}

char **Sys_ListFiles( const char *directory, const char *extension, char *filter, int *numfiles, qboolean wantsubs )
{
	struct dirent *d;
	DIR           *fdir;
	qboolean      dironly = wantsubs;
	char          search[MAX_OSPATH];
	int           nfiles;
	char          **listCopy;
	char          *list[MAX_FOUND_FILES];
	int           i;
	struct stat   st;
	int           extLen;

	if ( filter ) {
		nfiles = 0;
		Sys_ListFilteredFiles( directory, "", filter, list, &nfiles );

		list[ nfiles ] = NULL;
		*numfiles = nfiles;

		if ( !nfiles )
			return NULL;

		listCopy = Z_Malloc( ( nfiles + 1 ) * sizeof( *listCopy ) );
		for ( i = 0 ; i < nfiles ; i++ )
			listCopy[i] = list[i];
		listCopy[i] = NULL;
		return listCopy;
	}

	if ( directory[0] == '\0' ) {
		*numfiles = 0;
		return NULL;
	}

	if ( !extension )
		extension = "";

	if ( extension[0] == '/' && extension[1] == 0 ) {
		extension = "";
		dironly = qtrue;
	}

	extLen = strlen( extension );
	nfiles = 0;

	if ( ( fdir = opendir( directory ) ) == NULL ) {
		*numfiles = 0;
		return NULL;
	}

	while ( ( d = readdir( fdir ) ) != NULL ) {
		Com_sprintf( search, sizeof( search ), "%s/%s", directory, d->d_name );
		if ( stat( search, &st ) == -1 )
			continue;
		if ( ( dironly && !S_ISDIR( st.st_mode ) ) || ( !dironly && S_ISDIR( st.st_mode ) ) )
			continue;

		if ( *extension ) {
			if ( strlen( d->d_name ) < extLen ||
				Q_stricmp( d->d_name + strlen( d->d_name ) - extLen, extension ) )
				continue;
		}

		if ( nfiles == MAX_FOUND_FILES - 1 )
			break;
		list[ nfiles ] = CopyString( d->d_name );
		nfiles++;
	}

	list[ nfiles ] = NULL;
	closedir( fdir );

	*numfiles = nfiles;
	if ( !nfiles )
		return NULL;

	listCopy = Z_Malloc( ( nfiles + 1 ) * sizeof( *listCopy ) );
	for ( i = 0 ; i < nfiles ; i++ )
		listCopy[i] = list[i];
	listCopy[i] = NULL;
	return listCopy;
}

void Sys_FreeFileList( char **list )
{
	int i;
	if ( !list )
		return;
	for ( i = 0 ; list[i] ; i++ )
		Z_Free( list[i] );
	Z_Free( list );
}

void Sys_Sleep( int msec )
{
	if ( msec == 0 )
		return;
	if ( msec < 0 )
		msec = 10;
	nxhal_sleep_ms( msec );
}

// A fatal error: the text goes to the log and to crashlog.txt beside the configs, then the system's error screen.
void Sys_ErrorDialog( const char *error )
{
	char buffer[ 1024 ];
	unsigned int size;
	int f;
	const char *homepath = Cvar_VariableString( "fs_homepath" );
	const char *gamedir = Cvar_VariableString( "fs_game" );
	char *ospath;

	Sys_Print( va( "%s\n", error ) );

	if ( homepath[0] ) {
		ospath = FS_BuildOSPath( homepath, gamedir, "crashlog.txt" );
		f = open( ospath, O_CREAT | O_TRUNC | O_WRONLY, 0666 );
		if ( f != -1 ) {
			while ( ( size = CON_LogRead( buffer, sizeof( buffer ) ) ) > 0 ) {
				if ( write( f, buffer, size ) != size )
					break;
			}
			close( f );
		}
	}

	nxhal_show_error( error );
}

dialogResult_t Sys_Dialog( dialogType_t type, const char *message, const char *title )
{
	nxhal_log( "Dialog (%s): %s\n", title, message );
	if ( type == DT_ERROR )
		nxhal_show_error( message );
	// Questions are answered no: the only one the engine asks is, after a crash, whether to start with "safe" video
	// settings (640x480 in a window), which the console's screen does not need.
	return type == DT_YES_NO ? DR_NO : DR_OK;
}

void Sys_GLimpSafeInit( void )
{
}

void Sys_GLimpInit( void )
{
}

static void Sys_SetFloatEnv( void )
{
	fesetround( FE_TONEAREST );
}

void Sys_PlatformInit( void )
{
	Sys_SetFloatEnv();
	stdinIsATTY = qfalse;
}

// Leaving the game: the shutdown steps (renderer, sound, SDL) are done when this runs. The way out (thread report,
// exit trace) is in nx_hal.c.
void Sys_PlatformExit( void )
{
	nxhal_trace( "Exit: engine shutdown done (Sys_PlatformExit)" );
	nxsys_leave();
}

void Sys_SetEnv( const char *name, const char *value )
{
	if ( value && *value )
		setenv( name, value, 1 );
	else
		unsetenv( name );
}

int Sys_PID( void )
{
	return 1;
}

qboolean Sys_PIDIsRunning( int pid )
{
	// Only one program runs at a time: a PID file left behind is always from an earlier start.
	(void)pid;
	return qfalse;
}

qboolean Sys_DllExtension( const char *name )
{
	return COM_CompareExtension( name, DLL_EXT );
}

char *Sys_GetDLLName( const char *name )
{
	return va( "%s.sp." ARCH_STRING DLL_EXT, name );
}

int Sys_GetHighQualityCPU( void )
{
	return 1;
}

void Sys_StartProcess( char *cmdline, qboolean doexit )
{
	Com_DPrintf( "Sys_StartProcess %s: not available on this system\n", cmdline );
	if ( doexit )
		Cbuf_ExecuteText( EXEC_APPEND, "quit\n" );
}

void Sys_OpenURL( char *url, qboolean doexit )
{
	Com_Printf( "Visit %s on a computer.\n", url );
	if ( doexit )
		Cbuf_ExecuteText( EXEC_APPEND, "quit\n" );
}

// POSIX calls the engine makes that newlib on the console does not provide.
__attribute__((weak)) mode_t umask( mode_t mask )
{
	(void)mask;
	return 0;
}
