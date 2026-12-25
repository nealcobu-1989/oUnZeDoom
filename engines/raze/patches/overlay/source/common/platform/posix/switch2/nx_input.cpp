// Based on Raze's posix/sdl/i_input.cpp and i_joystick.cpp, and oUnZeDoom's switch2/nx_input.cpp.
// Copyright 2005-2016 Randy Heit (Marisa Heit)
// Copyright 2010-2016 Christoph Oelckers
// Copyright 2017-2025 GZDoom Maintainers and Contributors
// Copyright 2025-2026 UZDoom Maintainers and Contributors
// Copyright 2026 UZDoom for Switch 2 contributors (oUnZeDoom); adapted for oUnZe Raze
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_input.cpp - Switch 2 / Switch: controllers, gyro, rumble and keyboard for Raze (replaces SDL's i_input.cpp and
// i_joystick.cpp). Raze's controller model is the older ZDoom one: each stick axis is mapped to a game axis (turn,
// look, move, strafe); buttons are KEY_PAD_* keys bound in commonbinds.txt. Raze has no rumble API, so rumble follows
// the screen's pain flash (NX_RumbleFromBlend, called from DrawFullscreenBlends).
#include <math.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#include "basics.h"
#include "c_buttons.h"
#include "c_cvars.h"
#include "d_eventbase.h"
#include "d_gui.h"
#include "engineerrors.h"
#include "i_interface.h"
#include "keydef.h"
#include "m_joy.h"
#include "tarray.h"
#include "dikeys.h"
#include "nx_hal.h"

bool GUICapture;

CVAR(Bool, use_mouse, true, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)

// Gyro: 0 off, 1 always, 2 only while ZL is held
CVAR(Int, nx_gyro, 1, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Float, nx_gyro_sens_x, 1.5f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Float, nx_gyro_sens_y, 1.2f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Bool, nx_gyro_invert_x, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Bool, nx_gyro_invert_y, false, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
// Turn axis: 0 = yaw, 1 = roll (steering-wheel style), 2 = both added
CVAR(Int, nx_gyro_turn_axis, 0, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
CVAR(Float, nx_gyro_deadzone, 1.0f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG) // degrees/s
// Face buttons: 0 = by label (A confirms, Switch style), 1 = by position (Xbox style)
CVAR(Int, nx_abxy, 0, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)
// Rumble strength: 0 off, 1 normal, up to 2
CVAR(Float, nx_rumble, 1.0f, CVAR_ARCHIVE|CVAR_GLOBALCONFIG)

static uint64_t Ticks() { uint64_t t; asm volatile("mrs %0, cntpct_el0":"=r"(t)); return t; }
static uint64_t TickFreq() { uint64_t f; asm volatile("mrs %0, cntfrq_el0":"=r"(f)); return f; }

// ------------------------------------------------------------------ the controller

enum { AX_LX, AX_LY, AX_RX, AX_RY, AX_COUNT };

class NXJoystick : public IJoystickConfig
{
public:
	NXJoystick()
	{
		SetDefaultConfig();
		M_LoadJoystickConfig(this);
	}
	~NXJoystick()
	{
		M_SaveJoystickConfig(this);
	}

	FString GetName() override { return nxhal_pad_name(); }
	float GetSensitivity() override { return Multiplier; }
	void SetSensitivity(float scale) override { Multiplier = scale; }
	int GetNumAxes() override { return AX_COUNT; }
	float GetAxisDeadZone(int a) override { return Axes[a].DeadZone; }
	EJoyAxis GetAxisMap(int a) override { return Axes[a].GameAxis; }
	const char *GetAxisName(int a) override { return Axes[a].Name.GetChars(); }
	float GetAxisScale(int a) override { return Axes[a].Multiplier; }
	void SetAxisDeadZone(int a, float z) override { Axes[a].DeadZone = clamp(z, 0.000001f, 1.f); }
	void SetAxisMap(int a, EJoyAxis g) override { Axes[a].GameAxis = g; }
	void SetAxisScale(int a, float s) override { Axes[a].Multiplier = s; }
	bool GetEnabled() override { return Enabled; }
	void SetEnabled(bool e) override { Enabled = e; }
	bool AllowsEnabledInBackground() override { return false; }
	bool GetEnabledInBackground() override { return false; }
	void SetEnabledInBackground(bool) override {}
	bool IsSensitivityDefault() override { return Multiplier == 1.0f; }
	bool IsAxisDeadZoneDefault(int a) override { return Axes[a].DeadZone == DefaultDeadZone; }
	bool IsAxisMapDefault(int a) override { return Axes[a].GameAxis == DefaultAxes[a]; }
	bool IsAxisScaleDefault(int a) override { return Axes[a].Multiplier == 1.0f; }
	FString GetIdentifier() override { return "NX:0"; }

	void SetDefaultConfig() override
	{
		static const char *names[AX_COUNT] = { "Left Stick X", "Left Stick Y", "Right Stick X", "Right Stick Y" };
		Axes.Clear();
		for (int i = 0; i < AX_COUNT; i++)
		{
			AxisInfo info;
			info.Name = names[i];
			info.DeadZone = DefaultDeadZone;
			info.Multiplier = 1.0f;
			info.GameAxis = DefaultAxes[i];
			info.Value = 0;
			info.ButtonValue = 0;
			Axes.Push(info);
		}
	}

	// Same sign convention as Raze's SDL joystick: positive x is right, positive y is down, and the value is
	// subtracted from the game axis.
	void AddAxes(float axes[NUM_JOYAXIS])
	{
		for (int i = 0; i < AX_COUNT; ++i)
			if (Axes[i].GameAxis != JOYAXIS_None)
				axes[Axes[i].GameAxis] -= float(Axes[i].Value * Multiplier * Axes[i].Multiplier);
	}

	// The sticks also act as buttons (menus: KEY_PAD_LTHUMB_*; bindable: KEY_PAD_RTHUMB_*).
	void Stick(int ix, int iy, double x, double y, int base)
	{
		uint8_t b;
		Axes[ix].Value = Joy_RemoveDeadZone(x, Axes[ix].DeadZone, &b);
		Axes[iy].Value = Joy_RemoveDeadZone(y, Axes[iy].DeadZone, &b);
		// Joy_XYAxesToButtons: bit 0 right, bit 1 left, bit 2 down, bit 3 up - the order of KEY_PAD_LTHUMB_RIGHT...
		int buttons = Joy_XYAxesToButtons(Axes[ix].Value, Axes[iy].Value);
		Joy_GenerateButtonEvents(Axes[ix].ButtonValue, buttons, 4, base);
		Axes[ix].ButtonValue = buttons;
	}

	void ProcessInput(const nx_pad &p)
	{
		Stick(AX_LX, AX_LY, p.lx, p.ly, KEY_PAD_LTHUMB_RIGHT);
		Stick(AX_RX, AX_RY, p.rx, p.ry, KEY_PAD_RTHUMB_RIGHT);
	}

	struct AxisInfo
	{
		FString Name;
		float DeadZone;
		float Multiplier;
		EJoyAxis GameAxis;
		double Value;
		uint8_t ButtonValue;
	};
	static constexpr float DefaultDeadZone = 0.15f;
	static const EJoyAxis DefaultAxes[AX_COUNT];
	TArray<AxisInfo> Axes;
	float Multiplier = 1.0f;
	bool Enabled = true;
};

const EJoyAxis NXJoystick::DefaultAxes[AX_COUNT] = { JOYAXIS_Side, JOYAXIS_Forward, JOYAXIS_Yaw, JOYAXIS_Pitch };

static NXJoystick *Pad;
static uint32_t OldButtons;

// Digital buttons -> engine keys (ZL and ZR are the triggers)
static void PostButtons(uint32_t now)
{
	struct Map { uint32_t bit; int key_letter; int key_position; };
	static const Map map[] =
	{
		{ NXB_A, KEY_PAD_A, KEY_PAD_B },
		{ NXB_B, KEY_PAD_B, KEY_PAD_A },
		{ NXB_X, KEY_PAD_X, KEY_PAD_Y },
		{ NXB_Y, KEY_PAD_Y, KEY_PAD_X },
		{ NXB_L, KEY_PAD_LSHOULDER, KEY_PAD_LSHOULDER },
		{ NXB_R, KEY_PAD_RSHOULDER, KEY_PAD_RSHOULDER },
		{ NXB_ZL, KEY_PAD_LTRIGGER, KEY_PAD_LTRIGGER },
		{ NXB_ZR, KEY_PAD_RTRIGGER, KEY_PAD_RTRIGGER },
		{ NXB_PLUS, KEY_PAD_START, KEY_PAD_START },
		{ NXB_MINUS, KEY_PAD_BACK, KEY_PAD_BACK },
		{ NXB_LSTICK, KEY_PAD_LTHUMB, KEY_PAD_LTHUMB },
		{ NXB_RSTICK, KEY_PAD_RTHUMB, KEY_PAD_RTHUMB },
		{ NXB_UP, KEY_PAD_DPAD_UP, KEY_PAD_DPAD_UP },
		{ NXB_DOWN, KEY_PAD_DPAD_DOWN, KEY_PAD_DPAD_DOWN },
		{ NXB_LEFT, KEY_PAD_DPAD_LEFT, KEY_PAD_DPAD_LEFT },
		{ NXB_RIGHT, KEY_PAD_DPAD_RIGHT, KEY_PAD_DPAD_RIGHT },
		{ NXB_SL, KEY_JOY14, KEY_JOY14 },
		{ NXB_SR, KEY_JOY15, KEY_JOY15 },
	};
	uint32_t changed = now ^ OldButtons;
	if (!changed) return;
	for (const Map &m : map)
	{
		if (changed & m.bit)
		{
			event_t ev = {};
			ev.type = (now & m.bit) ? EV_KeyDown : EV_KeyUp;
			ev.data1 = nx_abxy ? m.key_position : m.key_letter;
			if (use_joystick && Pad && Pad->Enabled) D_PostEvent(&ev);
		}
	}
	OldButtons = now;
}

// ------------------------------------------------------------------ gyro -> view, like a precise mouse

static uint64_t LastGyroTick;
static double GyroRestX, GyroRestY;

static void GyroTick(const nx_pad &p)
{
	uint64_t now = Ticks();
	double dt = LastGyroTick ? double(now - LastGyroTick) / double(TickFreq()) : 0.0;
	LastGyroTick = now;
	if (dt <= 0.0 || dt > 0.1) return;

	if (nx_gyro == 0 || GUICapture) { GyroRestX = GyroRestY = 0; return; }
	if (nx_gyro == 2 && !(p.buttons & NXB_ZL)) { GyroRestX = GyroRestY = 0; return; }

	float yaw, pitch, roll;
	if (!nxhal_read_gyro(&yaw, &pitch, &roll)) return;

	float turn = nx_gyro_turn_axis == 1 ? -roll : (nx_gyro_turn_axis == 2 ? yaw - roll : yaw);
	float dz = nx_gyro_deadzone;
	if (fabsf(turn) < dz) turn = 0;
	if (fabsf(pitch) < dz) pitch = 0;
	if (turn == 0 && pitch == 0) return;

	// Raze: one mouse unit turns the view 1/16 of a degree (MOUSE_SCALE, gameinput.cpp) at m_yaw/m_pitch 1.
	const double unitsPerDeg = 16.0;
	double dx = -turn * dt * nx_gyro_sens_x * unitsPerDeg;
	double dy = pitch * dt * nx_gyro_sens_y * unitsPerDeg;
	if (nx_gyro_invert_x) dx = -dx;
	if (nx_gyro_invert_y) dy = -dy;

	// Keep the remainder so slow turns are not lost.
	dx += GyroRestX; dy += GyroRestY;
	double ix = trunc(dx * 64.0) / 64.0, iy = trunc(dy * 64.0) / 64.0;
	GyroRestX = dx - ix; GyroRestY = dy - iy;
	if (ix == 0 && iy == 0) return;

	event_t ev = {};
	ev.type = EV_Mouse;
	ev.x = float(ix);
	ev.y = float(iy);
	D_PostEvent(&ev);
}

// ------------------------------------------------------------------ rumble

// Raze has no rumble API. Every game shows damage as a red flash over the screen (palfadergb or the blood tint), drawn
// by DrawFullscreenBlends each frame: a sudden rise of its red part becomes a short rumble.
static uint64_t RumbleStop;
static float LastRed;

void NX_RumbleFromBlend(int r, int g, int b, int a, int tr, int tg, int tb)
{
	float fade = a > 0 ? (a / 255.f) * float(r - (g > b ? g : b)) / 255.f : 0.f;
	float tint = float(tr - (tg > tb ? tg : tb)) / 255.f;
	float red = fade > tint ? fade : tint;
	if (red < 0) red = 0;
	if (red > LastRed + 0.06f && nx_rumble > 0 && use_joystick && Pad && Pad->Enabled)
	{
		float amount = (0.35f + red * 2.0f) * (float)nx_rumble;
		if (amount > 1.f) amount = 1.f;
		nxhal_rumble(amount, amount * 0.6f);
		RumbleStop = Ticks() + TickFreq() * 3 / 20;   // 150 ms
	}
	LastRed = red;
}

static void RumbleTick()
{
	if (RumbleStop && Ticks() >= RumbleStop)
	{
		RumbleStop = 0;
		nxhal_rumble(0, 0);
	}
}

// USB or Bluetooth keyboard (handy for the engine console)
static uint8_t OldKeys[32];

// Keyboard HID usage codes -> engine DIK codes (and a character for text input)
static int HidToGameKey(int hid, uint32_t mods, int *ch)
{
	*ch = 0;
	bool shift = (mods & (1 << 1)) != 0; // HidKeyboardModifier_Shift
	static const uint8_t letters[26] = {
		DIK_A, DIK_B, DIK_C, DIK_D, DIK_E, DIK_F, DIK_G, DIK_H, DIK_I, DIK_J, DIK_K, DIK_L, DIK_M,
		DIK_N, DIK_O, DIK_P, DIK_Q, DIK_R, DIK_S, DIK_T, DIK_U, DIK_V, DIK_W, DIK_X, DIK_Y, DIK_Z };
	static const uint8_t digits[10] = { DIK_1, DIK_2, DIK_3, DIK_4, DIK_5, DIK_6, DIK_7, DIK_8, DIK_9, DIK_0 };
	if (hid >= 0x04 && hid <= 0x1d) { int c = 'a' + hid - 0x04; *ch = shift ? c - 32 : c; return letters[hid - 0x04]; }
	if (hid >= 0x1e && hid <= 0x27)
	{
		static const char dg[] = "1234567890", sh[] = "!@#$%^&*()";
		*ch = shift ? sh[hid - 0x1e] : dg[hid - 0x1e];
		return digits[hid - 0x1e];
	}
	if (hid >= 0x3a && hid <= 0x45) return DIK_F1 + (hid - 0x3a) + (hid >= 0x44 ? (DIK_F11 - DIK_F1 - 10) : 0);
	switch (hid)
	{
	case 0x28: return DIK_RETURN;
	case 0x29: return DIK_ESCAPE;
	case 0x2a: return DIK_BACK;
	case 0x2b: return DIK_TAB;
	case 0x2c: *ch = ' '; return DIK_SPACE;
	case 0x2d: *ch = shift ? '_' : '-'; return DIK_MINUS;
	case 0x2e: *ch = shift ? '+' : '='; return DIK_EQUALS;
	case 0x2f: *ch = shift ? '{' : '['; return DIK_LBRACKET;
	case 0x30: *ch = shift ? '}' : ']'; return DIK_RBRACKET;
	case 0x33: *ch = shift ? ':' : ';'; return DIK_SEMICOLON;
	case 0x34: *ch = shift ? '"' : '\''; return DIK_APOSTROPHE;
	case 0x35: return DIK_GRAVE;
	case 0x36: *ch = shift ? '<' : ','; return DIK_COMMA;
	case 0x37: *ch = shift ? '>' : '.'; return DIK_PERIOD;
	case 0x38: *ch = shift ? '?' : '/'; return DIK_SLASH;
	case 0x4f: return DIK_RIGHT;
	case 0x50: return DIK_LEFT;
	case 0x51: return DIK_DOWN;
	case 0x52: return DIK_UP;
	case 0xe0: return DIK_LCONTROL;
	case 0xe1: return DIK_LSHIFT;
	case 0xe2: return DIK_LMENU;
	default: return 0;
	}
}

static void KeyboardTick()
{
	uint8_t keys[16];
	uint32_t mods;
	int n = nxhal_read_keyboard(keys, 16, &mods);
	uint8_t now[32] = {};
	for (int i = 0; i < n; i++) now[keys[i] / 8] |= 1 << (keys[i] % 8);
	for (int k = 0; k < 256; k++)
	{
		bool was = OldKeys[k / 8] & (1 << (k % 8)), is = now[k / 8] & (1 << (k % 8));
		if (was == is) continue;
		int ch;
		int gk = HidToGameKey(k, mods, &ch);
		if (!gk) continue;
		event_t ev = {};
		if (GUICapture)
		{
			ev.type = EV_GUI_Event;
			ev.subtype = is ? EV_GUI_KeyDown : EV_GUI_KeyUp;
			switch (gk)
			{
			case DIK_RETURN: ev.data1 = GK_RETURN; break;
			case DIK_ESCAPE: ev.data1 = GK_ESCAPE; break;
			case DIK_BACK: ev.data1 = GK_BACKSPACE; break;
			case DIK_TAB: ev.data1 = GK_TAB; break;
			case DIK_UP: ev.data1 = GK_UP; break;
			case DIK_DOWN: ev.data1 = GK_DOWN; break;
			case DIK_LEFT: ev.data1 = GK_LEFT; break;
			case DIK_RIGHT: ev.data1 = GK_RIGHT; break;
			default: ev.data1 = ch ? toupper(ch) : 0; break;
			}
			if (!ev.data1 && !(is && ch)) continue;
			D_PostEvent(&ev);
			if (is && ch)
			{
				event_t c = {};
				c.type = EV_GUI_Event;
				c.subtype = EV_GUI_Char;
				c.data1 = ch;
				D_PostEvent(&c);
			}
		}
		else
		{
			ev.type = is ? EV_KeyDown : EV_KeyUp;
			ev.data1 = gk;
			ev.data2 = ch;
			D_PostEvent(&ev);
		}
	}
	memcpy(OldKeys, now, sizeof OldKeys);
}

// ------------------------------------------------------------------ engine interface

static void I_CheckGUICapture()
{
	bool wantCapt = sysCallbacks.WantGuiCapture && sysCallbacks.WantGuiCapture();
	if (wantCapt != GUICapture)
	{
		GUICapture = wantCapt;
		if (wantCapt) buttonMap.ResetButtonStates();
	}
}

void I_SetMouseCapture() {}
void I_ReleaseMouseCapture() {}

static nx_pad CurrentPad;

void I_GetEvent()
{
	nxhal_read_pad(&CurrentPad);
	PostButtons(CurrentPad.buttons);
	KeyboardTick();
}

void I_StartTic()
{
	// Raze ships use_joystick off (it expects a mouse and keyboard). On the console the controller is the only input,
	// so it is turned on here, once the console variables exist, and kept on over a raze.ini that says false.
	if (!use_joystick) use_joystick = true;
	if (!nxhal_applet_loop())
		throw CExitEvent(0);
	I_CheckGUICapture();
	I_GetEvent();
	GyroTick(CurrentPad);
	RumbleTick();
}

void I_StartFrame()
{
	if (use_joystick && Pad && Pad->Enabled)
		Pad->ProcessInput(CurrentPad);
}

void I_StartupJoysticks()
{
	// No use_joystick here: this runs before GameMain, while the console variables are not set up yet (assigning it
	// here crashed every game right after the launcher). I_StartTic turns it on.
	nxhal_input_init();
	if (!Pad) Pad = new NXJoystick();
}

void I_ShutdownInput()
{
	nxhal_rumble(0, 0);
	RumbleStop = 0;
	delete Pad;
	Pad = nullptr;
}

void I_GetJoysticks(TArray<IJoystickConfig *> &sticks)
{
	sticks.Clear();
	if (Pad)
	{
		M_LoadJoystickConfig(Pad);
		sticks.Push(Pad);
	}
}

void I_GetAxes(float axes[NUM_JOYAXIS])
{
	for (int i = 0; i < NUM_JOYAXIS; ++i) axes[i] = 0.0f;
	if (use_joystick && Pad && Pad->Enabled) Pad->AddAxes(axes);
}

IJoystickConfig *I_UpdateDeviceList()
{
	return NULL;
}
