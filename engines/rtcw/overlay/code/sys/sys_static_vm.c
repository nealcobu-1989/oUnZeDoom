/*
===========================================================================
Copyright (C) 2026 oUnZe contributors (Switch and Switch 2 port)

This file is part of the oUnZe port of iortcw.

It is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 3 of the License, or (at your option) any later version.

It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
===========================================================================
*/
// sys_static_vm.c - the game modules (qagame, cgame, ui) linked into the program.
//
// On a PC iortcw loads them with dlopen from qagame.sp.<arch>.so and the like. A Switch 2 homebrew program cannot load
// code at run time, so each module is built as a static library and turned into one relocatable object in which only
// its entry points are global, under a prefix (tools/isolate_module.sh): qagame_vmMain, cgame_dllEntry...
//
// dlopen gives a module fresh global variables every time it is loaded (the engine loads qagame and cgame again for
// every map, and ui at every restart). To keep that, the module's writable data is copied the first time it is loaded,
// before any of its code has run, and written back, with its bss cleared, at every later load.

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"

#define MODULE_DECL(p) \
	extern void p##_dllEntry( intptr_t ( QDECL *syscallptr )( intptr_t arg, ... ) ); \
	extern intptr_t p##_vmMain( intptr_t command, intptr_t arg0, intptr_t arg1, intptr_t arg2, intptr_t arg3, \
		intptr_t arg4, intptr_t arg5, intptr_t arg6, intptr_t arg7, intptr_t arg8, intptr_t arg9, intptr_t arg10, \
		intptr_t arg11 ); \
	extern char p##_data_start[], p##_data_end[], p##_bss_start[], p##_bss_end[];

MODULE_DECL( qagame )
MODULE_DECL( cgame )
MODULE_DECL( ui )

typedef struct {
	const char *name;
	void ( *dllEntry )( intptr_t ( QDECL *syscallptr )( intptr_t arg, ... ) );
	vmMainProc vmMain;
	char *data_start, *data_end, *bss_start, *bss_end;
	void *data_copy;      // the module's data before any of its code ran
	int loads;
} staticModule_t;

#define MODULE_ENTRY(p) { #p, p##_dllEntry, (vmMainProc)p##_vmMain, p##_data_start, p##_data_end, p##_bss_start, \
	p##_bss_end, NULL, 0 }

static staticModule_t staticModules[] = {
	MODULE_ENTRY( qagame ),
	MODULE_ENTRY( cgame ),
	MODULE_ENTRY( ui ),
};

/*
=================
Sys_LoadStaticVM

Returns a handle (the table entry) or NULL when the program has no module of that name.
=================
*/
void *Sys_LoadStaticVM( const char *name, vmMainProc *entryPoint, intptr_t ( QDECL *systemcalls )( intptr_t, ... ) )
{
	int i;
	for ( i = 0; i < ARRAY_LEN( staticModules ); i++ ) {
		staticModule_t *m = &staticModules[i];
		size_t dataSize, bssSize;

		if ( Q_stricmp( m->name, name ) )
			continue;

		dataSize = m->data_end - m->data_start;
		bssSize = m->bss_end - m->bss_start;
		if ( !m->data_copy ) {
			m->data_copy = malloc( dataSize ? dataSize : 1 );
			if ( !m->data_copy )
				Com_Error( ERR_FATAL, "Sys_LoadStaticVM: no memory for a copy of %s", name );
			memcpy( m->data_copy, m->data_start, dataSize );
		} else {
			memcpy( m->data_start, m->data_copy, dataSize );
			memset( m->bss_start, 0, bssSize );
		}
		m->loads++;
		Com_Printf( "Built-in module %s (load %d, data %d KB, bss %d KB)\n", name, m->loads,
			(int)( dataSize >> 10 ), (int)( bssSize >> 10 ) );

		*entryPoint = m->vmMain;
		m->dllEntry( systemcalls );
		return m;
	}
	return NULL;
}

void Sys_UnloadStaticVM( void *handle )
{
	(void)handle;   // the next load resets the module's data
}
