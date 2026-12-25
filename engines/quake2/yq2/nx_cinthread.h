/*
 * Copyright (C) 2026 oUnZe contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * nx_cinthread.h - the thread that decodes a cinematic ahead of time. Included twice by avdecode.h: first for what the
 * decoder calls, then (NXCIN_THREAD) for the thread itself and the main thread's side.
 * The ring holds NXCIN_FRAMES pictures; the thread waits when it is full. Sound goes to avdecode.h's audio_res.
 */
#ifndef NXCIN_ONCE
#define NXCIN_ONCE

#include <SDL2/SDL.h>

#define NXCIN_FRAMES 16

struct nxcin
{
	SDL_Thread *thread;
	SDL_mutex *lock;
	SDL_cond *changed;
	uint8_t *pic[NXCIN_FRAMES];
	int first, count;   /* pictures ready to show */
	int quit, done, started;
	/* for the log */
	int shown, waits;
	long long decode_us, convert_us, start_us;
	uint8_t *cu, *cv;   /* one row of chroma at full width */
};

static void
nxcin_lock(cinavdecode_t *state)
{
	SDL_LockMutex(state->nx->lock);
}

static void
nxcin_unlock(cinavdecode_t *state)
{
	SDL_UnlockMutex(state->nx->lock);
}

/* YUV 4:2:0 or 4:4:4 (BT.601, video range: what Theora and the .cin conversions use) to RGBA; plain loops, which the
 * compiler turns into NEON. swscale has no fast path for this on ARM. */
static void
nxcin_convert_row(uint8_t *restrict out, const uint8_t *restrict y, const uint8_t *restrict u,
	const uint8_t *restrict v, int w)
{
	int i;

	for (i = 0; i < w; i++)
	{
		int c = (y[i] - 16) * 4768 + 2048, d = u[i] - 128, e = v[i] - 128;
		int r = (c + 6537 * e) >> 12;
		int g = (c - 1605 * d - 3330 * e) >> 12;
		int b = (c + 8263 * d) >> 12;

		r = r < 0 ? 0 : r;
		g = g < 0 ? 0 : g;
		b = b < 0 ? 0 : b;
		out[i * 4 + 0] = r > 255 ? 255 : r;
		out[i * 4 + 1] = g > 255 ? 255 : g;
		out[i * 4 + 2] = b > 255 ? 255 : b;
		out[i * 4 + 3] = 255;
	}
}

static int
nxcin_convert(cinavdecode_t *state, uint8_t *out)
{
	const AVFrame *f = state->dec_frame;
	struct nxcin *n = state->nx;
	uint8_t *dst[1];
	int linesize[1];

	if (f->format == AV_PIX_FMT_YUV420P && f->width == state->width && f->height == state->height)
	{
		int x, y, half = (f->width + 1) / 2;

		for (y = 0; y < f->height; y++)
		{
			if (!(y & 1))
			{
				const uint8_t *restrict u = f->data[1] + (y / 2) * f->linesize[1];
				const uint8_t *restrict v = f->data[2] + (y / 2) * f->linesize[2];
				uint8_t *restrict cu = n->cu, *restrict cv = n->cv;

				for (x = 0; x < half; x++)
				{
					cu[x * 2] = cu[x * 2 + 1] = u[x];
					cv[x * 2] = cv[x * 2 + 1] = v[x];
				}
			}
			nxcin_convert_row(out + (size_t)y * f->width * 4, f->data[0] + (ptrdiff_t)y * f->linesize[0],
				n->cu, n->cv, f->width);
		}
		return 1;
	}

	dst[0] = out;
	linesize[0] = 4 * state->width;
	return sws_scale(state->swsctx_image, (const uint8_t *const *)f->data, f->linesize, 0, f->height, dst, linesize) >= 0;
}

/* The decoder has a picture in dec_frame: wait for a free place in the ring and convert it there. */
static int
nxcin_push(cinavdecode_t *state)
{
	struct nxcin *n = state->nx;
	long long t0;
	int slot, ok;

	SDL_LockMutex(n->lock);
	while (n->count == NXCIN_FRAMES && !n->quit)
	{
		SDL_CondWait(n->changed, n->lock);
	}
	if (n->quit)
	{
		SDL_UnlockMutex(n->lock);
		return 0;
	}
	slot = (n->first + n->count) % NXCIN_FRAMES; /* stays the same while the main thread takes pictures */
	SDL_UnlockMutex(n->lock);

	t0 = Sys_Microseconds();
	if (!n->pic[slot])
	{
		n->pic[slot] = malloc(state->video_frame_size);
	}
	ok = n->pic[slot] && nxcin_convert(state, n->pic[slot]);

	SDL_LockMutex(n->lock);
	n->convert_us += Sys_Microseconds() - t0;
	if (ok)
	{
		n->count++;
	}
	SDL_CondBroadcast(n->changed);
	SDL_UnlockMutex(n->lock);
	return ok;
}

static int nxcin_start(cinavdecode_t *state);
static void nxcin_stop(cinavdecode_t *state);
#endif

#if defined(NXCIN_THREAD) && !defined(NXCIN_THREAD_ONCE)
#define NXCIN_THREAD_ONCE

static int
nxcin_run(void *arg)
{
	cinavdecode_t *state = arg;
	struct nxcin *n = state->nx;

	while (!n->quit && !state->eof)
	{
		cinavdecode_parse_next(state);
	}

	SDL_LockMutex(n->lock);
	n->done = 1;
	SDL_CondBroadcast(n->changed);
	SDL_UnlockMutex(n->lock);
	return 0;
}

static int
nxcin_start(cinavdecode_t *state)
{
	struct nxcin *n = av_calloc(1, sizeof(*n));

	if (!n)
	{
		return 0;
	}
	state->nx = n;
	n->lock = SDL_CreateMutex();
	n->changed = SDL_CreateCond();
	n->cu = malloc(state->width + 64);
	n->cv = malloc(state->width + 64);
	n->start_us = Sys_Microseconds();
	if (!n->lock || !n->changed || !n->cu || !n->cv || !state->audio_res)
	{
		return 0;
	}
	n->thread = SDL_CreateThreadWithStackSize(nxcin_run, "cinematic", 1024 * 1024, state);
	return n->thread != NULL;
}

static void
nxcin_stop(cinavdecode_t *state)
{
	struct nxcin *n = state->nx;
	int i;

	if (!n)
	{
		return;
	}
	if (n->thread)
	{
		SDL_LockMutex(n->lock);
		n->quit = 1;
		SDL_CondBroadcast(n->changed);
		SDL_UnlockMutex(n->lock);
		SDL_WaitThread(n->thread, NULL);
	}
#ifdef __SWITCH__
	{
		extern int nxhal_log_level(void);

		if (nxhal_log_level() > 0 && n->shown)
		{
			printf("video: %s, %dx%d at %.2f fps: %d pictures in %lld ms, conversion %.1f ms each, waited for the decoder %d times\n",
				state->file_name, state->width, state->height, state->fps, n->shown,
				(Sys_Microseconds() - n->start_us) / 1000, n->convert_us / 1000.0 / n->shown, n->waits);
		}
	}
#endif
	for (i = 0; i < NXCIN_FRAMES; i++)
	{
		free(n->pic[i]);
	}
	free(n->cu);
	free(n->cv);
	if (n->changed)
	{
		SDL_DestroyCond(n->changed);
	}
	if (n->lock)
	{
		SDL_DestroyMutex(n->lock);
	}
	av_free(n);
	state->nx = NULL;
}

/* The main thread takes the next picture and its share of the sound. -1 at the end. */
static int
nxcin_pull(cinavdecode_t *state, uint8_t *video, uint8_t *audio)
{
	struct nxcin *n = state->nx;
	long have, want = state->audio_frame_size;
	int need = 1, slot;

	SDL_LockMutex(n->lock);
	if (!n->started)
	{
		need = NXCIN_FRAMES / 2; /* a head start, once */
		n->started = 1;
	}
	else if (!n->count && !n->done)
	{
		n->waits++;
	}
	/* a full ring with too little sound: the file's sound comes late or ended; silence fills in */
	while (!n->done && (n->count < need ||
		(state->audio_pos - state->audio_curr < want && n->count < NXCIN_FRAMES)))
	{
		SDL_CondWait(n->changed, n->lock);
	}
	if (!n->count)
	{
		SDL_UnlockMutex(n->lock);
		return -1;
	}

	have = state->audio_pos - state->audio_curr;
	have = have > want ? want : have;
	memcpy(audio, state->audio_res + state->audio_curr, have);
	memset(audio + have, 0, want - have);
	state->audio_curr += have;
	if (state->audio_curr >= state->audio_pos)
	{
		state->audio_curr = state->audio_pos = 0;
	}
	slot = n->first;
	SDL_UnlockMutex(n->lock);

	memcpy(video, n->pic[slot], state->video_frame_size); /* the thread does not touch it until it is given back */

	SDL_LockMutex(n->lock);
	n->first = (n->first + 1) % NXCIN_FRAMES;
	n->count--;
	n->shown++;
	SDL_CondBroadcast(n->changed);
	SDL_UnlockMutex(n->lock);
	return 1;
}
#endif
