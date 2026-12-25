/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (C) 2026 oUnZe contributors (Switch 2 port)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * yq2_hunk.c - the Hunk_* memory blocks on the Switch, in place of src/backends/unix/shared/hunk.c: there is no mmap
 * to reserve address space, so a hunk takes its maximum from the heap and keeps it.
 * Compiled into the engine and, as its own copy, into the renderer (as the original file is).
 */

#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "common/header/common.h"

static byte *membase;
static size_t maxhunksize;
static size_t curhunksize;

void *
Hunk_Begin(int maxsize)
{
	maxhunksize = maxsize + sizeof(size_t) + 32;
	curhunksize = 0;
	membase = memalign(64, maxhunksize);

	if (membase == NULL)
	{
		Sys_Error("%s: unable to allocate %d bytes", __func__, maxsize);
	}

	*((size_t *)membase) = curhunksize;
	return membase + sizeof(size_t);
}

void *
Hunk_Alloc(int size)
{
	byte *buf;

	/* round to cacheline */
	size = (size + 31) & ~31;

	if (curhunksize + size > maxhunksize)
	{
		Sys_Error("%s: overflow %zu > %zu", __func__, curhunksize + size, maxhunksize);
	}

	buf = membase + sizeof(size_t) + curhunksize;
	curhunksize += size;
	// mmap hands out zeroed pages and the loaders count on it: they fill only some of the fields.
	memset(buf, 0, size);
	return buf;
}

int
Hunk_End(void)
{
	// The block keeps its full size: giving back the unused tail with realloc moved it on the console (base1 of the
	// re-release: "the hunk moved when it shrank"), and every pointer into it would go stale. The sizes asked for are
	// close to what is used (Yamagi computes them from the file), and the heap has gigabytes.
	*((size_t *)membase) = curhunksize + sizeof(size_t);
	return curhunksize;
}

void
Hunk_Free(void *base)
{
	if (base)
	{
		free(((byte *)base) - sizeof(size_t));
	}
}

