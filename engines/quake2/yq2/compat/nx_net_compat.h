// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// Forced into Yamagi Quake II's network.c on the Switch: IPv6 multicast names libnx's headers lack.
// (NXQuake2 by fgsfds declares struct ipv6_mreq the same way.)
#pragma once
#include <netinet/in.h>
struct ipv6_mreq
{
	struct in6_addr ipv6mr_multiaddr;
	unsigned ipv6mr_interface;
};
#ifndef IPV6_JOIN_GROUP
#define IPV6_JOIN_GROUP 12
#endif
#ifndef IPV6_MULTICAST_IF
#define IPV6_MULTICAST_IF 17
#endif
