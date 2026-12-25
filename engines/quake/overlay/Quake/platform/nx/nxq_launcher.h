/*
Copyright (C) 2026 oUnZe contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/
// nxq_launcher.h - the front end of the Quake port: game, mod and options, before vkQuake starts.
#ifndef NXQ_LAUNCHER_H
#define NXQ_LAUNCHER_H
#ifdef __cplusplus
extern "C" {
#endif

#define NXQ_MAX_ARGS 48

typedef struct nxq_launch_s
{
	char  basedir[256];             // the data folder vkQuake runs on (-basedir)
	int	  argc;                     // vkQuake's arguments, argv[0] included
	char *argv[NXQ_MAX_ARGS];
	int	  tv_res;                   // nxhal_set_video_mode's docked_mode
	int	  fps_mode;                 // nxhal_set_video_mode's fps_mode
} nxq_launch_t;

// Shows the launcher. Returns 0 when the player leaves (back to the homebrew menu), 1 to start the game.
int NXQ_RunLauncher (nxq_launch_t *out, const char *self);
// The settings file (log level, language) is read before the launcher shows: called first thing in main.
void NXQ_ApplyEarlySettings (void);

#ifdef __cplusplus
}
#endif
#endif
