/* in_nx.c -- controllers for Switch 2 and Switch: buttons as keys, sticks for moving and looking, optional gyro aim.
 *
 * Based on in_nx.c of HeXen2NX (github.com/hazevauks/HeXen2NX): its button table, stick curve and menu repeat.
 * Ours reads the controller through nx_hal (the same layer as the launcher) and adds Joy-Con SL/SR and gyro aiming
 * (sign conventions as in oUnZeDoom's nx_input.cpp).
 * Copyright (C) 1996-1997  Id Software, Inc.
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

#include "nx_hal.h"

#define PITCH_MAX		80.0f
#define PITCH_MIN		-70.0f

#define MENU_STICK_THRESHOLD	0.5f
#define MENU_REPEAT_FIRST	0.40
#define MENU_REPEAT_NEXT	0.12

static cvar_t	joy_deadzone = {"joy_deadzone", "0.15", CVAR_ARCHIVE};
static cvar_t	joy_exponent = {"joy_exponent", "1.8", CVAR_ARCHIVE};	/* look: slower near the center */
static cvar_t	joy_yawspeed = {"joy_yawspeed", "220", CVAR_ARCHIVE};	/* degrees per second */
static cvar_t	joy_pitchspeed = {"joy_pitchspeed", "150", CVAR_ARCHIVE};
static cvar_t	joy_invertpitch = {"joy_invertpitch", "0", CVAR_ARCHIVE};
/* Gyro: 0 off, 1 always, 2 only while ZL is held. The launcher sets it on each start. */
static cvar_t	joy_gyro = {"joy_gyro", "0", CVAR_NONE};
static cvar_t	joy_gyrosens = {"joy_gyrosens", "1.5", CVAR_ARCHIVE};
static cvar_t	joy_gyrodeadzone = {"joy_gyrodeadzone", "1.0", CVAR_ARCHIVE};	/* degrees per second */

typedef struct
{
	uint32_t	mask;
	int	key;		/* in the game, and when binding a button */
	int	menu_key;	/* in the menus and the console, if anything */
	int	sent;		/* what a press sent, for its release to match */
} nx_button_t;

static nx_button_t buttons[] =
{
	{ NXB_PLUS,	K_ESCAPE,	K_ESCAPE,	0 },
	{ NXB_A,	K_NX_A,		K_ENTER,	0 },
	{ NXB_B,	K_NX_B,		K_ESCAPE,	0 },
	{ NXB_X,	K_NX_X,		K_BACKSPACE,	0 },
	{ NXB_Y,	K_NX_Y,		0,		0 },
	{ NXB_L,	K_NX_L,		0,		0 },
	{ NXB_R,	K_NX_R,		0,		0 },
	{ NXB_ZL,	K_NX_ZL,	K_PGUP,		0 },
	{ NXB_ZR,	K_NX_ZR,	K_PGDN,		0 },
	{ NXB_MINUS,	K_NX_MINUS,	0,		0 },
	{ NXB_LSTICK,	K_NX_L3,	0,		0 },
	{ NXB_RSTICK,	K_NX_R3,	0,		0 },
	{ NXB_UP,	K_NX_DUP,	K_UPARROW,	0 },
	{ NXB_DOWN,	K_NX_DDOWN,	K_DOWNARROW,	0 },
	{ NXB_LEFT,	K_NX_DLEFT,	K_LEFTARROW,	0 },
	{ NXB_RIGHT,	K_NX_DRIGHT,	K_RIGHTARROW,	0 },
	{ NXB_SL,	K_NX_SL,	0,		0 },
	{ NXB_SR,	K_NX_SR,	0,		0 }
};

static nx_pad	pad;
static uint32_t	buttons_held;

static int	menu_stick_key;
static double	menu_stick_next;
static double	gyro_last;


static void Force_CenterView_f (void)
{
	cl.viewangles[PITCH] = 0;
}

void IN_ShowMouse (void)
{
}

void IN_HideMouse (void)
{
}

void IN_ActivateMouse (void)
{
}

void IN_DeactivateMouse (void)
{
}

void IN_Commands (void)
{
}

void IN_ClearStates (void)
{
}

void IN_Init (void)
{
	Cvar_RegisterVariable (&joy_deadzone);
	Cvar_RegisterVariable (&joy_exponent);
	Cvar_RegisterVariable (&joy_yawspeed);
	Cvar_RegisterVariable (&joy_pitchspeed);
	Cvar_RegisterVariable (&joy_invertpitch);
	Cvar_RegisterVariable (&joy_gyro);
	Cvar_RegisterVariable (&joy_gyrosens);
	Cvar_RegisterVariable (&joy_gyrodeadzone);

	Cmd_AddCommand ("force_centerview", Force_CenterView_f);

	nxhal_input_init ();
	Con_Printf ("Controller: %s\n", nxhal_pad_name ());
}

void IN_Shutdown (void)
{
	nxhal_rumble (0, 0);
}

void IN_ReInit (void)
{
}

/* Removes the dead zone and rescales the rest to the range of -1 to 1. */
static float StickAxis (float value)
{
	const float	deadzone = joy_deadzone.value;
	float		sign = (value < 0) ? -1.0f : 1.0f;

	value = fabsf(value);
	if (value <= deadzone)
		return 0;
	value = (value - deadzone) / (1.0f - deadzone);
	if (value > 1.0f)
		value = 1.0f;
	return sign * value;
}

static float LookCurve (float value)
{
	const float	sign = (value < 0) ? -1.0f : 1.0f;

	return sign * powf(fabsf(value), joy_exponent.value);
}

static void GyroLook (void)
{
	const double	now = Sys_DoubleTime ();
	const double	dt = gyro_last ? now - gyro_last : 0;
	float		yaw, pitch, roll, dz = joy_gyrodeadzone.value;

	gyro_last = now;
	if (!joy_gyro.integer || dt <= 0 || dt > 0.1)
		return;
	if (joy_gyro.integer == 2 && !(pad.buttons & NXB_ZL))
		return;
	if (!nxhal_read_gyro (&yaw, &pitch, &roll))
		return;
	if (fabsf(yaw) < dz)
		yaw = 0;
	if (fabsf(pitch) < dz)
		pitch = 0;
	cl.viewangles[YAW] += yaw * dt * joy_gyrosens.value;
	cl.viewangles[PITCH] += pitch * dt * joy_gyrosens.value * (joy_invertpitch.integer ? -1.0f : 1.0f);
	if (pitch != 0)
		V_StopPitchDrift ();
}

void IN_Move (usercmd_t *cmd)
{
	float	speed, move, yaw, pitch;

	/* cl.v.cameramode: the view belongs to something else, like a puzzle's camera. */
	if (Key_GetDest() != key_game || cl.v.cameramode)
	{
		gyro_last = 0;
		return;
	}

	/* The same run and haste rules as for the keyboard, in CL_BaseMove. */
	speed = 200.0f;
	if (((cl_forwardspeed.value > 200) ^ (in_speed.state & 1)) && (cl.v.hasted <= 1))
		speed *= cl_movespeedkey.value;
	if (cl.v.hasted)
		speed *= cl.v.hasted;

	move = -StickAxis(pad.ly);	/* nx_pad: positive y is down */
	cmd->forwardmove += move * speed;
	move = StickAxis(pad.lx);
	cmd->sidemove += move * speed * (225.0f / 200.0f);

	yaw = LookCurve(StickAxis(pad.rx));
	pitch = LookCurve(StickAxis(-pad.ry));
	if (joy_invertpitch.integer)
		pitch = -pitch;

	cl.viewangles[YAW] -= yaw * joy_yawspeed.value * host_frametime;

	if (pitch != 0)
	{
		cl.viewangles[PITCH] -= pitch * joy_pitchspeed.value * host_frametime;
		V_StopPitchDrift ();
	}

	GyroLook ();

	if (cl.viewangles[PITCH] > PITCH_MAX)
		cl.viewangles[PITCH] = PITCH_MAX;
	if (cl.viewangles[PITCH] < PITCH_MIN)
		cl.viewangles[PITCH] = PITCH_MIN;
}

/* The left stick steps through the menus like the D-pad, with key repeat. */
static void MenuStickEvents (qboolean in_menu)
{
	const double	now = Sys_DoubleTime();
	int		key = 0;

	if (in_menu)
	{
		if (pad.ly < -MENU_STICK_THRESHOLD)
			key = K_UPARROW;
		else if (pad.ly > MENU_STICK_THRESHOLD)
			key = K_DOWNARROW;
		else if (pad.lx < -MENU_STICK_THRESHOLD)
			key = K_LEFTARROW;
		else if (pad.lx > MENU_STICK_THRESHOLD)
			key = K_RIGHTARROW;
	}

	if (key != menu_stick_key)
	{
		if (menu_stick_key)
			Key_Event (menu_stick_key, false);
		if (key)
			Key_Event (key, true);
		menu_stick_key = key;
		menu_stick_next = now + MENU_REPEAT_FIRST;
	}
	else if (key && now >= menu_stick_next)
	{
		Key_Event (key, true);
		menu_stick_next = now + MENU_REPEAT_NEXT;
	}
}

void IN_SendKeyEvents (void)
{
	const keydest_t	dest = Key_GetDest();
	const qboolean	raw = (dest == key_game || dest == key_menubind);
	size_t		i;
	uint32_t	held, changed;

	nxhal_read_pad (&pad);

	held = pad.buttons;
	changed = held ^ buttons_held;
	buttons_held = held;

	for (i = 0; i < Q_COUNTOF(buttons); i++)
	{
		nx_button_t	*b = &buttons[i];

		if (!(changed & b->mask))
			continue;

		if (held & b->mask)
		{
			b->sent = raw ? b->key : b->menu_key;
			if (b->sent)
				Key_Event (b->sent, true);
		}
		else if (b->sent)
		{
			Key_Event (b->sent, false);
			b->sent = 0;
		}
	}

	MenuStickEvents (!raw);
}
