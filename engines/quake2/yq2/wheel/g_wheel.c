/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * =======================================================================
 *
 * Weapon and item wheels, game side. The client asks for what the player
 * carries ("wheel 0" weapons, "wheel 1" items); the answer is a list of
 * console commands (see client/cl_wheel.c). It is made from the item list
 * of the game, so it knows the items of every game that has this file.
 *
 * =======================================================================
 */

#include "header/local.h"

#define WHEEL_CHUNK 1000

/* NXWHEEL_NUM_ITEMS is filled in by wheel.py: it depends on the game */

static qboolean
Wheel_IsWeapon(const gitem_t *it)
{
	return (it->flags & IT_WEAPON) != 0;
}

static qboolean
Wheel_IsOn(edict_t *ent, const gitem_t *it)
{
	if (!(ent->flags & FL_POWER_ARMOR) || !it->classname)
	{
		return false;
	}

	/* the shield wins when the player has both */
	if (!strcmp(it->classname, "item_power_shield"))
	{
		return true;
	}

	if (!strcmp(it->classname, "item_power_screen"))
	{
		const gitem_t *shield = FindItemByClassname("item_power_shield");

		return !shield || !ent->client->pers.inventory[ITEM_INDEX(shield)];
	}

	return false;
}

static void
Wheel_Send(edict_t *ent, char *text)
{
	if (text[0])
	{
		gi.WriteByte(11); /* svc_stufftext, in every protocol of the server */
		gi.WriteString(text);
		gi.unicast(ent, true);
		text[0] = 0;
	}
}

/* wl_begin; wl <item> <count> <on> <ammo item> <ammo count> <icon> <ammo icon>; ... wl_end <weapon in hand> */
static void
Wheel_List(edict_t *ent, qboolean powerups)
{
	char text[WHEEL_CHUNK + MAX_QPATH * 3];
	const gitem_t *held;
	int i;

	Com_sprintf(text, sizeof(text), "wl_begin %d\n", powerups);

	for (i = 1; i < NXWHEEL_NUM_ITEMS; i++)
	{
		const gitem_t *it = &itemlist[i], *ammo;
		int ammo_index = 0;

		if (!it->use || !it->pickup_name || !it->icon ||
			(it->flags & IT_KEY) || (Wheel_IsWeapon(it) == powerups))
		{
			continue;
		}

#ifdef HIDE_FROM_INVENTORY /* Zaero */
		if (it->hideFlags & HIDE_FROM_INVENTORY)
		{
			continue;
		}
#endif

		ammo = it->ammo ? FindItem((char *)it->ammo) : NULL;

		if (!ammo && powerups && it->classname && !strncmp(it->classname, "item_power_s", 12))
		{
			ammo = FindItem("Cells");
		}

		if (ammo)
		{
			ammo_index = ITEM_INDEX(ammo);
		}

		if (strlen(text) > WHEEL_CHUNK)
		{
			Wheel_Send(ent, text);
		}

		Com_sprintf(text + strlen(text), sizeof(text) - strlen(text), "wl %d %d %d %d %d %s %s\n",
			i, ent->client->pers.inventory[i], Wheel_IsOn(ent, it), ammo_index,
			ammo_index ? ent->client->pers.inventory[ammo_index] : 0,
			it->icon, (ammo && ammo->icon) ? ammo->icon : "-");
	}

	Wheel_Send(ent, text);

	held = ent->client->newweapon ? ent->client->newweapon : ent->client->pers.weapon;
	Com_sprintf(text, sizeof(text), "wl_end %d\n", held ? (int)ITEM_INDEX(held) : 0);
	Wheel_Send(ent, text);
}

/* true when the command was one of the wheels' */
qboolean
Wheel_Command(edict_t *ent, const char *cmd)
{
	if (!strcmp(cmd, "wheel"))
	{
		Wheel_List(ent, atoi(gi.argv(1)) != 0);
		return true;
	}

	if (!strcmp(cmd, "wheel_use"))
	{
		int i = atoi(gi.argv(1));

		if ((i > 0) && (i < NXWHEEL_NUM_ITEMS) && itemlist[i].use &&
			!(itemlist[i].flags & IT_KEY) && ent->client->pers.inventory[i])
		{
			itemlist[i].use(ent, &itemlist[i]);
		}

		return true;
	}

	return false;
}
