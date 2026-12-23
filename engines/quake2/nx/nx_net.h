// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: Zlib
// nx_net.h - see nx_net.c
#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
bool nxnet_start(void);
void nxnet_stop(void);
unsigned nxnet_ip(void);   // the console's address, network byte order (127.0.0.1 without a connection)
#ifdef __cplusplus
}
#endif
