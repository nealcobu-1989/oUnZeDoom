/* libounze - internal declarations shared by its source files.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 */
#pragma once
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* launcher.cpp, read by input.c: gyro mode etc. are engine business, nothing shared here yet. */
size_t ounze__strlcpy(char *dst, const char *src, size_t size);

#ifdef __cplusplus
}
#endif
