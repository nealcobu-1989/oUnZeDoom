// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: Zlib
// nx_net.c - the console's sockets for an engine that plays over the network. nxnet_start() before the engine opens
// its first socket, nxnet_stop() after it closed the last one (and again on every way out: it does nothing twice; a
// socket service left open would outlive the program inside the homebrew loader). Without a connection, or with an
// empty no-network.txt in the port's folder, nothing is opened and the engine's sockets fail as they always did.
#include <switch.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include "nx_hal.h"
#include "nx_net.h"

static bool s_up;
static u32 s_ip;   // network byte order

bool nxnet_start(void)
{
	if (s_up) return true;
	if (nxhal_test_switch("no-network.txt")) { nxhal_log("Network: off (no-network.txt)\n"); return false; }

	Result rc = nifmInitialize(NifmServiceType_User);
	if (R_FAILED(rc)) { nxhal_log("Network: the connection service did not open (0x%x)\n", rc); return false; }
	u32 ip = 0;
	rc = nifmGetCurrentIpAddress(&ip);
	nifmExit();
	if (R_FAILED(rc) || !ip) { nxhal_log("Network: the console is not connected (0x%x)\n", rc); return false; }

	rc = socketInitializeDefault();
	if (R_FAILED(rc)) { nxhal_log("Network: sockets did not start (0x%x)\n", rc); return false; }
	s_up = true;
	s_ip = ip;
	nxhal_log("Network: ready\n");   // the address stays out of the log: logs get shared
	return true;
}

unsigned nxnet_ip(void) { return s_up ? s_ip : htonl(INADDR_LOOPBACK); }

void nxnet_stop(void)
{
	if (!s_up) return;
	s_up = false;
	nxhal_trace("Exit: closing the sockets");
	socketExit();
	nxhal_trace("Exit: sockets closed");
}
