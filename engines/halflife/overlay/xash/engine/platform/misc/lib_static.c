/*
lib_static.c - static linking support
Copyright (C) 2018 Flying With Gauss
Copyright (C) 2026 oUnZe contributors (Switch 2: module tables, game code per game directory, save game names)

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

// Every module (file system, renderers, menu, and the client and server code of Half-Life, Opposing Force and Blue
// Shift) is linked into the program; tools/xmod.py renamed their symbols apart and wrote a table per module. This
// file stands in for dlopen/dlsym:
// - COM_LoadLibrary picks a module by the name the engine asks for. "client" and "server" are the current game's:
//   the game directory's own code when we have it (valve, gearbox, bshift), otherwise by the game's server library
//   name (a mod that uses dlls/hl.so runs on Half-Life's code, one that uses opfor.so on Opposing Force's).
// - COM_NameForFunction and COM_FunctionFromName use each server module's list of functions, so save games store
//   functions by name, as on every other platform: they survive a rebuild and load on other platforms.

#include "platform/platform.h"
#include "library.h"

#if XASH_LIB == LIB_STATIC
#include <stdlib.h>
#include "common.h"
#include "filesystem.h"
#include "nx2_modules.h"

static const nx2_module_t *NX2_FindModule( const char *kind, const char *game )
{
	const nx2_module_t *m;

	for( m = nx2_modules; m->kind; m++ )
	{
		if( Q_strcmp( m->kind, kind ))
			continue;
		if( !game || !m->game || !Q_stricmp( m->game, game ))
			return m;
	}

	return NULL;
}

// The game whose code runs the current game directory.
static const char *NX2_GameCode( const char *kind )
{
	const char *dir = GI ? GI->gamefolder : "valve";
	const char *dll = GI ? GI->game_dll_linux : "";

	if( NX2_FindModule( kind, dir ))
		return dir;

	if( dll && ( Q_stristr( dll, "opfor" ) || Q_stristr( dll, "gearbox" )))
		return "gearbox";
	if( dll && Q_stristr( dll, "bshift" ))
		return "bshift";

	return "valve";
}

void *COM_LoadLibrary( const char *dllname, int build_ordinals_table, qboolean directpath )
{
	const nx2_module_t *m = NULL;
	const char *base = COM_FileWithoutPath( dllname );

	COM_ResetLibraryError();

	if( Q_stristr( base, "filesystem" ))
		m = NX2_FindModule( "filesystem", NULL );
	else if( !Q_strnicmp( base, "ref_", 4 ))
	{
		string kind;
		Q_strncpy( kind, base, sizeof( kind ));
		COM_StripExtension( kind );
		m = NX2_FindModule( kind, NULL );
	}
	else if( !Q_strnicmp( base, "menu", 4 ))
		m = NX2_FindModule( "menu", NULL );
	else if( !Q_strnicmp( base, "client", 6 ))
		m = NX2_FindModule( "client", NX2_GameCode( "client" ));
	else if( !Q_strnicmp( base, "server", 6 ))
		m = NX2_FindModule( "server", NX2_GameCode( "server" ));

	if( !m )
	{
		COM_PushLibraryError( va( "%s is not built into this program", dllname ));
		return NULL;
	}

	Con_Reportf( "%s: %s -> %s%s%s\n", __func__, dllname, m->kind, m->game ? " of " : "", m->game ? m->game : "" );
	return (void *)m;
}

void COM_FreeLibrary( void *hInstance )
{
	// linked in: nothing to unload
}

static void *NX2_Find( const nx2_sym_t *tbl, const char *name )
{
	for( ; tbl && tbl->name; tbl++ )
	{
		if( !Q_strcmp( tbl->name, name ))
			return tbl->ptr;
	}
	return NULL;
}

void *COM_GetProcAddress( void *hInstance, const char *name )
{
	const nx2_module_t *m = hInstance;

	if( !m || !name )
		return NULL;

	return NX2_Find( m->exports, name );
}

void *COM_GetProcAddressFromDependency( void *hInstance, const char *depname, const char *name )
{
	return NULL;
}

// A server module's functions, sorted by name and by address the first time a save game needs them.
typedef struct
{
	const nx2_module_t *module;
	const nx2_sym_t **by_name;
	const nx2_sym_t **by_addr;
	size_t count;
} nx2_index_t;

static nx2_index_t nx2_index;

static int NX2_CmpName( const void *a, const void *b )
{
	return Q_strcmp( (*(const nx2_sym_t * const *)a)->name, (*(const nx2_sym_t * const *)b)->name );
}

static int NX2_CmpAddr( const void *a, const void *b )
{
	uintptr_t x = (uintptr_t)(*(const nx2_sym_t * const *)a)->ptr;
	uintptr_t y = (uintptr_t)(*(const nx2_sym_t * const *)b)->ptr;
	return x < y ? -1 : x > y ? 1 : 0;
}

static const nx2_index_t *NX2_Index( const nx2_module_t *m )
{
	size_t n = 0, i;

	if( nx2_index.module == m )
		return &nx2_index;

	free( nx2_index.by_name );
	free( nx2_index.by_addr );
	memset( &nx2_index, 0, sizeof( nx2_index ));

	for( i = 0; m->exports[i].name; i++ ) n++;
	for( i = 0; m->funcs && m->funcs[i].name; i++ ) n++;

	nx2_index.by_name = malloc( n * sizeof( *nx2_index.by_name ));
	nx2_index.by_addr = malloc( n * sizeof( *nx2_index.by_addr ));
	if( !nx2_index.by_name || !nx2_index.by_addr )
		return NULL;

	n = 0;
	for( i = 0; m->exports[i].name; i++ )
		nx2_index.by_name[n++] = &m->exports[i];
	for( i = 0; m->funcs && m->funcs[i].name; i++ )
		nx2_index.by_name[n++] = &m->funcs[i];

	memcpy( nx2_index.by_addr, nx2_index.by_name, n * sizeof( *nx2_index.by_addr ));
	qsort( nx2_index.by_name, n, sizeof( *nx2_index.by_name ), NX2_CmpName );
	qsort( nx2_index.by_addr, n, sizeof( *nx2_index.by_addr ), NX2_CmpAddr );
	nx2_index.count = n;
	nx2_index.module = m;

	Con_Reportf( "%s: %zu functions of %s %s\n", __func__, n, m->kind, m->game ? m->game : "" );
	return &nx2_index;
}

void *COM_FunctionFromName( void *hInstance, const char *pName )
{
	const nx2_module_t *m = hInstance;
	const nx2_index_t *idx;
	nx2_sym_t key;
	const nx2_sym_t *pkey = &key;
	const nx2_sym_t **hit;

	if( !m || !pName )
		return NULL;

	if( !( idx = NX2_Index( m )))
		return NX2_Find( m->exports, pName );

	key.name = pName;
	hit = bsearch( &pkey, idx->by_name, idx->count, sizeof( *idx->by_name ), NX2_CmpName );
	return hit ? (*hit)->ptr : NULL;
}

const char *COM_NameForFunction( void *hInstance, void *function )
{
	const nx2_module_t *m = hInstance;
	const nx2_index_t *idx;
	nx2_sym_t key;
	const nx2_sym_t *pkey = &key;
	const nx2_sym_t **hit;

	if( m && ( idx = NX2_Index( m )))
	{
		key.ptr = function;
		hit = bsearch( &pkey, idx->by_addr, idx->count, sizeof( *idx->by_addr ), NX2_CmpAddr );
		if( hit )
			return COM_GetPlatformNeutralName( (*hit)->name );
	}

#ifdef XASH_ALLOW_SAVERESTORE_OFFSETS
	return COM_OffsetNameForFunction( function );
#else
	return NULL;
#endif
}
#endif // XASH_LIB == LIB_STATIC
