/*
sys_nx2.c - Switch 2 backend (libounce), for the statically linked build
Copyright (C) 2021-2023 fgsfds (sys_nswitch.c, which this follows)
Copyright (C) 2026 oUnZe contributors

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "platform/platform.h"
#if defined( __SWITCH2__ )
#include <stdio.h>
#include <math.h>
#include "common.h"
#include "input.h"

// From nx/nx_hal.c (the port's layer over libounce).
void nxhal_log( const char *fmt, ... );
void nxhal_show_error( const char *text );
void nxhal_heartbeat( void );
_Bool nxhal_read_gyro( float *yaw_dps, float *pitch_dps, float *roll_dps );

void Platform_ShellExecute( const char *path, const char *parms )
{
	Con_Reportf( S_WARN "Tried to shell execute ;%s; -- not supported\n", path );
}

#if XASH_MESSAGEBOX == MSGBOX_NSWITCH
// Engine errors: kept in the log and shown with the console's error screen (the engine closes afterwards).
void Platform_MessageBox( const char *title, const char *message, qboolean unused )
{
	char text[2048];

	Q_snprintf( text, sizeof( text ), "%s:\n%s", title, message );
	fprintf( stderr, "%s\n", text );
	nxhal_show_error( text );
}
#endif // XASH_MESSAGEBOX == MSGBOX_NSWITCH

void NSwitch_Init( void )
{
	nxhal_log( "Xash3D FWGS: platform up (Switch 2, static build)\n" );
}

void NSwitch_Shutdown( void )
{
	nxhal_log( "Xash3D FWGS: platform shut down\n" );
}

qboolean NX2_GyroAvailable( void )
{
	float y, p, r;
	return nxhal_read_gyro( &y, &p, &r ) ? true : false;
}

// Once per frame, after SDL's events: the watchdog's heartbeat, and the gyro reading (degrees/s from libounce; the
// engine wants radians/s as pitch, yaw, roll).
void NX2_Frame( void )
{
	float y, p, r;
	vec3_t data;

	nxhal_heartbeat();

	if( !nxhal_read_gyro( &y, &p, &r ))
		return;

	data[0] = p * ( M_PI / 180.0f );
	data[1] = y * ( M_PI / 180.0f );
	data[2] = r * ( M_PI / 180.0f );
	Joy_GyroEvent( data );
}
#endif // __SWITCH2__
