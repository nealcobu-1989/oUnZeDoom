/*
Copyright (C) 2003-2012 Andrey Nazarov
Copyright (C) 2026 oUnZe contributors (Switch 2 port)

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

// q2_hunk.c - Q2PRO's hunks on the Switch, in place of src/unix/hunk.c. There is no mmap to reserve address space and
// commit it later: a hunk takes its whole maximum from the heap when it begins and gives back the unused tail when it
// ends (realloc to a smaller size keeps the block where it is, so pointers into it stay valid).

#include "shared/shared.h"
#include "common/common.h"
#include "system/hunk.h"
#include <malloc.h>

#define HUNK_ALIGN  64

void Hunk_Init(void)
{
}

void Hunk_Begin(memhunk_t *hunk, size_t maxsize)
{
    Q_assert(maxsize <= SIZE_MAX - (HUNK_ALIGN - 1));
    hunk->cursize = 0;
    hunk->maxsize = Q_ALIGN(maxsize, HUNK_ALIGN);
    hunk->base = memalign(HUNK_ALIGN, hunk->maxsize);
    if (!hunk->base)
        Com_Error(ERR_FATAL, "%s: couldn't allocate %zu bytes", __func__, hunk->maxsize);
    hunk->mapped = hunk->maxsize;
}

void *Hunk_TryAlloc(memhunk_t *hunk, size_t size, size_t align)
{
    void *buf;

    Q_assert(size <= SIZE_MAX - (align - 1));
    Q_assert(hunk->cursize <= hunk->maxsize);

    size = Q_ALIGN(size, align);
    if (size > hunk->maxsize - hunk->cursize)
        return NULL;

    buf = (byte *)hunk->base + hunk->cursize;
    hunk->cursize += size;
    // mmap hands out zeroed pages and the map loader counts on it (a second map died with "Duplicate face": the faces'
    // marks were left over from the first one); the heap gives memory back as it was.
    memset(buf, 0, size);
    return buf;
}

void *Hunk_Alloc(memhunk_t *hunk, size_t size, size_t align)
{
    void *buf = Hunk_TryAlloc(hunk, size, align);
    if (!buf)
        Com_Error(ERR_FATAL, "%s: couldn't allocate %zu bytes", __func__, size);
    return buf;
}

void Hunk_FreeToWatermark(memhunk_t *hunk, size_t size)
{
    Q_assert(size <= hunk->cursize);
    hunk->cursize = size;
}

void Hunk_End(memhunk_t *hunk)
{
    Q_assert(hunk->cursize <= hunk->maxsize);
    size_t newsize = Q_ALIGN(hunk->cursize, HUNK_ALIGN);
    if (newsize && newsize < hunk->maxsize) {
        void *buf = realloc(hunk->base, newsize);
        // newlib shrinks in place; if a C library ever moved the block, keep the old (bigger) one
        if (buf == hunk->base)
            hunk->mapped = newsize;
        else if (buf)
            Com_Error(ERR_FATAL, "%s: the hunk moved when it shrank", __func__);
    }
}

void Hunk_Free(memhunk_t *hunk)
{
    free(hunk->base);
    memset(hunk, 0, sizeof(*hunk));
}
