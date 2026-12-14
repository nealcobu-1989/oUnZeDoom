/* nx_h2.h -- what the ounze-hexen2 platform files share with each other.
 * Copyright (C) 2026  ounze-hexen2 contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef NX_H2_H
#define NX_H2_H

#ifdef __cplusplus
extern "C" {
#endif

#define NX_NUM_MODES	4	/* 640x360, 640x400, 960x540, 1280x720 */
#define NX_SCALE_SYSTEM	0	/* framebuffer of the render size, the display scales it */
#define NX_SCALE_CPU	1	/* framebuffer of the screen's size, we scale */

/* Per-frame costs of presenting, summed since start (vid_nx.c). */
typedef struct
{
	double	wait_ms, write_ms, end_ms;
	unsigned long	frames;
} nx_vidstats_t;
extern nx_vidstats_t	nx_vidstats;

void NX_Bench_f (void);

/* What the launcher hands to the engine (nx_launcher.cpp). */
enum { NXL_QUIT = 0, NXL_PLAY = 1, NXL_BENCH = 2 };
typedef struct
{
	int	action;		/* NXL_* */
	int	portals;	/* 1: Portal of Praevus */
	char	game[64];	/* a mod's folder next to data1, or "" */
	int	mode, scale, fps;	/* vid_nx modes, NX_SCALE_*, 60/40/30 */
	int	gyro;		/* 1: aim with the controller's motion */
	int	music;		/* 0 off, 1 CD tracks (music/trackNN.ogg), 2 MIDI names (music/<name>.ogg) */
	char	extra[256];	/* arguments typed in args.txt */
} nx_launch_t;

/* Shows the launcher and fills *out. 0 if the player chose to quit. */
int nxlauncher_run (nx_launch_t *out);
/* Reads the saved choices without showing anything (no-launcher.txt test switch, or no fonts). */
void nxlauncher_defaults (nx_launch_t *out);

/* nx_data.c */
void NX_PrepareGameData (const char *basedir);
/* Version of data1's paks: 0 missing, 1 retail 1.11 (or other known good), 2 retail 1.03 (needs the patch),
 * 3 unknown/other. Reads only the file sizes. */
int NX_PakVersion (const char *basedir);
/* Runs uHexen2's h2patch on data1 (nx_h2patch.c). Returns the number of files patched, or -1 on an error. */
int NX_RunH2Patch (const char *basedir);

#ifdef __cplusplus
}
#endif

#endif
