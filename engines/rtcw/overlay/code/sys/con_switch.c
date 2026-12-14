/*
===========================================================================
Copyright (C) 2026 oUnZe contributors (Switch and Switch 2 port)

This file is part of the oUnZe port of iortcw. It is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software Foundation; either version 3 of the
License, or (at your option) any later version. It is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General
Public License for more details.
===========================================================================
*/
// con_switch.c - the system console of the console: the engine's text goes to rtcw.log (stdout), and warnings and
// errors also to rtcw-err.log (stderr). Both are files on the SD card (nx_hal.c). No input: the game's own console
// (the ` key on a USB keyboard) works as usual.

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "sys_local.h"

#include <stdio.h>

void CON_Shutdown( void )
{
	fflush( stdout );
	fflush( stderr );
}

void CON_Init( void )
{
}

char *CON_Input( void )
{
	return NULL;
}

void CON_Print( const char *msg )
{
	char line[ MAXPRINTMSG ];
	Q_strncpyz( line, msg, sizeof( line ) );
	Q_CleanStr( line );
	fputs( line, stdout );
	if ( Q_stristr( line, "WARNING" ) || Q_stristr( line, "ERROR" ) )
		fputs( line, stderr );
}
