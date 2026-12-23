/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * =======================================================================
 *
 * The client's half of what the re-release's game code adds: the
 * compass (the arrows of the way and the icon of the place, svc_help_path
 * and svc_poi) and the moves of the player with its rules. The looks
 * follow Q2PRO's rerelease-game branch (Paril), CL_AddHelpPath and
 * SCR_DrawPOIs.
 *
 * =======================================================================
 */

#include "header/client.h"
#include "rr_client.h"

#define MAX_MARKERS 160
#define MAX_POIS 32
#define MARKER_TIME 10000

typedef struct
{
	vec3_t origin, angles;
	int start; /* 0: free */
} marker_t;

typedef struct
{
	int id, end; /* end 0: free, -1: stays */
	vec3_t origin;
	int image, color, flags;
} poi_t;

static marker_t markers[MAX_MARKERS];
static int next_marker;
static poi_t pois[MAX_POIS];
static struct model_s *marker_model;

void
CL_RRClear(void)
{
	memset(markers, 0, sizeof(markers));
	memset(pois, 0, sizeof(pois));
	next_marker = 0;
	marker_model = NULL;
}

void
CL_RRRegister(void)
{
	marker_model = R_RegisterModel("models/objects/pointer/tris.md2");
}

void
CL_AddHelpPath(qboolean first, const vec3_t origin, const vec3_t dir)
{
	marker_t *m;

	if (first)
	{
		memset(markers, 0, sizeof(markers));
		next_marker = 0;
	}

	m = &markers[next_marker++ % MAX_MARKERS];
	VectorCopy(origin, m->origin);
	m->origin[2] += 16.0f;
	m->angles[YAW] = atan2f(dir[1], dir[0]) * 180.0f / M_PI;
	m->angles[PITCH] = -atan2f(dir[2], sqrtf(dir[0] * dir[0] + dir[1] * dir[1])) * 180.0f / M_PI;
	m->angles[ROLL] = 0.0f;
	m->start = cl.time ? cl.time : 1;
}

/* They fall into their place, and fade. */
void
CL_AddMarkers(void)
{
	int i;

	if (!marker_model)
	{
		return;
	}

	for (i = 0; i < MAX_MARKERS; i++)
	{
		marker_t *m = &markers[i];
		const int age = cl.time - m->start;
		entity_t ent;

		if (!m->start)
		{
			continue;
		}

		if (age < 0 || age >= MARKER_TIME)
		{
			m->start = 0;
			continue;
		}

		memset(&ent, 0, sizeof(ent));
		VectorCopy(m->origin, ent.origin);

		if (age < 1000)
		{
			ent.origin[2] += 512.0f * powf(1.0f - age / 1000.0f, 8.0f);
		}

		VectorCopy(ent.origin, ent.oldorigin);
		VectorCopy(m->angles, ent.angles);
		VectorSet(ent.scale, 2.5f, 2.5f, 2.5f);
		ent.model = marker_model;
		ent.flags = RF_NOSHADOW | RF_MINLIGHT | RF_TRANSLUCENT;
		ent.alpha = 0.75f * (1.0f - (float)age / MARKER_TIME);
		V_AddEntity(&ent);
	}
}

/* time: milliseconds; 0 stays, 65535 (-1) takes it away. An id of 0 is for those that nobody will name again. */
void
CL_AddPOI(int id, int time, const vec3_t origin, int image, int color, int flags)
{
	poi_t *p = NULL;
	int i;

	id &= 0xffff;

	if (id)
	{
		for (i = 0; i < MAX_POIS; i++)
		{
			if (pois[i].end && pois[i].id == id)
			{
				p = &pois[i];
				break;
			}
		}
	}

	if ((time & 0xffff) == 0xffff)
	{
		if (p)
		{
			p->end = 0;
		}

		return;
	}

	for (i = 0; i < MAX_POIS && !p; i++)
	{
		if (!pois[i].end || (pois[i].end > 0 && pois[i].end <= cl.time))
		{
			p = &pois[i];
		}
	}

	if (!p || image < 0 || image >= MAX_IMAGES)
	{
		return;
	}

	p->id = id;
	p->end = time ? cl.time + (time & 0xffff) : -1;
	VectorCopy(origin, p->origin);
	p->image = image;
	p->color = color;
	p->flags = flags;
}

void
CL_DrawPOIs(void)
{
	const float w = viddef.width, h = viddef.height;
	vec3_t forward, right, up;
	float half_x, half_y, scale;
	int i;

	if (cls.state != ca_active || !cl.refdef.fov_x)
	{
		return;
	}

	AngleVectors(cl.refdef.viewangles, forward, right, up);
	half_x = tanf(cl.refdef.fov_x * M_PI / 360.0f);
	half_y = tanf(cl.refdef.fov_y * M_PI / 360.0f);
	scale = SCR_GetHUDScale();

	for (i = 0; i < MAX_POIS; i++)
	{
		const poi_t *p = &pois[i];
		const char *name;
		float x, y, z, a = 0.99f;
		vec3_t d;
		int pw, ph;

		if (!p->end || (p->end > 0 && p->end <= cl.time))
		{
			continue;
		}

		name = cl.configstrings[CS_IMAGES + p->image];

		if (!name[0])
		{
			continue;
		}

		Draw_GetPicSize(&pw, &ph, name);

		if (pw <= 0 || ph <= 0)
		{
			continue;
		}

		VectorSubtract(p->origin, cl.refdef.vieworg, d);
		z = DotProduct(d, forward);
		x = DotProduct(d, right) / half_x;
		y = DotProduct(d, up) / half_y;

		if (z > 1.0f)
		{
			x /= z;
			y /= z;
		}
		else
		{
			/* behind: at the edge of the side to turn to */
			x = (x < 0) ? -1.0f : 1.0f;
			y = -0.5f;
		}

		pw *= scale;
		ph *= scale;
		x = (x * 0.5f + 0.5f) * w - pw * 0.5f;
		y = (0.5f - y * 0.5f) * h - ph * 0.5f;
		x = Q_clamp(x, w * 0.04f, w * 0.96f - pw);
		y = Q_clamp(y, h * 0.06f, h * 0.80f - ph);

		if (p->flags & 1) /* not in front of what is being aimed at */
		{
			const float dx = x + (pw - w) * 0.5f, dy = y + (ph - h) * 0.5f;
			a *= Q_clamp(sqrtf(dx * dx + dy * dy) / (pw * 3.0f), 0.25f, 1.0f);
		}

		if (p->end > 0 && p->end - cl.time < 1000)
		{
			a *= (p->end - cl.time) / 1000.0f;
		}

		/* of the palette, the game uses its greens (208...) and its reds */
		if (p->color >= 208 && p->color < 224)
		{
			Draw_PicTint(x, y, pw, ph, name, 0.1f, 1.0f, 0.1f, a);
		}
		else if (p->color >= 240 && p->color < 248)
		{
			Draw_PicTint(x, y, pw, ph, name, 1.0f, 0.2f, 0.1f, a);
		}
		else
		{
			Draw_PicTint(x, y, pw, ph, name, 1.0f, 1.0f, 1.0f, a);
		}
	}
}

/*
 * The game code that runs in this same program, if it moves the player by rules of its own.
 */
const rr_client_t *
CL_GameMoves(void)
{
	extern const void *SV_GameClientAPI(void);
	const rr_client_t *rr = SV_GameClientAPI();

	return (rr && rr->version == RR_CLIENT_VERSION && !cl.attractloop) ? rr : NULL;
}
