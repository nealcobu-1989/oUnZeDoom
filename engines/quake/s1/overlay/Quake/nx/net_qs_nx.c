/*
Copyright (C) 1996-2001 Id Software, Inc.
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/
// net_qs_nx.c -- network drivers on the console (replaces net_bsd.c): single player only, through loopback.

#include "q_stdinc.h"
#include "arch_def.h"
#include "net_sys.h"
#include "quakedef.h"
#include "net_defs.h"
#include "net_dgrm.h"
#include "net_loop.h"

net_driver_t net_drivers[] =
{
	{	"Loopback", false, Loop_Init, Loop_Listen, Loop_SearchForHosts, Loop_Connect, Loop_CheckNewConnections,
		Loop_GetMessage, Loop_SendMessage, Loop_SendUnreliableMessage, Loop_CanSendMessage,
		Loop_CanSendUnreliableMessage, Loop_Close, Loop_Shutdown }
};
const int net_numdrivers = Q_COUNTOF(net_drivers);

net_landriver_t net_landrivers[1];
const int net_numlandrivers = 0;
