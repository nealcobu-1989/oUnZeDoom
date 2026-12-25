/*
Copyright (C) 1996-2001 Id Software, Inc.
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/
// net_nx.c -- network drivers on the consoles (replaces net/bsd.c): the loopback driver, and vkQuake's own datagram
// driver over UDP on IPv4 (net/udp.c) for games on the local network or at an address. nx_net.c opens the sockets.

#include "core/q_stdinc.h"
#include "core/arch_def.h"
#include "quakedef.h"
#include "net/sys.h"
#include "net/defs.h"
#include "net/datagram.h"
#include "net/loopback.h"
#include "net/udp.h"

net_driver_t net_drivers[] = {
	{"Loopback", false, Loop_Init, Loop_Listen, Loop_QueryAddresses, Loop_SearchForHosts, Loop_Connect, Loop_CheckNewConnections, Loop_GetAnyMessage,
	 Loop_GetMessage, Loop_SendMessage, Loop_SendUnreliableMessage, Loop_CanSendMessage, Loop_CanSendUnreliableMessage, Loop_Close, Loop_Shutdown},

	{"Datagram", false, Datagram_Init, Datagram_Listen, Datagram_QueryAddresses, Datagram_SearchForHosts, Datagram_Connect, Datagram_CheckNewConnections,
	 Datagram_GetAnyMessage, Datagram_GetMessage, Datagram_SendMessage, Datagram_SendUnreliableMessage, Datagram_CanSendMessage,
	 Datagram_CanSendUnreliableMessage, Datagram_Close, Datagram_Shutdown}};

const int net_numdrivers = countof (net_drivers);

net_landriver_t net_landrivers[] = {
	{"UDP", false, 0, UDP4_Init, UDP4_Shutdown, UDP4_Listen, UDP4_GetAddresses, UDP4_OpenSocket, UDP_CloseSocket, UDP_Connect,
	 UDP4_CheckNewConnections, UDP_Read, UDP_Write, UDP4_Broadcast, UDP_AddrToString, UDP4_StringToAddr, UDP_GetSocketAddr,
	 UDP_GetNameFromAddr, UDP4_GetAddrFromName, UDP_AddrCompare, UDP_GetSocketPort, UDP_SetSocketPort}};

const int net_numlandrivers = countof (net_landrivers);
