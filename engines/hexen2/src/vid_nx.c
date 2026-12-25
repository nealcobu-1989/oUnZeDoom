/* vid_nx.c -- video driver for the software renderer on Switch 2 (libounce) and Switch (libnx).
 *
 * The engine draws 8-bit pixels into a buffer in memory. Each frame they are expanded through the palette into a
 * framebuffer, in one of two ways (the "scale" setting):
 *   0 "system": the window and the framebuffer have the render size; the display scales the picture to the screen.
 *   1 "cpu":    the framebuffer has the screen's size (1920x1080 on Switch 2, 1280x720 on Switch); the expansion
 *               also scales the picture up (nearest pixel), keeping its shape, with black bars where needed.
 * Render sizes: 640x360, 640x400, 960x540, 1280x720 (vid_nx_mode 0..3). The CPU is the limit on these consoles, so
 * the time of each step is measured and logged, and "nx_bench" measures every combination on the current map.
 *
 * Based on vid_nx.c of HeXen2NX (github.com/hazevauks/HeXen2NX), itself from uHexen2's vid_sdl.c.
 * Copyright (C) 1996-1997  Id Software, Inc.
 * Copyright (C) 2004-2005  Steven Atkinson <stevenaaus@yahoo.com>
 * Copyright (C) 2005-2012  O.Sezer <sezero@users.sourceforge.net>
 * Copyright (C) 2026  HeXen2NX contributors
 * Copyright (C) 2026  ounze-hexen2 contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 */

#include "quakedef.h"
#include "d_local.h"
#include "cfgfile.h"

#include <switch.h>
#include <stdlib.h>
#include "nx_hal.h"
#include "nx_h2.h"

#define NX_BUFFERS	2

typedef struct { int w, h; } nx_mode_t;
static const nx_mode_t nx_modes[NX_NUM_MODES] = { {640, 360}, {640, 400}, {960, 540}, {1280, 720} };

unsigned short	d_8to16table[256];
unsigned int	d_8to24table[256];

byte		globalcolormap[VID_GRADES*256], lastglobalcolor = 0;
byte		*lastsourcecolormap = NULL;

viddef_t	vid;
modestate_t	modestate = MS_UNINIT;
qboolean	in_mode_set;

cvar_t		_enable_mouse = {"_enable_mouse", "0", CVAR_NONE};

static cvar_t	vid_showload = {"vid_showload", "1", CVAR_NONE};
static cvar_t	vid_nx_mode = {"vid_nx_mode", "0", CVAR_NONE};
static cvar_t	vid_nx_scale = {"vid_nx_scale", "0", CVAR_NONE};

static Framebuffer	framebuffer;
static qboolean		fb_open;
static qboolean		vid_initialized;
static int		cur_mode = -1, cur_scale = -1;
static int		fb_w, fb_h;		/* framebuffer size */
static int		dst_x, dst_y, dst_w, dst_h;	/* where the picture goes in it (cpu scale) */
static int		*xmap;			/* dst column -> src column (cpu scale) */
static int		bars_done;		/* frames whose black bars were cleared since the mode changed */

static u32		palette_rgba[256];
static byte		*vid_pixels;
static byte		*vid_surfcache;
static int		vid_surfcachesize;
static int		VID_highhunkmark;
static const unsigned char *vid_curpal;
static unsigned char	vid_palcopy[768];

nx_vidstats_t		nx_vidstats;

static inline double NowMs (void)
{
	return (double) armTicksToNs (armGetSystemTick ()) / 1e6;
}

static void VID_AllocBuffers (int width, int height)
{
	int		tsize, tbuffersize;

	tbuffersize = width * height * sizeof (*d_pzbuffer);
	tsize = D_SurfaceCacheForRes (width, height);
	tbuffersize += tsize;

	if (d_pzbuffer)
	{
		D_FlushCaches ();
		Hunk_FreeToHighMark (VID_highhunkmark);
		d_pzbuffer = NULL;
	}

	VID_highhunkmark = Hunk_HighMark ();
	d_pzbuffer = (short *) Hunk_HighAllocName (tbuffersize, "video");
	vid_surfcache = (byte *)d_pzbuffer + width * height * sizeof (*d_pzbuffer);
	vid_surfcachesize = tsize;
}

void VID_LockBuffer (void)
{
	if (r_dowarp)
		d_viewbuffer = r_warpbuffer;
	else
		d_viewbuffer = vid.buffer;

	if (r_dowarp)
		screenwidth = WARP_WIDTH;
	else
		screenwidth = vid.rowbytes;
}

void VID_UnlockBuffer (void)
{
}

void VID_SetPalette (const unsigned char *palette)
{
	int	i;

	if (palette != vid_palcopy)
	{
		memcpy (vid_palcopy, palette, sizeof(vid_palcopy));
		vid_curpal = vid_palcopy;
	}
	for (i = 0; i < 256; i++, palette += 3)
		palette_rgba[i] = RGBA8_MAXALPHA(palette[0], palette[1], palette[2]);
}

void VID_ShiftPalette (const unsigned char *palette)
{
	VID_SetPalette (palette);
}

/* The size of the screen-sized framebuffer for the "cpu" scale. */
static void ScreenSize (int *w, int *h)
{
#ifdef __SWITCH2__
	*w = 1920; *h = 1080;
#else
	if (nxhal_docked ()) { *w = 1920; *h = 1080; }
	else { *w = 1280; *h = 720; }
#endif
}

static void CloseFramebuffer (void)
{
	if (fb_open)
	{
		framebufferClose (&framebuffer);
		fb_open = false;
	}
}

static qboolean OpenFramebuffer (int w, int h)
{
	Result	rc;
	NWindow	*win = nwindowGetDefault ();

	rc = nwindowSetDimensions (win, w, h);
	if (R_FAILED(rc))
		nxhal_log ("Video: nwindowSetDimensions %dx%d failed: 0x%x\n", w, h, rc);
	rc = framebufferCreate (&framebuffer, win, w, h, PIXEL_FORMAT_RGBA_8888, NX_BUFFERS);
	if (R_SUCCEEDED(rc))
	{
		rc = framebufferMakeLinear (&framebuffer);
		if (R_FAILED(rc))
			framebufferClose (&framebuffer);
	}
	if (R_FAILED(rc))
	{
		nxhal_log ("Video: framebuffer %dx%d failed: 0x%x\n", w, h, rc);
		return false;
	}
	fb_open = true;
	fb_w = w;
	fb_h = h;
	return true;
}

/* Sets the render size and the way it reaches the screen. Called at start, from the console (vid_nx_apply) and by
 * the benchmark. Returns false if nothing could be opened (the caller then gives up). */
static qboolean VID_NX_SetMode (int mode, int scale)
{
	const int	w = nx_modes[mode].w, h = nx_modes[mode].h;
	int		sw, sh, i;

	if (mode == cur_mode && scale == cur_scale && fb_open)
		return true;

	in_mode_set = true;
	CloseFramebuffer ();

	if (scale == NX_SCALE_CPU)
		ScreenSize (&sw, &sh);
	else
	{
		sw = w;
		sh = h;
	}
	if (!OpenFramebuffer (sw, sh))
	{
		in_mode_set = false;
		return false;
	}

	if (mode != cur_mode)
	{
		free (vid_pixels);
		vid_pixels = (byte *) malloc (w * h);
		if (!vid_pixels)
			Sys_Error ("Not enough memory for a %dx%d picture", w, h);
		memset (vid_pixels, 0, w * h);

		vid.width = vid.conwidth = w;
		vid.height = vid.conheight = h;
		vid.buffer = vid.conbuffer = vid.direct = vid_pixels;
		vid.rowbytes = vid.conrowbytes = w;
		vid.numpages = 1;
		vid.aspect = ((float)vid.height / (float)vid.width) * (320.0 / 240.0);
		vid.maxwarpwidth = WARP_WIDTH;
		vid.maxwarpheight = WARP_HEIGHT;

		VID_AllocBuffers (vid.width, vid.height);
		D_InitCaches (vid_surfcache, vid_surfcachesize);
	}

	/* The picture keeps its shape: the largest size that fits, centred. */
	free (xmap);
	xmap = NULL;
	if (scale == NX_SCALE_CPU)
	{
		if (sw * h <= sh * w)
		{
			dst_w = sw;
			dst_h = h * sw / w;
		}
		else
		{
			dst_h = sh;
			dst_w = w * sh / h;
		}
		dst_x = (sw - dst_w) / 2;
		dst_y = (sh - dst_h) / 2;
		xmap = (int *) malloc (dst_w * sizeof(int));
		if (!xmap)
			Sys_Error ("Not enough memory for the scaler");
		for (i = 0; i < dst_w; i++)
			xmap[i] = i * w / dst_w;
	}

	cur_mode = mode;
	cur_scale = scale;
	bars_done = 0;
	modestate = MS_FULLDIB;
	vid.recalc_refdef = 1;
	in_mode_set = false;

	Cvar_SetValueQuick (&vid_nx_mode, mode);
	Cvar_SetValueQuick (&vid_nx_scale, scale);
	Con_SafePrintf ("Video mode: %dx%d, %s scaling, framebuffer %dx%d\n", w, h,
			scale == NX_SCALE_CPU ? "cpu" : "system", sw, sh);
	nxhal_log ("Video: %dx%d, %s scaling, framebuffer %dx%d\n", w, h,
			scale == NX_SCALE_CPU ? "cpu" : "system", sw, sh);
	return true;
}

static void VID_NX_Apply_f (void)
{
	int	mode = vid_nx_mode.integer, scale = vid_nx_scale.integer;

	if (mode < 0 || mode >= NX_NUM_MODES)
		mode = 0;
	scale = scale ? NX_SCALE_CPU : NX_SCALE_SYSTEM;
	if (!VID_NX_SetMode (mode, scale))
	{
		int	old_mode = cur_mode < 0 ? 0 : cur_mode, old_scale = cur_scale < 0 ? 0 : cur_scale;
		cur_mode = cur_scale = -1;
		if (!VID_NX_SetMode (old_mode, old_scale))
			Sys_Error ("Couldn't open the screen");
	}
	VID_SetPalette (vid_curpal ? vid_curpal : host_basepal);
}

static void VID_MenuDraw (void)
{
	ScrollTitle("gfx/menu/title7.lmp");

	M_Print (76, 92, "Renderer  : ");
	M_PrintWhite (76+12*8, 92, "software");
	M_Print (76, 100, "Resolution: ");
	M_PrintWhite (76+12*8, 100, va("%d x %d", vid.width, vid.height));
	M_Print (76, 108, "Scaling   : ");
	M_PrintWhite (76+12*8, 108, cur_scale == NX_SCALE_CPU ? "cpu" : "system");
	M_Print (60, 132, "Change them in the launcher");
}

static void VID_MenuKey (int key)
{
	if (key == K_ESCAPE || key == K_NX_B)
		M_Menu_Options_f ();
}

static int ArgValue (const char *name, int def, int lo, int hi)
{
	int	i = COM_CheckParm (name);
	int	v;

	if (!i || i >= com_argc - 1)
		return def;
	v = atoi (com_argv[i + 1]);
	return (v < lo || v > hi) ? def : v;
}

void VID_Init (const unsigned char *palette)
{
	int	temp, mode, scale;

	temp = scr_disabled_for_loading;
	scr_disabled_for_loading = true;

	Cvar_RegisterVariable (&_enable_mouse);
	Cvar_RegisterVariable (&vid_showload);
	Cvar_RegisterVariable (&vid_nx_mode);
	Cvar_RegisterVariable (&vid_nx_scale);
	Cmd_AddCommand ("vid_nx_apply", VID_NX_Apply_f);
	Cmd_AddCommand ("nx_bench", NX_Bench_f);

	vid.colormap = host_colormap;
	vid.fullbright = 256 - LittleLong (*((int *)vid.colormap + 2048));

	mode = ArgValue ("-nxmode", 0, 0, NX_NUM_MODES - 1);
	scale = ArgValue ("-nxscale", NX_SCALE_SYSTEM, 0, 1);
	if (!VID_NX_SetMode (mode, scale))
	{
		/* The other way of scaling, then the smallest size, before giving up. */
		if (!VID_NX_SetMode (mode, !scale) && !VID_NX_SetMode (0, NX_SCALE_CPU))
			Sys_Error ("Couldn't open the screen");
	}

	VID_SetPalette (palette);

	scr_disabled_for_loading = temp;
	vid_initialized = true;

	vid_menudrawfn = VID_MenuDraw;
	vid_menukeyfn = VID_MenuKey;
}

void VID_Shutdown (void)
{
	if (vid_initialized)
	{
		vid_initialized = false;
		nxhal_trace ("Exit: closing the framebuffer");
		CloseFramebuffer ();
		free (xmap);
		xmap = NULL;
		free (vid_pixels);
		vid_pixels = NULL;
		nxhal_trace ("Exit: framebuffer closed");
	}
}

/* 8-bit picture -> RGBA framebuffer, at the same size. */
static void WriteSame (u8 *dst, u32 stride)
{
	const byte	*src = vid_pixels;
	int		x, y;

	for (y = 0; y < vid.height; y++)
	{
		u32	*row = (u32 *) dst;

		for (x = 0; x < vid.width; x += 4)
		{
			row[x]   = palette_rgba[src[x]];
			row[x+1] = palette_rgba[src[x+1]];
			row[x+2] = palette_rgba[src[x+2]];
			row[x+3] = palette_rgba[src[x+3]];
		}
		src += vid.rowbytes;
		dst += stride;
	}
}

/* 8-bit picture -> RGBA framebuffer of the screen's size: nearest-pixel scaling, rows that repeat are copied. */
static void WriteScaled (u8 *dst, u32 stride)
{
	int		x, y, prev_sy = -1;
	u8		*prev_row = NULL;

	if (bars_done < NX_BUFFERS * 2)	/* each buffer once (twice for safety) after a mode change */
	{
		for (y = 0; y < fb_h; y++)
			memset (dst + y * stride, 0, fb_w * 4);
		bars_done++;
	}

	for (y = 0; y < dst_h; y++)
	{
		const int	sy = y * vid.height / dst_h;
		u8		*out = dst + (dst_y + y) * stride + dst_x * 4;

		if (sy == prev_sy)
		{
			memcpy (out, prev_row, dst_w * 4);
			continue;
		}
		{
			const byte	*src = vid_pixels + sy * vid.rowbytes;
			u32		*row = (u32 *) out;

			for (x = 0; x < dst_w; x++)
				row[x] = palette_rgba[src[xmap[x]]];
		}
		prev_sy = sy;
		prev_row = out;
	}
}

void VID_Update (vrect_t *rects)
{
	u32	stride;
	u8	*dst;
	double	t0, t1, t2, t3;

	(void) rects;	/* the whole frame goes out: the swap chain has two buffers */

	if (!fb_open)
		return;

	t0 = NowMs ();
	dst = (u8 *) framebufferBegin (&framebuffer, &stride);	/* waits for a free buffer */
	t1 = NowMs ();
	if (dst)
	{
		if (cur_scale == NX_SCALE_CPU)
			WriteScaled (dst, stride);
		else
			WriteSame (dst, stride);
	}
	t2 = NowMs ();
	framebufferEnd (&framebuffer);	/* Switch 2: converts to the display's tiled layout, then presents */
	t3 = NowMs ();

	nx_vidstats.wait_ms += t1 - t0;
	nx_vidstats.write_ms += t2 - t1;
	nx_vidstats.end_ms += t3 - t2;
	nx_vidstats.frames++;
}

void D_BeginDirectRect (int x, int y, byte *pbitmap, int width, int height)
{
	byte	*offset;

	if (!vid_initialized || !vid_pixels)
		return;
	if (x < 0)
		x = vid.width + x - 1;
	offset = vid_pixels + y * vid.rowbytes + x;
	while (height--)
	{
		memcpy (offset, pbitmap, width);
		offset += vid.rowbytes;
		pbitmap += width;
	}
}

void D_EndDirectRect (int x, int y, int width, int height)
{
	(void) x; (void) y; (void) width; (void) height;

	if (vid_initialized)
		VID_Update (NULL);
}

#ifndef H2W
void D_ShowLoadingSize (void)
{
#ifdef DRAW_PROGRESSBARS
	static int	prev_perc;
	int		cur_perc;
	viddef_t	save_vid;

	nxhal_heartbeat ();
	if (!vid_showload.integer || !vid_initialized)
		return;

	cur_perc = loading_stage * 100;
	if (total_loading_size)
		cur_perc += current_loading_size * 100 / total_loading_size;
	if (cur_perc == prev_perc)
		return;
	prev_perc = cur_perc;

	save_vid = vid;
	vid.buffer = vid.direct;

	SCR_DrawLoading();
	VID_Update (NULL);

	vid = save_vid;
#endif
}
#endif

void VID_HandlePause (qboolean paused)
{
	(void) paused;
}

void VID_ToggleFullscreen (void)
{
}

/*
================
NX_Bench_f

Renders 96 frames, turning on the spot (like timerefresh), in every render size and both kinds of scaling, and logs
how long each step took. The view and the mode in use are put back afterwards. Needs a map: the launcher's
benchmark starts the first one and runs this once the client has joined.
================
*/
#define BENCH_FRAMES	96

void NX_Bench_f (void)
{
	static int	tries;
	const int	keep_mode = cur_mode, keep_scale = cur_scale;
	const float	keep_angle = r_refdef.viewangles[1];
	int		mode, scale, i;

	if (cls.state != ca_connected || cls.signon != SIGNONS)
	{
		if (tries++ < 600)	/* about ten seconds: the map is still loading */
		{
			Cbuf_AddText ("wait\nnx_bench\n");
			return;
		}
		Con_Printf ("nx_bench: load a map first\n");
		tries = 0;
		return;
	}
	tries = 0;

	nxhal_log ("Bench: map %s, %d frames per setting, times in ms per frame\n", cl.levelname, BENCH_FRAMES);
	for (scale = 0; scale < 2; scale++)
	{
		for (mode = 0; mode < NX_NUM_MODES; mode++)
		{
			double	t0, render = 0, total;
			nx_vidstats_t	before;

			if (!VID_NX_SetMode (mode, scale))
			{
				nxhal_log ("Bench: %dx%d %s: could not open\n", nx_modes[mode].w, nx_modes[mode].h,
						scale ? "cpu" : "system");
				continue;
			}
			VID_SetPalette (vid_curpal ? vid_curpal : host_basepal);
			SCR_UpdateScreen ();	/* recomputes the view for the new size */
			nxhal_heartbeat ();

			before = nx_vidstats;
			t0 = NowMs ();
			for (i = 0; i < BENCH_FRAMES; i++)
			{
				double	r0;
				vrect_t	vr;

				r_refdef.viewangles[1] = i * 360.0f / BENCH_FRAMES;
				r0 = NowMs ();
				VID_LockBuffer ();
				R_RenderView ();
				VID_UnlockBuffer ();
				render += NowMs () - r0;
				vr.x = r_refdef.vrect.x;
				vr.y = r_refdef.vrect.y;
				vr.width = r_refdef.vrect.width;
				vr.height = r_refdef.vrect.height;
				vr.pnext = NULL;
				VID_Update (&vr);
			}
			total = NowMs () - t0;
			{
				const double	n = BENCH_FRAMES;
				const double	wait = (nx_vidstats.wait_ms - before.wait_ms) / n;
				const double	write = (nx_vidstats.write_ms - before.write_ms) / n;
				const double	end = (nx_vidstats.end_ms - before.end_ms) / n;
				const double	cpu = render / n + write + end;
				Con_Printf ("%4dx%-4d %-6s render %5.2f write %5.2f end %5.2f wait %5.2f: %5.1f fps (%5.1f without vsync)\n",
						nx_modes[mode].w, nx_modes[mode].h, scale ? "cpu" : "system", render / n, write, end,
						wait, 1000.0 * n / total, cpu > 0 ? 1000.0 / cpu : 0);
				nxhal_log ("Bench: %4dx%-4d %-6s render %5.2f write %5.2f end %5.2f wait %5.2f -> %5.1f fps shown, "
						"%5.1f fps of CPU work\n", nx_modes[mode].w, nx_modes[mode].h, scale ? "cpu" : "system",
						render / n, write, end, wait, 1000.0 * n / total, cpu > 0 ? 1000.0 / cpu : 0);
			}
		}
	}

	r_refdef.viewangles[1] = keep_angle;
	if (!VID_NX_SetMode (keep_mode, keep_scale))
		VID_NX_SetMode (0, NX_SCALE_CPU);
	VID_SetPalette (vid_curpal ? vid_curpal : host_basepal);
	nxhal_log ("Bench: done\n");
	Con_Printf ("nx_bench: results are in hexen2.log\n");
}
