/*
 * Copyright (C) 1997-2001 Id Software, Inc.
 * Copyright (c) ZeniMax Media Inc.
 * Copyright (C) 2026 oUnZe contributors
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
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 * =======================================================================
 *
 * Quake II re-release map entities: target_healthbar, func_eye,
 * info_world_text, target_poi, and the info_landmark level transitions.
 *
 * The logic is ported from id Software's Quake II re-release game source
 * (github.com/id-Software/quake2-rerelease-dll, Copyright (c) ZeniMax
 * Media Inc., GPL-2.0) by way of its C port, q2pro-rerelease-dll
 * (github.com/skullernet/q2pro-rerelease-dll, Andrey Nazarov, GPL-2.0):
 * g_target.c, g_func.c, g_misc.c, p_client.c and p_hud.c there.
 *
 * =======================================================================
 */

#include "header/local.h"

/* ===================================================================== */

/*
 * QUAKED target_healthbar (0 1 0) (-8 -8 -8) (8 8 8) PVS_ONLY
 *
 * Hook up health bars to monsters.
 * "delay" is how long to show the health bar for after death.
 * "message" is their name
 */

#define SPAWNFLAG_HEALTHBAR_PVS_ONLY 1

void
use_target_healthbar(edict_t *ent, edict_t *other, edict_t *activator)
{
	edict_t *target;
	int i;

	if (!ent)
	{
		return;
	}

	target = G_PickTarget(ent->target);

	if (!target || (ent->health != target->spawn_count))
	{
		if (target)
		{
			gi.dprintf("%s at %s: target %s changed from what it used to be\n",
					ent->classname, vtos(ent->s.origin), target->classname);
		}
		else
		{
			gi.dprintf("%s at %s: no target\n", ent->classname, vtos(ent->s.origin));
		}

		G_FreeEdict(ent);
		return;
	}

	for (i = 0; i < MAX_HEALTH_BARS; i++)
	{
		if (level.health_bar_entities[i])
		{
			continue;
		}

		ent->enemy = target;
		level.health_bar_entities[i] = ent;
		gi.configstring(CS_HEALTH_BAR_NAME, ent->message);
		return;
	}

	gi.dprintf("%s at %s: too many health bars\n", ent->classname, vtos(ent->s.origin));
	G_FreeEdict(ent);
}

void
check_target_healthbar(edict_t *ent)
{
	edict_t *target;

	if (!ent)
	{
		return;
	}

	target = G_PickTarget(ent->target);

	if (!target || !(target->svflags & SVF_MONSTER))
	{
		if (target)
		{
			gi.dprintf("%s at %s: target %s does not appear to be a monster\n",
					ent->classname, vtos(ent->s.origin), target->classname);
		}

		G_FreeEdict(ent);
		return;
	}

	/* just for sanity check */
	ent->health = target->spawn_count;
}

void
SP_target_healthbar(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		G_FreeEdict(self);
		return;
	}

	if (!self->target || !*self->target)
	{
		gi.dprintf("%s at %s: missing target\n", self->classname, vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	if (!self->message)
	{
		gi.dprintf("%s at %s: missing message\n", self->classname, vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	self->use = use_target_healthbar;
	self->think = check_target_healthbar;
	/* after the monsters have spawned (the re-release waits 25 ms) */
	self->nextthink = level.time + FRAMETIME;
}

/* One byte per bar: 0 hidden, 1 dead, 2..255 health. */
static int
G_EncodeHealthBar(int bar)
{
	edict_t *ent = level.health_bar_entities[bar];
	edict_t *enemy;
	float percent;
	int value;

	if (!ent)
	{
		return 0;
	}

	if (!ent->inuse)
	{
		level.health_bar_entities[bar] = NULL;
		return 0;
	}

	if (ent->timestamp)
	{
		if (ent->timestamp < level.time)
		{
			level.health_bar_entities[bar] = NULL;
			return 0;
		}

		return 1;
	}

	enemy = ent->enemy;

	if (!enemy)
	{
		level.health_bar_entities[bar] = NULL;
		return 0;
	}

	/* not spawned yet: the Makron thrown out by Jorg (see RR_HealthBarRetarget) */
	if (enemy->inuse && enemy->max_health <= 0)
	{
		return 1;
	}

	/* enemy dead */
	if (!enemy->inuse || (enemy->health <= 0))
	{
		/* hack for Makron: Jorg dies before the Makron comes out */
		if (enemy->monsterinfo.aiflags & AI_DOUBLE_TROUBLE)
		{
			return 1;
		}

		if (ent->delay)
		{
			ent->timestamp = level.time + ent->delay;
			return 1;
		}

		level.health_bar_entities[bar] = NULL;
		return 0;
	}

	if ((ent->spawnflags & SPAWNFLAG_HEALTHBAR_PVS_ONLY) &&
		!gi.inPVS(ent->s.origin, enemy->s.origin))
	{
		return 0;
	}

	percent = (float)enemy->health / (float)enemy->max_health;
	value = (int)(percent * 254 + 0.5f);

	if (value < 1)
	{
		value = 1;
	}
	else if (value > 254)
	{
		value = 254;
	}

	return 1 + value;
}

int
RR_HealthBarStat(void)
{
	return G_EncodeHealthBar(0) | (G_EncodeHealthBar(1) << 8);
}

/* The bar follows a monster that hands the fight over to another one (Jorg to the Makron). */
void
RR_HealthBarRetarget(const edict_t *from, edict_t *to)
{
	int i;

	for (i = 0; i < MAX_HEALTH_BARS; i++)
	{
		if (level.health_bar_entities[i] && (level.health_bar_entities[i]->enemy == from))
		{
			level.health_bar_entities[i]->enemy = to;
		}
	}
}

/* ===================================================================== */

/*
 * QUAKED func_eye (0 1 0) ?
 * Camera-like eye that can track entities.
 * "pathtarget" point to an info_notnull (which gets freed after spawn) to automatically set
 * the eye_position
 * "target"/"killtarget"/"delay"/"message" target keys to fire when we first spot a player
 * "eye_position" manually set the eye position; note that this is in "forward right up" format, relative to
 * the origin of the brush and using the entity's angles
 * "radius" default 512, detection radius for entities
 * "speed" default 45, how fast, in degrees per second, we should move on each axis to reach the target
 * "vision_cone" default 0.5 for half cone; how wide the cone of vision should be (relative to their initial angles)
 * "wait" default 0, the amount of time to wait before returning to neutral angles
 */

#define SPAWNFLAG_FUNC_EYE_FIRED_TARGETS 0x20000 /* internal use only */

void
func_eye_think(edict_t *self)
{
	float closest_dist = 999999.0f;
	edict_t *closest_player = NULL;
	vec3_t wanted_angles, fwd, rgt, up, eye_pos;
	int i;

	if (!self)
	{
		return;
	}

	/* find enemy to track */
	for (i = 1; i <= game.maxclients; i++)
	{
		edict_t *player = &g_edicts[i];
		vec3_t dir;
		float dist;

		if (!player->inuse)
		{
			continue;
		}

		VectorSubtract(player->s.origin, self->s.origin, dir);
		dist = VectorNormalize(dir);

		if (DotProduct(dir, self->movedir) < self->yaw_speed)
		{
			continue;
		}

		if (dist >= self->dmg_radius)
		{
			continue;
		}

		if (dist < closest_dist)
		{
			closest_player = player;
			closest_dist = dist;
		}
	}

	self->enemy = closest_player;

	/* tracking player */
	AngleVectors(self->s.angles, fwd, rgt, up);

	VectorCopy(self->s.origin, eye_pos);
	VectorMA(eye_pos, self->move_origin[0], fwd, eye_pos);
	VectorMA(eye_pos, self->move_origin[1], rgt, eye_pos);
	VectorMA(eye_pos, self->move_origin[2], up, eye_pos);

	if (self->enemy)
	{
		vec3_t dir;

		if (!(self->spawnflags & SPAWNFLAG_FUNC_EYE_FIRED_TARGETS))
		{
			G_UseTargets(self, self->enemy);
			self->spawnflags |= SPAWNFLAG_FUNC_EYE_FIRED_TARGETS;
		}

		VectorSubtract(self->enemy->s.origin, eye_pos, dir);
		VectorNormalize(dir);
		vectoangles(dir, wanted_angles);

		self->s.frame = 2;
		self->timestamp = level.time + self->wait;
	}
	else
	{
		if (self->timestamp <= level.time)
		{
			/* return to neutral */
			VectorCopy(self->move_angles, wanted_angles);
			self->s.frame = 0;
		}
		else
		{
			VectorCopy(self->s.angles, wanted_angles);
		}
	}

	for (i = 0; i < 2; i++)
	{
		float current = anglemod(self->s.angles[i]);
		float ideal = wanted_angles[i];
		float move;

		if (current == ideal)
		{
			continue;
		}

		move = ideal - current;

		if (ideal > current)
		{
			if (move >= 180)
			{
				move = move - 360;
			}
		}
		else
		{
			if (move <= -180)
			{
				move = move + 360;
			}
		}

		if (move > 0)
		{
			if (move > self->speed)
			{
				move = self->speed;
			}
		}
		else
		{
			if (move < -self->speed)
			{
				move = -self->speed;
			}
		}

		self->s.angles[i] = anglemod(current + move);
	}

	self->nextthink = level.time + FRAMETIME;
}

void
func_eye_setup(edict_t *self)
{
	edict_t *eye_pos;

	if (!self)
	{
		return;
	}

	eye_pos = G_PickTarget(self->pathtarget);

	if (!eye_pos)
	{
		gi.dprintf("%s at %s: bad target\n", self->classname, vtos(self->s.origin));
	}
	else
	{
		VectorSubtract(eye_pos->s.origin, self->s.origin, self->move_origin);
	}

	VectorCopy(self->move_origin, self->movedir);
	VectorNormalize(self->movedir);

	self->think = func_eye_think;
	self->nextthink = level.time + FRAMETIME;
}

void
SP_func_eye(edict_t *ent)
{
	if (!ent)
	{
		return;
	}

	ent->movetype = MOVETYPE_PUSH;
	ent->solid = SOLID_BSP;
	gi.setmodel(ent, ent->model);

	if (!st.radius)
	{
		ent->dmg_radius = 512;
	}
	else
	{
		ent->dmg_radius = st.radius;
	}

	if (!ent->speed)
	{
		ent->speed = 45;
	}

	/* set vision cone */
	if (st.vision_cone && *st.vision_cone)
	{
		ent->yaw_speed = (float)strtod(st.vision_cone, NULL);
	}

	if (!ent->yaw_speed)
	{
		ent->yaw_speed = 0.5f;
	}

	VectorCopy(st.eye_position, ent->move_origin);

	ent->speed *= FRAMETIME;
	VectorCopy(ent->s.angles, ent->move_angles);

	ent->wait = 1.0f;

	if (ent->pathtarget)
	{
		ent->think = func_eye_setup;
		ent->nextthink = level.time + FRAMETIME;
	}
	else
	{
		vec3_t right, up, move_origin;

		ent->think = func_eye_think;
		ent->nextthink = level.time + FRAMETIME;

		AngleVectors(ent->move_angles, ent->movedir, right, up);

		VectorCopy(ent->move_origin, move_origin);
		VectorScale(ent->movedir, move_origin[0], ent->move_origin);
		VectorMA(ent->move_origin, move_origin[1], right, ent->move_origin);
		VectorMA(ent->move_origin, move_origin[2], up, ent->move_origin);
	}

	gi.linkentity(ent);
}

/* ===================================================================== */

/*
 * QUAKED info_world_text (1.0 1.0 0.0) (-16 -16 0) (16 16 32)
 * designer placed in world text for debugging.
 *
 * The re-release draws the text only with its debug drawing interface,
 * which players never see; here it keeps its use/target logic, so maps
 * that chain triggers through it still work, and draws nothing.
 */

#define SPAWNFLAG_WORLD_TEXT_START_OFF 1
#define SPAWNFLAG_WORLD_TEXT_TRIGGER_ONCE 2
#define SPAWNFLAG_WORLD_TEXT_REMOVE_ON_TRIGGER 4

void
info_world_text_think(edict_t *self)
{
	/* debug text only: nothing to draw */
}

void
info_world_text_use(edict_t *self, edict_t *other, edict_t *activator)
{
	if (!self)
	{
		return;
	}

	if (!self->activator)
	{
		self->activator = activator;
		info_world_text_think(self);
	}
	else
	{
		self->nextthink = 0;
		self->activator = NULL;
	}

	if (self->spawnflags & SPAWNFLAG_WORLD_TEXT_TRIGGER_ONCE)
	{
		self->use = NULL;
	}

	if (self->target)
	{
		edict_t *target = G_PickTarget(self->target);

		if (target && target->use && (target != self))
		{
			target->use(target, self, self);
		}
	}

	if (self->spawnflags & SPAWNFLAG_WORLD_TEXT_REMOVE_ON_TRIGGER)
	{
		G_FreeEdict(self);
	}
}

void
SP_info_world_text(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (!self->message)
	{
		gi.dprintf("%s at %s: no message\n", self->classname, vtos(self->s.origin));
		G_FreeEdict(self);
		return;
	}

	self->use = info_world_text_use;
	self->svflags |= SVF_NOCLIENT;

	if (!(self->spawnflags & SPAWNFLAG_WORLD_TEXT_START_OFF))
	{
		self->activator = self;
	}
}

/* ===================================================================== */

/*
 * QUAKED target_poi (1 0 0) (-4 -4 -4) (4 4 4) NEAREST DUMMY DYNAMIC
 * [Paril-KEX] point of interest for help in player navigation.
 *
 * The re-release shows it on its compass, which this game has not got:
 * the entity is accepted (so maps load without warnings and targets that
 * point at it are valid) and does nothing when used.
 */

void
target_poi_use(edict_t *ent, edict_t *other, edict_t *activator)
{
}

void
SP_target_poi(edict_t *self)
{
	if (!self)
	{
		return;
	}

	if (deathmatch->value)
	{
		/* auto-remove for deathmatch */
		G_FreeEdict(self);
		return;
	}

	self->use = target_poi_use;
	self->svflags |= SVF_NOCLIENT;
}

/* ===================================================================== */

/*
 * info_landmark: seamless level transitions. target_changelevel stores
 * where the player stands relative to its landmark (and the velocity and
 * view angles, un-rotated by the landmark's angles); the next map places
 * the player at the same spot relative to its landmark of the same name.
 */

#define SPAWNFLAG_LANDMARK_KEEP_Z 1

/* axis[0] forward, axis[1] left, axis[2] up, as the re-release's AnglesToAxis */
static void
RR_AnglesToAxis(const vec3_t angles, vec3_t axis[3])
{
	AngleVectors(angles, axis[0], axis[1], axis[2]);
	VectorInverse(axis[1]);
}

static void
RR_TransposeAxis(vec3_t axis[3])
{
	float temp;

	temp = axis[0][1]; axis[0][1] = axis[1][0]; axis[1][0] = temp;
	temp = axis[0][2]; axis[0][2] = axis[2][0]; axis[2][0] = temp;
	temp = axis[1][2]; axis[1][2] = axis[2][1]; axis[2][1] = temp;
}

static void
RR_RotatePoint(vec3_t point, vec3_t axis[3])
{
	vec3_t temp;

	VectorCopy(point, temp);
	point[0] = DotProduct(temp, axis[0]);
	point[1] = DotProduct(temp, axis[1]);
	point[2] = DotProduct(temp, axis[2]);
}

/* called by use_target_changelevel once the client's landmark_name is set */
void
RR_LandmarkStore(edict_t *activator, const edict_t *landmark)
{
	gclient_t *client;
	vec3_t axis[3];

	if (!activator || !activator->client || !landmark)
	{
		return;
	}

	client = activator->client;

	/* get relative vector to landmark pos, and unrotate by the landmark
	   angles in preparation to be rotated by the next map */
	VectorSubtract(activator->s.origin, landmark->s.origin, client->landmark_rel_pos);

	RR_AnglesToAxis(landmark->s.angles, axis);
	RR_TransposeAxis(axis);
	RR_RotatePoint(client->landmark_rel_pos, axis);
	RR_RotatePoint(client->oldvelocity, axis);

	/* unrotate our view angles for the next map too */
	VectorSubtract(client->ps.viewangles, landmark->s.angles, client->oldviewangles);
}

/* the velocity to carry over, for PutClientInServer (which clears the client first) */
static vec3_t landmark_velocity;
static qboolean landmark_velocity_set;

qboolean
RR_TryLandmarkSpawn(const edict_t *ent, vec3_t origin, vec3_t angles)
{
	const edict_t *landmark;
	vec3_t point, axis[3];

	landmark_velocity_set = false;

	/* if transitioning from another level with a landmark seamless
	   transition just set the location here */
	if (!ent || !ent->client || !ent->client->landmark_name ||
		!ent->client->landmark_name[0])
	{
		return false;
	}

	landmark = G_PickTarget(ent->client->landmark_name);

	if (!landmark)
	{
		return false;
	}

	VectorCopy(ent->client->landmark_rel_pos, point);

	/* rotate our relative landmark into our new landmark's frame of reference */
	RR_AnglesToAxis(landmark->s.angles, axis);
	RR_RotatePoint(point, axis);

	VectorAdd(point, landmark->s.origin, point);

	if (landmark->spawnflags & SPAWNFLAG_LANDMARK_KEEP_Z)
	{
		point[2] = origin[2];
	}

	VectorCopy(point, origin);
	VectorAdd(ent->client->oldviewangles, landmark->s.angles, angles);

	/* rotate the velocity that we grabbed from the map */
	VectorCopy(ent->client->oldvelocity, landmark_velocity);
	RR_RotatePoint(landmark_velocity, axis);
	landmark_velocity_set = true;

	return true;
}

/* called by PutClientInServer once the client has been cleared */
void
RR_LandmarkRestoreVelocity(edict_t *ent)
{
	if (ent && landmark_velocity_set)
	{
		VectorCopy(landmark_velocity, ent->velocity);
	}

	landmark_velocity_set = false;

	/* give us one free fall ticket even if we didn't spawn from landmark:
	   the first landing does no damage and makes no noise */
	if (ent && ent->client && !deathmatch->value)
	{
		ent->client->landmark_free_fall = true;
	}
}

/* ===================================================================== */

/*
 * QUAKED trigger_safe_fall (.5 .5 .5) ?
 *
 * Players that touch this trigger in the air are granted one safe
 * landing (used by community maps made for the re-release).
 */
void
trigger_safe_fall_touch(edict_t *self, edict_t *other, const cplane_t *plane /* unused */,
		const csurface_t *surf /* unused */)
{
	if (self && other && other->client && !other->groundentity)
	{
		other->client->landmark_free_fall = true;
	}
}

void
SP_trigger_safe_fall(edict_t *self)
{
	if (!self)
	{
		return;
	}

	self->solid = SOLID_TRIGGER;
	self->movetype = MOVETYPE_NONE;
	self->svflags = SVF_NOCLIENT;
	if (self->model)
	{
		gi.setmodel(self, self->model);
	}
	self->touch = trigger_safe_fall_touch;
	gi.linkentity(self);
}
