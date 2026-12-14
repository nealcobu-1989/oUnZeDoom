/*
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

// q2_snd.c - Q2PRO's software-mixer ("DMA") sound output on the Switch's audout service. Q2PRO mixes into a ring
// buffer on the main thread; a thread of ours copies from the ring into audout buffers as the system releases them
// (48 kHz, stereo, 16-bit), the same way Q2PRO's SDL driver does from SDL's audio callback. The thread is started in
// Init and joined in Shutdown, which Q2PRO calls on the way out (S_Shutdown), so nothing is left running at exit.

#include "shared/shared.h"
#include "common/common.h"
#include "common/zone.h"
#include "client/sound/dma.h"

#include <switch.h>
#include <malloc.h>

#include "q2_nx.h"

#define NUM_BUFFERS     4
#define BUFFER_FRAMES   1024                // about 21 ms at 48 kHz
#define BUFFER_BYTES    ((BUFFER_FRAMES * 4 + 0xfff) & ~0xfff)

static AudioOutBuffer s_buf[NUM_BUFFERS];
static void *s_mem[NUM_BUFFERS];
static Thread s_thread;
static Mutex s_lock;
static volatile bool s_stop, s_paused;
static bool s_running, s_audout_open;

// Copies the next BUFFER_FRAMES frames from Q2PRO's ring into an audout buffer and queues it.
static void fill(AudioOutBuffer *b)
{
    int16_t *out = b->buffer;
    mutexLock(&s_lock);
    if (s_paused || !dma.buffer) {
        memset(out, 0, BUFFER_FRAMES * 4);
    } else {
        int size = dma.samples << 1;        // bytes in the ring
        int pos = dma.samplepos << 1;
        int len = BUFFER_FRAMES * 4;
        int wrapped = pos + len - size;
        if (wrapped < 0) {
            memcpy(out, dma.buffer + pos, len);
            dma.samplepos += len >> 1;
        } else {
            int remaining = size - pos;
            memcpy(out, dma.buffer + pos, remaining);
            memcpy((byte *)out + remaining, dma.buffer, wrapped);
            dma.samplepos = wrapped >> 1;
        }
    }
    mutexUnlock(&s_lock);
    b->data_size = BUFFER_FRAMES * 4;
    b->data_offset = 0;
    armDCacheFlush(b->buffer, b->buffer_size);
    audoutAppendAudioOutBuffer(b);
}

static void mixer_thread(void *arg)
{
    (void)arg;
    for (int i = 0; i < NUM_BUFFERS; i++)
        fill(&s_buf[i]);
    while (!s_stop) {
        AudioOutBuffer *released = NULL;
        u32 count = 0;
        // 100 ms at most, so Shutdown never waits long
        if (R_FAILED(audoutWaitPlayFinish(&released, &count, 100000000ull)) || !released)
            continue;
        fill(released);
        while (R_SUCCEEDED(audoutGetReleasedAudioOutBuffer(&released, &count)) && released && count)
            fill(released);
    }
}

static void Shutdown(void)
{
    Com_Printf("Shutting down audout sound.\n");
    if (s_running) {
        s_stop = true;
        threadWaitForExit(&s_thread);
        threadClose(&s_thread);
        s_running = false;
        nxhal_trace("Exit: sound thread joined");
    }
    if (s_audout_open) {
        bool flushed;
        audoutStopAudioOut();
        audoutFlushAudioOutBuffers(&flushed);
        audoutExit();
        s_audout_open = false;
    }
    for (int i = 0; i < NUM_BUFFERS; i++) {
        free(s_mem[i]);
        s_mem[i] = NULL;
    }
    Z_Freep(&dma.buffer);
}

static sndinitstat_t Init(void)
{
    if (nxhal_test_switch("no-sound.txt")) {
        Com_Printf("no-sound.txt: sound is off\n");
        return SIS_NOTAVAIL;
    }

    Result rc = audoutInitialize();
    if (R_FAILED(rc)) {
        Com_EPrintf("audoutInitialize failed: %#x\n", rc);
        return SIS_FAILURE;
    }
    s_audout_open = true;

    for (int i = 0; i < NUM_BUFFERS; i++) {
        s_mem[i] = memalign(0x1000, BUFFER_BYTES);
        if (!s_mem[i]) {
            Com_EPrintf("No memory for audio buffers\n");
            Shutdown();
            return SIS_FAILURE;
        }
        memset(s_mem[i], 0, BUFFER_BYTES);
        s_buf[i].next = NULL;
        s_buf[i].buffer = s_mem[i];
        s_buf[i].buffer_size = BUFFER_BYTES;
        s_buf[i].data_size = 0;
        s_buf[i].data_offset = 0;
    }

    u32 rate = audoutGetSampleRate();
    dma.speed = rate ? rate : 48000;
    dma.channels = 2;
    dma.samples = 0x8000 * 2;
    dma.submission_chunk = 1;
    dma.samplebits = 16;
    dma.buffer = Z_Mallocz(dma.samples * 2);
    dma.samplepos = 0;

    rc = audoutStartAudioOut();
    if (R_FAILED(rc)) {
        Com_EPrintf("audoutStartAudioOut failed: %#x\n", rc);
        Shutdown();
        return SIS_FAILURE;
    }

    mutexInit(&s_lock);
    s_stop = false;
    s_paused = false;
    // Priority a little above the main thread's (0x2C), on any core but the main one's.
    rc = threadCreate(&s_thread, mixer_thread, NULL, NULL, 0x8000, 0x2B, -2);
    if (R_SUCCEEDED(rc) && R_FAILED(rc = threadStart(&s_thread)))
        threadClose(&s_thread);
    if (R_FAILED(rc)) {
        Com_EPrintf("Couldn't start the sound thread: %#x\n", rc);
        Shutdown();
        return SIS_FAILURE;
    }
    s_running = true;

    Com_Printf("Using audout sound: %d Hz, stereo, 16-bit\n", dma.speed);
    return SIS_SUCCESS;
}

static void BeginPainting(void)
{
    mutexLock(&s_lock);
}

static void Submit(void)
{
    mutexUnlock(&s_lock);
}

static void Activate(bool active)
{
    s_paused = !active;
}

const snddma_driver_t snddma_nx = {
    .name = "nx",
    .init = Init,
    .shutdown = Shutdown,
    .begin_painting = BeginPainting,
    .submit = Submit,
    .activate = Activate,
};
