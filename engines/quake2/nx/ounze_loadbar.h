/* libounze - ounze_loadbar.h: the loading bar every oUnZe engine shows while it starts and while it loads a map.
 * Copyright (c) 2026 oUnZe contributors
 * SPDX-License-Identifier: Zlib
 *
 * Header only, no platform code and no libm, so an engine can carry a copy without linking libounze (and the code
 * could go upstream as it is). The engine keeps one ounze_loadbar, tells it when a load begins and ends and how much
 * real work it has (models, sounds, textures... counted as "units"), and calls ounze_loadbar_due() from its loading
 * loops: when that says yes (at most OUNZE_LOADBAR_HZ times a second) the engine draws one loading frame with its
 * own 2D calls and ounze_loadbar_draw() paints the bar through a small rectangle callback. Drawing that seldom costs
 * a few milliseconds per second of loading.
 *
 * Progress: with units known the bar follows done/total; before that (or for work that cannot be counted) it creeps
 * forward with time and slows down, so it never looks stuck and never runs to the end before the work does. The bar
 * never goes back during one load, and it moves smoothly from one drawn frame to the next.
 *
 * The look follows oUnZeDoom's start screen (UZDoom's generic one): a thin bar low in the middle of the screen,
 * under whatever the engine already shows while loading (its "loading" plaque, its logo or its splash).
 */
#ifndef OUNZE_LOADBAR_H
#define OUNZE_LOADBAR_H

#ifndef OUNZE_LOADBAR_HZ
#define OUNZE_LOADBAR_HZ 15.0       /* loading frames per second, at most */
#endif

typedef struct ounze_loadbar
{
	int active;         /* between begin and end */
	double start;       /* engine clock, seconds */
	double next_draw;   /* engine clock when the next loading frame is due */
	int total;          /* units of work announced so far (0 = unknown yet) */
	int done;           /* units finished */
	float shown;        /* fraction drawn last (0..1) */
} ounze_loadbar;

/* Rectangle roles handed to the fill callback; the engine maps them to its own colours (palette or RGBA). */
enum
{
	OUNZE_LOADBAR_FRAME,   /* the outline */
	OUNZE_LOADBAR_TROUGH,  /* the empty part */
	OUNZE_LOADBAR_FILL,    /* the done part */
	OUNZE_LOADBAR_SHINE    /* a lighter line along the top of the done part */
};

typedef void (*ounze_loadbar_fill_fn)(void *ctx, int role, int x, int y, int w, int h);

/* A load begins. A begin while one is running continues it (a map load inside a start-up, a level change...). */
static inline void ounze_loadbar_begin(ounze_loadbar *b, double now)
{
	if (b->active)
		return;
	b->active = 1;
	b->start = now;
	b->next_draw = now;
	b->total = 0;
	b->done = 0;
	b->shown = 0.0f;
}

/* The load is over: the next begin starts from zero. */
static inline void ounze_loadbar_end(ounze_loadbar *b)
{
	b->active = 0;
}

/* More work is known: units to come (models to load, sounds to cache...). */
static inline void ounze_loadbar_add(ounze_loadbar *b, int units)
{
	if (b->active && units > 0)
		b->total += units;
}

/* Units finished. */
static inline void ounze_loadbar_step(ounze_loadbar *b, int units)
{
	if (b->active && units > 0)
	{
		b->done += units;
		if (b->total > 0 && b->done > b->total)
			b->done = b->total;
	}
}

/* Is a loading frame due? Says yes at most OUNZE_LOADBAR_HZ times a second, and only during a load. */
static inline int ounze_loadbar_due(ounze_loadbar *b, double now)
{
	if (!b->active || now < b->next_draw)
		return 0;
	b->next_draw = now + 1.0 / OUNZE_LOADBAR_HZ;
	return 1;
}

/* The fraction to draw now (0..1); moves b->shown forward. */
static inline float ounze_loadbar_fraction(ounze_loadbar *b, double now)
{
	double t = now - b->start, target, creep;

	if (!b->active)
		return b->shown;
	if (t < 0.0)
		t = 0.0;
	/* time alone: 0 -> 0.5 in 5 s, -> 0.8 in 20 s, never 1 */
	creep = t / (t + 5.0);
	if (b->total > 0)
	{
		/* counted work decides */
		target = 0.04 + 0.94 * (double)b->done / b->total;
	}
	else
		target = 0.85 * creep;
	if (target > b->shown)
	{
		/* glide: a third of the way at each frame, at least a hair so it visibly moves */
		float step = (float)((target - b->shown) / 3.0);
		if (step < 0.002f)
			step = (float)(target - b->shown);
		b->shown += step;
	}
	if (b->shown > 1.0f)
		b->shown = 1.0f;
	return b->shown;
}

/* Where the bar goes on a screen (or a virtual canvas) of sw x sh: half the width, low in the middle. */
static inline void ounze_loadbar_rect(int sw, int sh, int *x, int *y, int *w, int *h)
{
	*w = sw / 2;
	*h = sh / 72;
	if (*h < 4)
		*h = 4;
	*x = (sw - *w) / 2;
	*y = sh - sh / 8 - *h;
}

/* Paints the bar at fraction frac in (x, y, w, h) through fill(). The outline is max(1, h/6) thick. */
static inline void ounze_loadbar_paint(ounze_loadbar_fill_fn fill, void *ctx, int x, int y, int w, int h, float frac)
{
	int line = h / 6 > 0 ? h / 6 : 1;
	int ix = x + line, iy = y + line, iw = w - 2 * line, ih = h - 2 * line, fw;

	if (iw <= 0 || ih <= 0)
		return;
	if (frac < 0.0f)
		frac = 0.0f;
	if (frac > 1.0f)
		frac = 1.0f;
	fw = (int)(iw * frac + 0.5f);
	fill(ctx, OUNZE_LOADBAR_FRAME, x, y, w, line);
	fill(ctx, OUNZE_LOADBAR_FRAME, x, y + h - line, w, line);
	fill(ctx, OUNZE_LOADBAR_FRAME, x, iy, line, ih);
	fill(ctx, OUNZE_LOADBAR_FRAME, x + w - line, iy, line, ih);
	if (fw < iw)
		fill(ctx, OUNZE_LOADBAR_TROUGH, ix + fw, iy, iw - fw, ih);
	if (fw > 0)
	{
		int shine = ih / 3 > 0 ? ih / 3 : 1;
		fill(ctx, OUNZE_LOADBAR_FILL, ix, iy, fw, ih);
		if (ih > 2)
			fill(ctx, OUNZE_LOADBAR_SHINE, ix, iy, fw, shine);
	}
}

/* ounze_loadbar_fraction + ounze_loadbar_paint. */
static inline void ounze_loadbar_draw(ounze_loadbar *b, double now, ounze_loadbar_fill_fn fill, void *ctx,
	int x, int y, int w, int h)
{
	ounze_loadbar_paint(fill, ctx, x, y, w, h, ounze_loadbar_fraction(b, now));
}

#endif /* OUNZE_LOADBAR_H */
