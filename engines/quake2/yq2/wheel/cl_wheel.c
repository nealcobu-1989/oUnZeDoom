/*
 * Copyright (C) 1997-2001 Id Software, Inc.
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
 * =======================================================================
 *
 * The re-release's weapon wheel (+wheel), item wheel (+wheel2) and weapon
 * carousel (cl_weapnext, cl_weapprev). The look (positions, sizes, fades,
 * slow motion) follows wheel.c of the "rerelease-game" branch of Q2PRO,
 * by Paril and res2k; the pictures are the re-release's own, read from
 * the player's files. The data comes from the game (g_wheel.c).
 *
 * =======================================================================
 */

#include "header/client.h"

#define WHEEL_ITEMS 64

typedef struct
{
	int item, count, on, ammo, ammo_count;
	int order, warn, base;
	char name[MAX_QPATH]; /* icon */
	char icon[MAX_QPATH], selected[MAX_QPATH], ammo_icon[MAX_QPATH];
	float dir[2];
} wheel_slot_t;

typedef struct
{
	qboolean powerups;
	int num, held;
	wheel_slot_t slots[WHEEL_ITEMS];
} wheel_list_t;

/* The re-release's order around the wheel, and the ammo at which the count turns red (5 when not here).
 * The ones of the original campaign always have their place; the others, which only some campaigns and mods have, get one
 * when the player carries them: with room for all of them the pictures were tiny. */
static const struct { const char *icon; int warn, base; } wheel_order[] = {
	{"w_blaster", 0, 1}, {"w_chainfist", 0, 0}, {"w_shotgun", 5, 1}, {"w_sshotgun", 10, 1}, {"w_machinegun", 30, 1},
	{"w_etf_rifle", 30, 0}, {"w_chaingun", 60, 1}, {"a_grenades", 2, 1}, {"a_trap", 1, 0}, {"a_tesla", 1, 0},
	{"w_glauncher", 5, 1}, {"w_proxlaunch", 5, 0}, {"w_rlauncher", 5, 1}, {"w_hyperblaster", 30, 1}, {"w_ripper", 30, 0},
	{"w_heatbeam", 50, 0}, {"w_railgun", 5, 1}, {"w_phallanx", 5, 0}, {"w_bfg", 50, 1}, {"w_disintegrator", 5, 0},
	{"p_compass", 0, 0}, {"p_torch", 0, 0}, {"i_powerscreen", 0, 1}, {"i_powershield", 0, 1}, {"p_nuke", 0, 0},
	{"p_quad", 0, 1}, {"p_quadfire", 0, 0}, {"p_invulnerability", 0, 1}, {"p_cloaker", 0, 0}, {"p_silencer", 0, 1},
	{"p_rebreather", 0, 1}, {"p_envirosuit", 0, 1}, {"p_adrenaline", 0, 1}, {"p_ir", 0, 0}, {"p_double", 0, 0},
	{"p_vengeance", 0, 0}, {"p_hunter", 0, 0}, {"p_defender", 0, 0}, {"p_doppleganger", 0, 0},
	{"tech1", 0, 0}, {"tech2", 0, 0}, {"tech3", 0, 0}, {"tech4", 0, 0}
};

static wheel_list_t wl_in, wl;

static qboolean wheel_held, wheel_ready, wheel_powerups;
static int wheel_selected = -1, wheel_deselect;
static float wheel_pos[2], wheel_timer;

static qboolean carousel_open;
static int carousel_pending, carousel_item, carousel_close;

static cvar_t *cl_wheel_slowmo, *cl_wheel_timeout;

/* The wheels need the game of this file: our own. Elsewhere the buttons fall back to the old commands. */
static qboolean
Wheel_Local(void)
{
	return (cls.state == ca_active) && Com_ServerState() && !cl.attractloop;
}

static void
Wheel_Tell(const char *cmd)
{
	MSG_WriteByte(&cls.netchan.message, clc_stringcmd);
	SZ_Print(&cls.netchan.message, cmd);
	cls.forcePacket = true;
}

static qboolean
Wheel_Exists(const char *pic)
{
	int w = 0, h = 0;

	Draw_GetPicSize(&w, &h, pic);

	return (w > 0) && (h > 0);
}

/* The re-release has pictures made for the wheel; the original edition, only the ones of its HUD. */
static void
Wheel_Icon(const char *icon, char *normal, char *selected, size_t size)
{
	static struct { char icon[MAX_QPATH]; int kind; } known[WHEEL_ITEMS * 2];
	static int num_known;
	int i;

	for (i = 0; (i < num_known) && strcmp(known[i].icon, icon); i++)
	{
	}

	Com_sprintf(normal, size, "/pics/wheel/%s.png", icon);

	if (i == num_known)
	{
		if (num_known == ARRLEN(known))
		{
			i = num_known = 0;
		}

		num_known++;
		Q_strlcpy(known[i].icon, icon, sizeof(known[i].icon));
		known[i].kind = Wheel_Exists(normal) ? 1 : 0;

		if (known[i].kind && selected)
		{
			Com_sprintf(selected, size, "/pics/wheel/%s_selected.png", icon);
			known[i].kind += Wheel_Exists(selected) ? 1 : 0;
		}
	}

	if (!known[i].kind)
	{
		Q_strlcpy(normal, icon, size);
	}

	if (selected)
	{
		if (known[i].kind == 2)
		{
			Com_sprintf(selected, size, "/pics/wheel/%s_selected.png", icon);
		}
		else
		{
			Q_strlcpy(selected, normal, size);
		}
	}
}

/* ------------------------------------------------------------------ */

static void
Wheel_Begin_f(void)
{
	memset(&wl_in, 0, sizeof(wl_in));
	wl_in.powerups = (int)strtol(Cmd_Argv(1), NULL, 10) != 0;
}

static void
Wheel_Item_f(void)
{
	wheel_slot_t *s;
	size_t i;

	if ((Cmd_Argc() < 8) || (wl_in.num == WHEEL_ITEMS))
	{
		return;
	}

	s = &wl_in.slots[wl_in.num++];
	s->item = (int)strtol(Cmd_Argv(1), NULL, 10);
	s->count = (int)strtol(Cmd_Argv(2), NULL, 10);
	s->on = (int)strtol(Cmd_Argv(3), NULL, 10);
	s->ammo = (int)strtol(Cmd_Argv(4), NULL, 10);
	s->ammo_count = (int)strtol(Cmd_Argv(5), NULL, 10);
	Q_strlcpy(s->name, Cmd_Argv(6), sizeof(s->name));
	s->order = 1000 + s->item;
	s->warn = 5;

	for (i = 0; i < ARRLEN(wheel_order); i++)
	{
		if (!strcmp(wheel_order[i].icon, s->name))
		{
			s->order = (int)i;
			s->warn = wheel_order[i].warn;
			s->base = wheel_order[i].base;
			break;
		}
	}

	if ((s->item < 0) || (s->item >= MAX_ITEMS))
	{
		wl_in.num--;
		return;
	}

	Wheel_Icon(s->name, s->icon, s->selected, sizeof(s->icon));

	if (strcmp(Cmd_Argv(7), "-"))
	{
		Wheel_Icon(Cmd_Argv(7), s->ammo_icon, NULL, sizeof(s->ammo_icon));
	}
}

static int
Wheel_Compare(const void *a, const void *b)
{
	return ((const wheel_slot_t *)a)->order - ((const wheel_slot_t *)b)->order;
}

static void
Carousel_Cycle(int offset)
{
	int i, n, at = -1;

	for (i = 0; i < wl.num; i++)
	{
		if (wl.slots[i].count && (wl.slots[i].item == carousel_item))
		{
			at = i;
		}
	}

	if (at < 0)
	{
		at = (offset > 0) ? wl.num - 1 : 0;
	}

	for (i = at, n = 0; n < wl.num; n++)
	{
		i = (i + offset + wl.num) % wl.num;

		if (wl.slots[i].count && (!wl.slots[i].ammo || wl.slots[i].ammo_count))
		{
			carousel_item = wl.slots[i].item;
			break;
		}
	}
}

static void
Wheel_End_f(void)
{
	int i, n;

	if (!wl_in.num)
	{
		return;
	}

	for (i = 0, n = 0; i < wl_in.num; i++)
	{
		int k;

		/* some lists have the hand grenades twice */
		for (k = 0; (k < wl_in.num) && ((k == i) || strcmp(wl_in.slots[k].name, wl_in.slots[i].name) ||
			(!wl_in.slots[k].count && (k > i))); k++)
		{
		}

		if (wl_in.slots[i].count || (wl_in.slots[i].base && (k == wl_in.num)))
		{
			wl_in.slots[n++] = wl_in.slots[i];
		}
	}

	wl_in.num = n;

	if (!n)
	{
		return;
	}

	qsort(wl_in.slots, wl_in.num, sizeof(wl_in.slots[0]), Wheel_Compare);

	for (i = 0; i < wl_in.num; i++)
	{
		float a = (float)(M_PI * 2) * i / wl_in.num;

		wl_in.slots[i].dir[0] = sinf(a);
		wl_in.slots[i].dir[1] = -cosf(a);
	}

	wl_in.held = (int)strtol(Cmd_Argv(1), NULL, 10);
	wl = wl_in;

	if (wheel_held && (wl.powerups == wheel_powerups))
	{
		wheel_ready = true;
	}

	if (carousel_pending && !wl.powerups)
	{
		int step = (carousel_pending > 0) ? 1 : -1;

		if (!carousel_open)
		{
			carousel_item = wl.held;
		}

		carousel_open = true;

		for (; carousel_pending; carousel_pending -= step)
		{
			Carousel_Cycle(step);
		}

		carousel_close = Sys_Milliseconds() + (int)cl_wheel_timeout->value;
	}
}

/* ------------------------------------------------------------------ */

static void
Wheel_Open(qboolean powerups)
{
	if (!Wheel_Local())
	{
		Cbuf_AddText(powerups ? "cmd invnext\n" : "cmd weapnext\n");
		return;
	}

	if (cls.key_dest != key_game)
	{
		return;
	}

	carousel_open = false;
	carousel_pending = 0;
	wheel_powerups = powerups;
	wheel_held = true;
	wheel_ready = false;
	wheel_selected = -1;
	wheel_deselect = 0;
	wheel_pos[0] = wheel_pos[1] = 0.0f;
	Wheel_Tell(powerups ? "wheel 1" : "wheel 0");
}

static void
Wheel_Close(qboolean released, qboolean powerups)
{
	if (!wheel_held || (wheel_powerups != powerups))
	{
		return;
	}

	if (released && wheel_ready && (wheel_selected >= 0) && Wheel_Local())
	{
		Wheel_Tell(va("wheel_use %d", wl.slots[wheel_selected].item));
	}

	wheel_held = false;
}

static void Wheel_Down_f(void) { Wheel_Open(false); }
static void Wheel_Up_f(void) { Wheel_Close(true, false); }
static void Wheel2_Down_f(void) { Wheel_Open(true); }
static void Wheel2_Up_f(void) { Wheel_Close(true, true); }

static void
Carousel_Press(int offset)
{
	if (!Wheel_Local())
	{
		Cbuf_AddText((offset > 0) ? "cmd weapnext\n" : "cmd weapprev\n");
		return;
	}

	if (wheel_held)
	{
		return;
	}

	carousel_pending += offset;
	Wheel_Tell("wheel 0");
}

static void Carousel_Next_f(void) { Carousel_Press(1); }
static void Carousel_Prev_f(void) { Carousel_Press(-1); }

/* ------------------------------------------------------------------ */

/* The right stick, -1 to 1. True while a wheel has it. */
qboolean
CL_WheelStick(float x, float y)
{
	if (!wheel_held)
	{
		return false;
	}

	if ((x * x + y * y) > (0.2f * 0.2f))
	{
		wheel_pos[0] = x;
		wheel_pos[1] = y;
	}
	else
	{
		wheel_pos[0] = wheel_pos[1] = 0.0f;
	}

	return true;
}

qboolean
CL_WheelMouse(float x, float y)
{
	if (!wheel_held)
	{
		return false;
	}

	wheel_pos[0] += x / 245.0f;
	wheel_pos[1] += y / 245.0f;

	return true;
}

/* How fast the world goes: it slows down with a wheel open, as in the re-release, when nobody else plays. */
float
CL_WheelTimeScale(void)
{
	if ((wheel_timer <= 0.0f) || !cl_wheel_slowmo || !cl_wheel_slowmo->value ||
		(Cvar_VariableValue("maxclients") > 1))
	{
		return 1.0f;
	}

	return Q_max(0.1f, 1.0f - wheel_timer);
}

void
CL_WheelFrame(void)
{
	static int last;
	int i, now = Sys_Milliseconds();
	float frac = Q_min(now - last, 100) * 0.003f, len;

	last = now;

	if (!Wheel_Local() || (cls.key_dest != key_game) ||
		(cl.frame.playerstate.stats[STAT_HEALTH] <= 0))
	{
		wheel_held = carousel_open = false;
		carousel_pending = 0;

		if (!Wheel_Local())
		{
			wheel_timer = 0.0f;
			wl.num = 0;
			return;
		}
	}

	if (carousel_open && (now >= carousel_close))
	{
		if (carousel_item != wl.held)
		{
			Wheel_Tell(va("wheel_use %d", carousel_item));
		}

		carousel_open = false;
	}

	if (!wheel_held || !wheel_ready)
	{
		wheel_timer = Q_max(0.0f, wheel_timer - frac);
		return;
	}

	wheel_timer = Q_min(1.0f, wheel_timer + frac);
	len = sqrtf(wheel_pos[0] * wheel_pos[0] + wheel_pos[1] * wheel_pos[1]);

	if (len > 1.0f)
	{
		wheel_pos[0] /= len;
		wheel_pos[1] /= len;
		len = 1.0f;
	}

	if (len > 0.57f)
	{
		float best = 0.8f * len; /* the nearest one the player has, within some 37 degrees */

		for (i = 0; i < wl.num; i++)
		{
			float dot = wl.slots[i].dir[0] * wheel_pos[0] + wl.slots[i].dir[1] * wheel_pos[1];

			if (wl.slots[i].count && (dot > best))
			{
				best = dot;
				wheel_selected = i;
				wheel_deselect = 0;
			}
		}
	}
	else if ((wheel_selected >= 0) && !wheel_deselect)
	{
		wheel_deselect = now + 200;
	}

	if (wheel_deselect && (now > wheel_deselect))
	{
		wheel_selected = -1;
		wheel_deselect = 0;
	}
}

/* ------------------------------------------------------------------ */

static void
Wheel_Pic(float x, float y, float size, const char *pic, float shadow, float alpha)
{
	if (shadow > 0.0f)
	{
		Draw_PicTint(x + shadow, y + shadow, size, size, pic, 0.0f, 0.0f, 0.0f, alpha);
	}

	Draw_PicTint(x, y, size, size, pic, 1.0f, 1.0f, 1.0f, alpha);
}

/* a number, centred, with the figures of the HUD (which has red ones) */
static void
Wheel_Number(float x, float y, float h, int n, qboolean red, float alpha)
{
	char text[16];
	int i, len;

	Com_sprintf(text, sizeof(text), "%d", n);
	len = (int)strlen(text);
	x -= len * h * 0.65f * 0.5f;

	for (i = 0; i < len; i++, x += h * 0.65f)
	{
		char pic[16];

		if (text[i] == '-')
		{
			continue;
		}

		Com_sprintf(pic, sizeof(pic), "%snum_%c", red ? "a" : "", text[i]);
		Draw_PicTint(x + h * 0.08f, y + h * 0.08f, h * 0.67f, h, pic, 0.0f, 0.0f, 0.0f, alpha);
		Draw_PicTint(x, y, h * 0.67f, h, pic, 1.0f, 1.0f, 1.0f, alpha);
	}
}

static void
Wheel_Text(float x, float y, float scale, const char *text)
{
	x -= strlen(text) * 4.0f * scale;
	Draw_StringScaled(x, y, scale, false, text);
}

static const char *
Wheel_ItemName(int item)
{
	return cl.configstrings[CS_ITEMS + item];
}

static void
Carousel_Draw(float s)
{
	float cell, icon, x, y = viddef.height * 0.72f;
	int i, num = 0;

	for (i = 0; i < wl.num; i++)
	{
		num += wl.slots[i].count ? 1 : 0;
	}

	cell = Q_min(88.0f * s, viddef.width * 0.92f / Q_max(num, 1));
	icon = cell * 0.92f;
	x = (viddef.width - num * cell) / 2.0f;

	for (i = 0; i < wl.num; i++)
	{
		const wheel_slot_t *slot = &wl.slots[i];
		qboolean selected = (slot->item == carousel_item);

		if (!slot->count)
		{
			continue;
		}

		Wheel_Pic(x, y, icon, selected ? slot->selected : slot->icon, 3.0f * s, 0.999f);

		if (selected)
		{
			static int frame = -1;

			if (frame < 0)
			{
				frame = Wheel_Exists("/pics/carousel/selected.png");
			}

			if (frame)
			{
				Wheel_Pic(x - cell * 0.04f, y - cell * 0.04f, cell, "/pics/carousel/selected.png", 0.0f, 0.999f);
			}

			Wheel_Text(viddef.width / 2.0f, y - 40.0f * s, 2.5f * s, Wheel_ItemName(slot->item));
		}

		if (slot->ammo)
		{
			Wheel_Number(x + icon / 2.0f, y + icon + 6.0f * s, Q_min(28.0f * s, cell * 0.4f), slot->ammo_count,
				slot->ammo_count <= slot->warn, 0.999f);
		}

		x += cell;
	}
}

void
CL_WheelDraw(void)
{
	static const char *circle, *button;
	/* larger than on a PC's monitor: the console's own screen is small, and the television is far */
	const float s = viddef.height / 1080.0f, size = 1000.0f * s, ring = size * 0.2625f;
	float cx, cy = viddef.height / 2.0f, t, alpha, room;
	int i;

	if (carousel_open)
	{
		Carousel_Draw(s);
	}

	if ((wheel_timer <= 0.0f) || !wl.num || (wl.powerups != wheel_powerups))
	{
		return;
	}

	if (!circle)
	{
		circle = Wheel_Exists("/gfx/weaponwheel.png") ? "/gfx/weaponwheel.png" : "/gfx/nxwheel.png";
		button = Wheel_Exists("/gfx/wheelbutton.png") ? "/gfx/wheelbutton.png" : "/gfx/nxbutton.png";
	}

	cx = viddef.width / 2.0f + (wheel_powerups ? -viddef.width : viddef.width) / 4.0f;
	t = 1.0f - wheel_timer;
	alpha = (0.5f + cosf(t * t * (float)M_PI) * 0.5f) * 0.999f;

	Wheel_Pic(cx - size / 2.0f, cy - size / 2.0f, size, circle, 0.0f, alpha);
	room = (float)(M_PI * 2) * ring / wl.num;

	for (i = 0; i < wl.num; i++)
	{
		const wheel_slot_t *slot = &wl.slots[i];
		qboolean selected = (wheel_selected == i);
		float half = Q_min(80.0f * s, room * 0.72f) * (selected ? 0.72f : 0.5f), a = alpha;
		float x = cx + slot->dir[0] * ring, y = cy + slot->dir[1] * ring;
		int count = wl.powerups ? slot->count : slot->ammo_count;
		qboolean show = wl.powerups || slot->ammo, red = !wl.powerups && (count <= slot->warn);

		if (!slot->count)
		{
			continue;
		}

		if (wl.powerups && slot->ammo)
		{
			/* power screen and shield: on or off, and the cells they eat */
			count = slot->ammo_count;
			a *= count ? 1.0f : 0.5f;
		}

		Wheel_Pic(x - half, y - half, half * 2.0f, (selected || slot->on) ? slot->selected : slot->icon, 4.0f * s, a);

		if (show && !selected)
		{
			Wheel_Number(x + half * 0.7f, y + half * 0.5f, Q_min(28.0f * s, half), count, red, alpha);
		}

		if (!selected)
		{
			continue;
		}

		if (alpha > 0.5f)
		{
			Wheel_Text(cx, cy - size / 8.0f, 2.5f * s, Wheel_ItemName(slot->item));
		}

		if (slot->ammo && slot->ammo_icon[0])
		{
			Wheel_Pic(cx - 48.0f * s, cy - 68.0f * s, 96.0f * s, slot->ammo_icon, 3.0f * s, alpha);
			Wheel_Number(cx, cy + 38.0f * s, 56.0f * s, count, red, alpha);
		}
		else if (show)
		{
			Wheel_Number(cx, cy - 28.0f * s, 56.0f * s, count, red, alpha);
		}
	}

	t = 64.0f * s;
	Wheel_Pic(cx + wheel_pos[0] * size * 0.32f - t / 2.0f, cy + wheel_pos[1] * size * 0.32f - t / 2.0f, t,
		button, 0.0f, alpha * 0.5f);
}

void
CL_WheelInit(void)
{
	cl_wheel_slowmo = Cvar_Get("cl_wheel_slowmo", "1", CVAR_ARCHIVE);
	cl_wheel_timeout = Cvar_Get("cl_wheel_timeout", "400", CVAR_ARCHIVE);

	Cmd_AddCommand("+wheel", Wheel_Down_f);
	Cmd_AddCommand("-wheel", Wheel_Up_f);
	Cmd_AddCommand("+wheel2", Wheel2_Down_f);
	Cmd_AddCommand("-wheel2", Wheel2_Up_f);
	Cmd_RemoveCommand("cl_weapnext"); /* passed on to the game until here */
	Cmd_RemoveCommand("cl_weapprev");
	Cmd_AddCommand("cl_weapnext", Carousel_Next_f);
	Cmd_AddCommand("cl_weapprev", Carousel_Prev_f);
	Cmd_AddCommand("wl_begin", Wheel_Begin_f);
	Cmd_AddCommand("wl", Wheel_Item_f);
	Cmd_AddCommand("wl_end", Wheel_End_f);
}
