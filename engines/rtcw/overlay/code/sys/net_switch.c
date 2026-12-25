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
// net_switch.c - the network layer of the single-player build: loopback only.
// The single-player game talks to its own server through the loopback buffers of net_chan.c; nothing goes on the
// network, so the console's socket service is never opened. The address helpers are those of iortcw's net_ip.c.

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "../switch/nx_hal.h"

qboolean NET_CompareBaseAdrMask( netadr_t a, netadr_t b, int netmask )
{
	byte cmpmask, *addra, *addrb;
	int curbyte;

	if ( a.type != b.type )
		return qfalse;

	if ( a.type == NA_LOOPBACK )
		return qtrue;

	if ( a.type == NA_IP ) {
		addra = (byte *)&a.ip;
		addrb = (byte *)&b.ip;
		if ( netmask < 0 || netmask > 32 )
			netmask = 32;
	} else if ( a.type == NA_IP6 ) {
		addra = (byte *)&a.ip6;
		addrb = (byte *)&b.ip6;
		if ( netmask < 0 || netmask > 128 )
			netmask = 128;
	} else {
		return a.type == NA_BOT;
	}

	curbyte = netmask >> 3;
	if ( curbyte && memcmp( addra, addrb, curbyte ) )
		return qfalse;

	netmask &= 0x07;
	if ( netmask ) {
		cmpmask = ( 1 << netmask ) - 1;
		cmpmask <<= 8 - netmask;
		return ( addra[curbyte] & cmpmask ) == ( addrb[curbyte] & cmpmask );
	}
	return qtrue;
}

qboolean NET_CompareBaseAdr( netadr_t a, netadr_t b )
{
	return NET_CompareBaseAdrMask( a, b, -1 );
}

const char *NET_AdrToString( netadr_t a )
{
	static char s[ NET_ADDRSTRMAXLEN ];

	if ( a.type == NA_LOOPBACK )
		Com_sprintf( s, sizeof( s ), "loopback" );
	else if ( a.type == NA_BOT )
		Com_sprintf( s, sizeof( s ), "bot" );
	else if ( a.type == NA_IP )
		Com_sprintf( s, sizeof( s ), "%d.%d.%d.%d", a.ip[0], a.ip[1], a.ip[2], a.ip[3] );
	else
		Com_sprintf( s, sizeof( s ), "unknown" );
	return s;
}

const char *NET_AdrToStringwPort( netadr_t a )
{
	static char s[ NET_ADDRSTRMAXLEN ];

	if ( a.type == NA_IP )
		Com_sprintf( s, sizeof( s ), "%s:%d", NET_AdrToString( a ), ( ( a.port & 0xff ) << 8 ) | ( ( a.port >> 8 ) & 0xff ) );
	else
		Com_sprintf( s, sizeof( s ), "%s", NET_AdrToString( a ) );
	return s;
}

qboolean NET_CompareAdr( netadr_t a, netadr_t b )
{
	if ( !NET_CompareBaseAdr( a, b ) )
		return qfalse;
	if ( a.type == NA_IP || a.type == NA_IP6 )
		return a.port == b.port;
	return qtrue;
}

qboolean NET_IsLocalAddress( netadr_t adr )
{
	return adr.type == NA_LOOPBACK;
}

// "localhost" is handled by NET_StringToAdr before this is called; there is no other address to reach.
qboolean Sys_StringToAdr( const char *s, netadr_t *a, netadrtype_t family )
{
	(void)s; (void)family;
	Com_Memset( a, 0, sizeof( *a ) );
	return qfalse;
}

void Sys_SendPacket( int length, const void *data, netadr_t to )
{
	(void)length; (void)data; (void)to;
}

qboolean Sys_IsLANAddress( netadr_t adr )
{
	return adr.type == NA_LOOPBACK;
}

void Sys_ShowIP( void )
{
	Com_Printf( "No network: single player only.\n" );
}

void NET_Init( void )
{
	Com_Printf( "Network: loopback only (single player)\n" );
}

void NET_Shutdown( void )
{
}

void NET_Config( qboolean enableNetworking )
{
	(void)enableNetworking;
}

void NET_Restart_f( void )
{
}

void NET_JoinMulticast6( void )
{
}

void NET_LeaveMulticast6( void )
{
}

// Com_Frame waits here between frames when the frame rate is capped (com_maxfps).
void NET_Sleep( int msec )
{
	if ( msec > 0 )
		nxhal_sleep_ms( msec );
	else
		nxhal_yield();
}
