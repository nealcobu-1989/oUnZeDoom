/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * =======================================================================
 *
 * What the re-release's game code offers to the client of the same
 * program (rr_bridge.cpp gives it, cl_rrgame.c and cl_prediction.c use
 * it): moving the player with its own rules.
 *
 * =======================================================================
 */
#ifndef RR_CLIENT_H
#define RR_CLIENT_H

#define RR_CLIENT_VERSION 1

typedef struct {
	int version;
	/* The state of a snapshot: origin as in the message, velocity from ps (a pmove_state_t). */
	int (*predict_begin)(int client, const void *ps, const int *origin);
	/* One command: takes pm->cmd (pm is a pmove_t), leaves the results in pm and the origin. */
	void (*predict_step)(void *pm, int *origin);
} rr_client_t;

#endif
