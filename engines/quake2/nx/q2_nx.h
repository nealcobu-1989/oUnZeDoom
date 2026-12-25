// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// q2_nx.h - what the port's own files share with each other and with the patched Q2PRO sources.
#pragma once
#include <stdbool.h>
#include "nx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { NXQ2_RERELEASE = 0, NXQ2_CLASSIC = 1 };

// Set by the launcher before the engine starts (q2_main.c).
extern int nxq2_edition;            // NXQ2_RERELEASE or NXQ2_CLASSIC
extern char nxq2_basedir[256];       // sdmc:/switch/quake2/rerelease or .../classic
extern char nxq2_homedir[256];       // sdmc:/switch/quake2/home/rerelease or .../classic

// Options from the launcher (profiles/_launcher.txt).
typedef struct {
    int res_mode;       // nxhal_set_video_mode
    int fps_mode;
    int gyro;           // 0 off, 1 always, 2 while ZL is held
    float gyro_sens;    // degrees turned per degree the controller turns
    int invert_y;       // right stick and gyro pitch
    float stick_sens;   // right stick: degrees per second at full tilt / 180
    int abxy;           // 0 by label (A confirms), 1 by position (Xbox style: B confirms)
    int id_game;        // Yamagi build: the re-release's own game code instead of Yamagi's
    int gl_es;          // 1 OpenGL ES 3 (default), 0 desktop OpenGL
} nxq2_options_t;
extern nxq2_options_t nxq2_opt;

int nxq2_run(int argc, char **argv);         // q2_sys.c: the engine, until it quits
void nxq2_exec_defaults(bool game_change);  // q2_input.c: controller bindings and Switch defaults
// q2_input.c, called from CL_UpdateCmd: analog movement (left stick) and look (right stick, gyro), in game only.
void nxq2_pad_move(float *localmove, float *viewangles, int msec);
void nxq2_pump_input(void);                 // q2_input.c, called from the video driver's pump_events
void nxq2_input_shutdown(void);

#ifdef __cplusplus
}
#endif
