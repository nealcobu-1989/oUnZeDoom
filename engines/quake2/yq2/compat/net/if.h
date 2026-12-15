// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// The Switch's C library has no net/if.h. if_nametoindex is a stub in yq2_sys.c (the console has one interface).
#pragma once
#define IF_NAMESIZE 16
unsigned int if_nametoindex(const char *ifname);
