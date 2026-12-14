/*
Copyright (C) 1996-2001 Id Software, Inc.
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/
// net_nx.c -- network drivers on the consoles (replaces net/bsd.c): single player only for now, through the
// loopback driver. LAN play would add the UDP driver after socketInitializeDefault (see QuakespasmNX's net_udp.c).

#include "core/q_stdinc.h"
#include "core/arch_def.h"
#include "quakedef.h"
#include "net/sys.h"
#include "net/defs.h"
#include "net/loopback.h"

net_driver_t net_drivers[] = {
	{"Loopback", false, Loop_Init, Loop_Listen, Loop_QueryAddresses, Loop_SearchForHosts, Loop_Connect, Loop_CheckNewConnections, Loop_GetAnyMessage,
	 Loop_GetMessage, Loop_SendMessage, Loop_SendUnreliableMessage, Loop_CanSendMessage, Loop_CanSendUnreliableMessage, Loop_Close, Loop_Shutdown}};

const int net_numdrivers = countof (net_drivers);

net_landriver_t net_landrivers[1];
const int		net_numlandrivers = 0;
